// ManageNamesWindow.cpp - Tools > Manage Supplier / Species Names, plus the entry-time name checks.
//
// v0.13.0 rewrite (Jack's design, 2026-11-06). The old popup used one multi-select list for everything, so
// clicking a second supplier (to look at its email, say) silently selected both and the next Apply merged them.
// Now:
//   - the list is single-select: a click only ever SELECTS a name, and shows its name/email underneath;
//   - merging is a separate, deliberate act: tick the check boxes, press "Merge ticked...", choose which name to
//     keep in a confirmation that says how many entries will change;
//   - the names come from the master list (names.txt, src/core/NameMaster.h), not just the open sheet, so a
//     name keeps existing between sheets; names that are only on the open sheet are marked "not in list";
//   - a "Possible duplicates" strip offers to tick names that differ only by case, spacing or punctuation;
//   - a merge or rename is remembered as an alias (Barra -> Barramundi) and can be undone once.
//
// The second half of the file is what Add Entry calls (ResolveEntryNames / RecordEntryNames): snap to the list's
// spelling, correct a remembered alias, ask "did you mean...?" for a near match, and add a genuinely new name
// silently.
//
// Rules from ARCHITECTURE.md followed here: every dimension goes through S(); ListView_SetItemText is a
// multi-statement macro so its text always comes from a named variable; the popup disables the main window on
// creation and re-enables it in its own WM_DESTROY; Esc closes via subclassing because this is a plain window.
#include "ManageNamesWindow.h"

#include "../PlatformWin.h"
#include <algorithm>
#include <cwchar>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../core/FishBalanceCore.h"
#include "../core/FishBalanceControlLimits.h"
#include "../core/NameMaster.h"
#include "../core/NameFindLogic.h" // v0.26.0: the Find box rules
#include "../data/AppData.h"
#include "../data/FishBalanceWin32IO.h"
#include "../data/Storage.h"
#include "ControlIds.h"
#include "UiState.h"
#include "MainWindowApi.h"
#include "MainWindowLayout.h"
#include "PopupPlacement.h"

namespace {

// ---------------------------------------------------------------------------
// Shared helpers
// ---------------------------------------------------------------------------

std::wstring TodayISO() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    SimpleDate d;
    d.year = st.wYear;
    d.month = st.wMonth;
    d.day = st.wDay;
    return FormatDateISO(d);
}

// First use: names.txt does not exist yet, so start the lists from whatever is on the open sheet. Afterwards the
// file exists and the sheet no longer decides what is in the lists.
void EnsureNameMasterSeeded() {
    if (g_nameMaster.fileExisted) return;
    AddSheetNamesToMaster(L"");
    SaveNameMaster(); // on failure fileExisted stays false and the next call simply tries again
}

// ---------------------------------------------------------------------------
// Manage Names window state (file-local)
// ---------------------------------------------------------------------------

struct ManageRow {
    std::wstring name;
    int entries = 0;          // how many entries on the OPEN sheet use it
    std::wstring email;       // suppliers only
    std::wstring aliases;     // "Blk Flat, Dusky Flathead" - other spellings that mean this name
    bool inMaster = false;
    bool recent = false;      // added to the master list in the last 7 days
    bool isMixed = false;     // v0.25.36: species only - a mixed lot (mixedlots.txt)
};

struct UndoSnapshot {
    bool valid = false;
    std::vector<Entry> entries;
    NameMasterData master;
    MixedLotData mixed;       // v0.25.36
    std::map<std::wstring, std::wstring> emails;
    bool dirty = false;
};

HWND g_hRadioSupplier = nullptr, g_hRadioSpecies = nullptr;
HWND g_hDupLbl = nullptr, g_hDupBtn = nullptr, g_hHint = nullptr;
HWND g_hList = nullptr;
HWND g_hListTip = nullptr;                    // v0.27.17: hover tooltip on a cut-off Email / Also known as cell
std::wstring g_tipText;
int g_tipRow = -1, g_tipSub = -1;
HWND g_hTickLbl = nullptr, g_hMergeBtn = nullptr;
HWND g_hNameLbl = nullptr, g_hNameEdit = nullptr, g_hRenameBtn = nullptr, g_hListBtn = nullptr;
HWND g_hEmailLbl = nullptr, g_hEmailEdit = nullptr, g_hEmailBtn = nullptr, g_hDontEmail = nullptr; // g_hDontEmail: v0.27.0
HWND g_hAliasLbl = nullptr, g_hAliasEdit = nullptr, g_hAliasAddBtn = nullptr, g_hAliasRemBtn = nullptr;
HWND g_hStatus = nullptr, g_hUndoBtn = nullptr, g_hCloseBtn = nullptr;
HWND g_hMixedLbl = nullptr, g_hMixedInfo = nullptr, g_hMixedBtn = nullptr; // v0.25.36: species only (where the Email row is for suppliers)
HWND g_hFindLbl = nullptr, g_hFindEdit = nullptr, g_hFindInfo = nullptr;      // v0.26.0: Find box

bool g_isSupplier = true;
std::vector<ManageRow> g_rows;
std::vector<std::wstring> g_dupGroup; // the names the "Tick these" button ticks
bool g_populating = false;            // true while the list is being rebuilt (ignore its change notifications)
bool g_settingText = false;           // true while the name/email boxes are being filled in by code
UndoSnapshot g_undo;

std::wstring g_pendingMixedLot; // v0.25.36: set by ResolveEntryNames when the user chose "mixed lot", used by RecordEntryNames

NameList& CurrentList() { return g_isSupplier ? g_nameMaster.suppliers : g_nameMaster.species; }

void SetStatus(const std::wstring& text) {
    if (g_hStatus) SetWindowTextW(g_hStatus, text.c_str());
}

std::wstring EntriesText(int n) { return std::to_wstring(n) + (n == 1 ? L" entry" : L" entries"); }

// Rows = every name in the master list + any name on the open sheet that is not in the list yet.
void BuildRows() {
    g_rows.clear();
    const NameList& list = CurrentList();
    std::map<std::wstring, int> counts;
    for (const Entry& e : g_entries) counts[g_isSupplier ? e.supplier : e.product]++;
    const std::wstring today = TodayISO();

    auto addRow = [&](const std::wstring& name, bool inMaster) {
        ManageRow r;
        r.name = name;
        auto c = counts.find(name);
        r.entries = (c == counts.end()) ? 0 : c->second;
        if (g_isSupplier) {
            auto em = g_supplierEmails.find(name);
            if (em != g_supplierEmails.end()) r.email = em->second;
        }
        r.inMaster = inMaster;
        r.isMixed = !g_isSupplier && MixedLotHas(g_mixedLots, name);
        {
            const std::vector<std::wstring> al = AliasesOf(list, name);
            for (size_t i = 0; i < al.size(); i++) r.aliases += (i ? L", " : L"") + al[i];
        }
        if (inMaster) {
            auto a = list.added.find(name);
            r.recent = a != list.added.end() && NameAddedRecently(a->second, today, 7);
        }
        g_rows.push_back(r);
    };
    std::set<std::wstring> seen;
    for (const std::wstring& n : list.names) {
        if (seen.insert(n).second) addRow(n, true);
    }
    // v0.25.36: mixed lots are not in names.txt, but they are listed here (even with no entries on this sheet) so they
    // can be renamed, merged or un-flagged.
    if (!g_isSupplier) {
        for (const std::wstring& n : g_mixedLots.names) {
            if (seen.insert(n).second) addRow(n, false);
        }
    }
    for (const auto& kv : counts) {
        if (!kv.first.empty() && seen.insert(kv.first).second) addRow(kv.first, false);
    }
    std::sort(g_rows.begin(), g_rows.end(), [](const ManageRow& a, const ManageRow& b) {
        return std::make_pair(NameKey(a.name), a.name) < std::make_pair(NameKey(b.name), b.name);
    });
}

int FindRow(const std::wstring& name) {
    for (size_t i = 0; i < g_rows.size(); i++) {
        if (g_rows[i].name == name) return (int)i;
    }
    return -1;
}

int SelectedRow() {
    if (!g_hList) return -1;
    int i = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED);
    return (i >= 0 && i < (int)g_rows.size()) ? i : -1;
}

std::vector<int> TickedRows() {
    std::vector<int> out;
    const int n = (int)g_rows.size();
    for (int i = 0; i < n; i++) {
        if (ListView_GetCheckState(g_hList, i)) out.push_back(i);
    }
    return out;
}

