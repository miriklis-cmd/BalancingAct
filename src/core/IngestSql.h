// IngestSql.h - Stage 4/6 of POSTGRES_INTEGRATION_PROPOSAL.md (v0.28.5). PORTABLE: no Windows calls, no database, no files.
//
// In plain words: turns one finalised day (already read from a .fbd file) into the SQL text that stores it in the database, and
// decides whether a day needs storing at all (new, changed, or already there). The command-line tool tools/fbm_loader.cpp is a
// thin wrapper around this; everything that can go wrong is here so it can be tested without a database.
//
// Rules (each has a test in tests/test_ingest_sql.cpp):
//   - A file is only used if its FINALIZED= date is present, is a real date, and matches the file name (YYYY-MM-DD.fbd). Otherwise
//     the file is reported and skipped; it is never repaired or guessed.
//   - A day is skipped (and reported) if any weight has more than one decimal place or any weight/price is negative or too large
//     for the column. Nothing is rounded or altered.
//   - One day = one transaction: delete the old copy of that day (if any), insert the day and its lines, append one log row.
//   - Text goes into SQL as quoted string literals with every quote doubled; control characters are refused.
//   - Day already stored with the same fingerprint and fingerprint version: nothing is written.
#pragma once

#include "SalesRows.h"

#include <cmath>
#include <map>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Strict UTF-8 -> wide text. Stores UTF-16 code units (so a character above U+FFFF becomes a surrogate pair), exactly as on
// Windows, so a day gets the same fingerprint whichever machine reads it. Returns false for invalid UTF-8.
// ---------------------------------------------------------------------------
inline bool StrictUtf8ToWide(const std::string& s, std::wstring& out) {
    out.clear();
    out.reserve(s.size());
    size_t i = 0;
    const size_t n = s.size();
    while (i < n) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        uint32_t cp = 0;
        size_t extra = 0;
        if (c < 0x80) { cp = c; extra = 0; }
        else if (c >= 0xC2 && c <= 0xDF) { cp = c & 0x1Fu; extra = 1; }
        else if (c >= 0xE0 && c <= 0xEF) { cp = c & 0x0Fu; extra = 2; }
        else if (c >= 0xF0 && c <= 0xF4) { cp = c & 0x07u; extra = 3; }
        else return false;
        for (size_t k = 1; k <= extra; k++) {
            if (i + k >= n) return false;
            const unsigned char cc = static_cast<unsigned char>(s[i + k]);
            if ((cc & 0xC0) != 0x80) return false;
            cp = (cp << 6) | (cc & 0x3Fu);
        }
        if (extra == 2 && cp < 0x800) return false;                       // overlong
        if (extra == 3 && (cp < 0x10000 || cp > 0x10FFFF)) return false;  // overlong or out of range
        if (cp >= 0xD800 && cp <= 0xDFFF) return false;                    // surrogates are not valid in UTF-8
        if (cp >= 0x10000) {
            const uint32_t v = cp - 0x10000;
            out.push_back(static_cast<wchar_t>(0xD800 + (v >> 10)));
            out.push_back(static_cast<wchar_t>(0xDC00 + (v & 0x3FF)));
        } else {
            out.push_back(static_cast<wchar_t>(cp));
        }
        i += extra + 1;
    }
    return true;
}

// ---------------------------------------------------------------------------
// SQL text helpers
// ---------------------------------------------------------------------------

// 'text' with quotes doubled. Returns false (and leaves out empty) if the text contains a control character (other than none),
// because those have no business in a supplier or species name.
inline bool SqlQuote(const std::wstring& w, std::string& out) {
    for (wchar_t c : w) {
        if (static_cast<unsigned>(c) < 0x20 || static_cast<unsigned>(c) == 0x7F) { out.clear(); return false; }
    }
    std::string u = PortableWToUtf8(w);
    std::string q = "'";
    for (char c : u) { if (c == '\'') q += "''"; else q += c; }
    q += "'";
    out = q;
    return true;
}
inline bool SqlQuoteAscii(const std::string& s, std::string& out) { return SqlQuote(std::wstring(s.begin(), s.end()), out); }

inline std::string SqlDateOrNull(const std::wstring& isoDate) {
    if (isoDate.empty()) return "NULL";
    return "'" + PortableWToUtf8(isoDate) + "'";
}

inline const char* SqlLineType(LineType t) {
    switch (t) {
        case LineType::Sale: return "'sale'";
        case LineType::Fee: return "'fee'";
        case LineType::Distributed: return "'distributed'";
        default: return "NULL";
    }
}

// ---------------------------------------------------------------------------
// One day, checked and ready
// ---------------------------------------------------------------------------
struct IngestDay {
    bool ok = false;
    std::string problem;                // when !ok: a short reason (no names or values)
    std::wstring finalizedDate;         // YYYY-MM-DD
    std::string sourceName;             // file name only
    std::string fingerprint;            // 64 hex
    std::vector<SheetRow> rows;
    int rowsWithoutDate = 0;
    int rowsDateDiffers = 0;            // entry date present but not equal to the finalised date (reported, never changed)
};

// Largest values the columns can hold (numeric(9,1) and numeric(12,4)); the app's own limits are far smaller.
inline bool IsWholeTenth(double kgs) {
    const double t = kgs * 10.0;
    return std::fabs(t - std::floor(t + 0.5)) < 1e-6;
}

