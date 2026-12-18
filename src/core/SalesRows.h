// SalesRows.h - Stage 4 of POSTGRES_INTEGRATION_PROPOSAL.md (v0.28.0). PORTABLE: no Windows calls, no database, no files.
//
// What this is, in plain words: the pure rules that turn one finalised day (its list of entries) into
//   (1) a list of plain rows ready to be stored, one per entry, in file order,
//   (2) a "fingerprint" - a 64-character code that changes if (and only if) anything the Price Guide could show changes, so a
//       later ingest can tell "same day" from "corrected day" without comparing files, and
//   (3) the Sales History counting rules (proposal section 13): which lines count as sales, which are fees or distributed
//       product, which names are mixed lots, and the weighted average price and supplier totals worked out from those rows.
// Nothing here is connected to the app yet; it is built and unit-tested first so the rules are fixed before any database exists.
//
// Rules that must stay true (each has a test in tests/test_sales_rows.cpp):
//   - The fingerprint and the rows come from the SAME function, so they cannot drift apart.
//   - The fingerprint ignores notes, books, the typed kgs expression, line endings, a BOM and file times; it includes the day,
//     every name, kg (one decimal), price (four decimals), entry date, the price flag, the stored line type and the row order.
//   - A price of 0 is never a sale and never enters a price statistic. A zero-kg row moves no average and is never "last sale".
//   - A mixed-lot species never enters any species price statistic, but always counts in supplier kg and dollars.
//   - Rows with no entry date are left out of date-filtered results and COUNTED, never silently dropped.
//   - Sums are unrounded; rounding is for display only.
#pragma once

#include "FishBalanceCore.h"

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// SHA-256 (FIPS 180-4), portable. Used for the day fingerprint. Checked against the standard test vectors.
// ---------------------------------------------------------------------------
inline std::string Sha256Hex(const std::string& data) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
    uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };

    std::string msg = data;
    const uint64_t bitLen = static_cast<uint64_t>(data.size()) * 8u;
    msg.push_back(static_cast<char>(0x80));
    while (msg.size() % 64 != 56) msg.push_back('\0');
    for (int i = 7; i >= 0; i--) msg.push_back(static_cast<char>((bitLen >> (i * 8)) & 0xff));

    auto rotr = [](uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };
    for (size_t off = 0; off < msg.size(); off += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; i++) {
            w[i] = (static_cast<uint32_t>(static_cast<unsigned char>(msg[off + i * 4])) << 24) |
                   (static_cast<uint32_t>(static_cast<unsigned char>(msg[off + i * 4 + 1])) << 16) |
                   (static_cast<uint32_t>(static_cast<unsigned char>(msg[off + i * 4 + 2])) << 8) |
                    static_cast<uint32_t>(static_cast<unsigned char>(msg[off + i * 4 + 3]));
        }
        for (int i = 16; i < 64; i++) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; i++) {
            const uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const uint32_t ch = (e & f) ^ (~e & g);
            const uint32_t t1 = hh + S1 + ch + K[i] + w[i];
            const uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t t2 = S0 + maj;
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    static const char* hex = "0123456789abcdef";
    std::string out;
    for (int i = 0; i < 8; i++)
        for (int j = 7; j >= 0; j--) out.push_back(hex[(h[i] >> (j * 4)) & 0xf]);
    return out;
}

// ---------------------------------------------------------------------------
// One finalised day -> rows + fingerprint
// ---------------------------------------------------------------------------

// Bump this if the canonical text below ever changes; every day then looks "changed" once and is re-ingested.
constexpr int kFingerprintVersion = 1;

struct SheetRow {
    int lineNo = 0;                 // 1-based, file order
    std::wstring supplier;          // raw text, exactly as in the file
    std::wstring species;           // raw text, exactly as in the file
    std::wstring kgsText;           // one decimal place, e.g. "13.8"
    std::wstring priceText;         // four decimal places, e.g. "9.5000"
    double kgs = 0.0;               // for calculation only (the text above is what is stored and fingerprinted)
    double price = 0.0;
    std::wstring entryDate;         // ISO YYYY-MM-DD, or empty = the file had no date (never filled in)
    bool flagged = false;           // the unusual-price flag
    LineType storedType = LineType::Unset; // what the file said; Unset = the file had no type
};

