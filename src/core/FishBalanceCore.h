// FishBalanceCore.h
//
// Platform-independent logic for Fish Balance Manager: the data model,
// parsing, formatting, report aggregation, and the CSV/email string-building
// used by the app. Deliberately has ZERO dependency on windows.h or any
// Win32 type (SYSTEMTIME, HWND, etc.) so it can be compiled and unit-tested
// on any platform, completely independent of the GUI.
//
// main.cpp #includes this and calls into it instead of keeping its own
// copies. Anywhere the app genuinely needs a Win32 type at the boundary
// (e.g. the DateTimePicker control talks in SYSTEMTIME, not this header's
// SimpleDate), main.cpp keeps a small, thin wrapper function that converts
// and delegates to the function here - the wrapper is Win32-only glue, the
// actual logic lives in exactly one place, here.
//
// See tests/ for the automated test suite that exercises everything in this
// file directly, without ever creating a Win32 window.
//
// IMPORTANT: when extracting code into this header, the goal was to move
// existing logic UNCHANGED, not to fix additional bugs while extracting.
// A couple of already-known, already-documented behaviors are preserved
// deliberately (not silently fixed here) - see the comments on
// ParseISODateCore and ParseSumExpr below.

#pragma once

#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#include <utility>
#include <functional>

// ---------------------------------------------------------------------------
// Data model
// ---------------------------------------------------------------------------

// v0.25.16: what kind of line an entry is, for Sales History (ROADMAP.md). It never changes any total, report,
// balance or the books - those still count every row. Unset = not classified yet (every entry from before v0.25.16,
// and new entries until Finalize); Sale; Fee = a handling fee charged to a supplier; Distributed = price 0, product
// supplied to Jack and passed on to customers. Stored in the .fbd as an optional 11th field (see BuildFbdText).
enum class LineType : unsigned char { Unset = 0, Sale = 1, Fee = 2, Distributed = 3 };

struct Entry {
    std::wstring supplier;
    std::wstring product; // "species"
    double kgs = 0.0;
    double price = 0.0;
    std::wstring date;  // ISO format YYYY-MM-DD; empty means not set (e.g. loaded from an older file)
    std::wstring notes;
    // Set when this entry's price was flagged as a same-day outlier at
    // commit time (ROADMAP.md item 7) and the user chose to save it
    // anyway. Cleared automatically the next time this entry is
    // committed (edited) and its price no longer looks unusual against
    // that day's other entries - see CommitEntryForm in main.cpp.
    bool priceFlagged = false;
    // v0.11.0: when Kgs was typed as a sum (e.g. "24+24+24"), the text as typed is kept here so
    // editing the entry can show how the total was reached. `kgs` always holds the evaluated total
    // - every report, total and the Kgs column use that, never this text. Empty for a plain number.
    std::wstring kgsExpr;
    // v0.12.0: which book (the paper Debtor/Cash book the entry was copied from) this entry belongs
    // to, e.g. "Cash1", "Book2". Empty = not assigned. bookType is L'D' (Debtor), L'C' (Cash) or 0.
    // Purely a label for checking per-book totals - it never changes any total.
    std::wstring book;
    wchar_t bookType = 0;
    LineType lineType = LineType::Unset; // v0.25.16
    double Total() const { return kgs * price; }
};

// A plain, platform-independent stand-in for SYSTEMTIME's year/month/day
// fields (the only ones this app's date handling ever uses). main.cpp
// converts to/from the real SYSTEMTIME at the one place it talks to the
// DateTimePicker control; everywhere else, including here, only this
// portable type is used.
struct SimpleDate {
    int year = 0, month = 0, day = 0;
};

// Shared grouping structures used both by the on-screen Breakdown list and by
// the printed/PDF report, so the two can never drift out of sync.
struct PriceLine { double price; double kgs; double amt; };
struct ProductGroup {
    std::wstring species;
    std::vector<PriceLine> prices;
    double totalKgs = 0, totalAmt = 0;
};
struct SupplierGroup {
    std::wstring supplier;
    std::vector<ProductGroup> products;
    double totalKgs = 0, totalAmt = 0;
};

// ---------------------------------------------------------------------------
// Small string/number utilities
// ---------------------------------------------------------------------------

