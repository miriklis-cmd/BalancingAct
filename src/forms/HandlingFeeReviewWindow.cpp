// HandlingFeeReviewWindow.cpp - see HandlingFeeReviewWindow.h. Own window class, owner disabled while open, nested message loop
// (same pattern as EmailNotesWindow). All sizes go through S() (DPI), per ARCHITECTURE.md. The window answers DM_GETDEFID itself
// so Enter presses the Finalize button. ListView_SetItemText is a macro: every string it gets is a named variable.
#include "HandlingFeeReviewWindow.h"
#include "ControlIds.h"
#include "MainWindowApi.h"
#include "MainWindowLayout.h"
#include "PopupPlacement.h"
#include "UiState.h"
#include "../PlatformWin.h"
#include <commctrl.h>
#include <string>
#include <vector>

namespace {

struct DlgState {
    const std::vector<Entry>* entries = nullptr;
    const std::vector<size_t>* rows = nullptr;
    const std::set<size_t>* suggested = nullptr;
    std::wstring holderNames;
    bool done = false;
    bool finalize = false;
    HWND list = nullptr;
    std::set<size_t> ticked;
};
DlgState* g_st = nullptr;

HWND Place(LPCWSTR cls, LPCWSTR text, DWORD style, int id, HWND parent, int x, int y, int w, int h) {
    HWND c = MakeControl(cls, text, style, id, parent);
    if (c) MoveWindow(c, S(x), S(y), S(w), S(h), TRUE);
    return c;
}

void FillList() {
    ListView_SetExtendedListViewStyle(g_st->list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_CHECKBOXES);
    AddColumn(g_st->list, 0, L"Supplier  (tick = handling fee)", 190);
    AddColumn(g_st->list, 1, L"Species", 140);
    AddColumn(g_st->list, 2, L"Kgs", 70);
    AddColumn(g_st->list, 3, L"Price ($/kg)", 100);
    for (size_t i = 0; i < g_st->rows->size(); i++) {
        const size_t idx = (*g_st->rows)[i];
        if (idx >= g_st->entries->size()) continue;
        const Entry& e = (*g_st->entries)[idx];
        const int row = static_cast<int>(i);
        LVITEMW item{};
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = row;
        item.iSubItem = 0;
        item.pszText = const_cast<LPWSTR>(e.supplier.c_str());
        item.lParam = static_cast<LPARAM>(idx);
        ListView_InsertItem(g_st->list, &item);
        ListView_SetItemText(g_st->list, row, 1, const_cast<LPWSTR>(e.product.c_str()));
        std::wstring kgsS = FormatKg(e.kgs);
        ListView_SetItemText(g_st->list, row, 2, const_cast<LPWSTR>(kgsS.c_str()));
        std::wstring priceS = FormatMoney(e.price);
        ListView_SetItemText(g_st->list, row, 3, const_cast<LPWSTR>(priceS.c_str()));
        if (g_st->suggested->count(idx) > 0) ListView_SetCheckState(g_st->list, row, TRUE); // after the insert, never before it
    }
}

// Reads the ticked rows back into entry indexes.
void CollectTicked() {
    g_st->ticked.clear();
    const int n = ListView_GetItemCount(g_st->list);
    for (int row = 0; row < n; row++) {
        if (!ListView_GetCheckState(g_st->list, row)) continue;
        LVITEMW item{};
        item.mask = LVIF_PARAM;
        item.iItem = row;
        if (ListView_GetItem(g_st->list, &item)) g_st->ticked.insert(static_cast<size_t>(item.lParam));
    }
}

LRESULT CALLBACK FeeReviewWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        const std::wstring intro = L"These priced entries are from " + g_st->holderNames + L". Tick the ones that are handling fees; the rest "
            L"are recorded as sales. Entries whose kg match the $0 entries are ticked for you - check them.";
        Place(L"STATIC", intro.c_str(), WS_VISIBLE, 0, hwnd, 16, 14, 548, 40);
        g_st->list = Place(L"SysListView32", L"", WS_VISIBLE | WS_BORDER | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                           ID_FEE_LIST, hwnd, 16, 60, 548, 280);
        FillList();
        Place(L"BUTTON", L"Finalize", WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON | BS_DEFPUSHBUTTON, ID_FEE_OK, hwnd, 346, 352, 108, 28);
        Place(L"BUTTON", L"Cancel", WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, IDCANCEL, hwnd, 462, 352, 102, 28);
        return 0;
    }
    case DM_GETDEFID:
        return MAKELONG(ID_FEE_OK, DC_HASDEFID); // a plain window needs to answer this for Enter to press the default button
    case WM_COMMAND: {
        const int id = LOWORD(wParam);
        if (id == ID_FEE_OK) { CollectTicked(); g_st->finalize = true; g_st->done = true; DestroyWindow(hwnd); return 0; }
        if (id == IDCANCEL) { g_st->finalize = false; g_st->done = true; DestroyWindow(hwnd); return 0; }
        break;
    }
    case WM_CLOSE:
        g_st->finalize = false;
        g_st->done = true;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_st->done = true;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

bool ShowHandlingFeeReview(HWND owner, const std::vector<Entry>& entries, const std::vector<size_t>& rows,
                           const std::set<size_t>& suggested, const std::wstring& holderNames, std::set<size_t>& ticked) {
    ticked.clear();
    if (rows.empty()) return true; // nothing to review

    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = FeeReviewWndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"HandlingFeeReviewWindow";
        RegisterClassExW(&wc);
        classRegistered = true;
    }

    DlgState st;
    st.entries = &entries;
    st.rows = &rows;
    st.suggested = &suggested;
    st.holderNames = holderNames;
    g_st = &st;

    // Client area 580 x 396 (96-dpi).
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    const DWORD exStyle = WS_EX_DLGMODALFRAME;
    RECT rc = { 0, 0, S(580), S(396) };
    AdjustWindowRectEx(&rc, style, FALSE, exStyle);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    RECT orc;
    GetWindowRect(owner, &orc);
    int x = orc.left + ((orc.right - orc.left) - w) / 2;
    int y = orc.top + ((orc.bottom - orc.top) - h) / 2;
    FitPopupToWorkArea(g_hMainWnd, x, y, w, h);

    EnableWindow(owner, FALSE);
    HWND hwnd = CreateWindowExW(exStyle, L"HandlingFeeReviewWindow", L"Handling fees?", style, x, y, w, h,
                                owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!hwnd) {
        EnableWindow(owner, TRUE);
        g_st = nullptr;
        MessageBoxW(owner, L"The handling-fee list could not be opened, so nothing was finalized.", L"Handling Fees", MB_OK | MB_ICONERROR);
        return false;
    }
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetFocus(st.list);

    MSG m;
    while (!st.done && GetMessageW(&m, nullptr, 0, 0)) {
        if (!IsDialogMessageW(hwnd, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (IsWindow(hwnd)) DestroyWindow(hwnd);
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);

    const bool ok = st.finalize;
    if (ok) ticked = st.ticked;
    g_st = nullptr;
    return ok;
}
