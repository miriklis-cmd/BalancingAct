#include "doctest_setup.h"
#include "doctest.h"
#include "../src/core/SalesRows.h"

namespace {
Entry MakeEntry(const wchar_t* sup, const wchar_t* sp, double kg, double price, const wchar_t* date = L"2026-12-01", LineType t = LineType::Unset) {
    Entry e;
    e.supplier = sup;
    e.product = sp;
    e.kgs = kg;
    e.price = price;
    e.date = date;
    e.lineType = t;
    return e;
}
std::vector<DatedRow> Dated(const std::vector<Entry>& es, const wchar_t* fin = L"2026-12-01") {
    std::vector<DatedRow> out;
    for (const SheetRow& r : BuildSheetRows(es)) out.push_back({ fin, r });
    return out;
}
bool NoneMixed(const std::wstring&) { return false; }
}

TEST_SUITE("Sha256Hex") {
    TEST_CASE("standard test vectors") {
        CHECK(Sha256Hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
        CHECK(Sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        CHECK(Sha256Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"); // two-block message
        CHECK(Sha256Hex(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    }
}

TEST_SUITE("BuildSheetRows and the fingerprint") {
    TEST_CASE("rows keep file order, raw names and fixed-decimal text") {
        std::vector<Entry> es = { MakeEntry(L"Jevans & Son", L"King George Whiting", 13.8, 9.5), MakeEntry(L"Ilford", L"Squid", 24.0, 0.0, L"") };
        const std::vector<SheetRow> rows = BuildSheetRows(es);
        REQUIRE(rows.size() == 2);
        CHECK(rows[0].lineNo == 1);
        CHECK(rows[0].supplier == L"Jevans & Son");
        CHECK(rows[0].kgsText == L"13.8");
        CHECK(rows[0].priceText == L"9.5000");
        CHECK(rows[1].lineNo == 2);
        CHECK(rows[1].kgsText == L"24.0");
        CHECK(rows[1].priceText == L"0.0000");
        CHECK(rows[1].entryDate.empty()); // never filled in
    }
    TEST_CASE("fingerprint is 64 hex characters and repeatable") {
        const std::vector<SheetRow> rows = BuildSheetRows({ MakeEntry(L"A", L"B", 1.0, 2.0) });
        const std::string f = SheetFingerprint(L"2026-12-01", rows);
        CHECK(f.size() == 64);
        CHECK(f == SheetFingerprint(L"2026-12-01", rows));
        for (char c : f) CHECK(((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')));
    }
    TEST_CASE("anything the Price Guide can show changes the fingerprint") {
        const std::vector<Entry> base = { MakeEntry(L"A", L"B", 1.0, 2.0), MakeEntry(L"C", L"D", 3.0, 4.0) };
        const std::string f0 = SheetFingerprint(L"2026-12-01", BuildSheetRows(base));
        auto changed = [&](auto edit) { std::vector<Entry> e = base; edit(e); return SheetFingerprint(L"2026-12-01", BuildSheetRows(e)) != f0; };
        CHECK(SheetFingerprint(L"2026-12-02", BuildSheetRows(base)) != f0); // the day
        CHECK(changed([](std::vector<Entry>& e) { e[0].supplier = L"A2"; }));
        CHECK(changed([](std::vector<Entry>& e) { e[0].product = L"B2"; }));
        CHECK(changed([](std::vector<Entry>& e) { e[0].kgs = 1.1; }));
        CHECK(changed([](std::vector<Entry>& e) { e[0].price = 2.0001; }));
        CHECK(changed([](std::vector<Entry>& e) { e[0].date = L"2026-11-30"; }));
        CHECK(changed([](std::vector<Entry>& e) { e[0].priceFlagged = true; }));
        CHECK(changed([](std::vector<Entry>& e) { e[0].lineType = LineType::Fee; }));
        CHECK(changed([](std::vector<Entry>& e) { e[0].lineType = LineType::Sale; })); // an explicit Sale differs from "no type"
        CHECK(changed([](std::vector<Entry>& e) { std::swap(e[0], e[1]); })); // row order
        CHECK(changed([](std::vector<Entry>& e) { e.pop_back(); }));
    }
    TEST_CASE("notes, books and the typed kgs expression do not change it") {
        const std::vector<Entry> base = { MakeEntry(L"A", L"B", 48.0, 2.0) };
        const std::string f0 = SheetFingerprint(L"2026-12-01", BuildSheetRows(base));
        std::vector<Entry> e = base;
        e[0].notes = L"a note";
        e[0].book = L"Cash1";
        e[0].bookType = L'C';
        e[0].kgsExpr = L"24+24";
        CHECK(SheetFingerprint(L"2026-12-01", BuildSheetRows(e)) == f0);
    }
    TEST_CASE("a price that differs only below four decimals gives the same fingerprint") {
        CHECK(SheetFingerprint(L"2026-12-01", BuildSheetRows({ MakeEntry(L"A", L"B", 1.0, 2.00001) })) ==
              SheetFingerprint(L"2026-12-01", BuildSheetRows({ MakeEntry(L"A", L"B", 1.0, 2.0) })));
    }
    TEST_CASE("a row with no stored type ends its line with nothing after the last separator") {
        const std::string t = CanonicalSheetText(L"2026-12-01", BuildSheetRows({ MakeEntry(L"A", L"B", 1.0, 2.0) }));
        CHECK(t.size() >= 2);
        CHECK(t.substr(t.size() - 2) == std::string("\x1f\n"));
    }
    TEST_CASE("names with accents and ampersands survive (UTF-8)") {
        const std::string t = CanonicalSheetText(L"2026-12-01", BuildSheetRows({ MakeEntry(L"Caf\u00e9 & Co", L"Squid", 1.0, 1.0) }));
        CHECK(t.find("Caf\xc3\xa9 & Co") != std::string::npos);
        CHECK(t.rfind("FBMFP1", 0) == 0);
    }
}

TEST_SUITE("line classification") {
    TEST_CASE("stored types win; an absent type is decided by price") {
        SheetRow r;
        r.price = 5.0;
        r.storedType = LineType::Fee;
        CHECK(DeriveLine(r) == DerivedLine::Fee);
        r.storedType = LineType::Distributed;
        CHECK(DeriveLine(r) == DerivedLine::Distributed);
        r.storedType = LineType::Sale;
        CHECK(DeriveLine(r) == DerivedLine::Sale);
        r.storedType = LineType::Unset;
        CHECK(DeriveLine(r) == DerivedLine::SaleByRule);
        r.price = 0.0;
        CHECK(DeriveLine(r) == DerivedLine::Distributed);
    }
    TEST_CASE("a stored Sale at price 0 stays a sale line but never enters price statistics") {
        const std::vector<DatedRow> rows = Dated({ MakeEntry(L"A", L"Squid", 10.0, 0.0, L"2026-12-01", LineType::Sale) });
        CHECK(IsSaleLine(rows[0].row));
        CHECK_FALSE(SpeciesPriceStats(rows, { GroupKey(L"Squid") }, NoneMixed, DateRange()).hasData);
    }
}

TEST_SUITE("species price statistics") {
    const std::set<std::wstring> squid = { GroupKey(L"Squid") };

    TEST_CASE("weighted average is sum(kg x price) / sum(kg)") {
        const auto rows = Dated({ MakeEntry(L"A", L"Squid", 10.0, 10.0, L"2026-12-01", LineType::Sale),
                                  MakeEntry(L"B", L"squid ", 30.0, 6.0, L"2026-12-01", LineType::Sale) }); // same species after GroupKey
        const PriceStats s = SpeciesPriceStats(rows, squid, NoneMixed, DateRange());
        REQUIRE(s.hasData);
        CHECK(s.rows == 2);
        CHECK(s.kgs == doctest::Approx(40.0));
        CHECK(s.weightedAvg == doctest::Approx(7.0)); // (100 + 180) / 40
        CHECK(s.highest == doctest::Approx(10.0));
        CHECK(s.lowest == doctest::Approx(6.0));
    }
    TEST_CASE("distributed, fee, zero price and zero kg rows are excluded") {
        const auto rows = Dated({ MakeEntry(L"A", L"Squid", 10.0, 10.0, L"2026-12-01", LineType::Sale),
                                  MakeEntry(L"A", L"Squid", 40.0, 0.0, L"2026-12-01", LineType::Distributed),
                                  MakeEntry(L"A", L"Squid", 40.0, 0.80, L"2026-12-01", LineType::Fee),
                                  MakeEntry(L"A", L"Squid", 5.0, 0.0),             // legacy $0: distributed by rule
                                  MakeEntry(L"A", L"Squid", 0.0, 99.0, L"2026-12-01", LineType::Sale) }); // zero kg
        const PriceStats s = SpeciesPriceStats(rows, squid, NoneMixed, DateRange());
        CHECK(s.rows == 1);
        CHECK(s.weightedAvg == doctest::Approx(10.0));
        CHECK(s.highest == doctest::Approx(10.0)); // the 99.00 zero-kg row did not become the highest
    }
    TEST_CASE("no qualifying rows is 'no data', not an error") {
        const PriceStats s = SpeciesPriceStats({}, squid, NoneMixed, DateRange());
        CHECK_FALSE(s.hasData);
        CHECK(s.weightedAvg == 0.0);
    }
    TEST_CASE("a mixed-lot species never enters price statistics") {
        const auto rows = Dated({ MakeEntry(L"A", L"Mixed", 10.0, 3.0, L"2026-12-01", LineType::Sale) });
        const std::set<std::wstring> mixed = { GroupKey(L"Mixed") };
        auto isMixed = [](const std::wstring& k) { return k == GroupKey(L"Mixed"); };
        CHECK_FALSE(SpeciesPriceStats(rows, mixed, isMixed, DateRange()).hasData);
        CHECK(SpeciesPriceStats(rows, mixed, NoneMixed, DateRange()).hasData); // control: only the flag excludes it
    }
    TEST_CASE("date range is inclusive on both ends and uses the entry date") {
        const auto rows = Dated({ MakeEntry(L"A", L"Squid", 1.0, 1.0, L"2026-11-30", LineType::Sale),
                                  MakeEntry(L"A", L"Squid", 1.0, 2.0, L"2026-12-01", LineType::Sale),
                                  MakeEntry(L"A", L"Squid", 1.0, 3.0, L"2026-12-03", LineType::Sale),
                                  MakeEntry(L"A", L"Squid", 1.0, 4.0, L"2026-12-04", LineType::Sale) }, L"2026-12-09");
        DateRange r;
        r.fromDate = L"2026-12-01";
        r.toDate = L"2026-12-03";
        const PriceStats s = SpeciesPriceStats(rows, squid, NoneMixed, r);
        CHECK(s.rows == 2);
        CHECK(s.lowest == doctest::Approx(2.0));
        CHECK(s.highest == doctest::Approx(3.0));
        CHECK(s.lastDate == L"2026-12-03");
    }
    TEST_CASE("undated rows are left out of a date-filtered result and counted") {
        const auto rows = Dated({ MakeEntry(L"A", L"Squid", 1.0, 2.0, L"", LineType::Sale),
                                  MakeEntry(L"A", L"Squid", 1.0, 3.0, L"2026-12-01", LineType::Sale) });
        DateRange r;
        r.fromDate = L"2026-01-01";
        const PriceStats filtered = SpeciesPriceStats(rows, squid, NoneMixed, r);
        CHECK(filtered.rows == 1);
        CHECK(filtered.undatedLeftOut == 1);
        const PriceStats unfiltered = SpeciesPriceStats(rows, squid, NoneMixed, DateRange());
        CHECK(unfiltered.rows == 2);          // no range: nothing to leave out
        CHECK(unfiltered.undatedLeftOut == 0);
    }
    TEST_CASE("last sale on the latest date: day's weighted price and low-high range") {
        const auto rows = Dated({ MakeEntry(L"A", L"Squid", 10.0, 5.0, L"2026-12-01", LineType::Sale),
                                  MakeEntry(L"B", L"Squid", 10.0, 8.0, L"2026-12-02", LineType::Sale),
                                  MakeEntry(L"C", L"Squid", 30.0, 4.0, L"2026-12-02", LineType::Sale) });
        const PriceStats s = SpeciesPriceStats(rows, squid, NoneMixed, DateRange());
        CHECK(s.lastDate == L"2026-12-02");
        CHECK(s.lastWeightedPrice == doctest::Approx(5.0)); // (80 + 120) / 40
        CHECK(s.lastLow == doctest::Approx(4.0));
        CHECK(s.lastHigh == doctest::Approx(8.0));
    }
    TEST_CASE("rows that are sales only by the compatibility rule are counted") {
        const auto rows = Dated({ MakeEntry(L"A", L"Squid", 10.0, 5.0),                              // legacy, no type
                                  MakeEntry(L"A", L"Squid", 10.0, 6.0, L"2026-12-01", LineType::Sale) });
        const PriceStats s = SpeciesPriceStats(rows, squid, NoneMixed, DateRange());
        CHECK(s.rows == 2);
        CHECK(s.ruleClassifiedRows == 1);
    }
    TEST_CASE("only the species asked for (and its aliases) are used") {
        const auto rows = Dated({ MakeEntry(L"A", L"Squid", 10.0, 5.0, L"2026-12-01", LineType::Sale),
                                  MakeEntry(L"A", L"Calamari", 10.0, 9.0, L"2026-12-01", LineType::Sale) });
        CHECK(SpeciesPriceStats(rows, squid, NoneMixed, DateRange()).rows == 1);
        CHECK(SpeciesPriceStats(rows, { GroupKey(L"Squid"), GroupKey(L"Calamari") }, NoneMixed, DateRange()).rows == 2);
    }
}

TEST_SUITE("supplier totals") {
    TEST_CASE("sales include mixed lots; distributed and fees are reported apart") {
        const auto rows = Dated({ MakeEntry(L"Jevans", L"Squid", 10.0, 5.0, L"2026-12-01", LineType::Sale),
                                  MakeEntry(L"Jevans", L"Mixed", 20.0, 2.0, L"2026-12-01", LineType::Sale),
                                  MakeEntry(L"Jevans", L"Squid", 40.0, 0.0, L"2026-12-01", LineType::Distributed),
                                  MakeEntry(L"Jevans", L"Squid", 40.0, 0.80, L"2026-12-01", LineType::Fee),
                                  MakeEntry(L"Ilford", L"Squid", 99.0, 9.0, L"2026-12-01", LineType::Sale) });
        const SupplierTotals t = SupplierSalesTotals(rows, { GroupKey(L"Jevans") }, DateRange());
        CHECK(t.soldKgs == doctest::Approx(30.0));
        CHECK(t.grossSales == doctest::Approx(90.0)); // 50 + 40
        CHECK(t.distributedKgs == doctest::Approx(40.0));
        CHECK(t.feeAmount == doctest::Approx(32.0));
    }
    TEST_CASE("supplier names group like the rest of the app (case, spacing, punctuation)") {
        const auto rows = Dated({ MakeEntry(L"J T Gray", L"Squid", 1.0, 1.0, L"2026-12-01", LineType::Sale),
                                  MakeEntry(L"jt gray", L"Squid", 1.0, 1.0, L"2026-12-01", LineType::Sale) });
        CHECK(SupplierSalesTotals(rows, { GroupKey(L"JT GRAY") }, DateRange()).soldKgs == doctest::Approx(2.0));
    }
    TEST_CASE("date filter and undated disclosure work the same as for species") {
        const auto rows = Dated({ MakeEntry(L"A", L"Squid", 1.0, 1.0, L"", LineType::Sale),
                                  MakeEntry(L"A", L"Squid", 2.0, 1.0, L"2026-12-05", LineType::Sale),
                                  MakeEntry(L"A", L"Squid", 4.0, 1.0, L"2026-11-05", LineType::Sale) });
        DateRange r;
        r.fromDate = L"2026-12-01";
        const SupplierTotals t = SupplierSalesTotals(rows, { GroupKey(L"A") }, r);
        CHECK(t.soldKgs == doctest::Approx(2.0));
        CHECK(t.undatedLeftOut == 1);
    }
    TEST_CASE("rule-classified sale rows are counted") {
        const auto rows = Dated({ MakeEntry(L"A", L"Squid", 1.0, 3.0), MakeEntry(L"A", L"Squid", 1.0, 0.0) });
        const SupplierTotals t = SupplierSalesTotals(rows, { GroupKey(L"A") }, DateRange());
        CHECK(t.ruleClassifiedRows == 1);
        CHECK(t.soldKgs == doctest::Approx(1.0));
        CHECK(t.distributedKgs == doctest::Approx(1.0)); // the legacy $0 row
    }
}
