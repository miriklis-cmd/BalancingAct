// CentralCopyLogic.h - v0.25.45: the rules for copying a finalized day to the central folder on the Linux Dell.
// Pure logic only (no files, no Windows), so the portable test suite covers it; the file work is in src/data/CentralCopy.h.
//
// The rule (Jack, 2026-12-09): a finalized day may be copied to the central folder, but a DIFFERENT file for the same date
// must never be overwritten. A PC may replace the central file only when that file is exactly what this PC itself put there
// before (a correction: Un-finalize, edit, Finalize again). The PC keeps a small ledger (date -> fingerprint of what it sent).
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace central_copy {

// FNV-1a, 64 bit, as 16 hex digits. Only used to tell "the same bytes" from "different bytes" (not for security).
inline std::string Fnv1a64Hex(const std::string& bytes) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : bytes) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    static const char* kHex = "0123456789abcdef";
    std::string out(16, '0');
    for (int i = 15; i >= 0; --i) {
        out[static_cast<size_t>(i)] = kHex[h & 0xF];
        h >>= 4;
    }
    return out;
}

enum class Action {
    Copy,         // nothing is there yet: copy
    AlreadyThere, // the central file is identical to ours: nothing to do
    Replace,      // the central file is what this PC sent earlier, and our file has changed since: a correction, replace it
    Conflict      // the central file is something else (another PC's, or changed by hand): do NOT touch it
};

inline Action DecideAction(bool centralExists, const std::string& centralHash, const std::string& localHash,
                           const std::string& lastSentHash) {
    if (!centralExists) return Action::Copy;
    if (centralHash == localHash) return Action::AlreadyThere;
    if (!lastSentHash.empty() && centralHash == lastSentHash) return Action::Replace;
    return Action::Conflict;
}

// The ledger file (central_sent.txt, in this PC's data folder): one line per day, "YYYY-MM-DD|fingerprint".
using Ledger = std::map<std::wstring, std::string>;

inline Ledger ParseLedger(const std::vector<std::wstring>& lines) {
    Ledger l;
    for (const std::wstring& line : lines) {
        const size_t bar = line.find(L'|');
        if (bar == std::wstring::npos || bar == 0 || bar + 1 >= line.size()) continue;
        std::string hash;
        bool ok = true;
        for (size_t i = bar + 1; i < line.size(); ++i) {
            const wchar_t c = line[i];
            if (c == L'\r' || c == L'\n') continue;
            if (!((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f'))) { ok = false; break; }
            hash.push_back(static_cast<char>(c));
        }
        if (ok && !hash.empty()) l[line.substr(0, bar)] = hash;
    }
    return l;
}

inline std::vector<std::wstring> BuildLedgerLines(const Ledger& l) {
    std::vector<std::wstring> lines;
    for (const auto& kv : l) {
        std::wstring h(kv.second.begin(), kv.second.end());
        lines.push_back(kv.first + L"|" + h);
    }
    return lines;
}

// "2026-12-06.fbd" -> "2026-12-06"; anything else -> "" (the catch-up only touches files named like a trading day).
inline std::wstring DayFromHistoryFileName(const std::wstring& name) {
    if (name.size() != 14) return L"";
    if (name.compare(10, 4, L".fbd") != 0) return L"";
    for (size_t i = 0; i < 10; ++i) {
        const wchar_t c = name[i];
        if (i == 4 || i == 7) { if (c != L'-') return L""; }
        else if (c < L'0' || c > L'9') return L"";
    }
    return name.substr(0, 10);
}

} // namespace central_copy