// fileName: the name only, e.g. "2026-12-16.fbd". parsed: the result of ParseFbdContent for that file.
inline IngestDay PrepareIngestDay(const std::string& fileName, const FbdLoadResult& parsed) {
    IngestDay d;
    d.sourceName = fileName;
    if (!parsed.ok) { d.problem = "the file could not be read as a Fish Balance file"; return d; }
    if (parsed.finalizedDate.empty()) { d.problem = "the file has no valid FINALIZED= date (not a finalised day)"; return d; }
    const std::string expectedName = PortableWToUtf8(parsed.finalizedDate) + ".fbd";
    if (fileName != expectedName) { d.problem = "the file name does not match its FINALIZED= date"; return d; }
    d.finalizedDate = parsed.finalizedDate;
    d.rows = BuildSheetRows(parsed.entries);
    for (const SheetRow& r : d.rows) {
        if (r.kgs < 0.0 || r.price < 0.0) { d.problem = "a weight or price is negative"; return d; }
        if (r.kgs > 9999999.0 || r.price > 99999999.0) { d.problem = "a weight or price is too large to store"; return d; }
        if (!IsWholeTenth(r.kgs)) { d.problem = "a weight has more than one decimal place"; return d; }
        std::string q;
        if (!SqlQuote(r.supplier, q) || !SqlQuote(r.species, q)) { d.problem = "a name contains a control character"; return d; }
        if (r.supplier.empty() || r.species.empty()) { d.problem = "a supplier or species name is empty"; return d; }
        if (r.entryDate.empty()) d.rowsWithoutDate++;
        else if (r.entryDate != d.finalizedDate) d.rowsDateDiffers++;
    }
    d.fingerprint = SheetFingerprint(d.finalizedDate, d.rows);
    d.ok = true;
    return d;
}

// What the database already holds for a day.
struct KnownDay { std::string fingerprint; int version = 0; int entryCount = 0; };
enum class IngestAction { None, Insert, Replace };

inline IngestAction DecideIngest(const IngestDay& day, const std::map<std::string, KnownDay>& known) {
    auto it = known.find(PortableWToUtf8(day.finalizedDate));
    if (it == known.end()) return IngestAction::Insert;
    if (it->second.fingerprint == day.fingerprint && it->second.version == kFingerprintVersion) return IngestAction::None;
    return IngestAction::Replace;
}

// The SQL for one day: one transaction. The first statement refuses to continue if this is not the database and environment
// the operator named (so a script pointed at the wrong database changes nothing). `env` is "test" or "live".
inline bool BuildIngestSql(const IngestDay& day, IngestAction action, const std::map<std::string, KnownDay>& known,
                           const std::string& env, const std::string& hostLabel, const std::string& sourceLabel,
                           std::string& sql) {
    sql.clear();
    if (!day.ok || action == IngestAction::None) return false;
    if (env != "test" && env != "live") return false;
    const std::string dateLit = "'" + PortableWToUtf8(day.finalizedDate) + "'";
    std::string qSource, qHost, qLabel;
    if (!SqlQuoteAscii(day.sourceName, qSource) || !SqlQuoteAscii(hostLabel, qHost) || !SqlQuoteAscii(sourceLabel, qLabel)) return false;

    std::string s = "BEGIN;\n";
    s += "DO $check$ BEGIN IF current_database() <> 'fbm_" + env + "' OR (SELECT count(*) FROM fbm.environment WHERE env = '" + env +
         "') <> 1 OR (SELECT count(*) FROM fbm.environment) <> 1 THEN RAISE EXCEPTION 'wrong database or environment marker'; END IF; END $check$;\n";
    std::string oldFp = "NULL", oldCount = "NULL";
    if (action == IngestAction::Replace) {
        auto it = known.find(PortableWToUtf8(day.finalizedDate));
        if (it != known.end()) { oldFp = "'" + it->second.fingerprint + "'"; oldCount = std::to_string(it->second.entryCount); }
        s += "DELETE FROM fbm.sheet WHERE finalized_date = " + dateLit + ";\n";
    }
    s += "INSERT INTO fbm.sheet (finalized_date, source_name, source_fingerprint, fingerprint_version, entry_count, app_version) VALUES (" +
         dateLit + ", " + qSource + ", '" + day.fingerprint + "', " + std::to_string(kFingerprintVersion) + ", " +
         std::to_string(day.rows.size()) + ", 'fbm_loader');\n";
    // lines in batches so a large day does not become one enormous statement
    const size_t kBatch = 200;
    for (size_t start = 0; start < day.rows.size(); start += kBatch) {
        s += "INSERT INTO fbm.entry (finalized_date, line_no, supplier, species, kgs, price, entry_date, price_flagged, line_type_stored) VALUES\n";
        const size_t end = (start + kBatch < day.rows.size()) ? start + kBatch : day.rows.size();
        for (size_t i = start; i < end; i++) {
            const SheetRow& r = day.rows[i];
            std::string qs, qp;
            if (!SqlQuote(r.supplier, qs) || !SqlQuote(r.species, qp)) return false;
            s += "(" + dateLit + ", " + std::to_string(r.lineNo) + ", " + qs + ", " + qp + ", " + PortableWToUtf8(r.kgsText) + ", " +
                 PortableWToUtf8(r.priceText) + ", " + SqlDateOrNull(r.entryDate) + ", " + (r.flagged ? "true" : "false") + ", " +
                 SqlLineType(r.storedType) + ")" + (i + 1 < end ? ",\n" : ";\n");
        }
    }
    s += "INSERT INTO fbm.ingest_log (action, finalized_date, old_fingerprint, new_fingerprint, old_entry_count, new_entry_count, source_label, ingest_host, note) VALUES ('" +
         std::string(action == IngestAction::Insert ? "insert" : "replace") + "', " + dateLit + ", " + oldFp + ", '" + day.fingerprint + "', " + oldCount +
         ", " + std::to_string(day.rows.size()) + ", " + qLabel + ", " + qHost + ", NULL);\n";
    s += "COMMIT;\n";
    sql = s;
    return true;
}
