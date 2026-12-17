// OpenCheckLogic.h - the pure rules behind the Open-time safeguards (v0.25.60). No Windows calls, so the unit tests
// here can run them. The Windows side (reading files, times, the PC name) is src/data/OpenCheck.h.
//
//  * "Which day is this sheet?"  -> SheetDay
//  * "Is this the same content?" -> SheetFingerprint (entries + Debtor + Cash; never the draft or the file's own bookkeeping
//                                   lines, so an autosave and a named save of the same sheet compare equal)
//  * "Does this PC hold a NEWER copy of the day being opened?" -> IsNewerCopy
#pragma once

#include <cstdio>
#include <string>
#include <vector>

#include "FishBalanceCore.h"

namespace open_check {

// What we know about one saved copy of a sheet.
struct SheetInfo {
    bool exists = false;
    long long savedUnix = 0;     // when the file was last written (seconds since 1970); 0 = unknown
    std::wstring day;            // ISO YYYY-MM-DD; empty = could not tell
    std::string fingerprint;     // SheetFingerprint of its content
};

// The business day a sheet belongs to: the day it was finalised as, else its newest entry date. Empty for a blank sheet.
inline std::wstring SheetDay(const std::vector<Entry>& entries, const std::wstring& finalizedDate) {
    if (!finalizedDate.empty()) return finalizedDate;
    std::wstring latest;
    for (const Entry& e : entries)
        if (!e.date.empty() && e.date > latest) latest = e.date; // ISO dates compare correctly as text
    return latest;
}

namespace detail {
inline unsigned long long Mix(unsigned long long h, const std::wstring& s) {
    for (wchar_t c : s) {
        h ^= static_cast<unsigned char>(static_cast<unsigned int>(c) & 0xFFu);
        h *= 1099511628211ULL;
        h ^= static_cast<unsigned char>((static_cast<unsigned int>(c) >> 8) & 0xFFu);
        h *= 1099511628211ULL;
    }
    h ^= 0x1Fu; // field separator, so "ab"+"c" differs from "a"+"bc"
    h *= 1099511628211ULL;
    return h;
}
} // namespace detail

inline std::string SheetFingerprint(const std::vector<Entry>& entries, const std::wstring& debtor, const std::wstring& cash) {
    unsigned long long h = 14695981039346656037ULL;
    h = detail::Mix(h, debtor);
    h = detail::Mix(h, cash);
    for (const Entry& e : entries) {
        wchar_t num[64];
        h = detail::Mix(h, e.supplier);
        h = detail::Mix(h, e.product);
        swprintf(num, 64, L"%.6f", e.kgs);
        h = detail::Mix(h, num);
        swprintf(num, 64, L"%.6f", e.price);
        h = detail::Mix(h, num);
        h = detail::Mix(h, e.date);
        h = detail::Mix(h, e.notes);
        h = detail::Mix(h, e.book);
        swprintf(num, 64, L"%d/%d", static_cast<int>(e.bookType), static_cast<int>(e.lineType));
        h = detail::Mix(h, num);
    }
    char hex[24];
    snprintf(hex, sizeof(hex), "%016llx", h);
    return hex;
}

// True when `local` is a copy of the same day as `opened`, holds different content, and was saved later - i.e. opening
// `opened` would put an older version of the day in front of the person while this PC has newer work.
// A couple of seconds of slack so clocks/file systems that round times never cause a false alarm.
inline bool IsNewerCopy(const SheetInfo& opened, const SheetInfo& local) {
    if (!opened.exists || !local.exists) return false;
    if (opened.day.empty() || local.day != opened.day) return false;
    if (opened.fingerprint == local.fingerprint) return false;
    if (opened.savedUnix <= 0 || local.savedUnix <= 0) return false;
    return local.savedUnix > opened.savedUnix + 2;
}

// 2026-12-16 -> 16/12/2026 (anything that is not an ISO date is returned unchanged).
inline std::wstring DisplayDay(const std::wstring& iso) {
    if (iso.size() == 10 && iso[4] == L'-' && iso[7] == L'-')
        return iso.substr(8, 2) + L"/" + iso.substr(5, 2) + L"/" + iso.substr(0, 4);
    return iso;
}

} // namespace open_check
