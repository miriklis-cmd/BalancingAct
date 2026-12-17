// NameFindLogic.h - the rules behind the Find box in Manage Supplier / Species Names (v0.26.0), shared by the Win32 and
// WinUI apps. Typing jumps to the first name containing the text (name or "also known as"), preferring one that STARTS
// with it; Enter goes to the next match, wrapping round. Pure code, unit tested.
#pragma once

#include <cwctype>
#include <string>
#include <vector>

namespace name_find {

inline std::wstring Lower(const std::wstring& s) {
    std::wstring o = s;
    for (wchar_t& c : o) c = static_cast<wchar_t>(towlower(c));
    return o;
}

// What was typed, trimmed and lower-cased. Empty = nothing to find.
inline std::wstring Clean(const std::wstring& typed) {
    const size_t a = typed.find_first_not_of(L' ');
    if (a == std::wstring::npos) return std::wstring();
    const size_t b = typed.find_last_not_of(L' ');
    return Lower(typed.substr(a, b - a + 1));
}

struct Hits {
    std::vector<int> all;   // row numbers that match, in list order
    int startsWith = -1;    // the first row whose NAME starts with the text, or -1
};

// names[i] and aliases[i] belong to row i (aliases is the text shown in the "Also known as" column).
inline Hits FindHits(const std::vector<std::wstring>& names, const std::vector<std::wstring>& aliases, const std::wstring& typed) {
    Hits h;
    const std::wstring needle = Clean(typed);
    if (needle.empty()) return h;
    for (size_t i = 0; i < names.size(); ++i) {
        const std::wstring name = Lower(names[i]);
        const bool inAlias = i < aliases.size() && Lower(aliases[i]).find(needle) != std::wstring::npos;
        if (name.find(needle) == std::wstring::npos && !inAlias) continue;
        h.all.push_back(static_cast<int>(i));
        if (h.startsWith < 0 && name.compare(0, needle.size(), needle) == 0) h.startsWith = static_cast<int>(i);
    }
    return h;
}

// The row to select. Typing: the first name that starts with the text, else the first that contains it.
// Enter (next = true): the first match after the selected row, wrapping to the first. -1 when nothing matches.
inline int PickTarget(const Hits& h, bool next, int selectedRow) {
    if (h.all.empty()) return -1;
    if (!next) return h.startsWith >= 0 ? h.startsWith : h.all[0];
    for (int row : h.all)
        if (row > selectedRow) return row;
    return h.all[0];
}

// The small note beside the Find box: "" when nothing was typed.
inline std::wstring InfoText(const std::wstring& typed, const Hits& h) {
    if (Clean(typed).empty()) return L"";
    if (h.all.empty()) return L"No match";
    if (h.all.size() == 1) return L"1 match";
    return std::to_wstring(h.all.size()) + L" matches (Enter = next)";
}

} // namespace name_find