// Enables/disables and fills everything below and around the list from the current selection and ticks.
void RefreshControls() {
    const int sel = SelectedRow();
    const std::vector<int> ticked = TickedRows();

    // Tick summary + Merge button
    std::wstring tickText = ticked.empty() ? L"Nothing ticked" : std::to_wstring(ticked.size()) + L" ticked";
    SetWindowTextW(g_hTickLbl, tickText.c_str());
    std::wstring mergeText = ticked.size() >= 2 ? L"Merge ticked (" + std::to_wstring(ticked.size()) + L")..." : L"Merge ticked...";
    SetWindowTextW(g_hMergeBtn, mergeText.c_str());
    EnableWindow(g_hMergeBtn, ticked.size() >= 2 ? TRUE : FALSE);

    // Name / email boxes follow the selection
    g_settingText = true;
    if (sel >= 0) {
        SetWindowTextW(g_hNameEdit, g_rows[sel].name.c_str());
        const EmailFieldParse pe = ParseEmailField(g_rows[sel].email); // v0.27.0: addresses in the box, "don't email" in the tick box
        SetWindowTextW(g_hEmailEdit, (pe.ok ? JoinEmailAddresses(pe.field.addresses) : g_rows[sel].email).c_str());
        SendMessageW(g_hDontEmail, BM_SETCHECK, pe.field.dontEmail ? BST_CHECKED : BST_UNCHECKED, 0);
    } else {
        SetWindowTextW(g_hNameEdit, L"");
        SetWindowTextW(g_hEmailEdit, L"");
        SendMessageW(g_hDontEmail, BM_SETCHECK, BST_UNCHECKED, 0);
    }
    g_settingText = false;
    EnableWindow(g_hNameEdit, sel >= 0 ? TRUE : FALSE);
    EnableWindow(g_hEmailEdit, (sel >= 0 && g_isSupplier) ? TRUE : FALSE);
    EnableWindow(g_hEmailBtn, (sel >= 0 && g_isSupplier) ? TRUE : FALSE);
    EnableWindow(g_hDontEmail, (sel >= 0 && g_isSupplier) ? TRUE : FALSE);
    ShowWindow(g_hDontEmail, g_isSupplier ? SW_SHOW : SW_HIDE);
    ShowWindow(g_hEmailLbl, g_isSupplier ? SW_SHOW : SW_HIDE);
    ShowWindow(g_hEmailEdit, g_isSupplier ? SW_SHOW : SW_HIDE);
    ShowWindow(g_hEmailBtn, g_isSupplier ? SW_SHOW : SW_HIDE);

    // v0.25.36: the Lot type row takes the Email row's place for species.
    ShowWindow(g_hMixedLbl, g_isSupplier ? SW_HIDE : SW_SHOW);
    ShowWindow(g_hMixedInfo, g_isSupplier ? SW_HIDE : SW_SHOW);
    ShowWindow(g_hMixedBtn, g_isSupplier ? SW_HIDE : SW_SHOW);
    if (!g_isSupplier) {
        if (sel < 0) {
            SetWindowTextW(g_hMixedInfo, L"");
            SetWindowTextW(g_hMixedBtn, L"Make mixed lot");
        } else if (g_rows[sel].isMixed) {
            SetWindowTextW(g_hMixedInfo, L"A mixed lot: kept out of the Species suggestions.");
            SetWindowTextW(g_hMixedBtn, L"Make normal species");
        } else {
            SetWindowTextW(g_hMixedInfo, LooksLikeMixedLotName(g_rows[sel].name)
                ? L"A normal species. This name looks like a mixed lot - is it?" : L"A normal species.");
            SetWindowTextW(g_hMixedBtn, L"Make mixed lot");
        }
        EnableWindow(g_hMixedBtn, sel >= 0 ? TRUE : FALSE);
    }

    // Add to / Remove from list
    if (sel < 0) {
        SetWindowTextW(g_hListBtn, L"Remove from list");
        EnableWindow(g_hListBtn, FALSE);
    } else if (!g_rows[sel].inMaster) {
        SetWindowTextW(g_hListBtn, L"Add to list");
        EnableWindow(g_hListBtn, TRUE);
    } else {
        SetWindowTextW(g_hListBtn, L"Remove from list");
        EnableWindow(g_hListBtn, g_rows[sel].entries == 0 ? TRUE : FALSE); // a name this sheet uses can't just vanish
    }
    EnableWindow(g_hUndoBtn, g_undo.valid ? TRUE : FALSE);

    // Aliases: only for a name that is in the list. Add needs a typed alias; Remove needs a name that has aliases.
    const bool aliasOk = sel >= 0 && g_rows[sel].inMaster;
    SendMessageW(g_hAliasEdit, CB_RESETCONTENT, 0, 0);
    SetWindowTextW(g_hAliasEdit, L"");
    if (aliasOk) {
        for (const std::wstring& a : AliasesOf(CurrentList(), g_rows[sel].name)) {
            SendMessageW(g_hAliasEdit, CB_ADDSTRING, 0, (LPARAM)a.c_str());
        }
    }
    EnableWindow(g_hAliasEdit, aliasOk ? TRUE : FALSE);
    EnableWindow(g_hAliasAddBtn, aliasOk ? TRUE : FALSE);
    EnableWindow(g_hAliasRemBtn, (aliasOk && !g_rows[sel].aliases.empty()) ? TRUE : FALSE);

    // Rename is available once the box holds a different, non-empty name
    bool canRename = false;
    if (sel >= 0) {
        wchar_t buf[kMaxSupplierSpeciesLength + 2];
        GetWindowTextW(g_hNameEdit, buf, (int)(kMaxSupplierSpeciesLength + 2));
        const std::wstring typed = CollapseNameSpaces(buf);
        canRename = !typed.empty() && typed != g_rows[sel].name;
    }
    EnableWindow(g_hRenameBtn, canRename ? TRUE : FALSE);

    // Duplicates strip
    std::vector<std::wstring> names;
    for (const ManageRow& r : g_rows) names.push_back(r.name);
    auto groups = FindDuplicateNameGroups(names);
    g_dupGroup = groups.empty() ? std::vector<std::wstring>() : groups[0];
    if (g_dupGroup.size() > 1) {
        std::wstring text = L"Possible duplicates:  ";
        for (size_t i = 0; i < g_dupGroup.size(); i++) {
            if (i) text += L"  /  ";
            text += g_dupGroup[i];
        }
        SetWindowTextW(g_hDupLbl, text.c_str());
        ShowWindow(g_hDupLbl, SW_SHOW);
        ShowWindow(g_hDupBtn, SW_SHOW);
    } else {
        ShowWindow(g_hDupLbl, SW_HIDE);
        ShowWindow(g_hDupBtn, SW_HIDE);
    }
}

void SetColumnWidths() {
    // v0.27.13: the columns share the list's width, so "Also known as" and the note column are never pushed off the right edge by a
    // long email list. Entries and the note column are fixed; Name / Email / Also known as share the rest. Species has no email, so
    // that column collapses to nothing and Name / Also known as share it.
    RECT rc;
    GetClientRect(g_hList, &rc);
    const int fixedW = S(65) + S(70);
    const int avail = (std::max)(S(300), (int)rc.right - GetSystemMetrics(SM_CXVSCROLL) - S(4) - fixedW);
    const int nameW = g_isSupplier ? avail * 26 / 100 : avail * 55 / 100;
    const int emailW = g_isSupplier ? avail * 44 / 100 : 0;
    const int akaW = avail - nameW - emailW;
    ListView_SetColumnWidth(g_hList, 0, nameW);
    ListView_SetColumnWidth(g_hList, 1, S(65));
    ListView_SetColumnWidth(g_hList, 2, emailW);
    ListView_SetColumnWidth(g_hList, 3, akaW);
    ListView_SetColumnWidth(g_hList, 4, S(70));
}

