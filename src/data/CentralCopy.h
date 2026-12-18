// CentralCopy.h - v0.25.45: copies finalized days (history\<date>.fbd) to the central folder on the Linux Dell.
// Header-only, Win32 API only (shared by the Win32 and WinUI apps). The decisions are in core/CentralCopyLogic.h (tested);
// this file only does the reading, writing and the small ledger (central_sent.txt, in this PC's data folder).
//
// Local-first: Finalize has ALREADY saved the day locally before any of this runs. Nothing here may stop or undo that;
// every failure just comes back as a result the caller shows as a message.
#pragma once

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "../core/CentralCopyLogic.h"
#include "FishBalanceWin32IO.h"

namespace central_copy {

enum class Kind { Off, Copied, Replaced, AlreadyThere, Conflict, Unreachable, Failed };

struct DayResult {
    Kind kind = Kind::Off;
    std::wstring detail; // only for Failed: the reason
};

inline std::wstring TrimSlashes(std::wstring p) {
    while (!p.empty() && (p.back() == L'\\' || p.back() == L'/' || p.back() == L' ')) p.pop_back();
    while (!p.empty() && p.front() == L' ') p.erase(p.begin());
    return p;
}

inline std::wstring LedgerPath(const std::wstring& dataDir) { return dataDir + L"\\central_sent.txt"; }

inline Ledger LoadLedger(const std::wstring& dataDir) {
    std::vector<std::wstring> lines;
    ReadAllLines(LedgerPath(dataDir), lines);
    return ParseLedger(lines);
}

inline void SaveLedger(const std::wstring& dataDir, const Ledger& l) {
    std::wstring text;
    for (const std::wstring& line : BuildLedgerLines(l)) text += line + L"\r\n";
    std::wstring ignored;
    WriteFileAtomicUtf8(LedgerPath(dataDir), WToUtf8(text), &ignored); // best effort: a lost ledger only makes a later correction ask first
}

inline bool IsDirectory(const std::wstring& p) {
    const DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

// v0.25.50: like IsDirectory, but a network path (\\server\share) gets at most waitMs to answer. Windows can take a minute or more
// to give up on an address that is not there (Tailscale off, Linux Dell asleep), and the app must never wait that long to
// start or to finalise. On a timeout the answer is "not reachable"; the abandoned check finishes harmlessly on its own thread.
inline bool IsDirectoryWithin(const std::wstring& p, DWORD waitMs = 3000) {
    if (p.size() < 2 || p[0] != L'\\' || p[1] != L'\\') return IsDirectory(p); // a local drive answers at once
    struct State { std::atomic<bool> done{false}; std::atomic<bool> isDir{false}; };
    auto st = std::make_shared<State>();
    std::wstring path = p;
    std::thread([st, path] {
        st->isDir = IsDirectory(path);
        st->done = true;
    }).detach();
    const ULONGLONG until = GetTickCount64() + waitMs;
    while (!st->done && GetTickCount64() < until) Sleep(20);
    return st->done && st->isDir;
}

// Copies ONE finalized day. centralRoot = the setting (e.g. \\server-name\fbm); empty = feature off.
// A caller doing several days passes its own loaded ledger and saves it once at the end (ledgerInOut); a caller doing one
// passes nullptr and the ledger is loaded and saved here.
inline DayResult CopyDay(const std::wstring& centralRootSetting, const std::wstring& localFile, const std::wstring& isoDate,
                         const std::wstring& dataDir, Ledger* ledgerInOut = nullptr) {
    DayResult r;
    const std::wstring root = TrimSlashes(centralRootSetting);
    if (root.empty()) return r; // Off

    std::string localBytes;
    const ReadBytesError le = ReadAllBytes(localFile, localBytes);
    if (le != ReadBytesError::Ok) { r.kind = Kind::Failed; r.detail = L"this PC's own record could not be read: " + DescribeReadBytesError(le); return r; }
    const std::string localHash = Fnv1a64Hex(localBytes);

    if (!IsDirectoryWithin(root)) { r.kind = Kind::Unreachable; return r; }
    const std::wstring histDir = root + L"\\history";
    if (!IsDirectory(histDir)) CreateDirectoryW(histDir.c_str(), nullptr);
    if (!IsDirectory(histDir)) { r.kind = Kind::Unreachable; return r; }
    const std::wstring target = histDir + L"\\" + isoDate + L".fbd";

    std::string centralBytes;
    bool exists = false;
    const ReadBytesError ce = ReadAllBytes(target, centralBytes);
    if (ce == ReadBytesError::Ok) exists = true;
    else if (ce != ReadBytesError::NotFound) { r.kind = Kind::Failed; r.detail = L"the central copy could not be checked: " + DescribeReadBytesError(ce); return r; }

    Ledger own;
    Ledger& ledger = ledgerInOut ? *ledgerInOut : own;
    if (!ledgerInOut) ledger = LoadLedger(dataDir);
    const auto it = ledger.find(isoDate);
    const std::string lastSent = (it == ledger.end()) ? std::string() : it->second;

    const Action act = DecideAction(exists, exists ? Fnv1a64Hex(centralBytes) : std::string(), localHash, lastSent);
    if (act == Action::Conflict) { r.kind = Kind::Conflict; return r; }
    if (act == Action::AlreadyThere) {
        r.kind = Kind::AlreadyThere;
    } else {
        std::wstring err;
        if (act == Action::Replace) {
            // Safety net: the record being replaced is kept in history\replaced\<date>_<time>.fbd first, so a correction made on
            // the wrong date can always be put back. If it cannot be kept, nothing is replaced.
            const std::wstring keepDir = histDir + L"\\replaced";
            if (!IsDirectory(keepDir)) CreateDirectoryW(keepDir.c_str(), nullptr);
            SYSTEMTIME now{};
            GetLocalTime(&now);
            wchar_t stamp[32];
            swprintf_s(stamp, L"%04d%02d%02d-%02d%02d%02d", now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);
            if (!WriteFileAtomicUtf8(keepDir + L"\\" + isoDate + L"_" + stamp + L".fbd", centralBytes, &err)) {
                r.kind = Kind::Failed; r.detail = L"the earlier central record could not be kept, so it was not replaced"; return r;
            }
        }
        if (!WriteFileAtomicUtf8(target, localBytes, &err)) { r.kind = Kind::Failed; r.detail = err; return r; }
        std::string back; // read it back: only count it as copied if the bytes on the Linux Dell match ours
        if (ReadAllBytes(target, back) != ReadBytesError::Ok || Fnv1a64Hex(back) != localHash) {
            r.kind = Kind::Failed; r.detail = L"the copy was written but did not read back the same"; return r;
        }
        r.kind = (act == Action::Replace) ? Kind::Replaced : Kind::Copied;
    }
    ledger[isoDate] = localHash;
    if (!ledgerInOut) SaveLedger(dataDir, ledger);
    return r;
}

struct CatchUpSummary {
    int copied = 0, replaced = 0, already = 0, failed = 0;
    std::vector<std::wstring> conflicts;   // days where the Linux Dell holds a different file: left alone
    bool unreachable = false;
    bool off = false;
    int checked() const { return copied + replaced + already + failed + (int)conflicts.size(); }
};

// Every history\<date>.fbd on this PC that the central folder is missing (or already has identically).
inline CatchUpSummary CatchUp(const std::wstring& centralRootSetting, const std::wstring& localHistoryDir, const std::wstring& dataDir) {
    CatchUpSummary s;
    if (TrimSlashes(centralRootSetting).empty()) { s.off = true; return s; }
    std::vector<std::wstring> days;
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((localHistoryDir + L"\\*.fbd").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            const std::wstring day = DayFromHistoryFileName(fd.cFileName);
            if (!day.empty()) days.push_back(day);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    Ledger ledger = LoadLedger(dataDir);
    for (const std::wstring& day : days) {
        const DayResult r = CopyDay(centralRootSetting, localHistoryDir + L"\\" + day + L".fbd", day, dataDir, &ledger);
        switch (r.kind) {
            case Kind::Copied: ++s.copied; break;
            case Kind::Replaced: ++s.replaced; break;
            case Kind::AlreadyThere: ++s.already; break;
            case Kind::Conflict: s.conflicts.push_back(day); break;
            case Kind::Unreachable: s.unreachable = true; break;
            case Kind::Failed: ++s.failed; break;
            case Kind::Off: break;
        }
        if (s.unreachable) break; // no point trying every day when the Linux Dell is not there
    }
    SaveLedger(dataDir, ledger);
    return s;
}

// Plain-words messages (shared so both apps and the tests say the same thing).
inline std::wstring FinalizeNote(const DayResult& r, const std::wstring& shownDate) {
    switch (r.kind) {
        case Kind::Off: return L"";
        case Kind::Copied: return L"Also copied to the central folder.";
        case Kind::Replaced: return L"Also updated in the central folder (this PC's earlier copy of " + shownDate + L" was replaced; the old one is kept in the history\\replaced folder there).";
        case Kind::AlreadyThere: return L"The central folder already has this exact record.";
        case Kind::Conflict:
            return L"NOT copied to the central folder: it already holds a DIFFERENT record for " + shownDate +
                   L" (probably finalised on another PC). Nothing there was changed. Please check with whoever finalised this day before finalising this day again.";
        case Kind::Unreachable: return L"NOT copied to the central folder yet: the Linux Dell could not be reached. The day is saved on this PC. Use File > Copy Finalised Days to Central Folder when it is back.";
        case Kind::Failed: return L"NOT copied to the central folder: " + r.detail + L". The day is saved on this PC.";
    }
    return L"";
}

inline std::wstring CatchUpMessage(const CatchUpSummary& s) {
    if (s.off) return L"No central folder is set. Add it in Settings first.";
    if (s.unreachable) return L"The central folder could not be reached (is the Linux Dell on?). Nothing was copied.";
    std::wstring m;
    if (s.checked() == 0) return L"There are no finalised days on this PC to copy.";
    m += std::to_wstring(s.copied + s.replaced) + L" day(s) copied, " + std::to_wstring(s.already) + L" already there.";
    if (!s.conflicts.empty()) {
        m += L"\n\nLeft alone, because the central folder holds a DIFFERENT record for the same day:";
        for (const std::wstring& d : s.conflicts) m += L"\n  " + d;
    }
    if (s.failed > 0) m += L"\n\n" + std::to_wstring(s.failed) + L" day(s) failed to copy.";
    return m;
}

} // namespace central_copy
