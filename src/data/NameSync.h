// NameSync.h - v0.25.49: keeps names.txt and mixedlots.txt in step between the PCs through the central folder.
// Header-only, Win32 API only (shared by the Win32 and WinUI apps). The rules are in core/NameSyncLogic.h (tested);
// this file reads and writes the files. Each PC always works from its own local copy; the shared copy is
// <central folder>\shared\<file>. The fingerprint of the shared file as this PC last saw it is kept in shared_sync.txt
// (data folder), one "file|fingerprint" line per file.
//
// Local-first: nothing here may stop the app. An unreachable central folder is reported as a result, never as an error.
#pragma once

#include <windows.h>

#include <cwctype>
#include <functional>
#include <string>
#include <vector>

#include "../core/CentralCopyLogic.h"
#include "../core/NameSyncLogic.h"
#include "CentralCopy.h"
#include "FishBalanceWin32IO.h"

namespace name_sync {

enum class Outcome { Off, Unreachable, InSync, Sent, Took, Merged, Failed };

struct FileResult {
    Outcome outcome = Outcome::Off;
    bool localChanged() const { return outcome == Outcome::Took || outcome == Outcome::Merged; } // this PC's file was rewritten
};

inline std::vector<std::wstring> BytesToLines(const std::string& bytes) {
    std::vector<std::wstring> lines;
    bool ok = true;
    std::wstring all = Utf8ToW(bytes, &ok);
    if (!ok) return lines;
    if (!all.empty() && all[0] == 0xFEFF) all.erase(0, 1);
    std::wstring cur;
    for (wchar_t c : all) {
        if (c == L'\n') {
            if (!cur.empty() && cur.back() == L'\r') cur.pop_back();
            lines.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) lines.push_back(cur);
    return lines;
}

inline std::string LinesToBytes(const std::vector<std::wstring>& lines) {
    std::string out;
    for (const std::wstring& l : lines) out += WToUtf8(l) + "\n";
    return out;
}

// merge(localBytes, sharedBytes) -> the combined file's bytes (empty = could not combine).
using MergeFn = std::function<std::string(const std::string&, const std::string&)>;

inline std::wstring SyncLedgerPath(const std::wstring& dataDir) { return dataDir + L"\\shared_sync.txt"; }

inline FileResult SyncFile(const std::wstring& centralRootSetting, const std::wstring& fileName, const std::wstring& localPath,
                           const std::wstring& dataDir, const MergeFn& merge) {
    using central_copy::Fnv1a64Hex;
    FileResult r;
    const std::wstring root = central_copy::TrimSlashes(centralRootSetting);
    if (root.empty()) return r; // Off
    if (!central_copy::IsDirectoryWithin(root)) { r.outcome = Outcome::Unreachable; return r; }
    const std::wstring sharedDir = root + L"\\shared";
    if (!central_copy::IsDirectory(sharedDir)) CreateDirectoryW(sharedDir.c_str(), nullptr);
    if (!central_copy::IsDirectory(sharedDir)) { r.outcome = Outcome::Unreachable; return r; }
    const std::wstring sharedPath = sharedDir + L"\\" + fileName;

    std::string localBytes, sharedBytes;
    bool localExists = false, sharedExists = false;
    const ReadBytesError le = ReadAllBytes(localPath, localBytes);
    if (le == ReadBytesError::Ok) localExists = true;
    else if (le != ReadBytesError::NotFound) { r.outcome = Outcome::Failed; return r; }
    const ReadBytesError se = ReadAllBytes(sharedPath, sharedBytes);
    if (se == ReadBytesError::Ok) sharedExists = true;
    else if (se != ReadBytesError::NotFound) { r.outcome = Outcome::Failed; return r; }

    central_copy::Ledger ledger = central_copy::ParseLedger([&] {
        std::vector<std::wstring> lines;
        ReadAllLines(SyncLedgerPath(dataDir), lines);
        return lines;
    }());
    // v0.25.55: the remembered "last agreed" fingerprint belongs to ONE central folder. Without this, switching the folder
    // setting compared this PC's list against another folder's copy using the old folder's memory, decided "only the other
    // PC changed it" and replaced this PC's list. A folder with no memory of its own always gets the safe combine.
    std::wstring rootLower = root;
    for (wchar_t& c : rootLower) c = static_cast<wchar_t>(towlower(c));
    const std::string rootTag = Fnv1a64Hex(WToUtf8(rootLower));
    const std::wstring ledgerKey = fileName + L"@" + std::wstring(rootTag.begin(), rootTag.end());
    const auto bi = ledger.find(ledgerKey);
    const std::string base = bi == ledger.end() ? std::string() : bi->second;
    const std::string lh = localExists ? Fnv1a64Hex(localBytes) : std::string();
    const std::string sh = sharedExists ? Fnv1a64Hex(sharedBytes) : std::string();

    const Action act = Decide(sharedExists, sh, localExists, lh, base);
    std::string newBase = base;
    std::wstring err;
    switch (act) {
        case Action::Nothing:
            r.outcome = Outcome::InSync;
            if (sharedExists && localExists) newBase = sh;
            break;
        case Action::PushLocal: {
            std::string back;
            if (!WriteFileAtomicUtf8(sharedPath, localBytes, &err) || ReadAllBytes(sharedPath, back) != ReadBytesError::Ok ||
                Fnv1a64Hex(back) != lh) { r.outcome = Outcome::Failed; return r; }
            newBase = lh;
            r.outcome = Outcome::Sent;
            break;
        }
        case Action::TakeShared:
            if (!WriteFileAtomicUtf8(localPath, sharedBytes, &err)) { r.outcome = Outcome::Failed; return r; }
            newBase = sh;
            r.outcome = Outcome::Took;
            break;
        case Action::Merge: {
            const std::string merged = merge(localBytes, sharedBytes);
            if (merged.empty()) { r.outcome = Outcome::Failed; return r; }
            std::string back;
            // shared first: if it cannot be written nothing on this PC has changed either
            if (!WriteFileAtomicUtf8(sharedPath, merged, &err) || ReadAllBytes(sharedPath, back) != ReadBytesError::Ok ||
                Fnv1a64Hex(back) != Fnv1a64Hex(merged)) { r.outcome = Outcome::Failed; return r; }
            if (!WriteFileAtomicUtf8(localPath, merged, &err)) { r.outcome = Outcome::Failed; return r; }
            newBase = Fnv1a64Hex(merged);
            r.outcome = Outcome::Merged;
            break;
        }
    }
    if (newBase != base) {
        ledger[ledgerKey] = newBase;
        std::wstring text;
        for (const std::wstring& line : central_copy::BuildLedgerLines(ledger)) text += line + L"\r\n";
        std::wstring ignored;
        WriteFileAtomicUtf8(SyncLedgerPath(dataDir), WToUtf8(text), &ignored); // best effort
    }
    return r;
}

// The two merges, working on the files' text.
inline std::string MergeNamesBytes(const std::string& local, const std::string& shared) {
    NameMasterData a, b;
    ParseNameMasterLines(BytesToLines(local), a);
    ParseNameMasterLines(BytesToLines(shared), b);
    return LinesToBytes(BuildNameMasterLines(MergeNames(a, b)));
}

inline std::string MergeMixedBytes(const std::string& local, const std::string& shared) {
    MixedLotData a, b;
    ParseMixedLotLines(BytesToLines(local), a);
    ParseMixedLotLines(BytesToLines(shared), b);
    return LinesToBytes(BuildMixedLotLines(MergeMixed(a, b)));
}

struct AllResult {
    FileResult names, mixed;
    bool off() const { return names.outcome == Outcome::Off; }
    bool unreachable() const { return names.outcome == Outcome::Unreachable || mixed.outcome == Outcome::Unreachable; }
    bool failed() const { return names.outcome == Outcome::Failed || mixed.outcome == Outcome::Failed; }
    bool merged() const { return names.outcome == Outcome::Merged || mixed.outcome == Outcome::Merged; }
    bool localChanged() const { return names.localChanged() || mixed.localChanged(); }
};

inline AllResult SyncAll(const std::wstring& centralRoot, const std::wstring& dataDir, const std::wstring& localNamesPath,
                         const std::wstring& localMixedPath) {
    AllResult a;
    a.names = SyncFile(centralRoot, L"names.txt", localNamesPath, dataDir, MergeNamesBytes);
    if (a.names.outcome == Outcome::Unreachable) { a.mixed.outcome = Outcome::Unreachable; return a; } // v0.25.51: do not wait a second time
    a.mixed = SyncFile(centralRoot, L"mixedlots.txt", localMixedPath, dataDir, MergeMixedBytes);
    return a;
}

inline std::wstring MergedNote() {
    return L"The name lists were changed on both PCs, so they have been combined: names added on either PC are kept. "
           L"If a name that you deleted has come back, delete it again.";
}

// Text for the manual "Sync Name Lists" menu item.
inline std::wstring ManualMessage(const AllResult& a) {
    if (a.off()) return L"No central folder is set. Add it in Settings first.";
    if (a.unreachable()) return L"The central folder could not be reached (is the Linux Dell on?). The name lists on this PC are unchanged and still work.";
    if (a.failed()) return L"The name lists could not be synced this time. They are unchanged on this PC.";
    if (a.merged()) return MergedNote();
    if (a.localChanged()) return L"The name lists were updated from the central folder (the other PC had changed them).";
    if (a.names.outcome == Outcome::Sent || a.mixed.outcome == Outcome::Sent) return L"The name lists on this PC were sent to the central folder.";
    return L"The name lists are already the same as in the central folder.";
}

} // namespace name_sync