inline std::wstring TrimW(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

// v0.19.0: the filter rule shared by the entries list and the summary tabs (Overview / Breakdown / By Species).
// Case-insensitive "contains" on supplier OR species; blank filter matches everything.
inline std::wstring NormalizeFilterText(const std::wstring& raw) {
    std::wstring f = TrimW(raw);
    for (auto& ch : f) ch = (wchar_t)::towlower(ch);
    return f;
}
inline bool EntryMatchesFilter(const Entry& e, const std::wstring& normalizedFilter) {
    if (normalizedFilter.empty()) return true;
    auto lower = [](std::wstring s) { for (auto& ch : s) ch = (wchar_t)::towlower(ch); return s; };
    return lower(e.supplier).find(normalizedFilter) != std::wstring::npos ||
           lower(e.product).find(normalizedFilter) != std::wstring::npos;
}
// The entries that pass the filter, in their original order (a copy; the originals are untouched).
inline std::vector<Entry> FilterEntries(const std::vector<Entry>& entries, const std::wstring& rawFilter) {
    const std::wstring f = NormalizeFilterText(rawFilter);
    if (f.empty()) return entries;
    std::vector<Entry> out;
    for (const auto& e : entries) if (EntryMatchesFilter(e, f)) out.push_back(e);
    return out;
}

// Dates are stored as ISO "YYYY-MM-DD" throughout (sorts correctly as plain
// text, unambiguous regardless of locale).
inline std::wstring FormatDateISO(const SimpleDate& d) {
    std::wstringstream ss;
    ss << std::setfill(L'0') << std::setw(4) << d.year << L"-"
       << std::setw(2) << d.month << L"-" << std::setw(2) << d.day;
    return ss.str();
}

// Phase 2 / F14 (2026-10-02): real calendar validation (leap years and
// correct month lengths), replacing the old flat 1-31 day-of-month check
// that let impossible dates like "2026-02-31" through. year/month/day are
// taken as already-range-checked small integers by the caller below.
inline bool IsLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

inline int DaysInMonth(int year, int month) {
    static const int kDays[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (month < 1 || month > 12) return 0;
    if (month == 2 && IsLeapYear(year)) return 29;
    return kDays[month - 1];
}

inline bool IsValidCalendarDate(int year, int month, int day) {
    if (month < 1 || month > 12) return false;
    if (day < 1) return false;
    return day <= DaysInMonth(year, month);
}

// Previously only range-checked each field independently (year >= 1900,
// 1 <= month <= 12, 1 <= day <= 31), which let a calendar-impossible date
// like "2026-02-31" or "2026-04-31" through as "valid" - see
// IsValidCalendarDate() above, now used here, for the real fix.
inline bool ParseISODate(const std::wstring& s, SimpleDate& out) {
    if (s.size() != 10 || s[4] != L'-' || s[7] != L'-') return false;
    SimpleDate d;
    // wcstol (standard C, <cwchar>) used instead of the Microsoft-specific
    // _wtoi so this file has no platform-specific CRT dependency - same
    // "parse leading digits" behavior either way for these fixed-width,
    // already-validated substrings.
    d.year = (int)wcstol(s.substr(0, 4).c_str(), nullptr, 10);
    d.month = (int)wcstol(s.substr(5, 2).c_str(), nullptr, 10);
    d.day = (int)wcstol(s.substr(8, 2).c_str(), nullptr, 10);
    if (d.year < 1900 || !IsValidCalendarDate(d.year, d.month, d.day)) return false;
    out = d;
    return true;
}

inline std::wstring ToFixed(double v, int decimals) {
    std::wstringstream ss;
    ss << std::fixed << std::setprecision(decimals) << v;
    return ss.str();
}

inline std::wstring FormatMoney(double v) {
    bool neg = v < 0;
    if (neg) v = -v;
    std::wstring s = ToFixed(v, 2);
    // v0.16.2: a tiny negative that rounds to 0.00 (floating-point dust, e.g. -1e-11) must not show as "-$0.00"
    if (neg && s == L"0.00") neg = false;
    size_t dot = s.find(L'.');
    std::wstring intPart = s.substr(0, dot);
    std::wstring frac = s.substr(dot);
    std::wstring withCommas;
    int cnt = 0;
    for (int i = (int)intPart.size() - 1; i >= 0; i--) {
        withCommas.push_back(intPart[i]);
        cnt++;
        if (cnt % 3 == 0 && i != 0) withCommas.push_back(L',');
    }
    std::reverse(withCommas.begin(), withCommas.end());
    return (neg ? std::wstring(L"-$") : std::wstring(L"$")) + withCommas + frac;
}

inline std::wstring FormatNum(double v) {
    return ToFixed(v, 2);
}

// Kg is always displayed to 1 decimal place (business convention) - kept
// separate from FormatNum since that's also used for plain-number dollar
// amounts in the CSV export, which still need 2 decimal places.
inline std::wstring FormatKg(double v) {
    return ToFixed(v, 1);
}

inline bool ParseDoubleW(const std::wstring& sIn, double& out) {
    std::wstring s = TrimW(sIn);
    if (s.empty()) return false;
    try {
        size_t pos = 0;
        double v = std::stod(s, &pos);
        if (pos != s.size()) return false; // trailing junk, e.g. "12abc"
        if (!std::isfinite(v)) return false; // std::stod happily parses "nan"/"inf"/"-inf" as a
                                              // fully-consumed, "successful" value - reject those
                                              // explicitly since they'd otherwise poison totals,
                                              // sorting, and the price-grouping maps downstream.
        out = v;
        return true;
    } catch (...) {
        return false;
    }
}

// Phase 2 / F15 (2026-10-02): business-defined magnitude ceilings for a
// single entry's Kgs and Price. No authoritative maximum was documented
// anywhere in this project (BUSINESS_RULES.md, DATA_FORMATS.md both
// checked), so these were confirmed directly with Jack (2026-10-02) rather
// than invented:
//   - Kgs:   10,000 kg - "a very large single truckload", meant as a
//            generous backstop, not a figure expected to be hit.
//   - Price: $250/kg   - Jack: "I don't think I've seen anything above
//            $120, but let's make it $250" - built-in headroom above
//            anything actually observed.
// Both exist to catch a typo (an extra digit), a corrupted/malicious file,
// or a unit mistake (e.g. grams entered as kg) - not to constrain a
// legitimate entry. Centralized here and used by both interactive entry
// (CommitEntryForm in main.cpp) and file loading (ParseFbdContent below),
// so the same rule applies everywhere rather than being duplicated.
static const double kMaxWeightKg = 10000.0;
static const double kMaxPriceDollars = 250.0;

struct NumericValidationResult {
    bool ok = false;
    std::wstring error; // meaningful only when ok == false; safe to show the user as-is
};

// v0.25.15 (Jack, 2026-12-01): weights are recorded to ONE decimal place (0.1 kg). True when `kgs` is a whole number of
// tenths. The tolerance only absorbs floating-point dust, e.g. the sum 0.1+0.2 evaluates to 0.30000000000000004; a value
// such as 13.85 is NOT accepted. Applied to the evaluated total, so 8*30 or 24.5+24.5 are fine as long as the total is.
inline bool IsOneDecimalKg(double kgs) {
    if (!std::isfinite(kgs)) return false;
    const double tenths = kgs * 10.0;
    return std::fabs(tenths - std::round(tenths)) < 1e-6;
}

inline NumericValidationResult ValidateWeightKg(double kgs) {
    NumericValidationResult r;
    if (!std::isfinite(kgs)) { r.error = L"Kgs must be a finite number."; return r; }
    if (kgs < 0) { r.error = L"Kgs can't be negative."; return r; }
    if (kgs > kMaxWeightKg) {
        r.error = L"Kgs is larger than the maximum allowed (" + FormatKg(kMaxWeightKg) + L" kg).";
        return r;
    }
    if (!IsOneDecimalKg(kgs)) {
        r.error = L"Kgs can have only one decimal place (to the nearest 0.1 kg).";
        return r;
    }
    r.ok = true;
    return r;
}

inline NumericValidationResult ValidatePriceDollars(double price) {
    NumericValidationResult r;
    if (!std::isfinite(price)) { r.error = L"Price must be a finite number."; return r; }
    if (price < 0) { r.error = L"Price can't be negative."; return r; }
    if (price > kMaxPriceDollars) {
        r.error = L"Price is larger than the maximum allowed (" + FormatMoney(kMaxPriceDollars) + L"/kg).";
        return r;
    }
    r.ok = true;
    return r;
}

// Multiplication/accumulation overflow guards (Phase 2 / F15). With both
// Kgs and Price bounded by ValidateWeightKg/ValidatePriceDollars above (and
// the total record count bounded by kMaxEntryRecords), a real double
// overflow is not reachable in practice (worst case: 10,000 x $250 x
// 100,000 rows is still many orders of magnitude below a double's ~1.8e308
// range) - these exist as defense-in-depth for call sites that compute a
// total, so a future change to those ceilings (or an unexpected calling
// pattern) fails closed - producing an explicit "cannot compute" signal -
// rather than silently displaying inf/-inf/NaN as if it were a real
// figure. Applied at this phase to the Reconciliation total in
// RenderReportPages (main.cpp), the one figure an actual balance decision
// is made from; not retrofitted into every aggregation call site in
// BuildBreakdownData below, since that would mean threading an overflow
// result through four call sites (Breakdown tab, print report, CSV export,
// email body) for a condition that is already structurally prevented by
// the bounds above - a broader change than this phase's authorized scope.
inline bool SafeMultiplyFinite(double a, double b, double& outResult) {
    double r = a * b;
    if (!std::isfinite(r)) return false;
    outResult = r;
    return true;
}

inline bool SafeAccumulate(double& accum, double delta) {
    double r = accum + delta;
    if (!std::isfinite(r)) return false;
    accum = r;
    return true;
}

// Parses simple sums/differences like "250.7+1826+2552+286" or
// "123+11-21" (mirrors how the original spreadsheet's Debtor/Cash cells
// were built up from several manual figures, including corrections/
// deductions). Both '+' and '-' are recognized as operators between
// terms - a '-' negates whichever term follows it, so "123+11-21"
// correctly computes 113, not 134.
//
// Result type for the strict parser below: reconciliation must fail
// closed, so a malformed expression can no longer silently resolve to
// "whatever std::stod managed to salvage" - the caller gets an explicit
// ok=false and must treat the figure as unusable rather than displaying
// a number that looks plausible but is quietly wrong.
struct SumParseResult {
    bool ok = false;
    double value = 0.0;
    std::wstring errorTerm; // the offending term/fragment, for user-facing messages
    bool tooLarge = false;  // true when ok=false because the TOTAL exceeded kMaxDebtorCashTotalDollars
};

// v0.9.57: ceiling on the absolute value of a single Debtor (or single Cash)
// box's evaluated total. Chosen by Jack (2026-10-14): a real day's total was
// $135,000, and he picked $1,000,000. Found in his manual check of v0.9.55:
// the Debtor/Cash boxes accepted absurd values (e.g. 40+ digit numbers) and
// displayed them (clipped) instead of refusing - the Phase 2 Kgs/Price
// ceilings never covered these two boxes.
static const double kMaxDebtorCashTotalDollars = 1000000.0;

// Phase 1 / F5 audit remediation (2026-09-30): replaces the old lenient
// ParseSumExpr(), which silently dropped any term that failed to parse
// (e.g. "oops" in "1000+oops+250" contributed nothing and the mismatch
// was invisible) and, because it called std::stod directly instead of
// the stricter ParseDoubleW, let a term like "12x" contribute 12 with
// the trailing "x" silently ignored. Both behaviours meant a typo in the
// Debtor/Cash box could quietly produce a balanced-looking total instead
// of an obvious error - exactly backwards for a reconciliation check.
//
// Grammar:
//   - empty/whitespace-only input is VALID and evaluates to 0 (preserves
//     the common case of an untouched Debtor/Cash field).
//   - a leading '+' or '-' is allowed only on the very first term of the
//     whole expression (e.g. "-50+100" is valid, matching the old
//     behaviour for that case).
//   - a '+'/'-' appearing anywhere else with no term accumulated since
//     the previous operator is rejected outright - one rule that cleanly
//     covers "100++20", "100+-20", and "100--20": each has an operator
//     immediately following another operator (or the leading sign) with
//     nothing in between.
//   - a trailing operator with nothing after it ("100+") is rejected as
//     a missing term.
//   - each term must consist of digits with at most one decimal point.
//     This rejects "12x" (trailing junk), "nan"/"inf"/"-inf" (std::stod
//     would otherwise happily parse these as "successful" - see
//     ParseDoubleW's comment above), and scientific notation like
//     "1e10" (deliberately not supported here - unrealistic for
//     manually-summed cash figures, and one less thing to explain to
//     users); it also means a term is rejected as "invalid" before
//     ParseDoubleW is even consulted for these cases.
// Unlike the old ParseSumExpr, a single bad term invalidates the WHOLE
// expression rather than being silently dropped or partially applied.
inline SumParseResult ParseSumExprFlat(const std::wstring& sIn, bool allowMul = false) {
    SumParseResult result;
    std::wstring s = TrimW(sIn);
    // v0.12.2: ';' separates the amounts of different paper books ("15470.2+22.4-133;26076.2+110") and
    // counts as '+' for the total - see SplitBookAmounts.
    for (auto& ch : s) if (ch == L';') ch = L'+';
    if (s.empty()) {
        result.ok = true;
        result.value = 0.0;
        return result;
    }

    auto isValidTermChars = [](const std::wstring& t) {
        bool sawDigit = false;
        bool sawDot = false;
        for (wchar_t ch : t) {
            if (ch >= L'0' && ch <= L'9') {
                sawDigit = true;
            } else if (ch == L'.') {
                if (sawDot) return false; // a second decimal point
                sawDot = true;
            } else {
                return false; // letters, a second sign, etc.
            }
        }
        return sawDigit; // "." alone (or empty) has no digits - invalid
    };

    // v0.12.4: with allowMul (the Kgs box only) a term may be a product such as "8*30" or "2*3*4".
    // '*' binds tighter than +/-, which falls out of treating each product as one term.
    auto evalTerm = [&](const std::wstring& t, double& out) {
        if (!allowMul || t.find(L'*') == std::wstring::npos)
            return isValidTermChars(t) && ParseDoubleW(t, out);
        double prod = 1.0;
        size_t start = 0;
        while (true) {
            const size_t p = t.find(L'*', start);
            const std::wstring f = TrimW(t.substr(start, p == std::wstring::npos ? std::wstring::npos : p - start));
            double fv = 0.0;
            if (!isValidTermChars(f) || !ParseDoubleW(f, fv)) return false;
            prod *= fv;
            if (p == std::wstring::npos) break;
            start = p + 1;
        }
        if (!std::isfinite(prod)) return false;
        out = prod;
        return true;
    };

    auto fail = [&](const std::wstring& badFragment) {
        result.ok = false;
        result.value = 0.0;
        result.errorTerm = badFragment;
        return result;
    };

    double sum = 0.0;
    double curSign = 1.0;
    std::wstring curTerm;
    const size_t n = s.size();

    for (size_t i = 0; i < n; i++) {
        wchar_t c = s[i];
        if (c == L'+' || c == L'-') {
            if (i == 0) {
                // leading sign on the very first term - not a separator
                curSign = (c == L'-') ? -1.0 : 1.0;
                continue;
            }
            std::wstring t = TrimW(curTerm);
            if (t.empty()) {
                // an operator right after another operator (or the leading
                // sign) with nothing accumulated in between
                return fail(s.substr(0, i + 1));
            }
            double v = 0.0;
            if (!evalTerm(t, v)) {
                return fail(t);
            }
            sum += curSign * v;
            curTerm.clear();
            curSign = (c == L'-') ? -1.0 : 1.0;
        } else {
            curTerm.push_back(c);
        }
    }

    std::wstring lastTerm = TrimW(curTerm);
    if (lastTerm.empty()) {
        return fail(s); // dangling trailing operator, e.g. "100+"
    }
    double v = 0.0;
    if (!evalTerm(lastTerm, v)) {
        return fail(lastTerm);
    }
    sum += curSign * v;

    // v0.9.57: magnitude ceiling on the evaluated total (see
    // kMaxDebtorCashTotalDollars). Also catches a non-finite sum. Checked on
    // the final total, not each term, so a legitimate "5000000-4999000"
    // style expression that nets to a small figure is still accepted.
    if (!std::isfinite(sum) || std::abs(sum) > kMaxDebtorCashTotalDollars) {
        result.ok = false;
        result.value = 0.0;
        result.tooLarge = true;
        return result;
    }

    result.ok = true;
    result.value = sum;
    return result;
}

// v0.12.3: ParseSumExprStrict also accepts parentheses to group one paper book's amount:
// "(15470.2+22.4-133)+(26076.2+110)". A group is a plain +/- sum (no nesting) and must sit between
// operators (or the ends); "(" ")" anywhere else is an error. Each group is evaluated by
// ParseSumExprFlat and folded into the expression as a signed number, so a text with no parentheses
// takes exactly the old path.
inline SumParseResult ParseSumExprStrict(const std::wstring& sIn, bool allowMul = false) {
    if (sIn.find(L'(') == std::wstring::npos && sIn.find(L')') == std::wstring::npos)
        return ParseSumExprFlat(sIn, allowMul);

    std::wstring s = TrimW(sIn);
    for (auto& ch : s) if (ch == L';') ch = L'+';
    auto fail = [](const std::wstring& frag) {
        SumParseResult r;
        r.ok = false;
        r.errorTerm = frag;
        return r;
    };
    std::wstring out;
    size_t i = 0;
    while (i < s.size()) {
        const wchar_t c = s[i];
        if (c == L')') return fail(L")");
        if (c != L'(') { out.push_back(c); i++; continue; }

        size_t j = i + 1;
        while (j < s.size() && s[j] != L')') {
            if (s[j] == L'(') return fail(L"(");   // groups cannot be nested
            j++;
        }
        if (j >= s.size()) return fail(L"(");      // never closed
        const std::wstring inner = s.substr(i + 1, j - i - 1);
        if (TrimW(inner).empty()) return fail(L"()");

        // What sits before the group must be an operator (or nothing); after it, an operator (or nothing).
        std::wstring before = TrimW(out);
        if (!before.empty() && before.back() != L'+' && before.back() != L'-') return fail(s.substr(i, j - i + 1));
        size_t k = j + 1;
        while (k < s.size() && s[k] == L' ') k++;
        if (k < s.size() && s[k] != L'+' && s[k] != L'-') return fail(s.substr(i, j - i + 1));

        SumParseResult g = ParseSumExprFlat(inner, allowMul);
        if (!g.ok) return g;

        const bool neg = g.value < 0;
        const std::wstring mag = ToFixed(neg ? -g.value : g.value, 6);
        if (before.empty()) {
            out = (neg ? L"-" : L"") + mag;
        } else {
            out = before;
            out.back() = (neg == (out.back() == L'-')) ? L'+' : L'-'; // a negative group flips the operator before it
            out += mag;
        }
        i = j + 1;
    }
    return ParseSumExprFlat(out, allowMul);
}

// ---------------------------------------------------------------------------
// v0.12.0: Books. Each entry can carry a book name (and Debtor/Cash type) so the entries copied from
// one paper book can be selected and totalled together. Boundaries are simply "where the name changes".
// ---------------------------------------------------------------------------
static const size_t kMaxBookNameLength = 30;

// A usable book name: 1..30 characters after trimming, no '|' (the .fbd field separator) and no
// line breaks. Returns the trimmed name, or empty when it is not usable.
inline std::wstring CleanBookName(const std::wstring& typed) {
    std::wstring t = TrimW(typed);
    if (t.empty() || t.size() > kMaxBookNameLength) return L"";
    for (wchar_t c : t)
        if (c == L'|' || c == L'\n' || c == L'\r' || c == L'\t') return L"";
    return t;
}

inline wchar_t CleanBookType(wchar_t t) { return (t == L'D' || t == L'C') ? t : (wchar_t)0; }

struct BookSummary {
    std::wstring name;
    wchar_t type = 0;      // L'D', L'C' or 0 (not set)
    int firstIndex = -1;   // index in the entries vector of the first row of this book
    int count = 0;
    double kgs = 0, amount = 0;
};

struct BooksResult {
    std::vector<BookSummary> books;  // in order of first appearance in the entries vector
    int unassignedCount = 0;         // entries with no book
    double unassignedKgs = 0;
    double unassignedAmount = 0;
};

inline BooksResult ComputeBookSummaries(const std::vector<Entry>& entries) {
    BooksResult r;
    for (size_t i = 0; i < entries.size(); i++) {
        const Entry& e = entries[i];
        if (e.book.empty()) { r.unassignedCount++; r.unassignedKgs += e.kgs; r.unassignedAmount += e.Total(); continue; }
        BookSummary* b = nullptr;
        for (auto& x : r.books) if (x.name == e.book) { b = &x; break; }
        if (!b) { r.books.push_back(BookSummary()); b = &r.books.back(); b->name = e.book; b->firstIndex = (int)i; }
        if (b->type == 0) b->type = e.bookType;
        b->count++;
        b->kgs += e.kgs;
        b->amount += e.Total();
    }
    return r;
}

// True when entry i is the first row of its book in the current row order (the row the grid draws a
// divider above and shows in bold).
inline bool IsBookStart(const std::vector<Entry>& entries, size_t i) {
    if (i >= entries.size() || entries[i].book.empty()) return false;
    return i == 0 || entries[i - 1].book != entries[i].book;
}

struct SelectionTotals { int count = 0; double kgs = 0, amount = 0; };

inline SelectionTotals ComputeSelectionTotals(const std::vector<Entry>& entries, const std::vector<int>& indices) {
    SelectionTotals t;
    for (int i : indices) {
        if (i < 0 || i >= (int)entries.size()) continue;
        t.count++;
        t.kgs += entries[i].kgs;
        t.amount += entries[i].Total();
    }
    return t;
}

// The separate amounts typed into the Debtor or Cash box, one per paper book, in order.
// v0.12.5: ';' is the ONLY thing that starts a new book. Everything between semicolons is one book's
// amount and may itself be a sum: "15470.2+22.4-133;26076.2+110" -> 2 amounts, and "2436.5+56+1900" ->
// 1 amount (a plain '+' or '-' is just arithmetic). Brackets group as before, and a ';' inside brackets
// does not split. Returns false (and an empty list) when the text is blank, any amount does not parse,
// or a piece between semicolons is empty ("100;", ";100", "1;;2").
inline bool SplitBookAmounts(const std::wstring& expr, std::vector<double>& out) {
    out.clear();
    std::wstring t = TrimW(expr);
    if (t.empty()) return false;
    std::wstring cur;
    std::vector<std::wstring> terms;
    int depth = 0;
    for (wchar_t c : t) {
        if (c == L'(') depth++;
        else if (c == L')' && depth > 0) depth--;
        if (c == L';' && depth == 0) { terms.push_back(cur); cur.clear(); }
        else cur.push_back(c);
    }
    terms.push_back(cur);
    for (auto& term : terms) {
        if (TrimW(term).empty()) { out.clear(); return false; }
        SumParseResult r = ParseSumExprStrict(term);
        if (!r.ok) { out.clear(); return false; }
        out.push_back(r.value);
    }
    return true;
}

// Per-book comparison for the Total Overview: the n-th Debtor book is checked against the n-th amount
// in the Debtor box, the n-th Cash book against the n-th amount in the Cash box. haveBookFigure is
// false when that box has no n-th amount (or the box can't be read) - then there is nothing to compare.
struct BookCheck {
    BookSummary book;
    bool haveBookFigure = false;
    double bookFigure = 0;
    double difference = 0; // entered - book figure
};

inline std::vector<BookCheck> ComputeBookChecks(const BooksResult& books, const std::wstring& debtorExpr, const std::wstring& cashExpr) {
    std::vector<double> debtor, cash;
    SplitBookAmounts(debtorExpr, debtor);
    SplitBookAmounts(cashExpr, cash);
    std::vector<BookCheck> out;
    size_t dn = 0, cn = 0;
    for (const auto& b : books.books) {
        BookCheck c;
        c.book = b;
        if (b.type == L'D' && dn < debtor.size()) { c.haveBookFigure = true; c.bookFigure = debtor[dn]; }
        else if (b.type == L'C' && cn < cash.size()) { c.haveBookFigure = true; c.bookFigure = cash[cn]; }
        if (b.type == L'D') dn++;
        else if (b.type == L'C') cn++;
        if (c.haveBookFigure) c.difference = b.amount - c.bookFigure;
        out.push_back(c);
    }
    return out;
}

// ---------------------------------------------------------------------------
// v0.11.0: Kgs can be typed as a sum ("24+24+24"). The entry stores the evaluated total in
// Entry::kgs (what every report uses) plus the text as typed in Entry::kgsExpr so editing can show it.
// ---------------------------------------------------------------------------
static const size_t kMaxKgsExprLength = 200;

// The text to keep in Entry::kgsExpr for what the user typed in the Kgs box: the trimmed text when it
// is a real sum or difference (an operator after the first character), otherwise empty - a plain
// number (or one with only a leading sign) has no expression worth remembering.
inline std::wstring KgsExprToStore(const std::wstring& typed) {
    std::wstring t = TrimW(typed);
    if (t.size() > kMaxKgsExprLength) return L"";
    for (size_t i = 1; i < t.size(); i++)
        if (t[i] == L'+' || t[i] == L'-' || t[i] == L'*') return t;
    return L"";
}

// What the Kgs box should contain when an entry is loaded for editing/duplicating.
// FormatKg is declared further down, so this takes the already-formatted total.
inline std::wstring KgsBoxText(const Entry& e, const std::wstring& formattedKgs) {
    return e.kgsExpr.empty() ? formattedKgs : e.kgsExpr;
}

// ---------------------------------------------------------------------------
// Report aggregation
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// v0.17.0: names that differ only in capitals, spaces or punctuation are ONE supplier / species in every
// report (Overview, Breakdown, By Species, drill-down, print, CSV). Typing and merging already worked that way
// (NameKey in NameMaster.h); the reports used to group by exact spelling, so "lyons" and "Lyons" showed as two
// fishermen. Nothing stored changes: each group is shown under its master-list spelling (J T Gray), else its
// most common spelling (ties: first seen).
// GroupKey must stay identical to NameKey (a unit test checks it) - it is repeated here because NameMaster.h
// includes this header, not the other way round.
// ---------------------------------------------------------------------------
inline std::wstring GroupKey(const std::wstring& s) {
    std::wstring k;
    for (wchar_t c : s)
        if (std::iswalnum((wint_t)c)) k += (wchar_t)std::towlower((wint_t)c);
    return k.empty() ? s : k; // a name with no letters or digits at all groups by its exact text
}

// v0.17.1: auto-complete that ignores spaces, capitals and punctuation, like the rest of name matching. Typing
// "jtm" finds "J T Gray"; "smlt" finds "S/Mlt". Returns the FIRST name (in the order given - the lists are
// sorted) whose key starts with the typed key and is longer than it, or "" if none. `consumed` is the position
// in that name just after the last typed letter/digit - the part from there on is the suggestion to highlight.
inline std::wstring FindNameByKeyPrefix(const std::vector<std::wstring>& names, const std::wstring& typed, size_t& consumed) {
    consumed = 0;
    std::wstring tk;
    for (wchar_t c : typed)
        if (std::iswalnum((wint_t)c)) tk += (wchar_t)std::towlower((wint_t)c);
    if (tk.empty()) return std::wstring();
    for (const auto& n : names) {
        size_t matched = 0, pos = 0;
        for (; pos < n.size() && matched < tk.size(); pos++) {
            if (!std::iswalnum((wint_t)n[pos])) continue;
            if ((wchar_t)std::towlower((wint_t)n[pos]) != tk[matched]) break;
            matched++;
        }
        if (matched != tk.size()) continue;
        if (GroupKey(n).size() <= tk.size()) continue; // nothing left to suggest
        consumed = pos;
        return n;
    }
    return std::wstring();
}

// The master-list spellings the reports prefer (set by the app whenever names.txt is loaded or saved; empty in
// tests unless a test sets them). A group whose key matches one of these is shown under that exact spelling.
inline std::vector<std::wstring>& PreferredSupplierSpellings() { static std::vector<std::wstring> v; return v; }
inline std::vector<std::wstring>& PreferredSpeciesSpellings() { static std::vector<std::wstring> v; return v; }

// The spelling each group is shown under: the master-list spelling if there is one, else the most common
// spelling (ties: the one seen first). group key -> spelling.
inline std::map<std::wstring, std::wstring> CanonicalSpellings(const std::vector<std::wstring>& names,
                                                               const std::vector<std::wstring>& preferred = {}) {
    std::map<std::wstring, std::vector<std::pair<std::wstring, int>>> seen; // key -> spellings in first-seen order
    for (const auto& n : names) {
        auto& v = seen[GroupKey(n)];
        bool found = false;
        for (auto& p : v) if (p.first == n) { p.second++; found = true; break; }
        if (!found) v.push_back({ n, 1 });
    }
    std::map<std::wstring, std::wstring> out;
    for (const auto& kv : seen) {
        const std::pair<std::wstring, int>* best = &kv.second[0];
        for (const auto& p : kv.second) if (p.second > best->second) best = &p;
        out[kv.first] = best->first;
    }
    for (const auto& p : preferred) {
        auto it = out.find(GroupKey(p));
        if (it != out.end()) it->second = p;
    }
    return out;
}

// A copy of the entries with every supplier and species replaced by its group's spelling. Totals are unchanged.
inline std::vector<Entry> WithCanonicalNames(const std::vector<Entry>& entries) {
    std::vector<std::wstring> sups, prods;
    sups.reserve(entries.size()); prods.reserve(entries.size());
    for (const auto& e : entries) { sups.push_back(e.supplier); prods.push_back(e.product); }
    const auto cs = CanonicalSpellings(sups, PreferredSupplierSpellings());
    const auto cp = CanonicalSpellings(prods, PreferredSpeciesSpellings());
    std::vector<Entry> out = entries;
    for (auto& e : out) { e.supplier = cs.at(GroupKey(e.supplier)); e.product = cp.at(GroupKey(e.product)); }
    return out;
}

// Supplier -> Species -> Price grouping, used by the on-screen Breakdown
// tab, the printed/PDF report, and the CSV export's Breakdown section.
inline std::vector<SupplierGroup> BuildBreakdownData(const std::vector<Entry>& rawEntries) {
    const std::vector<Entry> entries = WithCanonicalNames(rawEntries); // v0.17.0: lyons / Lyons are one group
    std::vector<SupplierGroup> result;

    std::vector<std::wstring> suppliers;
    for (auto& e : entries)
        if (std::find(suppliers.begin(), suppliers.end(), e.supplier) == suppliers.end())
            suppliers.push_back(e.supplier);
    std::sort(suppliers.begin(), suppliers.end());

    for (auto& sup : suppliers) {
        SupplierGroup sg;
        sg.supplier = sup;

        std::vector<std::wstring> products;
        for (auto& e : entries)
            if (e.supplier == sup && std::find(products.begin(), products.end(), e.product) == products.end())
                products.push_back(e.product);
        std::sort(products.begin(), products.end());

        for (auto& prod : products) {
            ProductGroup pg;
            pg.species = prod;

            std::vector<double> prices;
            std::map<double, double> kgsByPrice, amtByPrice;
            for (auto& e : entries) {
                if (e.supplier == sup && e.product == prod) {
                    if (kgsByPrice.find(e.price) == kgsByPrice.end()) {
                        kgsByPrice[e.price] = 0;
                        amtByPrice[e.price] = 0;
                        prices.push_back(e.price);
                    }
                    kgsByPrice[e.price] += e.kgs;
                    amtByPrice[e.price] += e.Total();
                }
            }
            std::sort(prices.begin(), prices.end());
            for (double p : prices) {
                pg.prices.push_back({ p, kgsByPrice[p], amtByPrice[p] });
                pg.totalKgs += kgsByPrice[p];
                pg.totalAmt += amtByPrice[p];
            }
            sg.products.push_back(pg);
            sg.totalKgs += pg.totalKgs;
            sg.totalAmt += pg.totalAmt;
        }
        result.push_back(sg);
    }
    return result;
}

// ---------------------------------------------------------------------------
// v0.12.6: Breakdown drill-down. Double-clicking a row on the Breakdown tab lists the entries behind
// it (like double-clicking a pivot cell in Excel). A Breakdown row is one of three kinds, and the list
// of entries shown is exactly the set of entries that row adds up, so the drill-down total matches it.
// ---------------------------------------------------------------------------
enum class BreakdownRowKind {
    Price,         // "Species  $price" line: this supplier's entries of that species at exactly that price
    SpeciesTotal,  // "Species Total" line: all of this supplier's entries of that species
    SupplierTotal  // "Supplier Total" line: all of this supplier's entries
};

struct BreakdownRowRef {
    BreakdownRowKind kind = BreakdownRowKind::Price;
    std::wstring supplier;
    std::wstring species; // empty for SupplierTotal
    double price = 0;     // only used by Price
};

// One reference per row of the Breakdown list, in the SAME order RefreshBreakdownList() inserts the rows:
// for each supplier, for each species: its price lines, then "<species> Total"; then "<supplier> Total".
inline std::vector<BreakdownRowRef> BuildBreakdownRowRefs(const std::vector<SupplierGroup>& data) {
    std::vector<BreakdownRowRef> refs;
    for (const auto& sg : data) {
        for (const auto& pg : sg.products) {
            for (const auto& pl : pg.prices) {
                BreakdownRowRef r;
                r.kind = BreakdownRowKind::Price;
                r.supplier = sg.supplier;
                r.species = pg.species;
                r.price = pl.price;
                refs.push_back(r);
            }
            BreakdownRowRef st;
            st.kind = BreakdownRowKind::SpeciesTotal;
            st.supplier = sg.supplier;
            st.species = pg.species;
            refs.push_back(st);
        }
        BreakdownRowRef sup;
        sup.kind = BreakdownRowKind::SupplierTotal;
        sup.supplier = sg.supplier;
        refs.push_back(sup);
    }
    return refs;
}

struct DrillDownResult {
    std::vector<size_t> indices; // into the entries vector, ordered by species then date (then entry order)
    double kgs = 0;
    double amt = 0;
};

// The entries a Breakdown row adds up. The price match is exact (==) on purpose: BuildBreakdownData groups
// price lines by the exact stored double, so the same test here picks exactly the entries in that line.
inline DrillDownResult ComputeDrillDown(const std::vector<Entry>& entries, const BreakdownRowRef& ref) {
    DrillDownResult r;
    for (size_t i = 0; i < entries.size(); i++) {
        const Entry& e = entries[i];
        if (GroupKey(e.supplier) != GroupKey(ref.supplier)) continue; // v0.17.0: same name ignoring capitals/spaces
        if (ref.kind != BreakdownRowKind::SupplierTotal && GroupKey(e.product) != GroupKey(ref.species)) continue;
        if (ref.kind == BreakdownRowKind::Price && e.price != ref.price) continue;
        r.indices.push_back(i);
    }
    std::stable_sort(r.indices.begin(), r.indices.end(), [&entries](size_t a, size_t b) {
        if (entries[a].product != entries[b].product) return entries[a].product < entries[b].product;
        return entries[a].date < entries[b].date; // ISO dates sort correctly as text
    });
    for (size_t i : r.indices) {
        r.kgs += entries[i].kgs;
        r.amt += entries[i].Total();
    }
    return r;
}

// v0.12.9: which column the drill-down list is sorted by (clicking a column header). Default keeps the
// order ComputeDrillDown returns (species, then date).
enum class DrillSortKey { Default, Supplier, Species, Date, Kgs, Price, Total };

// Re-orders `indices` (positions in `entries`, as returned by ComputeDrillDown) by one column. The sort is
// stable, so rows that tie keep the Default order (species, then date) - e.g. sorting by Price keeps each
// price's entries in date order. Only the order changes; the set of rows, and so the totals, do not.
inline void SortDrillDownIndices(const std::vector<Entry>& entries, std::vector<size_t>& indices,
                                 DrillSortKey key, bool ascending) {
    if (key == DrillSortKey::Default) return;
    auto less = [&entries, key](size_t a, size_t b) {
        const Entry& x = entries[a];
        const Entry& y = entries[b];
        switch (key) {
        case DrillSortKey::Supplier: return x.supplier < y.supplier;
        case DrillSortKey::Species:  return x.product < y.product;
        case DrillSortKey::Date:     return x.date < y.date;
        case DrillSortKey::Kgs:      return x.kgs < y.kgs;
        case DrillSortKey::Price:    return x.price < y.price;
        case DrillSortKey::Total:    return x.Total() < y.Total();
        case DrillSortKey::Default:  break;
        }
        return false;
    };
    if (ascending) std::stable_sort(indices.begin(), indices.end(), less);
    else std::stable_sort(indices.begin(), indices.end(), [&less](size_t a, size_t b) { return less(b, a); });
}

// Grouped Kgs/$ totals by an arbitrary key (Supplier for the Total Overview
// tab, Species for part of the By Species tab) - the pure computation
// behind PopulateGroupedTotalsList(), with all HWND/ListView rendering
// stripped out so it can be tested directly. This is exactly the
// computation behind the v0.9.1 "Total Overview showed Kgs under the
// Total ($) column" bug - the bug was in the caller's column definitions,
// not here, but this is the function a regression test needs to call.
struct GroupedTotal {
    std::wstring key;
    double kgs = 0;
    double amt = 0;
};
struct GroupedTotalsResult {
    std::vector<GroupedTotal> rows; // sorted by key
    double grandKgs = 0, grandAmt = 0;
};

inline GroupedTotalsResult ComputeGroupedTotals(const std::vector<Entry>& rawEntries, bool bySupplier) {
    const std::vector<Entry> entries = WithCanonicalNames(rawEntries); // v0.17.0
    GroupedTotalsResult result;
    std::vector<std::wstring> keys;
    std::map<std::wstring, double> kgsSum, amtSum;
    for (auto& e : entries) {
        const std::wstring& k = bySupplier ? e.supplier : e.product;
        if (kgsSum.find(k) == kgsSum.end()) {
            kgsSum[k] = 0;
            amtSum[k] = 0;
            keys.push_back(k);
        }
        kgsSum[k] += e.kgs;
        amtSum[k] += e.Total();
    }
    std::sort(keys.begin(), keys.end());

    for (auto& k : keys) {
        GroupedTotal row;
        row.key = k;
        row.kgs = kgsSum[k];
        row.amt = amtSum[k];
        result.rows.push_back(row);
        result.grandKgs += row.kgs;
        result.grandAmt += row.amt;
    }
    return result;
}

// Per-species Kgs/$ totals plus average/highest/lowest price seen - the
// pure computation behind RefreshBySpeciesList(), with rendering stripped
// out.
struct SpeciesStat {
    std::wstring species;
    double kgs = 0, amt = 0;
    double avgPrice = 0, maxPrice = 0, minPrice = 0;
    double wtdAvgPrice = 0; // v0.25.21: sale price weighted by kg (the simple mean above is kept as well)
};
struct SpeciesStatsResult {
    std::vector<SpeciesStat> rows; // sorted by species
    double grandKgs = 0, grandAmt = 0;
};

inline SpeciesStatsResult ComputeSpeciesStats(const std::vector<Entry>& rawEntries) {
    const std::vector<Entry> entries = WithCanonicalNames(rawEntries); // v0.17.0
    SpeciesStatsResult result;
    std::vector<std::wstring> keys;
    std::map<std::wstring, double> kgsSum, amtSum, priceSum, priceMax, priceMin, wDollars, wKgs;
    std::map<std::wstring, int> priceCount;
    for (auto& e : entries) {
        const std::wstring& k = e.product;
        if (kgsSum.find(k) == kgsSum.end()) {
            kgsSum[k] = 0;
            amtSum[k] = 0;
            priceSum[k] = 0;
            priceCount[k] = 0;
            priceMax[k] = 0;
            priceMin[k] = 0;
            wDollars[k] = 0;
            wKgs[k] = 0;
            keys.push_back(k);
        }
        const bool isFee = (e.lineType == LineType::Fee);
        // v0.25.21 (Jack): Kgs counts sale and distributed rows, not handling fees (a fee is a charge on kilos already
        // counted in the sale). Total ($) still counts every row so it agrees with the books.
        if (!isFee) kgsSum[k] += e.kgs;
        amtSum[k] += e.Total();
        // Price figures describe real sale prices only: a $0 (distributed) row and a handling fee are not sale prices.
        if (e.price > 0 && !isFee) {
            if (priceCount[k] == 0) { priceMax[k] = e.price; priceMin[k] = e.price; }
            priceSum[k] += e.price;
            priceCount[k]++;
            wDollars[k] += e.price * e.kgs;
            wKgs[k] += e.kgs;
            if (e.price > priceMax[k]) priceMax[k] = e.price;
            if (e.price < priceMin[k]) priceMin[k] = e.price;
        }
    }
    std::sort(keys.begin(), keys.end());

    for (auto& k : keys) {
        SpeciesStat row;
        row.species = k;
        row.kgs = kgsSum[k];
        row.amt = amtSum[k];
        row.avgPrice = priceCount[k] > 0 ? priceSum[k] / priceCount[k] : 0;
        row.maxPrice = priceMax[k];
        row.minPrice = priceMin[k];
        row.wtdAvgPrice = wKgs[k] > 0 ? wDollars[k] / wKgs[k] : 0;
        result.rows.push_back(row);
        result.grandKgs += row.kgs;
        result.grandAmt += row.amt;
    }
    return result;
}

// ---------------------------------------------------------------------------
// Outlier price detection (ROADMAP.md item 7)
//
// "Is this price a typo?" - checked against that species' OTHER entries on
// the same date (all suppliers pooled - see ROADMAP.md's discussion of
// why). Deliberately a same-day check only: no cross-day history, no
// dependency on item 5 (Price History) or the flat-file-vs-SQLite
// decision behind it.
// ---------------------------------------------------------------------------

// Every entry for `product` on `date`, excluding `excludeIndex` (pass -1 to
// exclude nothing) - so editing an existing entry compares it against the
// OTHER entries, never against its own old price.
inline std::vector<double> GatherOtherPricesForSpeciesOnDate(
        const std::vector<Entry>& entries, const std::wstring& product,
        const std::wstring& date, int excludeIndex) {
    std::vector<double> prices;
    for (size_t i = 0; i < entries.size(); i++) {
        if ((int)i == excludeIndex) continue;
        if (GroupKey(entries[i].product) == GroupKey(product) && entries[i].date == date)
            prices.push_back(entries[i].price);
    }
    return prices;
}

struct OutlierRange { double low = 0, high = 0; };

// Tukey's fences: sort the baseline prices, split into halves for Q1/Q3
// (median-of-halves method - for an odd count, the middle element is
// excluded from both halves), then flag anything outside
// [Q1 - 1.5*IQR, Q3 + 1.5*IQR]. Returns false (range left untouched) if
// there are fewer than kMinBaselineForOutlierCheck prices to work with -
// too few points for quartiles to mean anything, so no check is possible.
// static, not inline: this app's CMakeLists.txt build doesn't set
// /std:c++17 (only tests/run_tests.ps1's manual cl invocation does), and
// a plain namespace-scope "inline" variable is a C++17-only feature -
// static const has been valid since long before C++11 and needs nothing
// newer, with the same effect here (this header is only ever consumed
// as a value, never address-taken across translation units).
static const size_t kMinBaselineForOutlierCheck = 4;

// See the floor comment inside ComputeOutlierRange below for why this
// exists. 20% chosen with Jack 2026-09-22, after 5 identical $10 entries
// flagged a genuinely normal $12 sixth entry (IQR=0 without this floor).
static const double kOutlierFloorPercent = 0.20;

// v0.22.0: Tukey fence multiplier, set from Settings > Price-flag sensitivity (Relaxed / Normal / Strict).
// Normal (1.5) is the original behaviour and the default. Set once at startup and when Settings is saved.
enum class OutlierSensitivity { Relaxed = 0, Normal = 1, Strict = 2 };
inline double OutlierFenceForSensitivity(int s) { return s <= 0 ? 2.5 : (s == 1 ? 1.5 : 1.0); }
inline double g_outlierFence = 1.5;
inline int ClampOutlierSensitivity(int s) { return s < 0 ? 1 : (s > 2 ? 1 : s); } // unknown value = Normal
inline int ClampBackupMinutes(int m) { return m < 1 ? 1 : (m > 60 ? 60 : m); }
inline int ClampBackupKeep(int k) { return k < 10 ? 10 : (k > 500 ? 500 : k); }

inline bool ComputeOutlierRange(std::vector<double> prices, OutlierRange& outRange) {
    if (prices.size() < kMinBaselineForOutlierCheck) return false;
    std::sort(prices.begin(), prices.end());
    size_t n = prices.size();

    auto medianOfRange = [&](size_t lo, size_t hi) {
        size_t count = hi - lo; // half-open [lo, hi)
        if (count % 2 == 1) return prices[lo + count / 2];
        return (prices[lo + count / 2 - 1] + prices[lo + count / 2]) / 2.0;
    };

    size_t half = n / 2;
    double q1 = medianOfRange(0, half);
    double q3 = (n % 2 == 0) ? medianOfRange(half, n) : medianOfRange(half + 1, n);
    double iqr = q3 - q1;

    // Floor: a baseline with little or no price spread (e.g. several
    // identical entries - confirmed with Jack: five $10 entries in a row
    // gives IQR = 0, which without this floor makes the fence collapse to
    // exactly [$10, $10] and flags ANY deviation at all, even a cent) would
    // otherwise make Tukey's fence useless for a market where normal
    // day-to-day price movement exists. Floors the IQR used in the fence
    // at a percentage of the baseline's own median price, so a tight/
    // uniform baseline still allows reasonable movement instead of
    // demanding an exact match. 20% chosen with Jack 2026-09-22.
    double median = medianOfRange(0, n);
    double effectiveIqr = std::max(iqr, kOutlierFloorPercent * median);

    outRange.low = q1 - g_outlierFence * effectiveIqr;
    outRange.high = q3 + g_outlierFence * effectiveIqr;
    return true;
}

// Silently re-checks EVERY entry for `product` on `date`, not just one -
// each entry judged leave-one-out against the CURRENT full group (same
// method as a single check, just applied to the whole group at once).
// Call this after anything that changes which prices exist for a
// species/date - a commit (add/edit), a delete, or an undo-delete -
// since any of those can shift the baseline every sibling entry is
// judged against. A flag is therefore a live reflection of the current
// data, not a permanent record of a past decision: an entry manually
// cleared (or dismissed via ReviewOrEditEntry) can be silently
// re-flagged later if a subsequent change to a SIBLING entry makes it
// look unusual again - see the discussion around ROADMAP.md item 7 for
// why this is the intended behavior, not a bug.
inline void ReevaluateOutlierFlagsForSpeciesOnDate(std::vector<Entry>& entries,
        const std::wstring& product, const std::wstring& date) {
    for (size_t i = 0; i < entries.size(); i++) {
        if (GroupKey(entries[i].product) != GroupKey(product) || entries[i].date != date) continue;
        std::vector<double> baseline = GatherOtherPricesForSpeciesOnDate(entries, product, date, (int)i);
        OutlierRange range;
        entries[i].priceFlagged = ComputeOutlierRange(baseline, range) &&
                                   (entries[i].price < range.low || entries[i].price > range.high);
    }
}

// ---------------------------------------------------------------------------
// v0.9.62: sheet-wide outlier baseline (replaces the same-date grouping in
// the app; the date-scoped functions above are kept, unchanged and tested,
// but the app no longer calls them).
//
// Jack (2026-10-14): "one sheet is one balance session. That's why we have
// Finalize Day" - a sheet routinely holds more than one entry date (Monday
// and Tuesday balanced as one day; Saturday's entries balanced on the Monday
// with Saturday's date), so comparing only entries with an IDENTICAL date
// left real typos unflagged whenever a species had fewer than 4 other
// entries on the exact same date. The natural comparison group is the whole
// current sheet: every other entry for the same species, any date, any
// supplier. Everything else about the check (minimum of 4 other prices,
// Tukey fence, 20% floor, never blocks the entry) is unchanged.
// ---------------------------------------------------------------------------
// v0.25.39 (Jack, 2026-12-07): a mixed lot is priced by whatever was agreed for that load, so its prices are never
// "unusual". The app points this at its mixed-lot list at start-up; a name for which it returns true gets an empty
// baseline below, and an empty baseline never flags anything (every caller, including Reevaluate..., goes through here).
inline bool (*g_isOutlierExempt)(const std::wstring& product) = nullptr;

// v0.26.2: a Handling fee line (a charge per kg, not a sale price) and a Distributed line ($0) are never "unusual", and they
// must not count in the baseline the real sale lines are judged against. A $0 price is the same thing as Distributed.
inline bool IsPriceCheckExemptLine(const Entry& e) {
    return e.lineType == LineType::Fee || e.lineType == LineType::Distributed || e.price < 0.00005;
}

inline std::vector<double> GatherOtherPricesForSpecies(
        const std::vector<Entry>& entries, const std::wstring& product, int excludeIndex) {
    std::vector<double> prices;
    if (g_isOutlierExempt && g_isOutlierExempt(product)) return prices;
    for (size_t i = 0; i < entries.size(); i++) {
        if ((int)i == excludeIndex) continue;
        if (IsPriceCheckExemptLine(entries[i])) continue; // v0.26.2: fee and distributed lines are not sale prices
        if (GroupKey(entries[i].product) == GroupKey(product)) prices.push_back(entries[i].price);
    }
    return prices;
}

inline void ReevaluateOutlierFlagsForSpecies(std::vector<Entry>& entries, const std::wstring& product) {
    for (size_t i = 0; i < entries.size(); i++) {
        if (GroupKey(entries[i].product) != GroupKey(product)) continue;
        if (IsPriceCheckExemptLine(entries[i])) { entries[i].priceFlagged = false; continue; } // v0.26.2
        std::vector<double> baseline = GatherOtherPricesForSpecies(entries, product, (int)i);
        OutlierRange range;
        entries[i].priceFlagged = ComputeOutlierRange(baseline, range) &&
                                   (entries[i].price < range.low || entries[i].price > range.high);
    }
}

// v0.26.2: a sheet saved by an older version can carry the warning mark on fee / distributed lines. Called on load.
inline void ClearExemptLinePriceFlags(std::vector<Entry>& entries) {
    for (Entry& e : entries)
        if (e.priceFlagged && IsPriceCheckExemptLine(e)) e.priceFlagged = false;
}


// ---------------------------------------------------------------------------
// v0.9.63: mixed-date warning support. A sheet is normally one day (Finalize
// Day closes it), so adding an entry whose date isn't already on the sheet is
// unusual enough to confirm with the user (main.cpp's CommitEntryForm).
// `excludeIndex` leaves one row out (the row being edited), -1 excludes none.
// ---------------------------------------------------------------------------

// The distinct entry dates on the sheet (ISO strings), sorted ascending.
inline std::vector<std::wstring> DistinctSheetDates(const std::vector<Entry>& entries, int excludeIndex) {
    std::vector<std::wstring> dates;
    for (size_t i = 0; i < entries.size(); i++) {
        if ((int)i == excludeIndex) continue;
        dates.push_back(entries[i].date);
    }
    std::sort(dates.begin(), dates.end());
    dates.erase(std::unique(dates.begin(), dates.end()), dates.end());
    return dates;
}

// True when the sheet (ignoring excludeIndex) already has at least one entry
// AND none of them carries `date`. An empty sheet never counts - the first
// entry of a sheet can have any date.
inline bool IsNewDateOnSheet(const std::vector<Entry>& entries, const std::wstring& date, int excludeIndex) {
    std::vector<std::wstring> dates = DistinctSheetDates(entries, excludeIndex);
    if (dates.empty()) return false;
    return !std::binary_search(dates.begin(), dates.end(), date);
}


//
// Takes the FULL, ALREADY-DECODED file content as a single wstring (the
// Win32-specific "open the file, read the bytes, convert from UTF-8" step
// stays in main.cpp's LoadFromFile, since that's a genuine platform
// boundary - everything from "split into lines" onward, which is where
// every serious bug in this app has lived, is here and fully testable.
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// v0.25.16: line types (Sale / Handling fee / Distributed) - pure logic, tested in tests/test_line_type.cpp.
// ---------------------------------------------------------------------------
inline wchar_t LineTypeToCode(LineType t) {
    switch (t) {
        case LineType::Sale: return L'S';
        case LineType::Fee: return L'F';
        case LineType::Distributed: return L'D';
        default: return L'?';
    }
}
inline LineType LineTypeFromCode(wchar_t c) {
    switch (c) {
        case L'S': return LineType::Sale;
        case L'F': return LineType::Fee;
        case L'D': return LineType::Distributed;
        default: return LineType::Unset;
    }
}
// Text for a list column / tooltip. Unset reads as empty so existing screens look the same until a row is classified.
inline const wchar_t* LineTypeLabel(LineType t) {
    switch (t) {
        case LineType::Sale: return L"Sale";
        case LineType::Fee: return L"Handling fee";
        case LineType::Distributed: return L"Distributed ($0)";
        default: return L"";
    }
}
// The type an entry has after its price is committed (new or edited): price 0 is Distributed automatically; a row
// that was Distributed and now has a price goes back to unclassified; anything else keeps what it had.
inline LineType LineTypeAfterPriceCommit(LineType current, double price) {
    if (price < 0.00005) return LineType::Distributed;
    if (current == LineType::Distributed) return LineType::Unset;
    return current;
}

// Holder suppliers: suppliers whose rows are reviewed at Finalize because they carry both real sales and handling fees
// (Jack's "Inlet Co"). The setting is one text value, names separated by semicolons.
inline std::vector<std::wstring> ParseHolderSuppliers(const std::wstring& text) {
    std::vector<std::wstring> out;
    std::wstring cur;
    auto flush = [&]() {
        size_t b = 0, e = cur.size();
        while (b < e && iswspace((wint_t)cur[b])) b++;
        while (e > b && iswspace((wint_t)cur[e - 1])) e--;
        if (e > b) out.push_back(cur.substr(b, e - b));
        cur.clear();
    };
    for (wchar_t c : text) {
        if (c == L';' || c == L'\n' || c == L'\r') flush();
        else cur.push_back(c);
    }
    flush();
    return out;
}
inline std::wstring JoinHolderSuppliers(const std::vector<std::wstring>& v) {
    std::wstring s;
    for (const auto& n : v) { if (!s.empty()) s += L"; "; s += n; }
    return s;
}
// A holder-suppliers value as stored in settings.txt: one line (line breaks become semicolons), names trimmed, empty
// names dropped, at most 20 names and 255 characters each. An empty result means "none".
inline std::wstring CleanHolderSuppliersText(const std::wstring& text) {
    std::vector<std::wstring> v = ParseHolderSuppliers(text);
    std::vector<std::wstring> out;
    for (auto& n : v) {
        if (n.size() > 255) n.resize(255); // same bound as a supplier name everywhere else
        if (out.size() < 20) out.push_back(n);
    }
    return JoinHolderSuppliers(out);
}
inline bool IsHolderSupplier(const std::wstring& supplier, const std::vector<std::wstring>& holders) {
    const std::wstring k = GroupKey(supplier);
    for (const auto& h : holders) if (GroupKey(h) == k) return true;
    return false;
}

// Rows to review at Finalize: unclassified, price above 0, supplier is a holder supplier. (Rows already marked by the
// right-click, and $0 rows, need no review.)
inline std::vector<size_t> HolderRowsToReview(const std::vector<Entry>& entries, const std::vector<std::wstring>& holders) {
    std::vector<size_t> out;
    for (size_t i = 0; i < entries.size(); i++) {
        const Entry& e = entries[i];
        if (e.lineType == LineType::Unset && e.price >= 0.00005 && IsHolderSupplier(e.supplier, holders)) out.push_back(i);
    }
    return out;
}

// Which of those rows look like handling fees, so the review can pre-tick them: the row's kg equals the kg of one $0 row,
// or the total kg of all $0 rows of one supplier, or the total kg of all $0 rows on the sheet. Only a suggestion - the
// operator confirms every row. Compared in tenths of a kg (kgs has one decimal place).
inline std::vector<size_t> SuggestFeeRows(const std::vector<Entry>& entries, const std::vector<std::wstring>& holders) {
    auto tenths = [](double kg) { return (long long)std::llround(kg * 10.0); };
    std::set<long long> candidates;
    std::map<std::wstring, long long> perSupplier;
    long long all = 0;
    for (const Entry& e : entries) {
        if (e.price >= 0.00005) continue;
        const long long t = tenths(e.kgs);
        if (t <= 0) continue;
        candidates.insert(t);
        perSupplier[GroupKey(e.supplier)] += t;
        all += t;
    }
    for (const auto& kv : perSupplier) candidates.insert(kv.second);
    if (all > 0) candidates.insert(all);
    std::vector<size_t> out;
    for (size_t i : HolderRowsToReview(entries, holders)) {
        const long long t = tenths(entries[i].kgs);
        if (t > 0 && candidates.count(t)) out.push_back(i);
    }
    return out;
}

// Applies line types when a day is finalized. `reviewedFee` is the set of reviewed holder rows the operator ticked as
// handling fees, or nullptr when no review was done. With a review, every reviewed holder row becomes Fee (ticked) or
// Sale (not ticked). Then every still-unclassified row: price 0 -> Distributed; a non-holder supplier -> Sale; a holder
// row that was never reviewed stays Unset (reported to the caller, never guessed). Returns the number left Unset.
inline int ApplyFinalizeLineTypes(std::vector<Entry>& entries, const std::vector<std::wstring>& holders,
                                  const std::set<size_t>* reviewedFee) {
    if (reviewedFee) {
        for (size_t i : HolderRowsToReview(entries, holders))
            entries[i].lineType = reviewedFee->count(i) ? LineType::Fee : LineType::Sale;
    }
    int left = 0;
    for (Entry& e : entries) {
        if (e.lineType != LineType::Unset) continue;
        if (e.price < 0.00005) e.lineType = LineType::Distributed;
        else if (!IsHolderSupplier(e.supplier, holders)) e.lineType = LineType::Sale;
        else left++;
    }
    // v0.26.2: fee and distributed lines carry no price warning, and no longer count in their species' baseline.
    for (const Entry& e : entries)
        if (e.lineType == LineType::Fee || e.lineType == LineType::Distributed) ReevaluateOutlierFlagsForSpecies(entries, e.product);
    return left;
}

// Phase 1 completeness follow-up (2026-09-30, v0.9.50): structured parse
// diagnostics, requested so a rejected file can show the user something more
// useful than one generic "could not open" message. Each value names a
// distinct class of structural/content problem ParseFbdContent can reject
// on; FbdLoadResult::errorCode/errorLine/errorMessage below are only
// meaningful when ok is false. This intentionally does NOT distinguish
// every one of the read-side codes (file-not-found, access failure, short
// read, etc.) - those apply to the actual file read in main.cpp's
// ReadAllBytes/LoadFromFile, before content ever reaches this function; see
// ReadBytesError in main.cpp for that half of the diagnostic surface.
enum class FbdErrorCode {
    None = 0,               // ok == true; not a real error
    NotARecognizedFile,     // no DEBTOR=/CASH=/BEGIN/END/DRAFT_*/etc. marker at all
    MissingBegin,           // no BEGIN anywhere in the document
    MissingEnd,             // BEGIN present but no matching END
    DuplicateOrMisorderedMarker, // 2nd BEGIN, 2nd/unmatched END, or END before BEGIN
    DuplicateSingletonMetadata,  // 2nd DEBTOR= or 2nd CASH= line
    UnexpectedContentOutsideDataSection, // stray non-empty line before BEGIN/after END
    LineTooLong,            // a single decoded line exceeds kMaxLineLength
    FieldTooLong,           // a single KEY=/row field exceeds its documented limit
    RecordLimitExceeded,    // more than kMaxEntryRecords data rows
    MalformedEntryRow,      // wrong field count / unparseable shape
    InvalidNumericField,    // Kgs/Price not a finite, non-negative number
    EmptyRequiredField,     // empty Supplier or Species on a data row
};

// Phase 1 completeness follow-up (2026-09-30, v0.9.50): generous, documented
// bounds - far above any realistic business usage - that exist purely to
// stop a pathological or maliciously-crafted file from causing an
// unbounded allocation, a multi-gigabyte in-memory document, or a
// multi-million-row report/print/CSV pass. None of these are expected to
// ever be hit in real use; hitting one always means either a corrupted file
// or something that was never a genuine Fish Balance document. Interactive
// entry (CommitEntryForm et al. in main.cpp) enforces the same limits so a
// value the UI would reject can never be smuggled in via a hand-edited or
// otherwise-crafted file, and vice versa.
static const size_t kMaxEntryRecords = 100000;
static const size_t kMaxLineLength = 65536;
static const size_t kMaxSupplierSpeciesLength = 255;
static const size_t kMaxNotesLength = 4096;
static const size_t kMaxDebtorCashExprLength = 4096;
static const size_t kMaxDraftKgsPriceTextLength = 256;
static const size_t kMaxSourceFileLength = 32767;

struct FbdLoadResult {
    bool ok = false;              // false => reject the whole document; caller must not
                                   // touch any live state (see LoadFromFile in main.cpp)
    FbdErrorCode errorCode = FbdErrorCode::None; // meaningful only when ok == false
    int errorLine = 0;            // 1-based source line number, or 0 when not applicable
    std::wstring errorMessage;    // short, safe, human-readable reason - never echoes a
                                   // full field value verbatim, so a giant or sensitive
                                   // field can't end up rendered straight into a dialog
    std::vector<Entry> entries;
    std::wstring debtor;
    std::wstring cash;
    int skippedLines = 0;
    // In-progress "Add Entry" form draft (typed but not yet committed with
    // the Add Entry button) - persisted so a crash or power loss doesn't
    // lose it, the same way a graceful close never did. Empty strings mean
    // no draft was pending. draftDate is only ever set to a genuinely valid
    // ISO date (or left empty) - see ParseFbdContent.
    std::wstring draftSupplier, draftSpecies, draftKgs, draftPrice, draftNotes, draftDate;
    // v0.12.0: the book new entries are going into (set with Start Book, even before any entry exists)
    std::wstring draftBook;
    wchar_t draftBookType = 0;
    // Set only for a file that's been through Finalize Day (ROADMAP.md item
    // 3) and written into the history\ folder - a genuinely valid ISO date
    // (same validation as draftDate) recording which business day this
    // snapshot was locked in as, or empty for an ordinary (unlocked)
    // working file. main.cpp uses this to lock the entry form/Debtor/Cash
    // and relabel the Finalize button when such a file is loaded.
    std::wstring finalizedDate;
    // Phase 1 / F1 audit remediation (2026-09-30, narrowed on later review):
    // the full path of whichever named file (g_currentFile) was open in
    // main.cpp at the moment this content was written - empty if no named
    // file was open (an unsaved sheet). In practice only ever written into
    // autosave.fbd (see BuildFbdText here and SaveToFile in main.cpp) -
    // deliberately NOT written into named-file saves, history\ snapshots, or
    // backups\, since those routinely leave the machine (emailed, backed
    // up, opened elsewhere) and nothing ever reads this marker back out of
    // them anyway; embedding the original machine's absolute path/username
    // in every persisted file for no benefit was an oversight in the first
    // version of this fix. Used only at startup: main.cpp checks whether a
    // recovered autosave.fbd's own marker actually corresponds to
    // settings.txt's remembered last-opened file before silently
    // re-associating the two - see hasSourceFile below and the startup
    // logic in wWinMain. A file this field is parsed from that isn't
    // actually autosave.fbd (e.g. a named file, or one hand-edited to add
    // this line) is parsed the same way, but nothing currently reads the
    // result for any file other than the one just-loaded autosave.
    std::wstring sourceFile;
    // False for a file written before this field existed (or any file with
    // no SOURCE_FILE= line at all, e.g. hand-edited) - distinguishes "no
    // named file was open" (sourceFile empty, hasSourceFile true) from
    // "this save predates identity tracking, don't trust any comparison
    // against it" (hasSourceFile false).
    bool hasSourceFile = false;
};

inline FbdLoadResult ParseFbdContent(const std::wstring& all) {
    FbdLoadResult result;

    // reject() sets the structured diagnostic fields and returns the
    // still-not-ok result - every rejection path below goes through this
    // instead of a bare `return result;`, so every way this function can
    // fail carries a specific code, an optional 1-based line number (0 when
    // not applicable, e.g. a document-level check after the loop), and a
    // short human-readable reason. Never echoes a full field's content
    // verbatim (a Supplier/Notes/Debtor value could be long, or a hand-typed
    // line could contain something the user wouldn't want redisplayed) -
    // messages name the problem and its location, not the offending text.
    auto reject = [&](FbdErrorCode code, int line, const std::wstring& msg) -> FbdLoadResult {
        result.errorCode = code;
        result.errorLine = line;
        result.errorMessage = msg;
        return result;
    };

    std::vector<std::wstring> lines;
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

    std::vector<Entry> newEntries;
    std::wstring debtor, cash;
    std::wstring draftSupplier, draftSpecies, draftKgs, draftPrice, draftNotes, draftDate;
    std::wstring draftBook;
    wchar_t draftBookType = 0;
    std::wstring finalizedDate;
    std::wstring sourceFile;
    bool hasSourceFile = false;
    bool inData = false;
    bool sawRecognizedMarker = false; // any of DEBTOR=/CASH=/BEGIN/END/DRAFT_* actually seen
    bool sawBegin = false, sawEnd = false;
    bool sawDebtorLine = false, sawCashLine = false;
    int beginCount = 0, endCount = 0;
    int skippedLines = 0;
    int lineNo = 0;

    // Phase 1 / F3+F2 audit remediation (2026-09-30): the structural markers
    // below (BEGIN/END, DEBTOR=, CASH=) used to be tracked only loosely -
    // multiple BEGIN/END pairs, an END with no matching BEGIN, and duplicate
    // DEBTOR=/CASH= lines were all silently tolerated (the last one seen
    // simply won), rather than being treated as signs of a corrupted or
    // hand-edited file. Reject the whole document outright instead - a
    // reconciliation/loading feature must fail closed on a structurally
    // ambiguous file rather than guess which of two conflicting values to
    // trust.
    for (auto& line : lines) {
        lineNo++;

        // Phase 1 completeness follow-up (2026-09-30, v0.9.50): bound each
        // decoded line's length before doing anything else with it - applies
        // uniformly to every kind of line (a marker, a data row, or stray
        // content), so a single absurdly long line can't reach any of the
        // field-specific parsing below at all.
        if (line.size() > kMaxLineLength) {
            return reject(FbdErrorCode::LineTooLong, lineNo,
                L"a line is too long (over " + std::to_wstring(kMaxLineLength) + L" characters)");
        }

        if (line.rfind(L"DEBTOR=", 0) == 0) {
            if (sawDebtorLine) return reject(FbdErrorCode::DuplicateSingletonMetadata, lineNo, L"duplicate DEBTOR= line");
            sawDebtorLine = true;
            debtor = line.substr(7);
            if (debtor.size() > kMaxDebtorCashExprLength) {
                return reject(FbdErrorCode::FieldTooLong, lineNo,
                    L"DEBTOR= value is too long (over " + std::to_wstring(kMaxDebtorCashExprLength) + L" characters)");
            }
            sawRecognizedMarker = true;
        } else if (line.rfind(L"CASH=", 0) == 0) {
            if (sawCashLine) return reject(FbdErrorCode::DuplicateSingletonMetadata, lineNo, L"duplicate CASH= line");
            sawCashLine = true;
            cash = line.substr(5);
            if (cash.size() > kMaxDebtorCashExprLength) {
                return reject(FbdErrorCode::FieldTooLong, lineNo,
                    L"CASH= value is too long (over " + std::to_wstring(kMaxDebtorCashExprLength) + L" characters)");
            }
            sawRecognizedMarker = true;
        } else if (line.rfind(L"DRAFT_SUPPLIER=", 0) == 0) {
            draftSupplier = line.substr(15);
            if (draftSupplier.size() > kMaxSupplierSpeciesLength) {
                return reject(FbdErrorCode::FieldTooLong, lineNo, L"DRAFT_SUPPLIER= value is too long");
            }
            sawRecognizedMarker = true;
        } else if (line.rfind(L"DRAFT_SPECIES=", 0) == 0) {
            draftSpecies = line.substr(14);
            if (draftSpecies.size() > kMaxSupplierSpeciesLength) {
                return reject(FbdErrorCode::FieldTooLong, lineNo, L"DRAFT_SPECIES= value is too long");
            }
            sawRecognizedMarker = true;
        } else if (line.rfind(L"DRAFT_KGS=", 0) == 0) {
            draftKgs = line.substr(10);
            if (draftKgs.size() > kMaxDraftKgsPriceTextLength) {
                return reject(FbdErrorCode::FieldTooLong, lineNo, L"DRAFT_KGS= value is too long");
            }
            sawRecognizedMarker = true;
        } else if (line.rfind(L"DRAFT_PRICE=", 0) == 0) {
            draftPrice = line.substr(12);
            if (draftPrice.size() > kMaxDraftKgsPriceTextLength) {
                return reject(FbdErrorCode::FieldTooLong, lineNo, L"DRAFT_PRICE= value is too long");
            }
            sawRecognizedMarker = true;
        } else if (line.rfind(L"DRAFT_NOTES=", 0) == 0) {
            draftNotes = line.substr(12);
            if (draftNotes.size() > kMaxNotesLength) {
                return reject(FbdErrorCode::FieldTooLong, lineNo, L"DRAFT_NOTES= value is too long");
            }
            sawRecognizedMarker = true;
        } else if (line.rfind(L"DRAFT_DATE=", 0) == 0) {
            // Only accepted if it's a genuinely valid ISO date - a
            // corrupted/malformed value is dropped rather than being
            // passed through to whatever tries to parse it later (the
            // DateTimePicker default of "today" is a safe fallback).
            std::wstring candidate = line.substr(11);
            SimpleDate d;
            if (ParseISODate(candidate, d)) draftDate = candidate;
            sawRecognizedMarker = true;
        } else if (line.rfind(L"DRAFT_BOOK=", 0) == 0) {
            // v0.12.0: "DRAFT_BOOK=<name>|<D or C>". Anything unusable is ignored, never an error.
            std::wstring v = line.substr(11);
            size_t bar = v.rfind(L'|');
            if (bar != std::wstring::npos && bar + 2 == v.size()) {
                std::wstring nm = CleanBookName(v.substr(0, bar));
                if (!nm.empty()) { draftBook = nm; draftBookType = CleanBookType(v[bar + 1]); }
            }
            sawRecognizedMarker = true;
        } else if (line.rfind(L"SOURCE_FILE=", 0) == 0) {
            // Phase 1 / F1: identity marker, not a financial figure - unlike
            // DEBTOR=/CASH= a duplicate here isn't treated as corruption,
            // the last one seen simply wins (matches how every other single-
            // value marker except DEBTOR=/CASH= already behaves).
            sourceFile = line.substr(12);
            if (sourceFile.size() > kMaxSourceFileLength) {
                return reject(FbdErrorCode::FieldTooLong, lineNo, L"SOURCE_FILE= value is too long");
            }
            hasSourceFile = true;
            sawRecognizedMarker = true;
        } else if (line.rfind(L"FINALIZED=", 0) == 0) {
            // Same validation approach as DRAFT_DATE just above - a
            // corrupted/hand-edited value is dropped rather than treating
            // the file as locked based on garbage.
            std::wstring candidate = line.substr(10);
            SimpleDate d;
            if (ParseISODate(candidate, d)) finalizedDate = candidate;
            sawRecognizedMarker = true;
        } else if (line == L"BEGIN") {
            beginCount++;
            if (beginCount > 1) {
                return reject(FbdErrorCode::DuplicateOrMisorderedMarker, lineNo, L"a second BEGIN was found");
            }
            inData = true;
            sawRecognizedMarker = true;
            sawBegin = true;
        } else if (line == L"END") {
            endCount++;
            if (endCount > 1) {
                return reject(FbdErrorCode::DuplicateOrMisorderedMarker, lineNo, L"a second END was found");
            }
            if (beginCount == 0) {
                return reject(FbdErrorCode::DuplicateOrMisorderedMarker, lineNo, L"END appeared before any BEGIN");
            }
            inData = false;
            sawRecognizedMarker = true;
            sawEnd = true;
        } else if (inData && !line.empty()) {
            std::vector<std::wstring> parts;
            std::wstring c2;
            for (wchar_t ch : line) {
                if (ch == L'|') { parts.push_back(c2); c2.clear(); }
                else c2.push_back(ch);
            }
            parts.push_back(c2);

            // Phase 1 completeness follow-up (2026-09-30, v0.9.50): field
            // count is checked FIRST, before touching parts[2]/parts[3] at
            // all - keeps "wrong shape" (MalformedEntryRow) and "right shape
            // but a bad number" (InvalidNumericField) as distinct, correctly
            // attributed diagnostics instead of a fixed size>=4 heuristic
            // that could misclassify a wrong-count-and-bad-number row.
            if (parts.size() != 4 && parts.size() != 6 && parts.size() != 7 && parts.size() != 8 && parts.size() != 10 && parts.size() != 11) {
                // Wrong field count (e.g. an embedded '|' from before that
                // character was blocked at entry time) - can't be safely
                // reconstructed, and (Phase 1 / F3+F2) is no longer silently
                // dropped - it invalidates the whole load so the caller can
                // tell the user plainly rather than showing a sheet that's
                // quietly missing data.
                return reject(FbdErrorCode::MalformedEntryRow, lineNo, L"row does not have a supported field count");
            }

            double kgs = 0, price = 0;
            // Phase 2 / F15 (2026-10-02): the same ValidateWeightKg/
            // ValidatePriceDollars ceilings CommitEntryForm (main.cpp)
            // applies at entry time are now applied here too, so a
            // hand-edited or otherwise-tampered file can't smuggle in a
            // value the UI would have refused outright.
            bool numbersOk = ParseDoubleW(parts[2], kgs) && ValidateWeightKg(kgs).ok &&
                              ParseDoubleW(parts[3], price) && ValidatePriceDollars(price).ok;
            if (!numbersOk) {
                // A Kgs/Price value that isn't a valid finite number within
                // the supported range - same "can't be safely reconstructed"
                // reasoning.
                return reject(FbdErrorCode::InvalidNumericField, lineNo, L"row has an invalid, negative, or out-of-range Kgs/Price value, or a Kgs value with more than one decimal place");
            }

            Entry e;
            e.supplier = TrimW(parts[0]);
            e.product = TrimW(parts[1]);
            e.kgs = kgs;
            e.price = price;
            if (parts.size() >= 6) {
                e.date = parts[4];
                e.notes = parts[5];
            }
            if (parts.size() >= 7) {
                e.priceFlagged = (parts[6] == L"1");
            }
            if (parts.size() >= 8 && !parts[7].empty()) {
                // v0.11.0: the Kgs text as typed (e.g. "24+24+24"). Only trusted when it still
                // evaluates to the stored total; anything else (hand-edited, damaged, too long) is
                // dropped and the entry just keeps its numeric Kgs - never a reason to refuse the file.
                SumParseResult sr = ParseSumExprStrict(parts[7], true);
                if (parts[7].size() <= kMaxKgsExprLength && sr.ok && std::abs(sr.value - kgs) < 0.0005)
                    e.kgsExpr = KgsExprToStore(parts[7]);
            }
            if (parts.size() == 10 || parts.size() == 11) {
                // v0.12.0: book name + type. A name that isn't usable is dropped (entry stays
                // unassigned) rather than refusing the file - it is only a label.
                e.book = CleanBookName(parts[8]);
                if (!e.book.empty() && parts[9].size() == 1) e.bookType = CleanBookType(parts[9][0]);
            }
            if (parts.size() == 11 && parts[10].size() == 1) {
                // v0.25.16: line type code (S sale, F fee, D distributed). An unknown code is dropped (the entry
                // stays unclassified) rather than refusing the file - like the book label, it is only a label.
                e.lineType = LineTypeFromCode(parts[10][0]);
            }
            // parts.size() == 4 means a file saved before dates/notes
            // existed; parts.size() == 6 means a file saved before the
            // outlier-flag field existed (ROADMAP.md item 7) - in both
            // cases the missing field(s) just default (empty / false),
            // handled gracefully everywhere they're displayed.
            if (e.supplier.empty() || e.product.empty()) {
                // A row with no Supplier or Species can't have come from
                // the app's own entry form (that's rejected at entry
                // time) - only from a hand-edited or corrupted file.
                // Phase 1 / F3+F2: previously this incremented
                // skippedLines and silently continued, committing a
                // partial document once the loop finished. Reject the
                // WHOLE document instead - the caller must not build a
                // sheet that's missing rows the user never asked to drop.
                return reject(FbdErrorCode::EmptyRequiredField, lineNo, L"row has an empty Supplier or Species");
            }
            if (e.supplier.size() > kMaxSupplierSpeciesLength || e.product.size() > kMaxSupplierSpeciesLength) {
                return reject(FbdErrorCode::FieldTooLong, lineNo, L"row's Supplier or Species is too long");
            }
            if (e.notes.size() > kMaxNotesLength) {
                return reject(FbdErrorCode::FieldTooLong, lineNo, L"row's Notes is too long");
            }
            if (newEntries.size() >= kMaxEntryRecords) {
                return reject(FbdErrorCode::RecordLimitExceeded, lineNo,
                    L"more than " + std::to_wstring(kMaxEntryRecords) + L" entry rows");
            }
            newEntries.push_back(e);
        } else if (!line.empty()) {
            // F2 follow-up (post-review, 2026-09-30): a non-empty line that
            // isn't one of the recognized KEY= markers, isn't BEGIN/END, and
            // appears OUTSIDE the data section (before the first BEGIN,
            // after END, or anywhere once inData is false) used to simply
            // match no branch above and fall through silently - "entry
            // before BEGIN", "entry after END", and unrecognized stray
            // content were all tolerated exactly like the bare-END-as-no-op
            // gap F2 already closed above. Reject the whole document
            // instead, consistent with treating this kind of structural
            // ambiguity as a sign of a corrupted or hand-edited file. A
            // genuinely blank line outside the data section is still
            // harmless and ignored (matches the !line.empty() guard already
            // used for rows inside BEGIN/END).
            return reject(FbdErrorCode::UnexpectedContentOutsideDataSection, lineNo,
                L"unrecognised content outside the BEGIN/END data section");
        }
    }

    // Phase 1 completeness follow-up (2026-09-30, v0.9.50): a legitimate
    // .fbd document now ALWAYS has exactly one BEGIN and one matching END,
    // even an entirely empty sheet (DEBTOR=/CASH= with nothing else still
    // needs its own empty BEGIN...END pair) - a Debtor/Cash-only document
    // with no data-section markers at all is no longer accepted as a
    // legitimate historical format. This was tightened on further review:
    // the actual historical-compatibility requirement is about entry-ROW
    // shape (4/6/7-field rows, handled above), never about omitting the
    // structural section entirely - nothing in this app's own history ever
    // wrote a file with DEBTOR=/CASH= but no BEGIN/END at all, since every
    // save path (BuildFbdText, formerly BuildFbdSaveContent in main.cpp) has always written both,
    // even for a blank sheet. sawRecognizedMarker is checked first so a
    // totally unrelated text file gets the more accurate "not a Fish
    // Balance file" reason rather than "missing BEGIN".
    if (!sawRecognizedMarker) return reject(FbdErrorCode::NotARecognizedFile, 0, L"not a Fish Balance (.fbd) file");
    if (!sawBegin) return reject(FbdErrorCode::MissingBegin, 0, L"no BEGIN marker found");
    if (!sawEnd) return reject(FbdErrorCode::MissingEnd, 0, L"BEGIN was never matched by an END");

    result.ok = true;
    result.entries = std::move(newEntries);
    result.debtor = debtor;
    result.cash = cash;
    result.draftSupplier = draftSupplier;
    result.draftSpecies = draftSpecies;
    result.draftKgs = draftKgs;
    result.draftPrice = draftPrice;
    result.draftNotes = draftNotes;
    result.draftDate = draftDate;
    result.draftBook = draftBook;
    result.draftBookType = draftBookType;
    result.finalizedDate = finalizedDate;
    result.sourceFile = sourceFile;
    result.hasSourceFile = hasSourceFile;
    result.skippedLines = skippedLines;
    return result;
}

// ---------------------------------------------------------------------------
// Building .fbd content (v0.10.12, main.cpp split stage 7a)
//
// The mirror image of ParseFbdContent: everything a save writes, as plain data,
// and a pure function that turns it into the file text. Until v0.10.12 this was
// BuildFbdSaveContent() in main.cpp, which read the text boxes directly while
// building the string - so the file format could only be tested by running the
// GUI. main.cpp now only GATHERS this struct from the controls; the text itself
// is built (and unit-tested, including a round trip through ParseFbdContent) here.
// Output is byte-for-byte what the old inline code produced.
// ---------------------------------------------------------------------------
struct FbdSaveState {
    std::wstring debtor, cash;            // the raw text typed into the Debtor/Cash boxes
    bool includeSourceFile = false;       // true only for the autosave.fbd write
    std::wstring sourceFile;              // g_currentFile (written only when includeSourceFile)
    std::wstring finalizedDate;           // empty for an ordinary working file
    std::wstring draftSupplier, draftSpecies, draftKgs, draftPrice, draftNotes; // Add Entry form
    bool hasDraftDate = false;            // false only if the date picker doesn't exist
    std::wstring draftDate;               // ISO date from the date picker (when hasDraftDate)
    std::wstring draftBook;               // v0.12.0: book new entries go into (empty = none)
    wchar_t draftBookType = 0;
    std::vector<Entry> entries;
};

// Returns the .fbd document as UTF-16 text with "\n" line endings; the caller
// converts to UTF-8 for the file (WToUtf8 in the Win32 data layer).
inline std::wstring BuildFbdText(const FbdSaveState& s) {
    std::wstring out;
    auto writeLine = [&](const std::wstring& line) { out += line; out += L"\n"; };
    writeLine(L"DEBTOR=" + s.debtor);
    writeLine(L"CASH=" + s.cash);
    if (s.includeSourceFile) writeLine(L"SOURCE_FILE=" + s.sourceFile);
    if (!s.finalizedDate.empty()) writeLine(L"FINALIZED=" + s.finalizedDate);
    writeLine(L"DRAFT_SUPPLIER=" + s.draftSupplier);
    writeLine(L"DRAFT_SPECIES=" + s.draftSpecies);
    writeLine(L"DRAFT_KGS=" + s.draftKgs);
    writeLine(L"DRAFT_PRICE=" + s.draftPrice);
    writeLine(L"DRAFT_NOTES=" + s.draftNotes);
    if (s.hasDraftDate) writeLine(L"DRAFT_DATE=" + s.draftDate);
    if (!s.draftBook.empty() && CleanBookType(s.draftBookType) != 0)
        writeLine(L"DRAFT_BOOK=" + s.draftBook + L"|" + std::wstring(1, s.draftBookType));
    writeLine(L"BEGIN");
    for (const auto& e : s.entries) {
        writeLine(e.supplier + L"|" + e.product + L"|" +
                  ToFixed(e.kgs, 4) + L"|" + ToFixed(e.price, 4) + L"|" +
                  e.date + L"|" + e.notes + L"|" + (e.priceFlagged ? L"1" : L"0") +
                  (e.kgsExpr.empty() && e.book.empty() && e.lineType == LineType::Unset ? L"" : L"|" + e.kgsExpr) + // 8th field only when Kgs was a sum, there is a book or a line type
                  (e.book.empty() && e.lineType == LineType::Unset ? L"" : L"|" + e.book + L"|" +
                      (e.book.empty() ? std::wstring() : std::wstring(1, CleanBookType(e.bookType) ? e.bookType : L'D'))) + // 9th/10th: book name + type (both empty when only a line type is stored)
                  (e.lineType == LineType::Unset ? L"" : L"|" + std::wstring(1, LineTypeToCode(e.lineType)))); // 11th: line type code (v0.25.16)
    }
    writeLine(L"END");
    return out;
}

// ---------------------------------------------------------------------------
// Test-automation refactor (2026-09-30, v0.9.51): platform-independent
// COORDINATION logic for three areas Jack previously had to re-verify by
// hand after every change (autosave identity/recovery, Finalize Day
// persistence, Save As failure) - extracted here, out of main.cpp, so the
// existing portable doctest suite can exercise the actual decision logic
// with fake inputs/fake persistence, not just read the code and trust it.
// Each function below is a pure decision: given already-known facts (a load
// result, a set of injected success/failure outcomes), what should the
// caller do? All the genuinely platform-specific work - reading files,
// showing dialogs, actually writing to disk - stays in main.cpp exactly
// where it was; these functions never touch a file, a window, or global
// state themselves.
// ---------------------------------------------------------------------------

// Ordinal (not locale-aware) case-insensitive comparison - matches the
// semantics of the Windows-only `_wcsicmp` this replaces at the one call
// site that needed to move here (DecideAutosaveRecovery, just below), which
// compares two already-normalized Windows file paths, never natural-language
// text. Deliberately simple (ASCII-range `towupper`) rather than pulling in
// full Unicode case-folding - identical behavior to `_wcsicmp` for the kind
// of paths this is ever actually called with.
inline bool CaseInsensitiveEqualsW(const std::wstring& a, const std::wstring& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++) {
        if (towupper((wint_t)a[i]) != towupper((wint_t)b[i])) return false;
    }
    return true;
}

// --- Autosave identity/recovery (Phase 1 / F1, extracted from wWinMain's
// startup sequence in main.cpp) -------------------------------------------
//
// Reproduces the EXACT decision wWinMain's startup block already made
// inline - this is a refactor for testability, not a behavior change (see
// CHANGELOG.md / ROADMAP.md for this version). In particular it preserves
// one existing quirk rather than silently fixing it: if autosave.fbd simply
// doesn't exist (first run, or deliberately deleted) but settings.txt still
// remembers a LASTFILE from a previous session, the app still shows a
// "Recovered your last unsaved work..." message even though nothing was
// actually recovered (autosaveLoadFailed is false and hasSourceFile is
// false in that case, same as a genuine legacy-autosave-with-no-marker
// scenario, since main.cpp never distinguishes "no autosave" from
// "autosave exists but never got a chance to set hasSourceFile" before
// calling this). Flagged in CHANGELOG.md as a pre-existing quirk, not
// fixed here per the instruction to preserve current behavior exactly.
enum class AutosaveRecoveryOutcome {
    Rejected,                 // autosave.fbd existed but failed to load - blank sheet, original file untouched
    NamedFileNotRemembered,   // no LASTFILE at all - no association attempted, no message shown
    MatchedNamedFile,         // recovered content's SOURCE_FILE= agrees with LASTFILE - re-associate
    UnsavedLegacyNoMarker,    // recovered content has no SOURCE_FILE= marker at all (predates the field)
    UnsavedMismatch,          // recovered content's SOURCE_FILE= doesn't match LASTFILE
};

struct AutosaveRecoveryDecision {
    AutosaveRecoveryOutcome outcome = AutosaveRecoveryOutcome::NamedFileNotRemembered;
    // What g_currentFile should become - only ever non-empty for
    // MatchedNamedFile. The caller (main.cpp) proves "ordinary Save cannot
    // target an unrelated file" simply by using this value: every outcome
    // except MatchedNamedFile leaves it empty, so a subsequent Save routes
    // to Save As (a fresh file) rather than silently overwriting whatever
    // LASTFILE used to point at.
    std::wstring resultingCurrentFile;
};

inline AutosaveRecoveryDecision DecideAutosaveRecovery(
        bool autosaveLoadFailed, bool hasSourceFile, const std::wstring& sourceFile,
        const std::wstring& lastFile) {
    AutosaveRecoveryDecision d;
    if (autosaveLoadFailed) {
        d.outcome = AutosaveRecoveryOutcome::Rejected;
        return d;
    }
    if (lastFile.empty()) {
        d.outcome = AutosaveRecoveryOutcome::NamedFileNotRemembered;
        return d;
    }
    bool identityMatches = hasSourceFile && CaseInsensitiveEqualsW(sourceFile, lastFile);
    if (identityMatches) {
        d.outcome = AutosaveRecoveryOutcome::MatchedNamedFile;
        d.resultingCurrentFile = lastFile;
        return d;
    }
    d.outcome = hasSourceFile ? AutosaveRecoveryOutcome::UnsavedMismatch
                              : AutosaveRecoveryOutcome::UnsavedLegacyNoMarker;
    return d;
}

// --- Finalize Day persistence coordination (Phase 1 / F9, extracted from
// FinalizeWndProc's ID_FIN_OK handler in main.cpp) --------------------------
//
// The three writes involved (rolling backup snapshot, the permanent history
// record, and keeping a currently-open named file's own FINALIZED= marker
// in sync) are injected as ports so a test can make any combination
// independently succeed or fail without touching a real filesystem. Mirrors
// the real handler's exact sequencing and exact behavior on each outcome -
// see CHANGELOG.md for this version.
enum class FinalizeResultKind {
    HistoryWriteFailed,        // nothing was finalized - g_finalizedDate must NOT be set, dirty untouched
    FinalizedNamedFileSyncFailed, // history record IS locked in, but the open named file didn't get its own copy updated
    FinalizedClean,            // both writes (or just the history write, if no named file is open) succeeded
};

struct FinalizeOutcome {
    FinalizeResultKind kind = FinalizeResultKind::HistoryWriteFailed;
    bool finalized = false;   // true iff the permanent history record was actually written - caller sets
                              // g_finalizedDate/calls ApplyFinalizedLockState() only when this is true
    bool dirtyAfter = true;   // caller's new g_dirty value - ONLY meaningful when finalized is true;
                              // on HistoryWriteFailed the caller must leave g_dirty exactly as it was
    std::wstring message;     // user-facing text, already fully composed
};

// Ports: every write this coordination needs, injected as std::function so
// tests can supply fakes. writeBackupSnapshot has no failure signal because
// the real WriteBackupSnapshot() is already deliberately best-effort/silent
// (see its own comment in main.cpp) - a failed rolling backup does not and
// never has blocked Finalize Day.
struct FinalizePersistencePorts {
    std::function<void()> writeBackupSnapshot;
    std::function<bool(std::wstring* outError)> writeHistoryRecord;
    bool hasNamedFile = false;
    std::function<bool(std::wstring* outError)> writeNamedFileSync; // only called when hasNamedFile
};

inline FinalizeOutcome CoordinateFinalizeDay(const FinalizePersistencePorts& ports, const std::wstring& isoDate) {
    FinalizeOutcome out;
    if (ports.writeBackupSnapshot) ports.writeBackupSnapshot();

    std::wstring historyErr;
    bool historyOk = ports.writeHistoryRecord && ports.writeHistoryRecord(&historyErr);
    if (!historyOk) {
        out.kind = FinalizeResultKind::HistoryWriteFailed;
        out.finalized = false;
        out.message = L"Could not write the history record: " + historyErr;
        return out;
    }

    out.finalized = true;
    if (ports.hasNamedFile) {
        std::wstring namedErr;
        bool namedOk = ports.writeNamedFileSync && ports.writeNamedFileSync(&namedErr);
        if (!namedOk) {
            out.kind = FinalizeResultKind::FinalizedNamedFileSyncFailed;
            out.dirtyAfter = true; // the open file no longer matches what was just finalized
            out.message = L"Finalised as " + isoDate + L". The permanent history record was saved "
                          L"successfully, but the open file could not be re-saved to match it: " +
                          namedErr + L".\nUse File > Save to retry before closing the app.";
            return out;
        }
    }
    out.kind = FinalizeResultKind::FinalizedClean;
    out.dirtyAfter = false;
    out.message = L"Finalised as " + isoDate + L".";
    return out;
}

// --- Save As failure coordination (Phase 1 / F1, extracted from
// DoFileSaveAs in main.cpp) --------------------------------------------------
//
// Mirrors DoFileSaveAs's exact existing logic: the new path is provisionally
// adopted BEFORE the write is attempted (so the write's own SOURCE_FILE=
// identity marker is correct for the save it's actually part of), then
// reverted if the write fails - the production behavior this proves is
// "a failed Save As restores the previous file association," not a new
// invariant being introduced.
struct SaveAsOutcome {
    bool success = false;
    std::wstring resultingCurrentFile; // == newFile on success, == previousFile (reverted) on failure
    bool dirtyAfter = true;            // only meaningful when success is true (false = matches disk)
    std::wstring errorMessage;         // only meaningful when success is false
};

inline SaveAsOutcome CoordinateSaveAs(const std::wstring& previousFile, const std::wstring& newFile,
        const std::function<bool(const std::wstring& path, std::wstring* outError)>& writeFn) {
    SaveAsOutcome out;
    std::wstring err;
    bool ok = writeFn && writeFn(newFile, &err);
    if (ok) {
        out.success = true;
        out.resultingCurrentFile = newFile;
        out.dirtyAfter = false;
    } else {
        out.success = false;
        out.resultingCurrentFile = previousFile; // reverted - never left pointing at the failed target
        out.errorMessage = err;
    }
    return out;
}

// ---------------------------------------------------------------------------
// CSV export helpers
// ---------------------------------------------------------------------------

// Phase 2 / F12 (2026-10-02): CSV/spreadsheet-injection hardening.
//
// Documented policy (every attacker-controlled textual field passed to
// ExportToCsv() in main.cpp goes through this one function, via the
// csvRow() helper there, so the policy applies uniformly everywhere):
//
//   1. Control-character handling: NUL and every other C0 control
//      character EXCEPT TAB and LF are stripped from the field entirely -
//      they have no legitimate display meaning in a spreadsheet cell. CR
//      is stripped too (not just "other controls"): left unstripped, a CR
//      is how a field could masquerade as extra CSV records to a parser
//      that splits raw lines on CR/LF instead of respecting RFC4180
//      quoting. LF is deliberately preserved - it is how a genuine
//      multi-line Notes entry is represented - and, exactly as before,
//      forces the field to be quoted below.
//   2. Formula-injection guard: Excel/LibreOffice/Google Sheets treat a
//      cell starting with =, +, -, or @ as a formula. If the field's first
//      character that is NOT a plain space or tab is one of those four,
//      the field gets a single leading tab character. A tab makes the
//      cell's literal first character something other than a formula
//      trigger, which is what actually matters - not whether a formula
//      character appears somewhere inside leading whitespace. This closes
//      a previously-documented gap (see CHANGELOG.md / the old version of
//      this comment) where a leading space alone (" =1+1") bypassed a
//      first-character-only check.
//   3. RFC4180 quoting/escaping (comma, double-quote, embedded LF),
//      applied last, unchanged from the original logic.
//
// Limitation (documented, not silently hidden): only =, +, -, @ are
// treated as formula initiators, matching the spreadsheet applications
// this business actually uses (Excel/LibreOffice/Google Sheets). A
// different spreadsheet application with a wider or different set of
// formula-trigger characters is not covered.
inline std::wstring SanitizeCsvControlChars(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size());
    for (wchar_t c : s) {
        if (c == L'\0' || c == L'\r') continue;              // stripped unconditionally
        if (c < 0x20 && c != L'\t' && c != L'\n') continue;  // other C0 controls stripped
        out.push_back(c);
    }
    return out;
}

