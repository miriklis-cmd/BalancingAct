// OpenCheck.h - the Windows side of the Open-time safeguards (v0.25.60), shared by the Win32 and WinUI apps:
//   * SavedStamp          "16/12/2026 9:41 am" - when a file was last saved, taken from the file itself (no format change)
//   * ComputerNameShort   this PC's name for the title bar
//   * CheckForNewerLocalCopy / WarningText   "this PC has a NEWER copy of that day" before a file is opened
// Header-only. The rules themselves are in src/core/OpenCheckLogic.h (unit tested).
#pragma once

#include <windows.h>

#include <string>
#include <vector>

#include "FishBalanceWin32IO.h"
#include "../core/OpenCheckLogic.h"

namespace open_check {

inline bool IsNetworkPath(const std::wstring& p) { return p.size() >= 2 && p[0] == L'\\' && p[1] == L'\\'; }

inline bool SamePath(const std::wstring& a, const std::wstring& b) {
    return !a.empty() && !b.empty() && _wcsicmp(a.c_str(), b.c_str()) == 0;
}

// Last-write time of a file as seconds since 1970, 0 if it cannot be read.
inline long long FileSavedUnix(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA d{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &d)) return 0;
    ULARGE_INTEGER u;
    u.LowPart = d.ftLastWriteTime.dwLowDateTime;
    u.HighPart = d.ftLastWriteTime.dwHighDateTime;
    const long long secs = static_cast<long long>(u.QuadPart / 10000000ULL) - 11644473600LL;
    return secs > 0 ? secs : 0;
}

// "16/12/2026 9:41 am" in this PC's local time; empty if the time is unknown.
inline std::wstring FormatLocal(long long unixSecs) {
    if (unixSecs <= 0) return L"";
    ULARGE_INTEGER u;
    u.QuadPart = static_cast<unsigned long long>(unixSecs + 11644473600LL) * 10000000ULL;
    FILETIME ft;
    ft.dwLowDateTime = u.LowPart;
    ft.dwHighDateTime = u.HighPart;
    SYSTEMTIME utc{}, loc{};
    if (!FileTimeToSystemTime(&ft, &utc) || !SystemTimeToTzSpecificLocalTime(nullptr, &utc, &loc)) return L"";
    int h12 = loc.wHour % 12;
    if (h12 == 0) h12 = 12;
    wchar_t buf[48];
    swprintf(buf, 48, L"%02d/%02d/%04d %d:%02d %ls", loc.wDay, loc.wMonth, loc.wYear, h12, loc.wMinute, loc.wHour < 12 ? L"am" : L"pm");
    return buf;
}

// When this file was last saved, for the status bar. Empty for a file on a network path: asking the time of a file on a
// share that is slow or asleep can make the window wait, and the status bar is redrawn often.
inline std::wstring SavedStamp(const std::wstring& path) {
    if (path.empty() || IsNetworkPath(path)) return L"";
    return FormatLocal(FileSavedUnix(path));
}

inline std::wstring ComputerNameShort() {
    wchar_t b[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD n = MAX_COMPUTERNAME_LENGTH + 1;
    if (!GetComputerNameW(b, &n)) return L"";
    return std::wstring(b, n);
}

inline SheetInfo ReadSheetInfo(const std::wstring& path) {
    SheetInfo s;
    const LoadFbdFileResult r = LoadFbdFileContent(path);
    if (!r.ok) return s;
    s.exists = true;
    s.savedUnix = FileSavedUnix(path);
    s.day = SheetDay(r.parsed.entries, r.parsed.finalizedDate);
    s.fingerprint = SheetFingerprint(r.parsed.entries, r.parsed.debtor, r.parsed.cash);
    return s;
}

struct NewerCopyResult {
    bool newer = false;
    std::wstring what;       // "the sheet this PC was working on (autosave)" / "the finalised record on this PC"
    std::wstring day;        // ISO
    long long localSaved = 0;
    long long openedSaved = 0;
};

// Before opening `openedPath`: does this PC hold a newer, different copy of the same day? Looks only at this PC's own
// copies that can really mean "newer work": the autosave (the sheet being worked on) and the finalised record for that day.
// `currentFile` is the file open right now; opening that same file again is never flagged against the autosave.
inline NewerCopyResult CheckForNewerLocalCopy(const std::wstring& openedPath, const std::wstring& currentFile,
                                              const std::wstring& autosavePath, const std::vector<std::wstring>& historyDirs) {
    NewerCopyResult r;
    const SheetInfo opened = ReadSheetInfo(openedPath);
    if (!opened.exists || opened.day.empty()) return r;

    if (!SamePath(openedPath, autosavePath) && !SamePath(openedPath, currentFile)) {
        const SheetInfo local = ReadSheetInfo(autosavePath);
        if (IsNewerCopy(opened, local)) {
            r.newer = true;
            r.what = L"the sheet this PC was working on";
            r.day = opened.day;
            r.localSaved = local.savedUnix;
            r.openedSaved = opened.savedUnix;
            return r;
        }
    }
    for (const std::wstring& dir : historyDirs) {
        if (dir.empty()) continue;
        const std::wstring historyPath = dir + L"\\" + opened.day + L".fbd";
        if (SamePath(openedPath, historyPath)) continue;
        const SheetInfo local = ReadSheetInfo(historyPath);
        if (IsNewerCopy(opened, local)) {
            r.newer = true;
            r.what = L"the finalised record of that day on this PC";
            r.day = opened.day;
            r.localSaved = local.savedUnix;
            r.openedSaved = opened.savedUnix;
            return r;
        }
    }
    return r;
}

inline std::wstring WarningText(const NewerCopyResult& r) {
    std::wstring t = L"This PC has a newer copy of " + DisplayDay(r.day) + L".\n\n";
    t += L"This PC: " + r.what + L", saved " + FormatLocal(r.localSaved) + L".\n";
    t += L"The file you are opening was saved " + FormatLocal(r.openedSaved) + L".\n\n";
    t += L"Open the older file anyway?";
    return t;
}

} // namespace open_check