inline std::vector<SheetRow> BuildSheetRows(const std::vector<Entry>& entries) {
    std::vector<SheetRow> rows;
    rows.reserve(entries.size());
    int n = 0;
    for (const Entry& e : entries) {
        SheetRow r;
        r.lineNo = ++n;
        r.supplier = e.supplier;
        r.species = e.product;
        r.kgsText = ToFixed(e.kgs, 1);
        r.priceText = ToFixed(e.price, 4);
        r.kgs = e.kgs;
        r.price = e.price;
        r.entryDate = e.date;
        r.flagged = e.priceFlagged;
        r.storedType = e.lineType;
        rows.push_back(r);
    }
    return rows;
}

// The text that is hashed: tag, finalised date, then one line per row. Fields are separated by the control character 0x1F and
// every line ends with LF; UTF-8 throughout. See proposal section 6.5 for what it deliberately leaves out.
inline std::string CanonicalSheetText(const std::wstring& finalizedDate, const std::vector<SheetRow>& rows) {
    const char kSep = '\x1f';
    std::string t = "FBMFP1";
    t += kSep;
    t += PortableWToUtf8(finalizedDate);
    t += '\n';
    for (const SheetRow& r : rows) {
        t += PortableWToUtf8(r.supplier); t += kSep;
        t += PortableWToUtf8(r.species); t += kSep;
        t += PortableWToUtf8(r.kgsText); t += kSep;
        t += PortableWToUtf8(r.priceText); t += kSep;
        t += PortableWToUtf8(r.entryDate); t += kSep;
        t += r.flagged ? '1' : '0'; t += kSep;
        if (r.storedType != LineType::Unset) t += PortableWToUtf8(std::wstring(1, LineTypeToCode(r.storedType))); // S / F / D; nothing when the file had no type
        t += '\n';
    }
    return t;
}

// 64 lower-case hex characters. Same rows in, same fingerprint out; any change to a quantity, name, date, flag, type or the row
// order changes it.
inline std::string SheetFingerprint(const std::wstring& finalizedDate, const std::vector<SheetRow>& rows) {
    return Sha256Hex(CanonicalSheetText(finalizedDate, rows));
}

// ---------------------------------------------------------------------------
// Line classification (proposal 13.2) and the calculation populations (13.4)
// ---------------------------------------------------------------------------

// What a row counts as when a figure is worked out. SaleByRule = the file had no type and the price is above zero, so it is
// treated as a sale by the compatibility rule; Sales History shows how many rows were classified this way.
enum class DerivedLine { Sale, SaleByRule, Fee, Distributed };

inline DerivedLine DeriveLine(const SheetRow& r) {
    switch (r.storedType) {
        case LineType::Sale: return DerivedLine::Sale;
        case LineType::Fee: return DerivedLine::Fee;
        case LineType::Distributed: return DerivedLine::Distributed;
        default: break;
    }
    return r.price < 0.00005 ? DerivedLine::Distributed : DerivedLine::SaleByRule;
}

inline bool IsSaleLine(const SheetRow& r) {
    const DerivedLine d = DeriveLine(r);
    return d == DerivedLine::Sale || d == DerivedLine::SaleByRule;
}

// A row together with the day it was finalised on (the entry date can differ from it).
struct DatedRow {
    std::wstring finalizedDate;
    SheetRow row;
};

// Inclusive date range on the ENTRY date, ISO text compares correctly. Empty fromDate / toDate = open on that side.
// With neither set there is no date filtering and undated rows are not an issue.
struct DateRange {
    std::wstring fromDate, toDate;
    bool Active() const { return !fromDate.empty() || !toDate.empty(); }
    bool Contains(const std::wstring& isoDate) const {
        if (isoDate.empty()) return false;
        if (!fromDate.empty() && isoDate < fromDate) return false;
        if (!toDate.empty() && isoDate > toDate) return false;
        return true;
    }
};

