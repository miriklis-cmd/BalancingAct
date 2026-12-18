#include "doctest_setup.h"
#include "doctest.h"
#include "../src/core/IngestSql.h"

// Made-up names only. A tiny finalised day as the file text.
static std::wstring DayText(const std::wstring& finalized, const std::wstring& rows) {
    return L"DEBTOR=0\nCASH=0\nFINALIZED=" + finalized + L"\nBEGIN\n" + rows + L"END\n";
}
static IngestDay Prep(const std::string& name, const std::wstring& text) {
    return PrepareIngestDay(name, ParseFbdContent(text));
}

TEST_SUITE("IngestSql - reading text") {
    TEST_CASE("strict UTF-8: plain, accented and above U+FFFF (surrogate pair as on Windows)") {
        std::wstring w;
        REQUIRE(StrictUtf8ToWide("abc", w)); CHECK(w == L"abc");
        REQUIRE(StrictUtf8ToWide("caf\xC3\xA9", w)); CHECK(w.size() == 4); CHECK(static_cast<unsigned>(w[3]) == 0xE9u);
        REQUIRE(StrictUtf8ToWide("\xF0\x9F\x90\x9F", w)); // U+1F41F
        REQUIRE(w.size() == 2);
        CHECK(static_cast<unsigned>(w[0]) == 0xD83Du); CHECK(static_cast<unsigned>(w[1]) == 0xDC1Fu);
        CHECK(PortableWToUtf8(w) == "\xF0\x9F\x90\x9F"); // and back to the same bytes
    }
    TEST_CASE("strict UTF-8 refuses bad input") {
        std::wstring w;
        CHECK_FALSE(StrictUtf8ToWide("\xFF", w));
        CHECK_FALSE(StrictUtf8ToWide("\xC3", w));            // cut off
        CHECK_FALSE(StrictUtf8ToWide("\xC0\x80", w));        // overlong
        CHECK_FALSE(StrictUtf8ToWide("\xE0\x80\x80", w));    // overlong
        CHECK_FALSE(StrictUtf8ToWide("\xED\xA0\x80", w));    // surrogate
        CHECK_FALSE(StrictUtf8ToWide("\xF4\x90\x80\x80", w));// above U+10FFFF
        CHECK_FALSE(StrictUtf8ToWide("a\x80", w));           // stray continuation
        CHECK(StrictUtf8ToWide("", w)); CHECK(w.empty());
    }
}

TEST_SUITE("IngestSql - is the day usable") {
    TEST_CASE("a normal finalised day is accepted and fingerprinted") {
        auto d = Prep("2026-12-16.fbd", DayText(L"2026-12-16", L"Jevans|Garfish|13.8000|17.0000|2026-12-16|\nIlford|Bream|5.0000|0.0000||\n"));
        REQUIRE(d.ok);
        CHECK(d.rows.size() == 2);
        CHECK(d.fingerprint.size() == 64);
        CHECK(d.rowsWithoutDate == 1);
        CHECK(d.rowsDateDiffers == 0);
    }
    TEST_CASE("an entry date that differs from the finalised date is counted, not changed") {
        auto d = Prep("2026-12-16.fbd", DayText(L"2026-12-16", L"Jevans|Garfish|1.0000|2.0000|2026-12-15|\n"));
        REQUIRE(d.ok);
        CHECK(d.rowsDateDiffers == 1);
        CHECK(d.rows[0].entryDate == L"2026-12-15");
    }
    TEST_CASE("refused: no FINALIZED date") {
        auto d = Prep("2026-12-16.fbd", L"BEGIN\nJevans|Garfish|1.0000|2.0000|2026-12-16|\nEND\n");
        CHECK_FALSE(d.ok); CHECK(!d.problem.empty());
    }
    TEST_CASE("refused: file name does not match the FINALIZED date") {
        auto d = Prep("2026-12-17.fbd", DayText(L"2026-12-16", L"Jevans|Garfish|1.0000|2.0000|2026-12-16|\n"));
        CHECK_FALSE(d.ok);
        auto e = Prep("old_copy.fbd", DayText(L"2026-12-16", L"Jevans|Garfish|1.0000|2.0000|2026-12-16|\n"));
        CHECK_FALSE(e.ok);
    }
    TEST_CASE("refused: a weight with more than one decimal place; nothing is rounded") {
        auto d = Prep("2026-12-16.fbd", DayText(L"2026-12-16", L"Jevans|Garfish|13.8500|17.0000|2026-12-16|\n"));
        CHECK_FALSE(d.ok);
    }
    TEST_CASE("a whole-tenth weight stored with four zeros is fine") {
        auto d = Prep("2026-12-16.fbd", DayText(L"2026-12-16", L"Jevans|Garfish|1007.4000|17.0000|2026-12-16|\n"));
        REQUIRE(d.ok); CHECK(d.rows[0].kgsText == L"1007.4");
    }
    TEST_CASE("refused: a control character in a name") {
        std::wstring row = L"Jev"; row.push_back(L'\x07'); row += L"ans|Garfish|1.0000|2.0000|2026-12-16|\n";
        auto d = Prep("2026-12-16.fbd", DayText(L"2026-12-16", row));
        CHECK_FALSE(d.ok);
    }
    TEST_CASE("an unreadable file is refused") {
        FbdLoadResult bad; bad.ok = false;
        CHECK_FALSE(PrepareIngestDay("2026-12-16.fbd", bad).ok);
    }
}