inline std::wstring CsvField(const std::wstring& s) {
    std::wstring field = SanitizeCsvControlChars(s);

    // Formula-injection guard: look past leading spaces/tabs to find the
    // first character that actually matters to a spreadsheet application.
    size_t firstSignificant = field.find_first_not_of(L" \t");
    if (firstSignificant != std::wstring::npos) {
        wchar_t c = field[firstSignificant];
        if (c == L'=' || c == L'+' || c == L'-' || c == L'@')
            field = L"\t" + field;
    }

    bool needQuote = field.find(L',') != std::wstring::npos || field.find(L'"') != std::wstring::npos ||
                     field.find(L'\n') != std::wstring::npos;
    if (!needQuote) return field;
    std::wstring out = L"\"";
    for (wchar_t c : field) {
        if (c == L'"') out += L"\"\"";
        else out.push_back(c);
    }
    out += L"\"";
    return out;
}

// ---------------------------------------------------------------------------
// Email helpers
// ---------------------------------------------------------------------------

// A small, self-contained UTF-16 -> UTF-8 encoder used ONLY inside this
// header (by UrlEncodeForMailto below), so this file has no dependency on
// Win32's WideCharToMultiByte. main.cpp's own WToUtf8() is untouched and
// remains the one used for actual file I/O - this exists purely so the
// mailto: percent-encoding logic (which operates on UTF-8 bytes) can be
// compiled and tested on any platform. Handles the full Unicode range via
// UTF-16 surrogate pairs, matching what WideCharToMultiByte(CP_UTF8, ...)
// produces for the same input on Windows.
inline std::string PortableWToUtf8(const std::wstring& w) {
    std::string out;
    out.reserve(w.size());
    for (size_t i = 0; i < w.size(); i++) {
        uint32_t cp = (uint32_t)(uint16_t)w[i];
        if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < w.size()) {
            uint32_t low = (uint32_t)(uint16_t)w[i + 1];
            if (low >= 0xDC00 && low <= 0xDFFF) {
                cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                i++;
            }
        }
        if (cp <= 0x7F) {
            out.push_back((char)cp);
        } else if (cp <= 0x7FF) {
            out.push_back((char)(0xC0 | (cp >> 6)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back((char)(0xE0 | (cp >> 12)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else {
            out.push_back((char)(0xF0 | (cp >> 18)));
            out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

// Percent-encodes text for use in a mailto: URL (subject/body query
// values). Operates on the UTF-8 bytes so non-ASCII characters survive
// intact.
inline std::wstring UrlEncodeForMailto(const std::wstring& text) {
    std::string utf8 = PortableWToUtf8(text);
    std::wstring out;
    const wchar_t* hex = L"0123456789ABCDEF";
    for (unsigned char c : utf8) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back((wchar_t)c);
        } else {
            out.push_back(L'%');
            out.push_back(hex[(c >> 4) & 0xF]);
            out.push_back(hex[c & 0xF]);
        }
    }
    return out;
}

// Phase 2 / F13 (2026-10-02): email/mailto construction hardening.
//
// Accepts exactly the address shape this app actually supports: a single
// mailbox "local-part@domain", with no surrounding or embedded whitespace,
// no control characters, and none of the characters that would let a
// stored value escape its place in a mailto: URI or a "To"/"Cc" header if
// concatenated into one (?, &, #, %, comma, semicolon, angle brackets, and
// a few other URI/mailbox-syntax separators). This is deliberately NOT a
// full RFC 5321/5322 mailbox-syntax validator - quoted local parts,
// comments, and IP-literal domains are all rejected rather than partially
// supported, since this business has never used any of those forms and a
// narrower accepted shape is easier to reason about safely. Used both when
// an address is entered (main.cpp's Manage Names email field) and when
// addresses are loaded from emails.txt (LoadSupplierEmails in main.cpp),
// so a hand-edited or otherwise-tampered emails.txt can't smuggle in
// something this function would have rejected at entry time.
inline bool LooksLikeEmail(const std::wstring& email) {
    if (email.empty()) return false;
    for (wchar_t c : email) {
        if (c <= 0x20 || c == 0x7F) return false; // space, CR, LF, NUL, other controls, DEL
        if (c == L'?' || c == L'&' || c == L'#' || c == L'%' || c == L',' || c == L';' ||
            c == L'"' || c == L'\'' || c == L'<' || c == L'>' || c == L'\\' || c == L'/' ||
            c == L'(' || c == L')' || c == L'[' || c == L']' || c == L':')
            return false;
    }
    size_t at = email.find(L'@');
    if (at == std::wstring::npos || at == 0 || at == email.size() - 1) return false;
    if (email.find(L'@', at + 1) != std::wstring::npos) return false; // exactly one '@'

    std::wstring localPart = email.substr(0, at);
    std::wstring domain = email.substr(at + 1);
    if (localPart.front() == L'.' || localPart.back() == L'.' || localPart.find(L"..") != std::wstring::npos)
        return false;

    size_t dot = domain.find(L'.');
    if (dot == std::wstring::npos || dot == domain.size() - 1) return false;
    if (domain.front() == L'.' || domain.back() == L'.' || domain.find(L"..") != std::wstring::npos)
        return false;
    return true;
}

// ---------------------------------------------------------------------------
// v0.27.0: several addresses per supplier, and a "don't email" setting.
// A supplier's email field holds the addresses separated by commas or semicolons (or spaces) - the FIRST is the To address, any
// others are Cc - and may start with "!" meaning "don't email this supplier" (the addresses, if any, are kept). The field is
// still one text value, so everything that already stores, renames, merges, syncs and undoes a supplier's email carries the
// setting along. Every address is checked one by one with LooksLikeEmail, so nothing can slip an extra header or recipient in.
// ---------------------------------------------------------------------------
static const size_t kMaxEmailFieldLength = 400;
static const size_t kMaxEmailAddresses = 5;

struct EmailField {
    bool dontEmail = false;
    std::vector<std::wstring> addresses; // first = To, the rest = Cc
};
struct EmailFieldParse {
    bool ok = false;          // false: something in the text is not a valid address (field.dontEmail is still filled in)
    EmailField field;
    std::wstring error;       // user-facing reason when !ok
};

inline EmailFieldParse ParseEmailField(const std::wstring& text) {
    EmailFieldParse r;
    size_t i = 0;
    while (i < text.size() && static_cast<unsigned>(text[i]) <= 0x20) i++;
    if (i < text.size() && text[i] == L'!') { r.field.dontEmail = true; i++; }
    std::vector<std::wstring> tokens;
    std::wstring cur;
    for (; i <= text.size(); i++) {
        const bool end = (i == text.size());
        const wchar_t c = end ? L',' : text[i];
        if (end || c == L',' || c == L';' || static_cast<unsigned>(c) <= 0x20) {
            if (!cur.empty()) { tokens.push_back(cur); cur.clear(); }
        } else {
            cur += c;
        }
    }
    for (const std::wstring& t : tokens) {
        if (!LooksLikeEmail(t)) { r.error = L"\"" + t + L"\" doesn't look like a valid email address."; return r; }
        bool dup = false;
        for (const std::wstring& a : r.field.addresses) {
            if (a.size() != t.size()) continue;
            bool same = true;
            for (size_t k = 0; k < a.size(); k++) if (towlower(a[k]) != towlower(t[k])) { same = false; break; }
            if (same) { dup = true; break; }
        }
        if (dup) continue; // the same address typed twice counts once
        r.field.addresses.push_back(t);
        if (r.field.addresses.size() > kMaxEmailAddresses) {
            r.error = L"No more than " + std::to_wstring(kMaxEmailAddresses) + L" email addresses can be saved for one supplier.";
            return r;
        }
    }
    r.ok = true;
    return r;
}

// v0.27.12: an address that is shaped like an address but ends oddly ("anc@anc.ocm") is WARNED about at save, never refused:
// the app cannot know every real ending. Two-letter endings (country codes) are never questioned.
inline std::wstring EmailEndingOf(const std::wstring& address) {
    const size_t dot = address.rfind(L'.');
    std::wstring e = dot == std::wstring::npos ? std::wstring() : address.substr(dot + 1);
    for (wchar_t& c : e) c = static_cast<wchar_t>(towlower(c));
    return e;
}
inline bool IsUsualEmailEnding(const std::wstring& ending) {
    if (ending.size() == 2) return true;
    static const wchar_t* const kUsual[] = { L"com", L"net", L"org", L"edu", L"gov", L"mil", L"int", L"biz", L"info", L"name", L"pro",
                                             L"xyz", L"app", L"dev", L"online", L"shop", L"site", L"store", L"tech", L"club", L"fish",
                                             L"mobi", L"asia", L"cloud" };
    for (const wchar_t* u : kUsual) if (ending == u) return true;
    return false;
}
// Edit distance with swapped neighbours counting as one step ("ocm" -> "com" is 1).
inline size_t EmailEndingDistance(const std::wstring& a, const std::wstring& b) {
    std::vector<std::vector<size_t>> d(a.size() + 1, std::vector<size_t>(b.size() + 1, 0));
    for (size_t i = 0; i <= a.size(); i++) d[i][0] = i;
    for (size_t j = 0; j <= b.size(); j++) d[0][j] = j;
    for (size_t i = 1; i <= a.size(); i++)
        for (size_t j = 1; j <= b.size(); j++) {
            const size_t cost = a[i - 1] == b[j - 1] ? 0 : 1;
            d[i][j] = (std::min)({ d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + cost });
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) d[i][j] = (std::min)(d[i][j], d[i - 2][j - 2] + 1);
        }
    return d[a.size()][b.size()];
}
// "" when nothing close enough is found.
inline std::wstring SuggestEmailEnding(const std::wstring& ending) {
    static const wchar_t* const kCommon[] = { L"com", L"net", L"org", L"edu", L"gov", L"biz", L"info" };
    for (const wchar_t* c : kCommon) if (EmailEndingDistance(ending, c) <= 1) return c;
    return L"";
}
struct EmailEndingWarning { std::wstring address; std::wstring ending; std::wstring suggestion; };
inline std::vector<EmailEndingWarning> FindUnusualEmailEndings(const std::vector<std::wstring>& addresses) {
    std::vector<EmailEndingWarning> out;
    for (const std::wstring& a : addresses) {
        const std::wstring e = EmailEndingOf(a);
        if (!IsUsualEmailEnding(e)) out.push_back({ a, e, SuggestEmailEnding(e) });
    }
    return out;
}
// The question put to the user before saving; they answer Yes (save anyway) or No (go back and fix it).
inline std::wstring EmailEndingWarningText(const std::vector<EmailEndingWarning>& w) {
    std::wstring t;
    for (const EmailEndingWarning& x : w) {
        t += x.address + L"  ends in \".";
        t += x.ending + L"\", which is an unusual ending.";
        if (!x.suggestion.empty()) t += L" Did you mean \"." + x.suggestion + L"\"?";
        t += L"\n";
    }
    t += L"\nSave it anyway?";
    return t;
}

// "a@x.com; b@y.com" (no setting marker).
inline std::wstring JoinEmailAddresses(const std::vector<std::wstring>& addresses) {
    std::wstring o;
    for (size_t i = 0; i < addresses.size(); i++) o += (i ? L"; " : L"") + addresses[i];
    return o;
}
// The stored form: "!" first when the supplier is not emailed, then the addresses.
inline std::wstring FormatEmailField(const EmailField& f) {
    return (f.dontEmail ? std::wstring(L"!") : std::wstring()) + JoinEmailAddresses(f.addresses);
}
// True when the stored value holds at least one usable address (a bare "!" does not).
inline bool HasEmailAddress(const std::wstring& stored) {
    const EmailFieldParse p = ParseEmailField(stored);
    return p.ok && !p.field.addresses.empty();
}
inline bool DontEmailSupplier(const std::wstring& stored) {
    return ParseEmailField(stored).field.dontEmail;
}
// What the Manage Names list shows in its Email column.
inline std::wstring EmailColumnText(const std::wstring& stored) {
    const EmailFieldParse p = ParseEmailField(stored);
    const std::wstring addrs = p.ok ? JoinEmailAddresses(p.field.addresses) : stored;
    if (p.field.dontEmail) return addrs.empty() ? std::wstring(L"not emailed") : L"not emailed  (" + addrs + L")";
    return addrs.empty() ? std::wstring(L"no email saved") : addrs;
}

// Email Suppliers: the suppliers that start ticked as "don't email today" (the ones marked so in Manage Names), and the list
// of suppliers left after the user's final choice.
inline std::set<std::wstring> DefaultDontEmailToday(const std::vector<SupplierGroup>& data,
                                                    const std::map<std::wstring, std::wstring>& storedEmails) {
    std::set<std::wstring> skip;
    for (const SupplierGroup& sg : data) {
        auto it = storedEmails.find(sg.supplier);
        if (it != storedEmails.end() && DontEmailSupplier(it->second)) skip.insert(sg.supplier);
    }
    return skip;
}
inline std::vector<SupplierGroup> SuppliersToEmail(const std::vector<SupplierGroup>& data, const std::set<std::wstring>& skip) {
    std::vector<SupplierGroup> out;
    for (const SupplierGroup& sg : data) if (!skip.count(sg.supplier)) out.push_back(sg);
    return out;
}
// "  - A\n  - B\n" for a message box.
inline std::wstring BulletList(const std::vector<std::wstring>& names) {
    std::wstring o;
    for (const std::wstring& n : names) o += L"  - " + n + L"\n";
    return o;
}

// Result of building a mailto: URI - see BuildMailtoUri() below.
struct MailtoBuildResult {
    bool ok = false;
    std::wstring uri;     // meaningful only when ok == true
    std::wstring error;   // meaningful only when ok == false; safe to show the user as-is
};

// Builds a mailto: URI for at most one recipient, with the recipient,
// subject, and body each percent-encoded INDEPENDENTLY, so nothing in any
// one of them can inject another query parameter (a second "&subject=", an
// "&cc="/"&bcc=", extra recipients separated by a comma, etc.) into the
// final URI. An empty `email` is a deliberately supported case (the app
// lets the user leave a supplier's address unset and pick a recipient
// manually in their email client), so it produces a recipient-less
// "mailto:?subject=...&body=..." URI rather than being treated as invalid.
// A non-empty `email` that fails LooksLikeEmail() is refused outright
// (ok == false, with a user-facing error) rather than attempting to encode
// around whatever made it invalid - launching a "best-effort" URI built
// from an untrusted, malformed address is exactly the failure mode this
// guards against. The '@' separating localPart/domain is the one character
// RFC 6068 requires to appear literally in a mailto: address, so it is
// never itself percent-encoded.
inline MailtoBuildResult BuildMailtoUri(const std::wstring& email, const std::wstring& subject,
                                         const std::wstring& body) {
    MailtoBuildResult result;
    // v0.27.0: `email` may hold several addresses - the first is the To address, the others go in cc=. Each is validated and
    // percent-encoded on its own, so none of them can add a parameter or another recipient of its own.
    const EmailFieldParse parsed = ParseEmailField(email);
    if (!parsed.ok) {
        result.error = L"This supplier's stored email address isn't valid, so the email "
                        L"couldn't be opened. Fix it in Manage Names and try again.";
        return result;
    }
    auto encodeAddress = [](const std::wstring& a) {
        const size_t at = a.find(L'@');
        return UrlEncodeForMailto(a.substr(0, at)) + L"@" + UrlEncodeForMailto(a.substr(at + 1));
    };
    std::wstring encodedEmail, cc;
    for (size_t i = 0; i < parsed.field.addresses.size(); i++) {
        if (i == 0) encodedEmail = encodeAddress(parsed.field.addresses[i]);
        else cc += (cc.empty() ? L"" : L",") + encodeAddress(parsed.field.addresses[i]);
    }
    result.ok = true;
    result.uri = L"mailto:" + encodedEmail + L"?" + (cc.empty() ? std::wstring() : L"cc=" + cc + L"&") + L"subject=" +
                 UrlEncodeForMailto(subject) + L"&body=" + UrlEncodeForMailto(body);
    return result;
}

// v0.9.64 (audit F8): rolling-backup filename. Previously second resolution
// only, so two snapshots of the same file label inside one second (e.g. a
// deliberate Save immediately after an autosave-triggered snapshot) got the
// same name and the later one silently replaced the earlier. Now adds
// milliseconds (fixed width, so name order is still chronological order for
// PruneOldBackups), plus an optional collision counter the caller bumps if
// the name already exists. counter 0 adds no suffix.
inline std::wstring BuildBackupFileName(int year, int month, int day, int hour,
                                        int minute, int second, int millis,
                                        const std::wstring& label, int counter) {
    wchar_t stamp[48];
    swprintf(stamp, 48, L"%04d%02d%02d_%02d%02d%02d_%03d",
             year, month, day, hour, minute, second, millis);
    std::wstring name = L"backup_" + std::wstring(stamp);
    if (counter > 0) name += L"-" + std::to_wstring(counter);
    return name + L"_" + label + L".fbd";
}

// v0.10.14 (main.cpp split stage 7b): the two small decisions behind autosave and the rolling
// backups, as pure functions so they can be unit-tested (they used to be inline in main.cpp
// between the file writes and the warning popups).
//
// Warn-once-per-problem: call after every save attempt. Returns true exactly when the caller
// should show its warning now - i.e. the save failed, nothing has been warned about since the
// last success, and a window exists to show it on. A success re-arms the warning.
inline bool NoteSaveOutcome(bool saveOk, bool& alreadyWarned, bool canShowWarning) {
    if (saveOk) { alreadyWarned = false; return false; }
    if (!alreadyWarned && canShowWarning) { alreadyWarned = true; return true; }
    return false;
}

// True when a rolling backup is due: none taken yet (lastTickMs == 0) or at least intervalMs
// has passed since the last one. (Tick counts are GetTickCount64 milliseconds.)
inline bool BackupIntervalElapsed(unsigned long long lastTickMs, unsigned long long nowMs,
                                  unsigned long long intervalMs) {
    return lastTickMs == 0 || (nowMs - lastTickMs) >= intervalMs;
}

// v0.9.64 (audit F6): temp file name used by the atomic writer. Previously a
// fixed path + ".tmp", so two writers targeting the same file could trample
// each other's temp file. Now includes the process id, so concurrent
// processes never share one (the app is single-instance as of v0.9.64
// anyway; this is belt and braces).
inline std::wstring BuildAtomicTempPath(const std::wstring& path, unsigned long processId) {
    return path + L"." + std::to_wstring(processId) + L".tmp";
}

// v0.10.7: pure geometry for keeping a popup window on screen. Clamps the
// outer rectangle (x,y,w,h) so it is no larger than the area and lies fully
// inside it (area = a monitor's work area). Used by FitPopupToWorkArea()
// in forms/PopupPlacement.h - kept here so it can be unit tested.
inline void ClampRectIntoArea(int areaLeft, int areaTop, int areaRight, int areaBottom,
                              int& x, int& y, int& w, int& h) {
    int maxW = areaRight - areaLeft;
    int maxH = areaBottom - areaTop;
    if (w > maxW) w = maxW;
    if (h > maxH) h = maxH;
    if (x + w > areaRight) x = areaRight - w;
    if (y + h > areaBottom) y = areaBottom - h;
    if (x < areaLeft) x = areaLeft;
    if (y < areaTop) y = areaTop;
}

inline std::wstring GreetingForHour(int hour) {
    if (hour < 12) return L"Good morning";
    if (hour < 17) return L"Good afternoon";
    return L"Good evening"; // covers evening hours too, beyond just morning/afternoon
}

// v0.23.0 (Tools > Settings): date style for emails. 0 = "18 November 2026" (default), 1 = "18 Nov 2026", 2 = "18/11/2026".
inline int ClampDateStyle(int v) { return (v >= 0 && v <= 2) ? v : 0; }
// v0.23.0: list text size in percent. Only 100 / 125 / 150 are offered; anything else is treated as 100.
inline int ClampTextPercent(int v) { return (v == 125 || v == 150) ? v : 100; }

// B4 (v0.25.0): what the WinUI app does with the sheet it recovers from autosave.fbd at start-up (setting STARTUPMODE).
// 0 = always resume it, 1 = resume it, but ask first when its entries are from an earlier day (the default),
// 2 = always start blank (the old sheet is kept in backups\ first, so Restore from Backup brings it back).
inline int ClampStartupMode(int v) { return (v == 0 || v == 2) ? v : 1; }
enum class StartupAction { Resume, Ask, Blank };
// The newest entry date (ISO YYYY-MM-DD; empty when no entry has a date).
inline std::wstring NewestEntryDate(const std::vector<Entry>& entries) {
    std::wstring newest;
    for (const Entry& e : entries)
        if (!e.date.empty() && e.date > newest) newest = e.date;
    return newest;
}
// True when the sheet has dated entries and the newest one is before today (todayIso is ISO, so a string compare is a date compare).
inline bool SheetIsFromEarlierDay(const std::vector<Entry>& entries, const std::wstring& todayIso) {
    const std::wstring newest = NewestEntryDate(entries);
    return !newest.empty() && newest < todayIso;
}
// hasContent = the recovered sheet has anything in it (entries, Debtor/Cash, a half-typed row); an empty one is simply resumed.
inline StartupAction DecideStartupAction(int mode, bool hasContent, bool fromEarlierDay) {
    if (!hasContent) return StartupAction::Resume;
    switch (ClampStartupMode(mode)) {
        case 0: return StartupAction::Resume;
        case 2: return StartupAction::Blank;
        default: return fromEarlierDay ? StartupAction::Ask : StartupAction::Resume;
    }
}
// ---- v0.25.10 (D6 / D5): the decisions inside the WinUI start-up and recovery code, as plain tested functions ----------
// True when a loaded sheet has anything in it (entries, Debtor/Cash, or a half-typed row). An empty autosave is not "recovered".
inline bool SheetHasContent(const FbdLoadResult& f) {
    return !f.entries.empty() || !f.debtor.empty() || !f.cash.empty() ||
           !f.draftSupplier.empty() || !f.draftSpecies.empty() || !f.draftKgs.empty() || !f.draftPrice.empty();
}
// A sheet recovered from autosave counts as unsaved unless it is linked to a named file AND the app was closed cleanly.
inline bool RecoveredSheetIsDirty(bool linkedToNamedFile, bool dirtyAtExit) { return !linkedToNamedFile || dirtyAtExit; }
inline std::wstring RecoveredStatusNote(size_t entryCount, bool linkedToNamedFile) {
    return L"Recovered your last session from autosave - " + std::to_wstring(entryCount) + L" entries" +
           (linkedToNamedFile ? L"" : L" (not linked to a file: use File > Save As to keep it)");
}
// The status-bar line after a sheet is put on screen. finalizedDisplayDate is already formatted (empty = not finalized).
inline std::wstring OpenedStatusMessage(const std::wstring& statusNote, size_t entryCount,
                                        const std::wstring& finalizedDisplayDate, int skippedLines) {
    std::wstring msg = statusNote.empty() ? (L"Opened - " + std::to_wstring(entryCount) + L" entries") : statusNote;
    if (!finalizedDisplayDate.empty()) msg += L" - FINALISED " + finalizedDisplayDate + L", locked";
    if (skippedLines > 0) msg += L" (" + std::to_wstring(skippedLines) + L" unreadable lines skipped)";
    return msg;
}
// Showing a recovered Supplier / Species draft in an editable drop-down: an unfocused editable ComboBox shows its SELECTED
// ITEM, not its text, so the draft has to be selected in the list (added first when it is a new name).
enum class DraftComboAction { None, SelectExisting, AddAndSelect };
struct DraftComboChoice { DraftComboAction action = DraftComboAction::None; size_t index = 0; };
inline std::wstring LowerForMatch(std::wstring v) {
    for (wchar_t& ch : v) ch = static_cast<wchar_t>(std::towlower(static_cast<wint_t>(ch)));
    return v;
}
// Never over an existing selection (the user, or an earlier restore, already chose); empty draft = nothing to show.
inline DraftComboChoice ChooseDraftComboItem(const std::vector<std::wstring>& items, const std::wstring& want, int selectedIndex) {
    DraftComboChoice c;
    if (want.empty() || selectedIndex >= 0) return c;
    const std::wstring wl = LowerForMatch(want);
    for (size_t i = 0; i < items.size(); ++i)
        if (LowerForMatch(items[i]) == wl) { c.action = DraftComboAction::SelectExisting; c.index = i; return c; }
    c.action = DraftComboAction::AddAndSelect;
    c.index = items.size();
    return c;
}
// The delayed re-apply (0.3 s and 1.5 s after load): only while the box is still empty / nothing selected, and never over
// text the user has typed since (typed text must be empty or already the draft).
inline bool ShouldReapplyDraftToBox(bool textEmpty, int selectedIndex, const std::wstring& typedText, const std::wstring& wantedDraft) {
    return (textEmpty || selectedIndex < 0) && (typedText.empty() || typedText == wantedDraft);
}
// ---- v0.25.11 (D6 step 4): the summary-tab filter rules, as tested functions ----------------------------------------------
// The Total Overview / Breakdown / By Species tabs share ONE filter (three boxes kept in step). A box whose text already
// equals the shared filter has nothing new to say: WinUI raises TextChanged late, so without this check the boxes we copy
// the text into echo an OLDER value back into the box being typed in (0.25.0: the caret jumped to the start of the box).
inline bool SummaryFilterBoxChanged(const std::wstring& boxText, const std::wstring& sharedFilter) { return boxText != sharedFilter; }
// "GRAND TOTAL", or "GRAND TOTAL (filtered)" while a filter is narrowing the report.
inline std::wstring GrandTotalLabel(const std::wstring& rawFilter) {
    return NormalizeFilterText(rawFilter).empty() ? L"GRAND TOTAL" : L"GRAND TOTAL (filtered)";
}


// v0.23.0: print defaults. Orientation 0 = printer default, 1 = portrait, 2 = landscape. Paper 0 = printer default, 1 = A4, 2 = A3.
inline int ClampPrintOrientation(int v) { return (v >= 0 && v <= 2) ? v : 0; }
inline int ClampPrintPaper(int v) { return (v >= 0 && v <= 2) ? v : 0; }

inline std::wstring FormatLongDate(const SimpleDate& d);
inline std::wstring FormatDateStyle(const SimpleDate& d, int style) {
    style = ClampDateStyle(style);
    if (style == 2) {
        auto two = [](int v) { return (v < 10 ? L"0" : L"") + std::to_wstring(v); };
        return two(d.day) + L"/" + two(d.month) + L"/" + std::to_wstring(d.year);
    }
    if (style == 1) {
        static const wchar_t* abbr[] = { L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun", L"Jul", L"Aug", L"Sep", L"Oct", L"Nov", L"Dec" };
        std::wstring m = (d.month >= 1 && d.month <= 12) ? abbr[d.month - 1] : L"";
        return std::to_wstring(d.day) + L" " + m + L" " + std::to_wstring(d.year);
    }
    return FormatLongDate(d);
}

// v0.25.19: a stored ISO date (YYYY-MM-DD) shown in the entries list and messages in the user's chosen Settings date style
// (0 = 1 December 2026, 1 = 1 Dec 2026, 2 = 01/12/2026). Anything that is not a valid ISO date is returned unchanged.
inline std::wstring FormatListDate(const std::wstring& iso, int style) {
    SimpleDate d;
    if (!ParseISODate(iso, d)) return iso;
    return FormatDateStyle(d, style);
}

// v0.25.33: "Edit > Change Date of All Entries". Sets every entry's date to newIso and returns how many
// actually changed (rows already on that date are not counted). Nothing else about an entry changes: the
// outlier check compares a species across the whole sheet, so a new date cannot change any flag.
inline int RedateAllEntries(std::vector<Entry>& entries, const std::wstring& newIso) {
    int changed = 0;
    for (auto& e : entries) {
        if (e.date != newIso) { e.date = newIso; changed++; }
    }
    return changed;
}

// v0.25.44: Finalize date check. Sales History uses each entry's OWN date, so before a day is finalized the app warns when
// entries are dated something other than the Finalize date (the classic case: Saturday's sheet entered on Monday with the
// Date box left on Monday). Nothing about balances or totals depends on it, so this is a warning, never a block.
struct EntryDateCheck {
    int total = 0;
    int other = 0;                                              // entries dated something other than the Finalize date
    int noDate = 0;                                             // entries with no date at all (old files)
    std::vector<std::pair<std::wstring, int>> otherDates;       // distinct other dates, commonest first (ISO, count)
    bool mismatch() const { return other + noDate > 0; }
};

inline EntryDateCheck CheckEntryDatesAgainst(const std::vector<Entry>& entries, const std::wstring& finalizeIso) {
    EntryDateCheck c;
    std::map<std::wstring, int> counts;
    for (const auto& e : entries) {
        c.total++;
        if (e.date.empty()) { c.noDate++; continue; }
        if (e.date != finalizeIso) { c.other++; counts[e.date]++; }
    }
    c.otherDates.assign(counts.begin(), counts.end());
    std::stable_sort(c.otherDates.begin(), c.otherDates.end(),
        [](const std::pair<std::wstring, int>& a, const std::pair<std::wstring, int>& b) { return a.second > b.second; });
    return c;
}

// The text both apps show. `finalizeShown` and `show` format dates the way the app's date setting says. No question is
// asked here (Win32 adds "Finalize anyway?"; WinUI has the buttons).
inline std::wstring BuildEntryDateWarning(const EntryDateCheck& c, const std::wstring& finalizeShown,
                                          const std::function<std::wstring(const std::wstring&)>& show) {
    const int bad = c.other + c.noDate;
    std::wstring m = std::to_wstring(bad) + L" of " + std::to_wstring(c.total) + (c.total == 1 ? L" entry is" : L" entries are") +
                     L" not dated " + finalizeShown + L":\n";
    size_t shownCount = 0;
    for (const auto& d : c.otherDates) {
        if (shownCount == 3) break;
        m += L"\n   " + std::to_wstring(d.second) + (d.second == 1 ? L" entry" : L" entries") + L" dated " + show(d.first);
        ++shownCount;
    }
    if (c.otherDates.size() > shownCount)
        m += L"\n   and entries on " + std::to_wstring(c.otherDates.size() - shownCount) + L" other date(s)";
    if (c.noDate > 0)
        m += L"\n   " + std::to_wstring(c.noDate) + (c.noDate == 1 ? L" entry has" : L" entries have") + L" no date";
    m += L"\n\nThe balance and every total are not affected, but Sales History uses each entry's own date.\n\n"
         L"To fix it: cancel, set the Date box on the Data Entry tab to " + finalizeShown +
         L", then use Edit > Change Date of All Entries.";
    return m;
}

// v0.23.0: the date an email should carry = the sheet's own date (the date picker value on its entries), NOT the
// day the email is sent: Saturday's sales entered on Monday are sent as Saturday's. A sheet is one day in practice;
// if it ever holds several, the latest is used. No dated entries -> `today`.
inline std::wstring EmailDateText(const std::vector<Entry>& entries, int style, const SimpleDate& today) {
    bool have = false;
    SimpleDate best;
    for (const auto& e : entries) {
        SimpleDate d;
        if (!ParseISODate(e.date, d)) continue;
        if (!have || e.date > FormatDateISO(best)) { best = d; have = true; }
    }
    return FormatDateStyle(have ? best : today, style);
}

inline std::wstring FormatLongDate(const SimpleDate& d) {
    static const wchar_t* months[] = { L"January", L"February", L"March", L"April", L"May", L"June",
                                        L"July", L"August", L"September", L"October", L"November", L"December" };
    std::wstring m = (d.month >= 1 && d.month <= 12) ? months[d.month - 1] : L"";
    return std::to_wstring(d.day) + L" " + m + L" " + std::to_wstring(d.year);
}

// Pads a string with trailing spaces to at least `width` characters, for a
// best-effort aligned plain-text table (exact alignment isn't guaranteed in
// every email client, since not all render plain text in a fixed-width
// font, but this matches in the common case).
inline std::wstring PadRight(const std::wstring& s, size_t width) {
    std::wstring out = s;
    while (out.size() < width) out.push_back(L' ');
    return out;
}

// currentHour is passed in (rather than read via GetLocalTime internally)
// specifically so this function has no Win32 dependency and can be tested
// directly with any hour value - main.cpp's call site passes the real
// current hour.
// Pads a string with leading spaces to at least `width` characters (right-aligns numbers in the email table).
inline std::wstring PadLeft(const std::wstring& s, size_t width) {
    std::wstring out = s;
    while (out.size() < width) out.insert(out.begin(), L' ');
    return out;
}

// v0.18.1-v0.18.4: dated intro line, then a KG / SPECIES / PRICE table, then the sign-off. Columns are separated with
// TAB characters, not runs of spaces: Outlook writes drafts in a proportional font and collapses repeated spaces, so a
// space-aligned table fell apart, whereas tab stops survive. The number of tabs after each species is chosen so the
// PRICE column starts at the same tab stop for every row (a tab stop is taken to be 8 characters wide - proportional
// fonts only approximate that, so very wide or very narrow names can be one stop out). dateText is optional.
// v0.22.0: the wording of supplier emails, editable in Settings > Email. Blank/whitespace-only means "use the default".
// Single line each; {supplier} and {date} in the subject are filled in. Intro has no trailing colon (the date, if any, and a
// colon are added after it).
// v0.24.0: optional notes for ONE supplier's email, typed in the Email Suppliers dialog. They are added under the prices
// table, above the signature, each under its own heading; a block left empty adds nothing at all (heading included).
// The text is free (bins x weight, kg, anything) and is cleaned by CleanNoteBlock before it is used.
struct EmailNotes {
    std::wstring notSold, up, down; // NOT SOLD: / UP: (arrived over the manifest) / DOWN: (short of the manifest)
};
struct EmailWording {
    std::wstring subject = L"Prices - {date} - {supplier}";
    std::wstring intro = L"Please find below the prices for today's sale";
    std::wstring signoff = L"Kind regards,";
    std::wstring signature; // v0.24.0: optional, several lines separated by '\n' (name, company, phone); goes under the sign-off
    std::wstring dateText; // v0.23.0: the date to print (the sheet date, already formatted). Empty = today (caller falls back).
    EmailNotes notes;      // v0.24.0: this supplier's notes (callers copy the wording per supplier and set this)
};
// v0.24.0: multi-line text for emails (notes, signature). Line breaks are kept ('\n'); \r and other control characters (tab
// included) become spaces or vanish; each line is trimmed and cut at maxLineChars; blank lines at the start and end are
// dropped, and at most maxLines lines are kept. Returns "" when nothing is left.
inline std::wstring CleanMultiline(const std::wstring& raw, size_t maxLines, size_t maxLineChars) {
    std::vector<std::wstring> lines(1);
    for (size_t i = 0; i < raw.size(); ++i) {
        const wchar_t ch = raw[i];
        if (ch == L'\r') { if (i + 1 < raw.size() && raw[i + 1] == L'\n') continue; lines.emplace_back(); continue; }
        if (ch == L'\n') { lines.emplace_back(); continue; }
        lines.back() += (ch < 0x20 || ch == 0x7F) ? L' ' : ch;
    }
    for (auto& l : lines) {
        l = TrimW(l);
        if (l.size() > maxLineChars) { l.resize(maxLineChars); l = TrimW(l); }
    }
    while (!lines.empty() && lines.back().empty()) lines.pop_back();
    size_t first = 0;
    while (first < lines.size() && lines[first].empty()) ++first;
    std::wstring out;
    size_t kept = 0;
    for (size_t i = first; i < lines.size() && kept < maxLines; ++i, ++kept) { if (kept) out += L'\n'; out += lines[i]; }
    return out;
}
inline std::wstring CleanNoteBlock(const std::wstring& raw) { return CleanMultiline(raw, 30, 150); }
inline std::wstring CleanSignature(const std::wstring& raw, const std::wstring& fallback) {
    const std::wstring c = CleanMultiline(raw, 8, 150);
    return c.empty() ? fallback : c;
}
// settings.txt is one line per setting, so a multi-line value is stored with "\n" for a line break and "\\" for a backslash.
// DecodeMultiline leaves any other backslash alone, so an old single-line value reads back exactly as it was.
inline std::wstring EncodeMultiline(const std::wstring& s) {
    std::wstring o;
    for (wchar_t ch : s) {
        if (ch == L'\\') o += L"\\\\";
        else if (ch == L'\n') o += L"\\n";
        else if (ch != L'\r') o += ch;
    }
    return o;
}
inline std::wstring DecodeMultiline(const std::wstring& s) {
    std::wstring o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == L'\\' && i + 1 < s.size() && s[i + 1] == L'n') { o += L'\n'; ++i; }
        else if (s[i] == L'\\' && i + 1 < s.size() && s[i + 1] == L'\\') { o += L'\\'; ++i; }
        else o += s[i];
    }
    return o;
}
inline std::wstring NewlinesToCrlf(const std::wstring& s) {
    std::wstring o;
    for (wchar_t ch : s) { if (ch == L'\n') o += L"\r\n"; else o += ch; }
    return o;
}
// The notes as plain text: a blank line, the heading, the lines. Used by the mailto body.
// The closing of an email: the sign-off, then (if there is one) a blank line and the signature. Lines separated by '\n'.
inline std::wstring SignOffBlock(const EmailWording& w) {
    return w.signature.empty() ? w.signoff : w.signoff + L"\n\n" + w.signature;
}
inline std::wstring BuildNotesPlain(const EmailNotes& n) {
    std::wstring out;
    auto add = [&](const wchar_t* heading, const std::wstring& raw) {
        const std::wstring t = CleanNoteBlock(raw);
        if (t.empty()) return;
        out += L"\r\n" + std::wstring(heading) + L"\r\n" + NewlinesToCrlf(t) + L"\r\n";
    };
    add(L"NOT SOLD:", n.notSold);
    add(L"UP:", n.up);
    add(L"DOWN:", n.down);
    return out;
}
inline std::wstring CleanWordingLine(const std::wstring& raw, const std::wstring& fallback) {
    std::wstring o;
    for (wchar_t ch : raw) o += (ch < 0x20 || ch == 0x7F) ? L' ' : ch; // no line breaks / control characters (blocks header injection)
    o = TrimW(o);
    if (o.size() > 150) o.resize(150);
    o = TrimW(o);
    return o.empty() ? fallback : o;
}
inline EmailWording ResolveEmailWording(const std::wstring& subject, const std::wstring& intro, const std::wstring& signoff,
                                        const std::wstring& signature = std::wstring()) {
    const EmailWording d;
    EmailWording w;
    w.subject = CleanWordingLine(subject, d.subject);
    w.intro = CleanWordingLine(intro, d.intro);
    w.signoff = CleanWordingLine(signoff, d.signoff);
    w.signature = CleanMultiline(DecodeMultiline(signature), 8, 150); // v0.24.0: optional, blank = none
    return w;
}
inline std::wstring FormatEmailSubject(const std::wstring& tmpl, const std::wstring& dateText, const std::wstring& supplier) {
    std::wstring out;
    for (size_t i = 0; i < tmpl.size();) {
        if (tmpl.compare(i, 10, L"{supplier}") == 0) { out += supplier; i += 10; }
        else if (tmpl.compare(i, 6, L"{date}") == 0) { out += dateText; i += 6; }
        else out += tmpl[i++];
    }
    return CleanWordingLine(out, L"Prices");
}

inline std::wstring BuildSupplierEmailBody(const SupplierGroup& sg, int currentHour, const std::wstring& dateText = L"",
                                           const EmailWording& wording = EmailWording()) {
    const size_t kStop = 8; // characters per tab stop (approximate)
    size_t maxLen = 7;      // length of the "SPECIES" heading
    for (auto& pg : sg.products) if (pg.species.size() > maxLen) maxLen = pg.species.size();
    const size_t targetStops = maxLen / kStop + 1; // tab stops needed to get past the longest species name
    auto tabsAfter = [&](size_t len) { return std::wstring(targetStops - (len / kStop), L'\t'); };

    std::wstring body = GreetingForHour(currentHour) + L",\r\n\r\n";
    body += dateText.empty() ? (wording.intro + L":")
                              : (wording.intro + L" (" + dateText + L"):");
    body += L"\r\n\r\n";
    body += L"KG\tSPECIES" + tabsAfter(7) + L"PRICE\r\n";
    const std::wstring rule = std::wstring(7, L'-') + L"\t" + std::wstring(maxLen, L'-') + L"\t" + std::wstring(9, L'-');
    body += rule + L"\r\n";
    for (auto& pg : sg.products) {
        for (auto& pl : pg.prices) {
            body += FormatKg(pl.kgs) + L"\t" + pg.species + tabsAfter(pg.species.size()) + FormatMoney(pl.price) + L"\r\n";
        }
    }
    body += rule + L"\r\n";
    body += BuildNotesPlain(wording.notes);
    body += L"\r\n" + NewlinesToCrlf(SignOffBlock(wording));

    // mailto: bodies are practically capped well under the URL length some
    // mail clients/OS versions tolerate - if a supplier has an unusually
    // long list of line items, fall back to a shorter summary instead of
    // risking a mailto that silently fails to open or gets truncated.
    if (body.size() > 1500) {
        body = GreetingForHour(currentHour) + L",\r\n\r\nPlease see prices below - " +
               std::to_wstring(sg.products.size()) + L" species, total weight " +
               FormatKg(sg.totalKgs) + L" kg.\r\n\r\n(Full line-by-line pricing is in the app - "
               L"this summary was shortened because the full list was too long for email.)\r\n" +
               BuildNotesPlain(wording.notes) + L"\r\n" + NewlinesToCrlf(SignOffBlock(wording));
    }
    return body;
}

// ---------------------------------------------------------------------------
// v0.20.0: how supplier emails are opened (Tools > Email method) and the .eml draft builder
// ---------------------------------------------------------------------------
enum class EmailMode { Mailto = 0, Eml = 1, Gmail = 2 };
inline EmailMode ParseEmailMode(const std::wstring& s) {
    if (s == L"eml") return EmailMode::Eml;
    if (s == L"gmail") return EmailMode::Gmail;
    return EmailMode::Mailto; // anything unknown or missing = the original behaviour
}
inline const wchar_t* EmailModeToString(EmailMode m) {
    return m == EmailMode::Eml ? L"eml" : (m == EmailMode::Gmail ? L"gmail" : L"mailto");
}

inline std::wstring HtmlEscapeW(const std::wstring& s) {
    std::wstring o;
    for (wchar_t c : s) {
        if (c == L'&') o += L"&amp;";
        else if (c == L'<') o += L"&lt;";
        else if (c == L'>') o += L"&gt;";
        else if (c == L'"') o += L"&quot;";
        else o += c;
    }
    return o;
}

inline std::string Base64EncodeBytes(const std::string& in) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    size_t i = 0;
    for (; i + 2 < in.size(); i += 3) {
        unsigned v = ((unsigned char)in[i] << 16) | ((unsigned char)in[i + 1] << 8) | (unsigned char)in[i + 2];
        out += t[(v >> 18) & 63]; out += t[(v >> 12) & 63]; out += t[(v >> 6) & 63]; out += t[v & 63];
    }
    if (i + 1 == in.size()) {
        unsigned v = (unsigned char)in[i] << 16;
        out += t[(v >> 18) & 63]; out += t[(v >> 12) & 63]; out += "==";
    } else if (i + 2 == in.size()) {
        unsigned v = ((unsigned char)in[i] << 16) | ((unsigned char)in[i + 1] << 8);
        out += t[(v >> 18) & 63]; out += t[(v >> 12) & 63]; out += t[(v >> 6) & 63]; out += '=';
    }
    return out;
}

struct EmlBuildResult {
    bool ok = false;
    std::string content;  // the whole .eml file, UTF-8, CRLF line ends (meaningful only when ok)
    std::wstring error;   // user-facing reason when !ok
};

// Builds an UNSENT draft (X-Unsent: 1) as an .eml file: an HTML email with the same wording as the mailto body but
// a real table, which classic Outlook opens as an editable draft. `email` may be empty (To left blank for the user to fill in);
// a non-empty address must pass LooksLikeEmail() (this also blocks header injection). The subject may not contain
// control characters; non-ASCII subjects are encoded per RFC 2047.
inline EmlBuildResult BuildSupplierEml(const SupplierGroup& sg, int currentHour, const std::wstring& dateText,
                                       const std::wstring& email, const std::wstring& subject, bool unsent = true,
                                       const EmailWording& wording = EmailWording()) {
    // unsent=false (the Gmail API path): the same message without the "X-Unsent: 1" line - Gmail makes it a draft itself.
    EmlBuildResult r;
    const EmailFieldParse parsedTo = ParseEmailField(email); // v0.27.0: first address = To, the others = Cc
    if (!parsedTo.ok) {
        r.error = L"The email address saved for this supplier doesn't look valid (" + email + L"). Fix it in Tools > Manage Names.";
        return r;
    }
    for (wchar_t ch : subject)
        if (ch < 0x20 || ch == 0x7F) { r.error = L"The email subject contains a control character."; return r; }

    std::string subj = PortableWToUtf8(subject);
    bool ascii = true;
    for (unsigned char ch : subj) if (ch >= 0x80) ascii = false;
    std::string subjHeader = ascii ? subj : ("=?UTF-8?B?" + Base64EncodeBytes(subj) + "?=");

    const std::wstring td = L"<td style=\"padding:3px 18px 3px 0;";
    std::wstring h = L"<html><body style=\"font-family:Calibri,Arial,sans-serif;font-size:11pt\">\r\n";
    h += L"<p>" + HtmlEscapeW(GreetingForHour(currentHour)) + L",</p>\r\n";
    h += L"<p>" + HtmlEscapeW(wording.intro) +
         (dateText.empty() ? std::wstring() : L" (" + HtmlEscapeW(dateText) + L")") + L":</p>\r\n";
    h += L"<table style=\"border-collapse:collapse\">\r\n";
    h += L"<tr style=\"border-bottom:1px solid #000\"><th style=\"text-align:right;padding:3px 18px 3px 0\">KG</th>"
         L"<th style=\"text-align:left;padding:3px 18px 3px 0\">SPECIES</th>"
         L"<th style=\"text-align:right;padding:3px 0\">PRICE</th></tr>\r\n";
    for (const auto& pg : sg.products)
        for (const auto& pl : pg.prices)
            h += L"<tr>" + td + L"text-align:right\">" + HtmlEscapeW(FormatKg(pl.kgs)) + L"</td>" +
                 td + L"\">" + HtmlEscapeW(pg.species) + L"</td>" +
                 L"<td style=\"padding:3px 0;text-align:right\">" + HtmlEscapeW(FormatMoney(pl.price)) + L"</td></tr>\r\n";
    h += L"</table>\r\n";
    // v0.24.0: this supplier's notes (each block only if something was typed), then the (multi-line) signature.
    auto htmlLines = [](const std::wstring& text) {
        std::wstring o;
        for (wchar_t ch : text) { if (ch == L'\n') o += L"<br>\r\n"; else o += HtmlEscapeW(std::wstring(1, ch)); }
        return o;
    };
    auto noteBlock = [&](const wchar_t* heading, const std::wstring& raw) {
        const std::wstring t = CleanNoteBlock(raw);
        if (!t.empty()) h += L"<p><b>" + std::wstring(heading) + L"</b><br>\r\n" + htmlLines(t) + L"</p>\r\n";
    };
    noteBlock(L"NOT SOLD:", wording.notes.notSold);
    noteBlock(L"UP:", wording.notes.up);
    noteBlock(L"DOWN:", wording.notes.down);
    h += L"<p>" + htmlLines(SignOffBlock(wording)) + L"</p></body></html>\r\n";

    std::string recipients = "To: " + PortableWToUtf8(parsedTo.field.addresses.empty() ? std::wstring() : parsedTo.field.addresses[0]) + "\r\n";
    if (parsedTo.field.addresses.size() > 1) {
        std::vector<std::wstring> ccList(parsedTo.field.addresses.begin() + 1, parsedTo.field.addresses.end());
        std::wstring ccText;
        for (size_t i = 0; i < ccList.size(); i++) ccText += (i ? L", " : L"") + ccList[i];
        recipients += "Cc: " + PortableWToUtf8(ccText) + "\r\n";
    }
    r.content = std::string(unsent ? "X-Unsent: 1\r\n" : "") + recipients + "Subject: " + subjHeader +
                "\r\nMIME-Version: 1.0\r\nContent-Type: text/html; charset=utf-8\r\nContent-Transfer-Encoding: 8bit\r\n\r\n" +
                PortableWToUtf8(h);
    r.ok = true;
    return r;
}

// ---------------------------------------------------------------------------
// Phase 2 / F10-F11 (2026-10-02): print & print-preview resource bounds.
//
// Pure, GDI-free helpers so the dimension/overflow/memory-budget decisions
// behind report rendering can be unit tested without a display, a printer,
// or any Win32 dependency. The actual GDI rendering (main.cpp's
// RenderReportPages/PrintBreakdownReport/OpenPrintPreview) calls these
// before touching any GDI object, and is the only place that still does
// real drawing - these functions never draw anything.
// ---------------------------------------------------------------------------

// Portable equivalent of Win32's MulDiv(value, num, den) (rounds to nearest,
// using a 64-bit intermediate so pixel/DPI-sized inputs can't overflow).
// Returns 0 for a zero or negative denominator - a bad denominator should
// never scale a coordinate up into something huge or sign-flipped; 0 just
// means "no offset", which is the safe direction for layout math.
inline int ScaleRound(int value, int num, int den) {
    if (den <= 0) return 0;
    long long v = (long long)value * (long long)num;
    long long half = den / 2;
    long long result = (v >= 0) ? (v + half) / den : -(((-v) + half) / den);
    if (result > (long long)INT32_MAX) return INT32_MAX;
    if (result < (long long)INT32_MIN) return INT32_MIN;
    return (int)result;
}

// Documented, explicit bounds for report rendering. Generous relative to any
// real page/printer/screen this app will ever meet - they exist purely to
// put a hard ceiling on memory use and catch a corrupt/pathological printer
// driver or display configuration, not to constrain normal operation.
static const int kReportMinPagePx = 100;          // smaller than any real page/screen
static const int kReportMaxPagePx = 20000;         // far beyond any real printer/monitor resolution
static const int kReportMinDpi = 36;               // below typical screen DPI (96) but still sane
static const int kReportMaxDpi = 2400;             // far beyond any real printer's native DPI
static const int kReportMaxPages = 200;            // existing cap (was a local constant in main.cpp)
static const long long kReportMaxSinglePageBytes = 64LL * 1024 * 1024;   // 64MB/page hard ceiling
static const long long kReportMaxPreviewTotalBytes = 512LL * 1024 * 1024; // total Print Preview budget

// Validates page geometry before any GDI object is created from it. Returns
// false (with *outError set, if provided) for a width/height/DPI outside
// the documented bounds above, including <= 0 and overflow-prone values.
inline bool ValidateReportPageDimensions(int pageWidthPx, int pageHeightPx, int dpiX, int dpiY,
                                          std::wstring* outError = nullptr) {
    auto fail = [&](const wchar_t* msg) { if (outError) *outError = msg; return false; };
    if (pageWidthPx < kReportMinPagePx || pageWidthPx > kReportMaxPagePx)
        return fail(L"The report page width is outside the supported range.");
    if (pageHeightPx < kReportMinPagePx || pageHeightPx > kReportMaxPagePx)
        return fail(L"The report page height is outside the supported range.");
    if (dpiX < kReportMinDpi || dpiX > kReportMaxDpi)
        return fail(L"The horizontal print/screen resolution is outside the supported range.");
    if (dpiY < kReportMinDpi || dpiY > kReportMaxDpi)
        return fail(L"The vertical print/screen resolution is outside the supported range.");
    return true;
}

// Byte size of one top-down 24-bit-per-pixel DIB page at widthPx x heightPx
// (rows padded to a 4-byte boundary, matching what CreateDIBSection() uses
// for BI_RGB/24bpp). Returns -1 for non-positive dimensions, arithmetic
// overflow, or a single page over kReportMaxSinglePageBytes - all of which
// mean "do not attempt to allocate this".
inline long long ComputeDibPageBytes(int widthPx, int heightPx) {
    if (widthPx <= 0 || heightPx <= 0) return -1;
    if (widthPx > kReportMaxPagePx || heightPx > kReportMaxPagePx) return -1;
    long long strideBytes = ((long long)widthPx * 3 + 3) & ~3LL; // 24bpp, DWORD-aligned rows
    if (strideBytes <= 0) return -1;
    long long total = strideBytes * (long long)heightPx;
    if (total <= 0 || total > kReportMaxSinglePageBytes) return -1;
    return total;
}

// Decides whether an in-memory collection of `pageCount` full pages at
// widthPx x heightPx fits the documented Print Preview memory budget.
// Printing never holds more than one rendered page at a time (see
// PrintBreakdownReport in main.cpp), so this budget applies to Print
// Preview only.
//
// OpenPrintPreview (main.cpp) calls this with pageCount = 1 BEFORE
// rendering starts, purely as a "does even a single page fit at all"
// sanity check on the page size/DPI it computed - it does NOT know the
// real page count yet, and checking against the worst case (kReportMaxPages)
// at that point would wrongly refuse an ordinary, legitimate multi-page
// report purely because 200 copies of an ordinary-sized page would be
// large, even though a real report almost never approaches 200 pages. The
// actual total-memory bound is enforced progressively instead, inside
// RenderReportPages itself: it derives how many pages this specific
// per-page byte size can afford within kReportMaxPreviewTotalBytes (via
// ComputeDibPageBytes) and stops - exactly like hitting kReportMaxPages -
// once rendering more pages would exceed that budget, reporting it the
// same way as the ordinary page-count cap (pageCapHit).
inline bool PreviewBudgetAllows(int widthPx, int heightPx, long long pageCount,
                                 std::wstring* outError = nullptr) {
    auto fail = [&](const wchar_t* msg) { if (outError) *outError = msg; return false; };
    if (pageCount < 0 || pageCount > (long long)kReportMaxPages)
        return fail(L"The report has too many pages to preview.");
    long long perPage = ComputeDibPageBytes(widthPx, heightPx);
    if (perPage < 0)
        return fail(L"The report page size is too large to preview.");
    // Safe from overflow: pageCount <= kReportMaxPages (200) and perPage is
    // capped at kReportMaxSinglePageBytes (64MB), so the product is at most
    // ~12.8GB, well inside a 64-bit range.
    long long totalBytes = perPage * pageCount;
    if (totalBytes > kReportMaxPreviewTotalBytes)
        return fail(L"The report is too large to preview at this resolution.");
    return true;
}