struct PriceStats {
    bool hasData = false;            // false = "no data" (not an error)
    size_t rows = 0;                 // qualifying rows
    double kgs = 0.0;                // sum of kg over qualifying rows
    double amount = 0.0;             // sum of kg x price
    double weightedAvg = 0.0;        // amount / kgs (0 when there is no data)
    double highest = 0.0, lowest = 0.0;
    std::wstring lastDate;           // the latest entry date with a qualifying row
    double lastWeightedPrice = 0.0;  // weighted price on that date
    double lastLow = 0.0, lastHigh = 0.0;
    size_t ruleClassifiedRows = 0;   // qualifying rows that were sales only by the compatibility rule
    size_t undatedLeftOut = 0;       // only counted when the range is active: rows that would have qualified but have no entry date
};

// Species price statistics (13.4): sale rows only, price above 0, kg above 0, name NOT a mixed lot, and - when a range is given -
// an entry date inside it. `speciesKeys` holds GroupKey values (the caller expands aliases); `isMixedKey` says whether a species
// key is flagged as a mixed or combined lot.
inline PriceStats SpeciesPriceStats(const std::vector<DatedRow>& rows, const std::set<std::wstring>& speciesKeys,
                                    const std::function<bool(const std::wstring&)>& isMixedKey, const DateRange& range) {
    PriceStats s;
    std::vector<const SheetRow*> used;
    for (const DatedRow& d : rows) {
        const SheetRow& r = d.row;
        const std::wstring key = GroupKey(r.species);
        if (!speciesKeys.count(key)) continue;
        if (isMixedKey && isMixedKey(key)) continue;
        if (!IsSaleLine(r) || r.price < 0.00005 || r.kgs <= 0.0) continue;
        if (range.Active() && r.entryDate.empty()) { s.undatedLeftOut++; continue; }
        if (range.Active() && !range.Contains(r.entryDate)) continue;
        used.push_back(&r);
    }
    if (used.empty()) return s;
    s.hasData = true;
    s.rows = used.size();
    s.highest = s.lowest = used[0]->price;
    for (const SheetRow* r : used) {
        s.kgs += r->kgs;
        s.amount += r->kgs * r->price;
        if (r->price > s.highest) s.highest = r->price;
        if (r->price < s.lowest) s.lowest = r->price;
        if (DeriveLine(*r) == DerivedLine::SaleByRule) s.ruleClassifiedRows++;
        if (r->entryDate > s.lastDate) s.lastDate = r->entryDate;
    }
    s.weightedAvg = s.kgs > 0.0 ? s.amount / s.kgs : 0.0;
    double lk = 0.0, la = 0.0;
    bool first = true;
    for (const SheetRow* r : used) {
        if (r->entryDate != s.lastDate) continue;
        lk += r->kgs;
        la += r->kgs * r->price;
        if (first || r->price < s.lastLow) s.lastLow = r->price;
        if (first || r->price > s.lastHigh) s.lastHigh = r->price;
        first = false;
    }
    s.lastWeightedPrice = lk > 0.0 ? la / lk : 0.0;
    return s;
}

struct SupplierTotals {
    double soldKgs = 0.0;       // sale rows, mixed lots included
    double grossSales = 0.0;
    double distributedKgs = 0.0; // shown separately, never part of sales
    double feeAmount = 0.0;     // handling fees: in neither sales nor sold kg
    size_t ruleClassifiedRows = 0;
    size_t undatedLeftOut = 0;  // only counted when the range is active
};

// Supplier gross sales and sold kg (13.4): sale rows including mixed lots; distributed and fee rows are reported separately.
inline SupplierTotals SupplierSalesTotals(const std::vector<DatedRow>& rows, const std::set<std::wstring>& supplierKeys,
                                          const DateRange& range) {
    SupplierTotals t;
    for (const DatedRow& d : rows) {
        const SheetRow& r = d.row;
        if (!supplierKeys.count(GroupKey(r.supplier))) continue;
        if (range.Active() && r.entryDate.empty()) { t.undatedLeftOut++; continue; }
        if (range.Active() && !range.Contains(r.entryDate)) continue;
        switch (DeriveLine(r)) {
            case DerivedLine::Sale:
            case DerivedLine::SaleByRule:
                t.soldKgs += r.kgs;
                t.grossSales += r.kgs * r.price;
                if (DeriveLine(r) == DerivedLine::SaleByRule) t.ruleClassifiedRows++;
                break;
            case DerivedLine::Distributed: t.distributedKgs += r.kgs; break;
            case DerivedLine::Fee: t.feeAmount += r.kgs * r.price; break;
        }
    }
    return t;
}