// Rebuilds the list. `selectName` (if still present) stays selected so the boxes below keep showing it.
void PopulateList(const std::wstring& selectName) {
    g_populating = true;
    ListView_DeleteAllItems(g_hList);
    BuildRows();
    for (size_t i = 0; i < g_rows.size(); i++) {
        const ManageRow& r = g_rows[i];
        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = (int)i;
        item.iSubItem = 0;
        item.pszText = const_cast<LPWSTR>(r.name.c_str());
        ListView_InsertItem(g_hList, &item);
        std::wstring cnt = std::to_wstring(r.entries);
        ListView_SetItemText(g_hList, (int)i, 1, const_cast<LPWSTR>(cnt.c_str()));
        std::wstring email = g_isSupplier ? EmailColumnText(r.email) : r.email; // v0.27.0: several addresses / "not emailed"
        ListView_SetItemText(g_hList, (int)i, 2, const_cast<LPWSTR>(email.c_str()));
        std::wstring note = r.isMixed ? (r.inMaster ? L"mixed lot, in list" : L"mixed lot")
                          : (!r.inMaster ? L"not in list" : (r.recent ? L"new" : L""));
        if (!g_isSupplier && !r.isMixed && LooksLikeMixedLotName(r.name)) note += (note.empty() ? L"mixed lot?" : L", mixed lot?");
        ListView_SetItemText(g_hList, (int)i, 3, const_cast<LPWSTR>(r.aliases.c_str()));
        ListView_SetItemText(g_hList, (int)i, 4, const_cast<LPWSTR>(note.c_str()));
    }
    SetColumnWidths();
    int idx = selectName.empty() ? -1 : FindRow(selectName);
    if (idx >= 0) {
        ListView_SetItemState(g_hList, idx, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(g_hList, idx, FALSE);
    }
    g_populating = false;
    RefreshControls();
}

// ---------------------------------------------------------------------------
// Choosing which name survives a merge
// ---------------------------------------------------------------------------

typedef HRESULT(WINAPI* TaskDialogIndirectFn)(const TASKDIALOGCONFIG*, int*, int*, BOOL*);

// Returns the index (into `names`) of the name to keep, or -1 for Cancel. Uses a Task Dialog with one radio button
// per name where available (needs the comctl32 v6 manifest, Vista or later); otherwise - or with many names - a
// plain Yes/No question about the most-used name.
// `listMerge` (in/out): the "also merge them in the list" tick box. Unticked = only fix the entries on this sheet and
// leave the names in the master list alone (right when a real name was simply typed by mistake).
int ChooseKeepName(HWND owner, const std::vector<std::wstring>& names, const std::vector<int>& counts, int defaultIdx,
                   const std::wstring& extra, bool& listMerge) {
    int total = 0;
    for (int c : counts) total += c;

    TaskDialogIndirectFn fn = nullptr;
    if (HMODULE h = GetModuleHandleW(L"comctl32.dll")) {
        fn = reinterpret_cast<TaskDialogIndirectFn>(reinterpret_cast<void*>(GetProcAddress(h, "TaskDialogIndirect")));
    }
    if (fn && names.size() <= 8) {
        const int kRadioBase = 1000;
        std::vector<std::wstring> labels;
        std::vector<TASKDIALOG_BUTTON> radios;
        for (size_t i = 0; i < names.size(); i++) {
            labels.push_back(names[i] + L"   (" + EntriesText(total - counts[i]) + L" change)");
        }
        for (size_t i = 0; i < names.size(); i++) {
            TASKDIALOG_BUTTON b;
            b.nButtonID = kRadioBase + (int)i;
            b.pszButtonText = labels[i].c_str();
            radios.push_back(b);
        }
        TASKDIALOG_BUTTON buttons[2];
        buttons[0].nButtonID = IDOK;
        buttons[0].pszButtonText = L"Merge";
        buttons[1].nButtonID = IDCANCEL;
        buttons[1].pszButtonText = L"Cancel";

        const std::wstring instruction = L"Merge " + std::to_wstring(names.size()) + L" names into one?";
        const std::wstring content = L"Choose the name to keep. Entries on this sheet using the other names are changed "
                                     L"to it." +
                                     (extra.empty() ? std::wstring() : L"\n\n" + extra);
        TASKDIALOGCONFIG cfg{};
        cfg.cbSize = sizeof(cfg);
        cfg.hwndParent = owner;
        cfg.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | (listMerge ? TDF_VERIFICATION_FLAG_CHECKED : 0);
        cfg.pszVerificationText = L"They are the same thing spelled differently: also remove the other names from the list "
                                  L"and correct them automatically from now on";
        cfg.pszWindowTitle = L"Merge Names";
        cfg.pszMainInstruction = instruction.c_str();
        cfg.pszContent = content.c_str();
        cfg.cButtons = 2;
        cfg.pButtons = buttons;
        cfg.nDefaultButton = IDOK;
        cfg.cRadioButtons = (UINT)radios.size();
        cfg.pRadioButtons = radios.data();
        cfg.nDefaultRadioButton = kRadioBase + defaultIdx;
        int button = 0, radio = 0;
        BOOL verified = listMerge ? TRUE : FALSE;
        if (SUCCEEDED(fn(&cfg, &button, &radio, &verified))) {
            if (button != IDOK) return -1;
            listMerge = verified ? true : false;
            const int idx = radio - kRadioBase;
            return (idx >= 0 && idx < (int)names.size()) ? idx : defaultIdx;
        }
        // Task Dialog failed to show: fall through to the plain question.
    }

    std::wstring msg = L"Merge " + std::to_wstring(names.size()) + L" names into \"" + names[defaultIdx] + L"\"?\n\n" +
                       EntriesText(total - counts[defaultIdx]) + L" will change. The other names are replaced "
                       L"everywhere they appear.";
    if (!extra.empty()) msg += L"\n\n" + extra;
    return MessageBoxW(owner, msg.c_str(), L"Merge Names", MB_YESNO | MB_ICONQUESTION) == IDYES ? defaultIdx : -1;
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------

void TakeUndoSnapshot() {
    g_undo.valid = true;
    g_undo.entries = g_entries;
    g_undo.master = g_nameMaster;
    g_undo.mixed = g_mixedLots; // v0.25.36
    g_undo.emails = g_supplierEmails;
    g_undo.dirty = g_dirty;
}

// Folds `sources` into `target` on the open sheet, in the master list and (suppliers) in the email list.
// `alsoList` false = fix the entries only: the names stay in the list, no alias is recorded, emails are untouched.
void ExecuteMerge(const std::vector<std::wstring>& sources, const std::wstring& target, bool isRename = false,
                  bool alsoList = true) {
    TakeUndoSnapshot();

    // v0.25.36: mixed lots (species only). A rename of a mixed lot keeps it a mixed lot under the new name ("rock x" ->
    // "blk flt x"); a merge into a name that is already a mixed lot stays a mixed lot; a merge into an ordinary species
    // makes the lot ordinary (the target's own setting wins). The source flags are dropped because those names vanish.
    // A mixed lot never goes into names.txt, so the list steps below are skipped for it.
    bool mixedTarget = false;
    bool mixedChanged = false;
    if (!g_isSupplier) {
        bool anySourceMixed = false;
        for (const std::wstring& s : sources) {
            if (MixedLotHas(g_mixedLots, s)) anySourceMixed = true;
        }
        mixedTarget = MixedLotHas(g_mixedLots, target) || (isRename && anySourceMixed);
        for (const std::wstring& s : sources) {
            if (s != target && MixedLotRemove(g_mixedLots, s)) mixedChanged = true; // (a merge lists the kept name among the sources)
        }
        if (mixedTarget && MixedLotAdd(g_mixedLots, target, TodayISO())) mixedChanged = true;
    }

    // Email: the kept supplier's own address wins; if it has none, the first address found on the others.
    bool emailsChanged = false;
    std::wstring keptEmail;
    if (g_isSupplier && alsoList) {
        auto t = g_supplierEmails.find(target);
        if (t != g_supplierEmails.end()) keptEmail = t->second;
        for (const std::wstring& s : sources) {
            if (s == target) continue;
            auto it = g_supplierEmails.find(s);
            if (keptEmail.empty() && it != g_supplierEmails.end()) keptEmail = it->second;
            if (it != g_supplierEmails.end()) { g_supplierEmails.erase(it); emailsChanged = true; }
        }
        if (!keptEmail.empty()) {
            auto t2 = g_supplierEmails.find(target);
            if (t2 == g_supplierEmails.end() || t2->second != keptEmail) {
                g_supplierEmails[target] = keptEmail;
                emailsChanged = true;
            }
        }
    }

    int changed = 0;
    for (Entry& e : g_entries) {
        std::wstring& field = g_isSupplier ? e.supplier : e.product;
        if (field == target) continue;
        for (const std::wstring& s : sources) {
            if (field == s) { field = target; changed++; break; }
        }
    }

    if (mixedTarget) {
        // v0.25.36: names.txt is left alone - a mixed lot is not a species-list name.
    } else if (alsoList) NameListMerge(CurrentList(), sources, target, TodayISO());
    else NameListAdd(CurrentList(), target, TodayISO()); // the kept name must be in the list (no-op if it is)
    const bool masterSaved = SaveNameMaster() && (!mixedChanged || SaveMixedLots());
    const bool emailsSaved = emailsChanged ? SaveSupplierEmails() : true;

    if (g_editIndex != -1) CancelEdit();
    // A pending Undo Delete buffer may hold a copy of a row carrying an old spelling; undoing it afterwards would
    // bring the variant back (same rule as the old Apply button), so any actual change drops it.
    if (changed > 0) { ClearUndoState(); g_dirty = true; }
    RefreshAll();
    PopulateList(target);

    std::wstring status = !alsoList
        ? L"Changed " + std::to_wstring(changed) + (changed == 1 ? L" entry" : L" entries") + L" to \"" + target +
          L"\". The other names are still in the list."
        : isRename
        ? L"Renamed \"" + sources[0] + L"\" to \"" + target + L"\". " + EntriesText(changed) + L" updated."
        : L"Merged " + std::to_wstring(sources.size()) + L" names into \"" + target + L"\". " + EntriesText(changed) + L" updated.";
    SetStatus(status);
    if (!masterSaved || !emailsSaved) {
        MessageBoxW(g_hManageWnd,
                    L"The change was made, but names.txt could not be written. It will be lost when "
                    L"the app closes unless a later save succeeds. Check that it isn't open in another "
                    L"program.",
                    L"Save Failed", MB_OK | MB_ICONWARNING);
    }
}

void DoMergeTicked() {
    const std::vector<int> ticked = TickedRows();
    if (ticked.size() < 2) return;
    std::vector<std::wstring> names;
    std::vector<int> counts;
    int best = 0;
    for (size_t i = 0; i < ticked.size(); i++) {
        names.push_back(g_rows[ticked[i]].name);
        counts.push_back(g_rows[ticked[i]].entries);
        if (counts[i] > counts[best]) best = (int)i;
    }

    std::wstring extra;
    if (g_isSupplier) {
        std::vector<std::wstring> distinct;
        std::wstring lines;
        for (int ri : ticked) {
            const ManageRow& r = g_rows[ri];
            if (r.email.empty()) continue;
            if (std::find(distinct.begin(), distinct.end(), r.email) == distinct.end()) distinct.push_back(r.email);
            lines += L"\n  " + r.name + L"  -  " + EmailColumnText(r.email);
        }
        if (distinct.size() > 1) {
            extra = L"These suppliers have different email addresses:" + lines +
                    L"\n\nThe kept supplier's address is used (or the first one above, if it has none). You can "
                    L"change it afterwards.";
        }
    }
    // Default for the tick box: ticked unless two or more of the names are genuinely different names in the list
    // (capitals/spacing/punctuation ignored) - then it is most likely a real name typed by mistake, so only the entries
    // are fixed. A name that is not in the list at all (a stray typo from this sheet) never prevents the tick.
    bool listMerge = true;
    for (int ri : ticked) {
        if (g_rows[ri].inMaster && NameKey(g_rows[ri].name) != NameKey(g_rows[ticked[0]].name)) listMerge = false;
        if (g_rows[ri].isMixed) listMerge = false; // v0.25.36: a mixed lot is fixed on the sheet only - no alias, no list change
    }
    const int keep = ChooseKeepName(g_hManageWnd, names, counts, best, extra, listMerge);
    if (keep < 0) return; // cancelled - nothing has changed
    ExecuteMerge(names, names[keep], false, listMerge);
}

void DoTickDuplicates() {
    const int n = (int)g_rows.size();
    for (int i = 0; i < n; i++) {
        const bool want = std::find(g_dupGroup.begin(), g_dupGroup.end(), g_rows[i].name) != g_dupGroup.end();
        ListView_SetCheckState(g_hList, i, want ? TRUE : FALSE);
    }
    RefreshControls();
}

void DoRename() {
    const int sel = SelectedRow();
    if (sel < 0) return;
    wchar_t buf[kMaxSupplierSpeciesLength + 2];
    GetWindowTextW(g_hNameEdit, buf, (int)(kMaxSupplierSpeciesLength + 2));
    const std::wstring newName = CollapseNameSpaces(buf);
    const std::wstring oldName = g_rows[sel].name;
    if (newName.empty() || newName == oldName) return;
    if (newName.find(L'|') != std::wstring::npos) {
        MessageBoxW(g_hManageWnd, L"Names can't contain the '|' character - it's used internally as a separator when saving.",
                    L"Invalid Name", MB_OK | MB_ICONWARNING);
        return;
    }

    // Typing a name that is already in the list (even just in different capitals) means "merge into that one".
    std::wstring existing;
    const std::wstring newKey = NameKey(newName);
    for (const ManageRow& r : g_rows) {
        if (r.name != oldName && (r.name == newName || (!newKey.empty() && NameKey(r.name) == newKey))) {
            existing = r.name;
            break;
        }
    }
    if (!existing.empty()) {
        const std::wstring msg = L"\"" + existing + L"\" is already in the list.\n\nMerge \"" + oldName + L"\" into \"" +
                                 existing + L"\"? " + EntriesText(g_rows[sel].entries) + L" will change.";
        if (MessageBoxW(g_hManageWnd, msg.c_str(), L"Merge Names", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
        ExecuteMerge({ oldName }, existing, false, !g_rows[sel].isMixed); // v0.25.36: entries only for a mixed lot
        return;
    }
    ExecuteMerge({ oldName }, newName, true);
}

void DoSaveEmail() {
    const int sel = SelectedRow();
    if (sel < 0 || !g_isSupplier) return;
    const std::wstring supplier = g_rows[sel].name;
    wchar_t buf[kMaxEmailFieldLength + 2];
    GetWindowTextW(g_hEmailEdit, buf, (int)(kMaxEmailFieldLength + 2));
    const std::wstring typed = TrimW(buf);
    // v0.27.0: several addresses (commas or semicolons; the first is the To address, the rest are Cc) and a "Don't email" tick.
    if (typed.find(L'|') != std::wstring::npos || typed.find(L'!') != std::wstring::npos) {
        MessageBoxW(g_hManageWnd, L"Email addresses can't contain the '|' or '!' characters.", L"Invalid Email", MB_OK | MB_ICONWARNING);
        return;
    }
    const EmailFieldParse parsed = ParseEmailField(typed);
    if (!parsed.ok) {
        MessageBoxW(g_hManageWnd, (parsed.error + L"\n\nSeparate several addresses with commas or semicolons.").c_str(), L"Invalid Email", MB_OK | MB_ICONWARNING);
        return;
    }
    const std::vector<EmailEndingWarning> oddEndings = FindUnusualEmailEndings(parsed.field.addresses); // v0.27.12: warn, never block
    if (!oddEndings.empty() &&
        MessageBoxW(g_hManageWnd, EmailEndingWarningText(oddEndings).c_str(), L"Check the Email Address", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
        return;
    EmailField toStore = parsed.field;
    toStore.dontEmail = (SendMessageW(g_hDontEmail, BM_GETCHECK, 0, 0) == BST_CHECKED);
    const std::wstring email = FormatEmailField(toStore); // "" = nothing to store; "!" = no address yet but never emailed
    if (email.empty()) g_supplierEmails.erase(supplier);
    else {
        g_supplierEmails[supplier] = email;
        // v0.15.0: the address is stored on the supplier's names.txt line, so the supplier must be in the list.
        NameListAdd(g_nameMaster.suppliers, supplier, TodayISO());
    }
    const bool saved = SaveSupplierEmails();
    PopulateList(supplier);
    if (saved) {
        SetStatus(email.empty() ? L"Email cleared for \"" + supplier + L"\"."
                                : (toStore.dontEmail ? L"Saved for \"" + supplier + L"\" - this supplier will not be emailed."
                                                     : L"Email saved for \"" + supplier + L"\"."));
    } else {
        MessageBoxW(g_hManageWnd,
                    L"Could not save the email address to disk - the change is still in memory for this session, but "
                    L"will be lost when the app closes unless the save succeeds. Check that names.txt isn't open in "
                    L"another program and try again.",
                    L"Save Failed", MB_OK | MB_ICONWARNING);
    }
}

void DoAddRemoveListName() {
    const int sel = SelectedRow();
    if (sel < 0) return;
    const std::wstring name = g_rows[sel].name;
    std::wstring status;
    bool removed = false;
    if (!g_rows[sel].inMaster) {
        NameListAdd(CurrentList(), name, TodayISO());
        status = L"\"" + name + L"\" added to the list.";
    } else if (g_rows[sel].entries == 0) {
        NameListRemove(CurrentList(), name);
        if (g_isSupplier) g_supplierEmails.erase(name); // the address lives on the list line, so it goes too
        status = L"\"" + name + L"\" removed from the list.";
        removed = true;
    } else {
        return;
    }
    const bool saved = SaveNameMaster();
    PopulateList(removed ? std::wstring() : name);
    SetStatus(status);
    if (!saved) {
        MessageBoxW(g_hManageWnd, L"Could not save names.txt. The change is in memory only until a later save succeeds.",
                    L"Save Failed", MB_OK | MB_ICONWARNING);
    }
}

// v0.25.36: Make mixed lot / Make normal species (species only). Making a lot mixed takes the name out of names.txt
// (its aliases go with it, and the status line says so) - except "Mixed" itself, which stays so that the alias "x" can
// point at it. Making it normal puts it back in the list.
void DoToggleMixed() {
    const int sel = SelectedRow();
    if (sel < 0 || g_isSupplier) return;
    const std::wstring name = g_rows[sel].name;
    std::wstring status;
    TakeUndoSnapshot();
    if (g_rows[sel].isMixed) {
        MixedLotRemove(g_mixedLots, name);
        NameListAdd(g_nameMaster.species, name, TodayISO());
        status = L"\"" + name + L"\" is now a normal species and is in the list.";
    } else {
        MixedLotAdd(g_mixedLots, name, TodayISO());
        status = L"\"" + name + L"\" is now a mixed lot.";
        if (NameKey(name) != NameKey(L"Mixed") && NameListHas(g_nameMaster.species, name)) {
            const std::vector<std::wstring> gone = AliasesOf(g_nameMaster.species, name);
            NameListRemove(g_nameMaster.species, name);
            status += L" It was taken out of the species list";
            if (!gone.empty()) status += L" (" + std::to_wstring(gone.size()) + (gone.size() == 1 ? L" alias" : L" aliases") + L" went with it)";
            status += L".";
        }
    }
    const bool saved = SaveMixedLots() && SaveNameMaster();
    RefreshAll(); // the Species drop-down and the unusual-price marks follow the flag
    PopulateList(name);
    SetStatus(status);
    if (!saved) {
        MessageBoxW(g_hManageWnd, L"Could not save the names files. The change is in memory only until a later save succeeds.",
                    L"Save Failed", MB_OK | MB_ICONWARNING);
    }
}

void DoAddAlias() {
    const int sel = SelectedRow();
    if (sel < 0 || !g_rows[sel].inMaster) return;
    const std::wstring name = g_rows[sel].name;
    wchar_t buf[kMaxSupplierSpeciesLength + 2];
    GetWindowTextW(g_hAliasEdit, buf, (int)(kMaxSupplierSpeciesLength + 2));
    const std::wstring typed = CollapseNameSpaces(buf);
    // Would this replace an alias that points somewhere else? Say so in the status line afterwards.
    std::wstring movedFrom;
    std::wstring replacedSpelling; // same spelling ignoring capitals/spaces/punctuation, so it is replaced, not added
    {
        const NameList& cur = CurrentList();
        for (const auto& kv : cur.aliases) {
            if (NameKey(kv.first) != NameKey(typed)) continue;
            if (kv.second != name) movedFrom = kv.second;
            else if (kv.first != typed) replacedSpelling = kv.first;
        }
    }
    const UndoSnapshot previousUndo = g_undo;
    TakeUndoSnapshot();
    const AliasAddResult res = NameListAddAlias(CurrentList(), typed, name);
    if (res != AliasAddResult::Added) {
        g_undo = previousUndo; // nothing changed - keep whatever Undo was there before
        switch (res) {
        case AliasAddResult::Empty: SetStatus(L"Type the other spelling first, then press Add alias."); break;
        case AliasAddResult::SameAsName: SetStatus(L"\"" + typed + L"\" is already this name (capitals and spacing are matched automatically)."); break;
        case AliasAddResult::IsAName: SetStatus(L"\"" + typed + L"\" is already a name in the list - tick both and use Merge instead."); break;
        default: SetStatus(L"That name is not in the list."); break;
        }
        RefreshControls();
        return;
    }
    const bool saved = SaveNameMaster();
    PopulateList(name);
    SetStatus(L"\"" + typed + L"\" will now be read as \"" + name + L"\"." +
              (movedFrom.empty() ? L"" : L" (It used to mean \"" + movedFrom + L"\".)") +
              (replacedSpelling.empty() ? L"" : L" It replaced \"" + replacedSpelling + L"\" - spellings that differ only in capitals, spaces or punctuation count as the same."));
    if (!saved) {
        MessageBoxW(g_hManageWnd, L"Could not save names.txt. The change is in memory only until a later save succeeds.",
                    L"Save Failed", MB_OK | MB_ICONWARNING);
    }
}

// Removes the alias typed in the box if it belongs to the selected name; with an empty box, removes the name's only
// alias, or asks which one when there are several.
void DoRemoveAlias() {
    const int sel = SelectedRow();
    if (sel < 0 || !g_rows[sel].inMaster) return;
    const std::wstring name = g_rows[sel].name;
    const std::vector<std::wstring> mine = AliasesOf(CurrentList(), name);
    if (mine.empty()) return;
    wchar_t buf[kMaxSupplierSpeciesLength + 2];
    GetWindowTextW(g_hAliasEdit, buf, (int)(kMaxSupplierSpeciesLength + 2));
    const std::wstring typed = CollapseNameSpaces(buf);
    std::wstring target;
    if (typed.empty()) {
        if (mine.size() == 1) target = mine[0];
        else { SetStatus(L"Pick which one to remove from the drop-down box (" + g_rows[sel].aliases + L")."); return; }
    } else {
        for (const std::wstring& a : mine) {
            if (NameKey(a) == NameKey(typed)) target = a;
        }
        if (target.empty()) { SetStatus(L"\"" + typed + L"\" is not one of this name's other spellings (" + g_rows[sel].aliases + L")."); return; }
    }
    TakeUndoSnapshot();
    NameListRemoveAlias(CurrentList(), target);
    const bool saved = SaveNameMaster();
    PopulateList(name);
    SetStatus(L"\"" + target + L"\" is no longer read as \"" + name + L"\".");
    if (!saved) {
        MessageBoxW(g_hManageWnd, L"Could not save names.txt. The change is in memory only until a later save succeeds.",
                    L"Save Failed", MB_OK | MB_ICONWARNING);
    }
}

void DoUndo() {
    if (!g_undo.valid) return;
    if (g_editIndex != -1) CancelEdit();
    g_entries = g_undo.entries;
    g_nameMaster = g_undo.master;
    g_mixedLots = g_undo.mixed; // v0.25.36
    g_supplierEmails = g_undo.emails;
    g_dirty = g_undo.dirty;
    g_undo.valid = false;
    ClearUndoState();
    const bool a = SaveNameMaster() && SaveMixedLots();
    const bool b = SaveSupplierEmails();
    RefreshAll();
    PopulateList(L"");
    SetStatus(L"Undone.");
    if (!a || !b) {
        MessageBoxW(g_hManageWnd, L"The merge was undone on screen, but names.txt could not be written.",
                    L"Save Failed", MB_OK | MB_ICONWARNING);
    }
}

// ---------------------------------------------------------------------------
// v0.26.0: Find box. Typing jumps to (selects and scrolls to) the first name that contains the text, preferring one that
// STARTS with it; the text is matched against the name and its "also known as" spellings. Enter goes to the next match.
// Nothing is hidden or rebuilt, so the ticks chosen for a merge are never lost while finding the next name.
// ---------------------------------------------------------------------------
std::wstring FindTyped() {
    if (!g_hFindEdit) return std::wstring();
    wchar_t buf[kMaxSupplierSpeciesLength + 2];
    GetWindowTextW(g_hFindEdit, buf, (int)(kMaxSupplierSpeciesLength + 2));
    return buf;
}

void DoFind(bool next) {
    if (!g_hFindEdit || !g_hFindInfo || !g_hList) return;
    const std::wstring typed = FindTyped();
    std::vector<std::wstring> names, aliases;
    for (const ManageRow& r : g_rows) { names.push_back(r.name); aliases.push_back(r.aliases); }
    const name_find::Hits hits = name_find::FindHits(names, aliases, typed);
    SetWindowTextW(g_hFindInfo, name_find::InfoText(typed, hits).c_str());
    const int target = name_find::PickTarget(hits, next, SelectedRow());
    if (target < 0) return;
    ListView_SetItemState(g_hList, target, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(g_hList, target, FALSE);
}

// Esc closes the popup from any control; Enter in the Name / Email boxes presses Rename / Save Email. This is a
// plain window, not a dialog, so none of that comes for free (same approach as DrillDownWindow.cpp).
// v0.27.17: hovering an Email or Also known as cell that is too narrow for its text shows the whole text (WinUI has the same).
// The tooltip is a normal tooltip control on the list; its text is swapped as the pointer moves between cells.
void UpdateListTip(HWND list, int x, int y) {
    if (!g_hListTip) return;
    int row = -1, sub = -1;
    std::wstring text;
    LVHITTESTINFO h{};
    h.pt.x = x;
    h.pt.y = y;
    if (ListView_SubItemHitTest(list, &h) >= 0 && h.iItem >= 0 && (h.iSubItem == 2 || h.iSubItem == 3)) {
        wchar_t buf[700];
        buf[0] = 0;
        ListView_GetItemText(list, h.iItem, h.iSubItem, buf, 700);
        if (buf[0] && ListView_GetStringWidth(list, buf) + S(14) > ListView_GetColumnWidth(list, h.iSubItem)) {
            row = h.iItem;
            sub = h.iSubItem;
            text = buf;
        }
    }
    if (row == g_tipRow && sub == g_tipSub) return;
    g_tipRow = row;
    g_tipSub = sub;
    g_tipText = text;
    SendMessageW(g_hListTip, TTM_POP, 0, 0);
    if (text.empty()) { SendMessageW(g_hListTip, TTM_ACTIVATE, FALSE, 0); return; }
    TTTOOLINFOW ti{};
    ti.cbSize = sizeof(TTTOOLINFOW);
    ti.hwnd = GetParent(list);
    ti.uId = (UINT_PTR)list;
    ti.lpszText = g_tipText.data();
    SendMessageW(g_hListTip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&ti);
    SendMessageW(g_hListTip, TTM_ACTIVATE, TRUE, 0);
}

LRESULT CALLBACK ManageChildSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    if (msg == WM_KEYDOWN && wParam == VK_ESCAPE) {
        if (hwnd == g_hFindEdit && GetWindowTextLengthW(hwnd) > 0) { SetWindowTextW(hwnd, L""); return 0; } // Esc clears the find text first
        DestroyWindow(GetParent(hwnd));
        return 0; // hwnd is destroyed with its parent - nothing may touch it after this
    }
    if ((msg == WM_KEYDOWN || msg == WM_CHAR) && wParam == VK_RETURN) {
        const int id = GetDlgCtrlID(hwnd);
        if (msg == WM_KEYDOWN) {
            if (id == ID_MNG_NAME_EDIT) PostMessageW(GetParent(hwnd), WM_COMMAND, MAKEWPARAM(ID_MNG_RENAME, BN_CLICKED), (LPARAM)g_hRenameBtn);
            if (id == ID_MNG_EMAIL_EDIT) PostMessageW(GetParent(hwnd), WM_COMMAND, MAKEWPARAM(ID_MNG_EMAIL_SAVE, BN_CLICKED), (LPARAM)g_hEmailBtn);
            if (id == ID_MNG_FIND_EDIT) DoFind(true); // Enter = the next match
        }
        if (id == ID_MNG_NAME_EDIT || id == ID_MNG_EMAIL_EDIT || id == ID_MNG_FIND_EDIT) return 0; // swallow the Enter so there is no beep
    }
    if (msg == WM_MOUSEMOVE && hwnd == g_hList) UpdateListTip(hwnd, (int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam));
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(hwnd, ManageChildSubclassProc, 1);
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK ManageWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_hRadioSupplier = MakeControl(L"BUTTON", L"Suppliers", WS_VISIBLE | WS_TABSTOP | BS_AUTORADIOBUTTON | BS_PUSHLIKE | WS_GROUP, ID_MNG_RADIO_SUPPLIER, hwnd);
        g_hRadioSpecies = MakeControl(L"BUTTON", L"Species", WS_VISIBLE | WS_TABSTOP | BS_AUTORADIOBUTTON | BS_PUSHLIKE, ID_MNG_RADIO_SPECIES, hwnd);
        g_hFindLbl = MakeControl(L"STATIC", L"Find:", WS_VISIBLE, 0, hwnd);
        g_hFindEdit = MakeControl(L"EDIT", L"", WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, ID_MNG_FIND_EDIT, hwnd);
        g_hFindInfo = MakeControl(L"STATIC", L"", WS_VISIBLE | SS_NOPREFIX | SS_ENDELLIPSIS, 0, hwnd);
        // SS_NOPREFIX everywhere a name can appear: "Jevans & Son" must show the '&' literally.
        g_hDupLbl = MakeControl(L"STATIC", L"", WS_VISIBLE | SS_NOPREFIX | SS_ENDELLIPSIS, 0, hwnd);
        g_hDupBtn = MakeControl(L"BUTTON", L"Tick these", WS_VISIBLE | WS_TABSTOP, ID_MNG_DUP_TICK, hwnd);
        g_hHint = MakeControl(L"STATIC", L"Click a name to view or edit it. Tick boxes only when you want to merge names.",
                              WS_VISIBLE | SS_NOPREFIX, 0, hwnd);
        g_hList = MakeControl(L"SysListView32", L"",
                              WS_VISIBLE | WS_TABSTOP | WS_BORDER | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                              ID_MNG_LIST, hwnd);
        g_hTickLbl = MakeControl(L"STATIC", L"", WS_VISIBLE | SS_NOPREFIX, 0, hwnd);
        g_hMergeBtn = MakeControl(L"BUTTON", L"Merge ticked...", WS_VISIBLE | WS_TABSTOP, ID_MNG_MERGE, hwnd);
        g_hNameLbl = MakeControl(L"STATIC", L"Name:", WS_VISIBLE, 0, hwnd);
        g_hNameEdit = MakeControl(L"EDIT", L"", WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, ID_MNG_NAME_EDIT, hwnd);
        g_hRenameBtn = MakeControl(L"BUTTON", L"Rename", WS_VISIBLE | WS_TABSTOP, ID_MNG_RENAME, hwnd);
        g_hListBtn = MakeControl(L"BUTTON", L"Remove from list", WS_VISIBLE | WS_TABSTOP, ID_MNG_LISTBTN, hwnd);
        g_hEmailLbl = MakeControl(L"STATIC", L"Email:", WS_VISIBLE, 0, hwnd);
        g_hEmailEdit = MakeControl(L"EDIT", L"", WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL, ID_MNG_EMAIL_EDIT, hwnd);
        g_hEmailBtn = MakeControl(L"BUTTON", L"Save Email", WS_VISIBLE | WS_TABSTOP, ID_MNG_EMAIL_SAVE, hwnd);
        g_hDontEmail = MakeControl(L"BUTTON", L"Don't email", WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, ID_MNG_DONTEMAIL, hwnd); // v0.27.0
        g_hAliasLbl = MakeControl(L"STATIC", L"Also known as:", WS_VISIBLE | SS_NOPREFIX, 0, hwnd);
        // A drop-down box: pick one of the name's existing aliases (to remove it) or type a new one (to add it).
        g_hAliasEdit = MakeControl(L"COMBOBOX", L"", WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL, ID_MNG_ALIAS_EDIT, hwnd);
        g_hAliasAddBtn = MakeControl(L"BUTTON", L"Add alias", WS_VISIBLE | WS_TABSTOP, ID_MNG_ALIAS_ADD, hwnd);
        g_hAliasRemBtn = MakeControl(L"BUTTON", L"Remove alias", WS_VISIBLE | WS_TABSTOP, ID_MNG_ALIAS_REMOVE, hwnd);
        g_hStatus = MakeControl(L"STATIC", L"", WS_VISIBLE | SS_NOPREFIX | SS_ENDELLIPSIS, 0, hwnd);
        g_hUndoBtn = MakeControl(L"BUTTON", L"Undo", WS_VISIBLE | WS_TABSTOP, ID_MNG_UNDO, hwnd);
        g_hCloseBtn = MakeControl(L"BUTTON", L"Close", WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, ID_MNG_CLOSE, hwnd);
        g_hMixedLbl = MakeControl(L"STATIC", L"Lot type:", WS_VISIBLE, 0, hwnd);
        g_hMixedInfo = MakeControl(L"STATIC", L"", WS_VISIBLE | SS_NOPREFIX | SS_ENDELLIPSIS, 0, hwnd);
        g_hMixedBtn = MakeControl(L"BUTTON", L"Make mixed lot", WS_VISIBLE | WS_TABSTOP, ID_MNG_MIXED, hwnd);
        if (!g_hRadioSupplier || !g_hRadioSpecies || !g_hDupLbl || !g_hDupBtn || !g_hHint || !g_hList || !g_hTickLbl ||
            !g_hMergeBtn || !g_hNameLbl || !g_hNameEdit || !g_hRenameBtn || !g_hListBtn || !g_hEmailLbl ||
            !g_hEmailEdit || !g_hEmailBtn || !g_hDontEmail || !g_hAliasLbl || !g_hAliasEdit || !g_hAliasAddBtn || !g_hAliasRemBtn || !g_hStatus || !g_hUndoBtn || !g_hCloseBtn || !g_hMixedLbl || !g_hMixedInfo || !g_hMixedBtn || !g_hFindLbl || !g_hFindEdit || !g_hFindInfo) {
            SetLastError(ERROR_INVALID_WINDOW_HANDLE);
            return -1;
        }

        // Names and emails share the 255-character bound used everywhere else (see ApplyFieldLengthLimits).
        {
            FieldLengthLimitTargets limits;
            limits.manageTargetEdit = g_hNameEdit;
            limits.manageEmailEdit = g_hEmailEdit;
            SendMessageW(g_hAliasEdit, CB_LIMITTEXT, (WPARAM)kMaxSupplierSpeciesLength, 0);
            ApplyFieldLengthLimits(limits);
        }

        ListView_SetExtendedListViewStyle(g_hList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_CHECKBOXES);
        AddColumn(g_hList, 0, L"Name", 230);
        AddColumn(g_hList, 1, L"Entries", 65);
        AddColumn(g_hList, 2, L"Email", 210);
        AddColumn(g_hList, 3, L"Also known as", 170);
        AddColumn(g_hList, 4, L"", 120);

        SendMessageW(g_hFindEdit, EM_LIMITTEXT, (WPARAM)kMaxSupplierSpeciesLength, 0);
        SetWindowSubclass(g_hFindEdit, ManageChildSubclassProc, 1, 0);
        SetWindowSubclass(g_hList, ManageChildSubclassProc, 1, 0);
        g_hListTip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP,
                                     CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, hwnd, nullptr,
                                     GetModuleHandleW(nullptr), nullptr);
        if (g_hListTip) { // a failure here is harmless: the list works the same without the tooltip
            SendMessageW(g_hListTip, TTM_SETMAXTIPWIDTH, 0, (LPARAM)S(420));
            SendMessageW(g_hListTip, TTM_SETDELAYTIME, TTDT_INITIAL, 300);
            SendMessageW(g_hListTip, TTM_SETDELAYTIME, TTDT_AUTOPOP, 30000);
            TTTOOLINFOW ti{};
            ti.cbSize = sizeof(TTTOOLINFOW);
            ti.uFlags = TTF_SUBCLASS | TTF_IDISHWND;
            ti.hwnd = hwnd;
            ti.uId = (UINT_PTR)g_hList;
            ti.lpszText = const_cast<LPWSTR>(L" ");
            SendMessageW(g_hListTip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
            SendMessageW(g_hListTip, TTM_ACTIVATE, FALSE, 0);
        }
        SetWindowSubclass(g_hNameEdit, ManageChildSubclassProc, 1, 0);
        SetWindowSubclass(g_hEmailEdit, ManageChildSubclassProc, 1, 0);
        SetWindowSubclass(g_hCloseBtn, ManageChildSubclassProc, 1, 0);

        g_isSupplier = true;
        g_undo = UndoSnapshot();
        SendMessageW(g_hRadioSupplier, BM_SETCHECK, BST_CHECKED, 0);
        SetStatus(L"");
        PopulateList(L"");
        SetFocus(g_hFindEdit); // v0.26.0: open with the cursor in the Find box - just start typing a name
        return 0;
    }
    case WM_SIZE: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        const int w = rc.right;
        MoveWindow(g_hRadioSupplier, S(15), S(12), S(110), S(28), TRUE);
        MoveWindow(g_hRadioSpecies, S(125), S(12), S(110), S(28), TRUE);
        MoveWindow(g_hFindLbl, S(260), S(17), S(42), S(22), TRUE);            // v0.26.0
        MoveWindow(g_hFindEdit, S(304), S(13), S(220), S(26), TRUE);
        MoveWindow(g_hFindInfo, S(534), S(17), (std::max)(0, w - S(534) - S(15)), S(22), TRUE);
        MoveWindow(g_hDupLbl, S(15), S(48), w - S(30) - S(115), S(22), TRUE);
        MoveWindow(g_hDupBtn, w - S(15) - S(105), S(46), S(105), S(26), TRUE);
        MoveWindow(g_hHint, S(15), S(76), w - S(30), S(20), TRUE);
        const int listBottom = std::max((int)rc.bottom - S(283), S(160));
        MoveWindow(g_hList, S(15), S(100), w - S(30), listBottom - S(100), TRUE);
        SetColumnWidths(); // v0.27.13: columns follow the list width
        MoveWindow(g_hTickLbl, S(15), listBottom + S(12), S(200), S(22), TRUE);
        MoveWindow(g_hMergeBtn, w - S(15) - S(150), listBottom + S(8), S(150), S(28), TRUE);

        const int y1 = listBottom + S(50);
        const int btnRight = w - S(15);
        MoveWindow(g_hNameLbl, S(15), y1 + S(3), S(50), S(22), TRUE);
        MoveWindow(g_hListBtn, btnRight - S(120), y1 - S(1), S(120), S(28), TRUE);
        MoveWindow(g_hRenameBtn, btnRight - S(120) - S(8) - S(85), y1 - S(1), S(85), S(28), TRUE);
        MoveWindow(g_hNameEdit, S(115), y1, btnRight - S(120) - S(8) - S(85) - S(8) - S(115), S(24), TRUE);
        const int y2 = y1 + S(38);
        MoveWindow(g_hEmailLbl, S(15), y2 + S(3), S(50), S(22), TRUE);
        MoveWindow(g_hEmailBtn, btnRight - S(120), y2 - S(1), S(120), S(28), TRUE);
        MoveWindow(g_hDontEmail, btnRight - S(120) - S(8) - S(110), y2 + S(1), S(110), S(22), TRUE); // v0.27.0
        MoveWindow(g_hEmailEdit, S(115), y2, btnRight - S(120) - S(8) - S(110) - S(8) - S(115), S(46), TRUE); // v0.27.11: two-three wrapped lines (Enter still saves)
        MoveWindow(g_hMixedLbl, S(15), y2 + S(3), S(80), S(22), TRUE); // v0.25.36: same row as Email (species have no email)
        MoveWindow(g_hMixedBtn, btnRight - S(150), y2 - S(1), S(150), S(28), TRUE);
        MoveWindow(g_hMixedInfo, S(115), y2 + S(3), btnRight - S(150) - S(8) - S(115), S(22), TRUE);
        const int y3 = y2 + S(58);
        MoveWindow(g_hAliasLbl, S(15), y3 + S(3), S(100), S(22), TRUE);
        MoveWindow(g_hAliasRemBtn, btnRight - S(120), y3 - S(1), S(120), S(28), TRUE);
        MoveWindow(g_hAliasAddBtn, btnRight - S(120) - S(8) - S(85), y3 - S(1), S(85), S(28), TRUE);
        MoveWindow(g_hAliasEdit, S(115), y3, btnRight - S(120) - S(8) - S(85) - S(8) - S(115), S(220), TRUE); // height = dropdown list

        MoveWindow(g_hStatus, S(15), rc.bottom - S(46), w - S(30) - S(190), S(22), TRUE);
        MoveWindow(g_hUndoBtn, w - S(15) - S(85) - S(8) - S(85), rc.bottom - S(50), S(85), S(30), TRUE);
        MoveWindow(g_hCloseBtn, w - S(15) - S(85), rc.bottom - S(50), S(85), S(30), TRUE);
        return 0;
    }
    case WM_NOTIFY: {
        LPNMHDR hdr = (LPNMHDR)lParam;
        if (hdr->idFrom == ID_MNG_LIST && hdr->code == LVN_ITEMCHANGED && !g_populating) {
            LPNMLISTVIEW nm = (LPNMLISTVIEW)lParam;
            if ((nm->uChanged & LVIF_STATE) && ((nm->uOldState ^ nm->uNewState) & (LVIS_SELECTED | LVIS_STATEIMAGEMASK))) {
                RefreshControls();
            }
            return 0;
        }
        break;
    }
    case WM_COMMAND: {
        const int id = LOWORD(wParam);
        const int code = HIWORD(wParam);
        if ((id == ID_MNG_RADIO_SUPPLIER || id == ID_MNG_RADIO_SPECIES) && code == BN_CLICKED) {
            g_isSupplier = (id == ID_MNG_RADIO_SUPPLIER);
            SetStatus(L"");
            SetWindowTextW(g_hFindEdit, L""); // a different list: start the Find box afresh
            PopulateList(L"");
            return 0;
        }
        if (id == ID_MNG_FIND_EDIT && code == EN_CHANGE) { DoFind(false); return 0; }
        if (id == ID_MNG_NAME_EDIT && code == EN_CHANGE) {
            if (!g_settingText) {
                const int sel = SelectedRow();
                bool canRename = false;
                if (sel >= 0) {
                    wchar_t buf[kMaxSupplierSpeciesLength + 2];
                    GetWindowTextW(g_hNameEdit, buf, (int)(kMaxSupplierSpeciesLength + 2));
                    const std::wstring typed = CollapseNameSpaces(buf);
                    canRename = !typed.empty() && typed != g_rows[sel].name;
                }
                EnableWindow(g_hRenameBtn, canRename ? TRUE : FALSE);
            }
            return 0;
        }
        if (code == BN_CLICKED) {
            if (id == ID_MNG_MERGE) { DoMergeTicked(); return 0; }
            if (id == ID_MNG_DUP_TICK) { DoTickDuplicates(); return 0; }
            if (id == ID_MNG_RENAME) { DoRename(); return 0; }
            if (id == ID_MNG_EMAIL_SAVE) { DoSaveEmail(); return 0; }
            if (id == ID_MNG_DONTEMAIL && code == BN_CLICKED) { DoSaveEmail(); return 0; } // v0.27.0: the tick takes effect straight away
            if (id == ID_MNG_MIXED) { DoToggleMixed(); return 0; }
            if (id == ID_MNG_LISTBTN) { DoAddRemoveListName(); return 0; }
            if (id == ID_MNG_UNDO) { DoUndo(); return 0; }
            if (id == ID_MNG_ALIAS_ADD) { DoAddAlias(); return 0; }
            if (id == ID_MNG_ALIAS_REMOVE) { DoRemoveAlias(); return 0; }
            if (id == ID_MNG_CLOSE) { DestroyWindow(hwnd); return 0; }
        }
        break;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_undo = UndoSnapshot(); // an Undo is only offered while the window that made the change is open
        g_hList = nullptr;
        g_hListTip = nullptr;
        g_tipRow = g_tipSub = -1;
        g_hFindEdit = nullptr;
        g_hFindInfo = nullptr;
        if (g_hMainWnd) EnableWindow(g_hMainWnd, TRUE);
        g_hManageWnd = nullptr;
        SetForegroundWindow(g_hMainWnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// Entry-time checks
// ---------------------------------------------------------------------------

// Resolves one typed name. Returns false if the user chose to go back and edit. `note` collects what was done.
// v0.25.36: `isSpecies` turns on mixed-lot handling. A name that is already a mixed lot is accepted quietly; a species
// name that is new (not in the list, not a mixed lot) asks once whether it belongs in the species list or is a mixed
// lot. `becameMixed` is set when the user chose "mixed lot" (RecordEntryNames then saves the flag after the entry is added).
bool ResolveOneName(HWND owner, const wchar_t* kindLower, const wchar_t* kindTitle, NameList& list, std::wstring& name,
                    std::wstring& note, bool isSpecies = false, bool* becameMixed = nullptr) {
    const std::wstring typed = name;
    if (isSpecies) {
        const std::wstring lot = MixedLotFind(g_mixedLots, typed);
        if (!lot.empty()) {
            name = lot;
            if (lot != CollapseNameSpaces(typed)) {
                note += std::wstring(kindTitle) + L" \"" + CollapseNameSpaces(typed) + L"\" corrected to \"" + lot + L"\". ";
            }
            return true;
        }
    }
    // Asked for a new species name (also after "No" to a near match): list it, or keep it out of the list as a mixed lot.
    auto askNewSpecies = [&](const std::wstring& newName) -> bool {
        const std::wstring msg = L"\"" + newName + L"\" is a new species name.\n\n"
            L"Yes = add it to the species list (it will appear in the suggestions)\n"
            L"No = save it as a mixed lot (the entry is saved as normal; the name stays out of the suggestions)\n"
            L"Cancel = go back and edit";
        const int a = g_nameQuestionHook ? g_nameQuestionHook(L"New Species?")
                                         : MessageBoxW(owner, msg.c_str(), L"New Species?", MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON1);
        if (a == IDCANCEL) return false;
        if (a == IDNO && becameMixed) *becameMixed = true;
        return true;
    };
    NameResolution r = ResolveName(list, typed);
    // v0.25.40 (Jack, 2026-12-07): a species name that looks like a mixed lot ("mlt flat x") skips the "did you mean...?" question
    // (it only matched the start of an alias such as "mlt") and goes straight to the new-species question.
    if (isSpecies && r.kind == NameMatch::Near && LooksLikeMixedLotName(r.name)) r.kind = NameMatch::New;
    switch (r.kind) {
    case NameMatch::Exact:
        name = r.name;
        break;
    case NameMatch::New:
        name = r.name;
        if (isSpecies && !NameKey(r.name).empty() && !askNewSpecies(r.name)) return false;
        break;
    case NameMatch::Snapped:
    case NameMatch::Alias:
        name = r.name;
        if (r.name != CollapseNameSpaces(typed)) {
            note += std::wstring(kindTitle) + L" \"" + CollapseNameSpaces(typed) + L"\" corrected to \"" + r.name + L"\". ";
        }
        break;
    case NameMatch::Near: {
        std::wstring msg = L"\"" + r.name + L"\" isn't in the " + kindLower + L" list.\n\nDid you mean \"" + r.similar[0] + L"\"?";
        if (r.similar.size() > 1) {
            msg += L"\n\n(Other close names: ";
            for (size_t i = 1; i < r.similar.size(); i++) {
                if (i > 1) msg += L", ";
                msg += L"\"" + r.similar[i] + L"\"";
            }
            msg += L")";
        }
        if (!r.similarVia.empty() && !r.similarVia[0].empty()) {
            msg += L"\n\n(\"" + r.similarVia[0] + L"\" is another name for it.)";
        }
        msg += L"\n\nYes = use \"" + r.similar[0] + L"\"\nNo = add \"" + r.name + L"\" as a new " + kindLower +
               L"\nCancel = go back and edit";
        const std::wstring title = std::wstring(L"New ") + kindTitle + L"?";
        const int a = g_nameQuestionHook ? g_nameQuestionHook(title)
                                         : MessageBoxW(owner, msg.c_str(), title.c_str(), MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON1);
        if (a == IDCANCEL) return false;
        if (a == IDYES) {
            name = r.similar[0];
            note += std::wstring(kindTitle) + L" \"" + r.name + L"\" changed to \"" + name + L"\". ";
        } else {
            name = r.name;
            if (isSpecies && !askNewSpecies(r.name)) return false;
        }
        break;
    }
    }
    return true;
}

} // namespace

// v0.25.59: see ManageNamesWindow.h. Outside the anonymous namespace so the message loop in main.cpp can call it.
bool ManageNamesHandleEscape(HWND target) {
    if (!g_hManageWnd || !IsWindow(g_hManageWnd)) return false;
    if (target != g_hManageWnd && !IsChild(g_hManageWnd, target)) return false;
    if (g_hAliasEdit && SendMessageW(g_hAliasEdit, CB_GETDROPPEDSTATE, 0, 0)) return false; // Esc closes the open list first
    if (target == g_hFindEdit && GetWindowTextLengthW(g_hFindEdit) > 0) { SetWindowTextW(g_hFindEdit, L""); return true; } // clears the find text first
    DestroyWindow(g_hManageWnd);
    return true;
}

// ---------------------------------------------------------------------------
// Public: entry-time checks (called by CommitEntryForm in main.cpp)
// ---------------------------------------------------------------------------

bool ResolveEntryNames(std::wstring& supplier, std::wstring& product, std::wstring& note) {
    EnsureNameMasterSeeded();
    const std::wstring origSupplier = supplier, origProduct = product;
    std::wstring s = supplier, p = product;
    std::wstring n;
    g_pendingMixedLot.clear();
    if (!ResolveOneName(g_hMainWnd, L"supplier", L"Supplier", g_nameMaster.suppliers, s, n)) {
        SetFocus(hCmbSupplier);
        return false;
    }
    bool becameMixed = false;
    if (!ResolveOneName(g_hMainWnd, L"species", L"Species", g_nameMaster.species, p, n, true, &becameMixed)) {
        SetFocus(hCmbProduct);
        return false;
    }
    if (becameMixed) g_pendingMixedLot = p;
    supplier = s;
    product = p;
    note += n;
    // Show the list's spelling in the form too (Supplier stays filled for the next row).
    if (s != origSupplier) { SetWindowTextW(hCmbSupplier, s.c_str()); g_prevSupplierLen = (int)s.size(); }
    if (p != origProduct) { SetWindowTextW(hCmbProduct, p.c_str()); g_prevProductLen = (int)p.size(); }
    return true;
}

void RecordEntryNames(const std::wstring& supplier, const std::wstring& product, std::wstring& note) {
    const std::wstring today = TodayISO();
    bool changed = false;
    if (NameListAdd(g_nameMaster.suppliers, supplier, today)) {
        note += L"New supplier \"" + supplier + L"\" added to the list. ";
        changed = true;
    }
    // v0.25.36: a name the user just called a mixed lot is flagged now (the entry has been accepted); a mixed lot is
    // never added to the species list.
    if (!g_pendingMixedLot.empty() && NameKey(g_pendingMixedLot) == NameKey(product)) {
        if (MixedLotAdd(g_mixedLots, product, today)) {
            note += L"Species \"" + product + L"\" saved as a mixed lot. ";
            if (!SaveMixedLots()) note += L"(mixedlots.txt could not be saved.) ";
        }
    }
    g_pendingMixedLot.clear();
    if (!MixedLotHas(g_mixedLots, product) && NameListAdd(g_nameMaster.species, product, today)) {
        note += L"New species \"" + product + L"\" added to the list. ";
        changed = true;
    }
    if (changed && !SaveNameMaster()) note += L"(names.txt could not be saved.) ";
}

void OpenManageNamesWindow() {
    if (g_hManageWnd) {
        SetForegroundWindow(g_hManageWnd);
        return;
    }
    SyncSharedNameLists(false); // v0.25.49: pick up the other PC's changes before showing the lists
    EnsureNameMasterSeeded();

    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = ManageWndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"ManageNamesWindow";
        RegisterClassExW(&wc);
        classRegistered = true;
    }

    RECT mrc;
    GetWindowRect(g_hMainWnd, &mrc);
    int w = S(760), h = S(690);
    int x = mrc.left + ((mrc.right - mrc.left) - w) / 2;
    int y = mrc.top + ((mrc.bottom - mrc.top) - h) / 2;
    FitPopupToWorkArea(g_hMainWnd, x, y, w, h); // never taller/wider than the screen

    g_hManageWnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"ManageNamesWindow", L"Manage Supplier / Species Names",
                                    WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, w, h,
                                    g_hMainWnd, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_hManageWnd) {
        MessageBoxW(g_hMainWnd, L"The Manage Names window could not be opened.", L"Manage Names", MB_OK | MB_ICONWARNING);
        return;
    }
    EnableWindow(g_hMainWnd, FALSE);
    ShowWindow(g_hManageWnd, SW_SHOW);
    UpdateWindow(g_hManageWnd);
}