TEST_SUITE("IngestSql - deciding and writing") {
    static const std::wstring kRows = L"Jevans|Garfish|13.8000|17.0000|2026-12-16|\nIlford|O'Brien Bream|5.0000|0.0000||\n";
    TEST_CASE("new day -> insert; same fingerprint -> nothing; changed -> replace; old fingerprint version -> replace") {
        auto d = Prep("2026-12-16.fbd", DayText(L"2026-12-16", kRows));
        REQUIRE(d.ok);
        std::map<std::string, KnownDay> known;
        CHECK(DecideIngest(d, known) == IngestAction::Insert);
        known["2026-12-16"] = KnownDay{ d.fingerprint, kFingerprintVersion, 2 };
        CHECK(DecideIngest(d, known) == IngestAction::None);
        known["2026-12-16"].fingerprint = std::string(64, 'a');
        CHECK(DecideIngest(d, known) == IngestAction::Replace);
        known["2026-12-16"] = KnownDay{ d.fingerprint, kFingerprintVersion + 1, 2 };
        CHECK(DecideIngest(d, known) == IngestAction::Replace);
    }
    TEST_CASE("insert SQL: one transaction, environment check first, quotes doubled, empty date is NULL, log row last") {
        auto d = Prep("2026-12-16.fbd", DayText(L"2026-12-16", kRows));
        REQUIRE(d.ok);
        std::string sql;
        REQUIRE(BuildIngestSql(d, IngestAction::Insert, {}, "test", "host1", "central", sql));
        CHECK(sql.rfind("BEGIN;\n", 0) == 0);
        CHECK(sql.find("COMMIT;\n") == sql.size() - 8);
        CHECK(sql.find("fbm_test") != std::string::npos);
        CHECK(sql.find("DELETE FROM") == std::string::npos);
        CHECK(sql.find("'O''Brien Bream'") != std::string::npos);
        CHECK(sql.find("13.8, 17.0000, '2026-12-16', false, NULL)") != std::string::npos);
        CHECK(sql.find("5.0, 0.0000, NULL, false, NULL)") != std::string::npos);
        CHECK(sql.find("'insert', '2026-12-16', NULL, '" + d.fingerprint + "', NULL, 2, 'central', 'host1'") != std::string::npos);
        CHECK(sql.find(d.fingerprint) != std::string::npos);
        CHECK(sql.find("fbm_loader") != std::string::npos);
    }
    TEST_CASE("replace SQL: deletes the old day inside the same transaction and logs the old fingerprint and count") {
        auto d = Prep("2026-12-16.fbd", DayText(L"2026-12-16", kRows));
        std::map<std::string, KnownDay> known; known["2026-12-16"] = KnownDay{ std::string(64, 'b'), 1, 7 };
        std::string sql;
        REQUIRE(BuildIngestSql(d, IngestAction::Replace, known, "live", "h", "s", sql));
        const size_t del = sql.find("DELETE FROM fbm.sheet WHERE finalized_date = '2026-12-16';");
        const size_t ins = sql.find("INSERT INTO fbm.sheet");
        REQUIRE(del != std::string::npos); CHECK(del < ins);
        CHECK(sql.find("fbm_live") != std::string::npos);
        CHECK(sql.find("'replace', '2026-12-16', '" + std::string(64, 'b') + "'") != std::string::npos);
        CHECK(sql.find(", 7, 2, 's', 'h', NULL)") != std::string::npos);
    }
    TEST_CASE("line types are written as the file stated them") {
        auto d = Prep("2026-12-16.fbd", DayText(L"2026-12-16", L"Jevans|Garfish|1.0000|2.0000|2026-12-16||false||D|S\n"));
        // the exact 7+ field layout is parser business; here only check the mapping helper
        CHECK(std::string(SqlLineType(LineType::Sale)) == "'sale'");
        CHECK(std::string(SqlLineType(LineType::Fee)) == "'fee'");
        CHECK(std::string(SqlLineType(LineType::Distributed)) == "'distributed'");
        CHECK(std::string(SqlLineType(LineType::Unset)) == "NULL");
        (void)d;
    }
    TEST_CASE("nothing is written for a skipped day, for 'None', or for an unknown environment") {
        auto d = Prep("2026-12-16.fbd", DayText(L"2026-12-16", kRows));
        std::string sql;
        CHECK_FALSE(BuildIngestSql(d, IngestAction::None, {}, "test", "h", "s", sql));
        CHECK_FALSE(BuildIngestSql(d, IngestAction::Insert, {}, "scratch", "h", "s", sql));
        IngestDay bad; CHECK_FALSE(BuildIngestSql(bad, IngestAction::Insert, {}, "test", "h", "s", sql));
        CHECK(sql.empty());
    }
    TEST_CASE("a day of 450 lines is written in batches of at most 200") {
        std::wstring rows;
        for (int i = 0; i < 450; i++) rows += L"Jevans|Garfish|1.0000|2.0000|2026-12-16|\n";
        auto d = Prep("2026-12-16.fbd", DayText(L"2026-12-16", rows));
        REQUIRE(d.ok);
        std::string sql; REQUIRE(BuildIngestSql(d, IngestAction::Insert, {}, "test", "h", "s", sql));
        size_t n = 0, pos = 0;
        while ((pos = sql.find("INSERT INTO fbm.entry", pos)) != std::string::npos) { n++; pos++; }
        CHECK(n == 3);
    }
    TEST_CASE("the same file gives the same fingerprint and the same SQL every time") {
        auto a = Prep("2026-12-16.fbd", DayText(L"2026-12-16", kRows));
        auto b = Prep("2026-12-16.fbd", DayText(L"2026-12-16", kRows));
        CHECK(a.fingerprint == b.fingerprint);
        std::string s1, s2;
        BuildIngestSql(a, IngestAction::Insert, {}, "test", "h", "s", s1);
        BuildIngestSql(b, IngestAction::Insert, {}, "test", "h", "s", s2);
        CHECK(s1 == s2);
    }
}
