#include "doctest_setup.h"
#include "doctest.h"
#include "../src/core/FishBalanceCore.h"

namespace {
// Shared fixture used across several test cases below:
//   Jbrown / Garfish  : 10kg @ $5, 5kg @ $5   (same price, should merge)
//   Jbrown / Snapper  : 2kg @ $20
//   Wgreen    / Garfish  : 8kg @ $6
std::vector<Entry> MakeFixture() {
    std::vector<Entry> entries;
    Entry e1; e1.supplier = L"Jbrown"; e1.product = L"Garfish"; e1.kgs = 10; e1.price = 5;
    Entry e2; e2.supplier = L"Jbrown"; e2.product = L"Garfish"; e2.kgs = 5;  e2.price = 5;
    Entry e3; e3.supplier = L"Jbrown"; e3.product = L"Snapper"; e3.kgs = 2;  e3.price = 20;
    Entry e4; e4.supplier = L"Wgreen";    e4.product = L"Garfish"; e4.kgs = 8;  e4.price = 6;
    entries.push_back(e1);
    entries.push_back(e2);
    entries.push_back(e3);
    entries.push_back(e4);
    return entries;
}
}

TEST_SUITE("BuildBreakdownData") {
    TEST_CASE("groups by Supplier -> Species -> Price, sorted alphabetically, "
              "with correct subtotals") {
        auto data = BuildBreakdownData(MakeFixture());
        REQUIRE(data.size() == 2); // Jbrown, Wgreen (alphabetical)
        CHECK(data[0].supplier == L"Jbrown");
        CHECK(data[1].supplier == L"Wgreen");

        // Jbrown's total: 10*5 + 5*5 + 2*20 = 50+25+40 = 115
        CHECK(data[0].totalKgs == 17); // 10+5+2
        CHECK(data[0].totalAmt == doctest::Approx(115));

        // Within Jbrown, Garfish's two same-price rows should merge into
        // one PriceLine at $5 (this is exactly what feeds the Breakdown
        // tab's per-price grouping and the printed report).
        REQUIRE(data[0].products.size() == 2); // Garfish, Snapper
        CHECK(data[0].products[0].species == L"Garfish");
        REQUIRE(data[0].products[0].prices.size() == 1); // merged into one price line
        CHECK(data[0].products[0].prices[0].price == 5);
        CHECK(data[0].products[0].prices[0].kgs == 15); // 10+5

        CHECK(data[1].supplier == L"Wgreen");
        CHECK(data[1].totalKgs == 8);
        CHECK(data[1].totalAmt == doctest::Approx(48));
    }

    TEST_CASE("empty entries produces an empty breakdown") {
        auto data = BuildBreakdownData({});
        CHECK(data.empty());
    }

    TEST_CASE("different prices for the same supplier/species stay as "
              "separate price lines, sorted ascending") {
        std::vector<Entry> entries;
        Entry a; a.supplier = L"S"; a.product = L"P"; a.kgs = 1; a.price = 10;
        Entry b; b.supplier = L"S"; b.product = L"P"; b.kgs = 2; b.price = 5;
        entries.push_back(a);
        entries.push_back(b);
        auto data = BuildBreakdownData(entries);
        REQUIRE(data.size() == 1);
        REQUIRE(data[0].products.size() == 1);
        REQUIRE(data[0].products[0].prices.size() == 2);
        CHECK(data[0].products[0].prices[0].price == 5);  // ascending
        CHECK(data[0].products[0].prices[1].price == 10);
    }
}

TEST_SUITE("ComputeGroupedTotals - v0.9.1 regression: the Total Overview column bug") {
    // This is the exact computation behind the v0.9.1 bug where the Total
    // Overview tab's "Total ($)" column was actually showing Kgs, because
    // the list view was missing a column, not because this math was wrong.
    // This test pins down that the math itself has always been correct -
    // the fix was in main.cpp's column definitions, not here.
    TEST_CASE("grouping by supplier produces correct Kgs and dollar totals "
              "per supplier, plus a correct grand total") {
        auto result = ComputeGroupedTotals(MakeFixture(), /*bySupplier=*/true);
        REQUIRE(result.rows.size() == 2);
        CHECK(result.rows[0].key == L"Jbrown");
        CHECK(result.rows[0].kgs == 17);
        CHECK(result.rows[0].amt == doctest::Approx(115));
        CHECK(result.rows[1].key == L"Wgreen");
        CHECK(result.rows[1].kgs == 8);
        CHECK(result.rows[1].amt == doctest::Approx(48));
        CHECK(result.grandKgs == 25);           // 17+8
        CHECK(result.grandAmt == doctest::Approx(163)); // 115+48
    }

    TEST_CASE("grouping by species instead of supplier") {
        auto result = ComputeGroupedTotals(MakeFixture(), /*bySupplier=*/false);
        REQUIRE(result.rows.size() == 2); // Garfish, Snapper
        for (auto& row : result.rows) {
            if (row.key == L"Garfish") {
                CHECK(row.kgs == 23); // 10+5+8 across both suppliers
                CHECK(row.amt == doctest::Approx(50 + 25 + 48));
            }
        }
    }

    TEST_CASE("empty entries produces zero grand totals and no rows") {
        auto result = ComputeGroupedTotals({}, true);
        CHECK(result.rows.empty());
        CHECK(result.grandKgs == 0);
        CHECK(result.grandAmt == 0);
    }
}

TEST_SUITE("ComputeSpeciesStats") {
    TEST_CASE("computes Kgs/Total plus average/highest/lowest price per species") {
        auto result = ComputeSpeciesStats(MakeFixture());
        REQUIRE(result.rows.size() == 2); // Garfish, Snapper

        bool foundGarfish = false;
        for (auto& row : result.rows) {
            if (row.species == L"Garfish") {
                foundGarfish = true;
                CHECK(row.kgs == 23);  // 10+5+8
                CHECK(row.amt == doctest::Approx(50 + 25 + 48));
                // Prices seen for Garfish: 5, 5, 6 -> avg 16/3
                CHECK(row.avgPrice == doctest::Approx((5.0 + 5.0 + 6.0) / 3.0));
                CHECK(row.maxPrice == 6);
                CHECK(row.minPrice == 5);
            }
        }
        CHECK(foundGarfish);
    }

    TEST_CASE("a species with only one entry has avg == max == min == that price") {
        std::vector<Entry> entries;
        Entry e; e.supplier = L"S"; e.product = L"Only"; e.kgs = 1; e.price = 7;
        entries.push_back(e);
        auto result = ComputeSpeciesStats(entries);
        REQUIRE(result.rows.size() == 1);
        CHECK(result.rows[0].avgPrice == 7);
        CHECK(result.rows[0].maxPrice == 7);
        CHECK(result.rows[0].minPrice == 7);
    }

    TEST_CASE("average price is NOT quantity-weighted (a documented business "
              "rule, not a bug - see BUSINESS_RULES.md)") {
        // Two entries at very different weights but we still want a simple
        // mean of the price values, not total$/totalKg.
        std::vector<Entry> entries;
        Entry a; a.supplier = L"S"; a.product = L"P"; a.kgs = 1000; a.price = 1;
        Entry b; b.supplier = L"S"; b.product = L"P"; b.kgs = 1;    b.price = 9;
        entries.push_back(a);
        entries.push_back(b);
        auto result = ComputeSpeciesStats(entries);
        REQUIRE(result.rows.size() == 1);
        // Simple mean of (1, 9) = 5, NOT the quantity-weighted
        // (1000*1 + 1*9) / 1001 =~ 1.008
        CHECK(result.rows[0].avgPrice == doctest::Approx(5.0));
    }
}

TEST_SUITE("ComputeSpeciesStats v0.25.21 rules") {
    TEST_CASE("sale + distributed kgs count, the fee row's kgs do not; $0 and fee rows stay out of price figures") {
        std::vector<Entry> entries;
        Entry sale; sale.supplier = L"A"; sale.product = L"Sardine"; sale.kgs = 121; sale.price = 29;
        Entry fee;  fee.supplier = L"Inlet Co"; fee.product = L"Sardine"; fee.kgs = 121; fee.price = 1; fee.lineType = LineType::Fee;
        Entry dist; dist.supplier = L"A"; dist.product = L"Sardine"; dist.kgs = 121; dist.price = 0;
        entries.push_back(sale); entries.push_back(fee); entries.push_back(dist);
        auto r = ComputeSpeciesStats(entries);
        REQUIRE(r.rows.size() == 1);
        CHECK(r.rows[0].kgs == doctest::Approx(242.0));
        CHECK(r.rows[0].amt == doctest::Approx(121 * 29 + 121 * 1)); // $ still counts every row
        CHECK(r.rows[0].avgPrice == doctest::Approx(29.0));
        CHECK(r.rows[0].wtdAvgPrice == doctest::Approx(29.0));
        CHECK(r.rows[0].maxPrice == 29);
        CHECK(r.rows[0].minPrice == 29);
        CHECK(r.grandKgs == doctest::Approx(242.0));
    }
    TEST_CASE("weighted average is by kg and sits beside the plain mean") {
        std::vector<Entry> entries;
        Entry a; a.supplier = L"S"; a.product = L"P"; a.kgs = 1000; a.price = 1;
        Entry b; b.supplier = L"S"; b.product = L"P"; b.kgs = 1;    b.price = 9;
        entries.push_back(a); entries.push_back(b);
        auto r = ComputeSpeciesStats(entries);
        REQUIRE(r.rows.size() == 1);
        CHECK(r.rows[0].avgPrice == doctest::Approx(5.0));                     // plain mean, as before
        CHECK(r.rows[0].wtdAvgPrice == doctest::Approx((1000.0 + 9.0) / 1001.0)); // by kg
    }
    TEST_CASE("a species with only $0 rows: kgs count, every price figure is 0") {
        std::vector<Entry> entries;
        Entry d; d.supplier = L"A"; d.product = L"Free"; d.kgs = 10; d.price = 0;
        entries.push_back(d);
        auto r = ComputeSpeciesStats(entries);
        REQUIRE(r.rows.size() == 1);
        CHECK(r.rows[0].kgs == 10);
        CHECK(r.rows[0].avgPrice == 0);
        CHECK(r.rows[0].wtdAvgPrice == 0);
        CHECK(r.rows[0].maxPrice == 0);
        CHECK(r.rows[0].minPrice == 0);
    }
}

TEST_SUITE("GatherOtherPricesForSpeciesOnDate") {
    TEST_CASE("only entries matching both product AND date are included") {
        std::vector<Entry> entries;
        Entry a; a.supplier = L"S1"; a.product = L"Grenadier"; a.date = L"2026-09-22"; a.price = 7; entries.push_back(a);
        Entry b; b.supplier = L"S2"; b.product = L"Grenadier"; b.date = L"2026-09-22"; b.price = 8; entries.push_back(b);
        Entry c; c.supplier = L"S1"; c.product = L"Grenadier"; c.date = L"2026-09-21"; c.price = 99; entries.push_back(c); // wrong date
        Entry d; d.supplier = L"S1"; d.product = L"Garfish";   d.date = L"2026-09-22"; d.price = 99; entries.push_back(d); // wrong species
        auto prices = GatherOtherPricesForSpeciesOnDate(entries, L"Grenadier", L"2026-09-22", -1);
        REQUIRE(prices.size() == 2);
        CHECK(prices[0] == doctest::Approx(7.0));
        CHECK(prices[1] == doctest::Approx(8.0));
    }

    TEST_CASE("excludeIndex leaves that entry's own price out of its own baseline") {
        std::vector<Entry> entries;
        Entry a; a.supplier = L"S1"; a.product = L"Grenadier"; a.date = L"2026-09-22"; a.price = 50; entries.push_back(a);
        Entry b; b.supplier = L"S2"; b.product = L"Grenadier"; b.date = L"2026-09-22"; b.price = 7;  entries.push_back(b);
        auto prices = GatherOtherPricesForSpeciesOnDate(entries, L"Grenadier", L"2026-09-22", 0);
        REQUIRE(prices.size() == 1);
        CHECK(prices[0] == doctest::Approx(7.0));
    }

    TEST_CASE("excludeIndex of -1 excludes nothing") {
        std::vector<Entry> entries;
        Entry a; a.supplier = L"S1"; a.product = L"Grenadier"; a.date = L"2026-09-22"; a.price = 50; entries.push_back(a);
        auto prices = GatherOtherPricesForSpeciesOnDate(entries, L"Grenadier", L"2026-09-22", -1);
        REQUIRE(prices.size() == 1);
    }
}

TEST_SUITE("ComputeOutlierRange") {
    TEST_CASE("fewer than 4 prices: returns false, no range computed") {
        OutlierRange range;
        CHECK(ComputeOutlierRange({5.0, 6.0, 7.0}, range) == false);
    }

    TEST_CASE("exactly 4 prices (even count) - hand-checked Tukey's fences") {
        // Sorted: 3, 5, 8, 12. Q1 = mean(3,5) = 4. Q3 = mean(8,12) = 10.
        // IQR = 6. low = 4 - 9 = -5. high = 10 + 9 = 19.
        OutlierRange range;
        REQUIRE(ComputeOutlierRange({12.0, 3.0, 8.0, 5.0}, range) == true);
        CHECK(range.low == doctest::Approx(-5.0));
        CHECK(range.high == doctest::Approx(19.0));
    }

    TEST_CASE("5 prices (odd count) - hand-checked Tukey's fences, middle "
              "element excluded from both halves") {
        // Sorted: 2, 4, 6, 8, 10. Lower half {2,4} -> Q1=3. Upper half
        // {8,10} -> Q3=9 (the middle element, 6, is in neither half).
        // IQR = 6. low = 3 - 9 = -6. high = 9 + 9 = 18.
        OutlierRange range;
        REQUIRE(ComputeOutlierRange({10.0, 2.0, 6.0, 4.0, 8.0}, range) == true);
        CHECK(range.low == doctest::Approx(-6.0));
        CHECK(range.high == doctest::Approx(18.0));
    }

    TEST_CASE("Jack's own example: most Blue Grenadier $5-$10, a $25 entry "
              "falls outside the computed range, a normal $7 does not") {
        std::vector<double> baseline = {5.0, 6.0, 7.0, 8.0, 9.0, 10.0};
        OutlierRange range;
        REQUIRE(ComputeOutlierRange(baseline, range) == true);
        CHECK(25.0 > range.high);
        CHECK_FALSE(7.0 < range.low);
        CHECK_FALSE(7.0 > range.high);
    }

    TEST_CASE("v0.9.23 floor fix: five identical $10 entries used to give "
              "IQR=0 and flag ANY deviation - Jack hit this with a "
              "genuinely normal $12 sixth entry. With the 20% floor, $12 "
              "is now within range, but a real typo like $50 still isn't") {
        std::vector<double> baseline = {10.0, 10.0, 10.0, 10.0, 10.0};
        OutlierRange range;
        REQUIRE(ComputeOutlierRange(baseline, range) == true);
        CHECK(range.low == doctest::Approx(7.0));  // 10 - 1.5*(0.20*10)
        CHECK(range.high == doctest::Approx(13.0)); // 10 + 1.5*(0.20*10)
        CHECK_FALSE(12.0 > range.high);  // the genuine false positive Jack reported
        CHECK_FALSE(12.0 < range.low);
        CHECK(50.0 > range.high);        // a real typo still gets caught
    }

    TEST_CASE("the floor only ever widens the fence, never narrows a "
              "baseline that already has real spread (re-checks the "
              "existing even/odd-count cases above still hold)") {
        OutlierRange range;
        REQUIRE(ComputeOutlierRange({12.0, 3.0, 8.0, 5.0}, range) == true);
        CHECK(range.low == doctest::Approx(-5.0));
        CHECK(range.high == doctest::Approx(19.0));
    }
}

TEST_SUITE("ReevaluateOutlierFlagsForSpeciesOnDate") {
    TEST_CASE("Jack's reported scenario: a first-entry typo isn't caught "
              "until enough LATER entries exist to check it against - "
              "this is exactly the gap this function closes") {
        // Real numbers from the bug report: $1111 typo entered first,
        // then four correctly-priced $11/$11/$11/$111 entries after it.
        std::vector<Entry> entries;
        for (double p : {1111.0, 11.0, 11.0, 11.0, 111.0}) {
            Entry e; e.supplier = L"J Brown"; e.product = L"bonito";
            e.date = L"2026-09-22"; e.kgs = 111.0; e.price = p;
            entries.push_back(e);
        }
        ReevaluateOutlierFlagsForSpeciesOnDate(entries, L"bonito", L"2026-09-22");
        CHECK(entries[0].priceFlagged == true);  // the $1111 typo
        CHECK(entries[1].priceFlagged == false);
        CHECK(entries[2].priceFlagged == false);
        CHECK(entries[3].priceFlagged == false);
        CHECK(entries[4].priceFlagged == false); // the $111 entry that finally exposed it
    }

    TEST_CASE("with only 4 total entries (so each one's own leave-one-out "
              "baseline is just 3), nothing is flagged - below minimum") {
        std::vector<Entry> entries;
        for (double p : {1111.0, 11.0, 11.0, 11.0}) {
            Entry e; e.supplier = L"S"; e.product = L"bonito"; e.date = L"2026-09-22";
            e.kgs = 1; e.price = p;
            entries.push_back(e);
        }
        ReevaluateOutlierFlagsForSpeciesOnDate(entries, L"bonito", L"2026-09-22");
        for (auto& e : entries) CHECK(e.priceFlagged == false);
    }

    TEST_CASE("entries for a different species or date are left untouched") {
        std::vector<Entry> entries;
        Entry a; a.supplier=L"S"; a.product=L"bonito";  a.date=L"2026-09-22"; a.price=1111; a.priceFlagged=true; entries.push_back(a);
        Entry b; b.supplier=L"S"; b.product=L"garfish";  b.date=L"2026-09-22"; b.price=1111; b.priceFlagged=true; entries.push_back(b); // different species
        Entry c; c.supplier=L"S"; c.product=L"bonito";  c.date=L"2026-09-21"; c.price=1111; c.priceFlagged=true; entries.push_back(c); // different date
        ReevaluateOutlierFlagsForSpeciesOnDate(entries, L"bonito", L"2026-09-22");
        // Only entries[0] is in-scope; the other two keep whatever flag they had.
        CHECK(entries[1].priceFlagged == true);
        CHECK(entries[2].priceFlagged == true);
    }

    TEST_CASE("a previously-flagged entry is un-flagged once the data around "
              "it changes enough to no longer look unusual") {
        std::vector<Entry> entries;
        for (double p : {1111.0, 11.0, 11.0, 11.0, 111.0}) {
            Entry e; e.supplier = L"S"; e.product = L"bonito"; e.date = L"2026-09-22";
            e.kgs = 1; e.price = p;
            entries.push_back(e);
        }
        ReevaluateOutlierFlagsForSpeciesOnDate(entries, L"bonito", L"2026-09-22");
        REQUIRE(entries[0].priceFlagged == true); // confirmed flagged first, same as above

        entries[0].price = 11.0; // "fixing" the typo, as if the user edited it
        ReevaluateOutlierFlagsForSpeciesOnDate(entries, L"bonito", L"2026-09-22");
        CHECK(entries[0].priceFlagged == false);
    }
}


// ---------------------------------------------------------------------------
// v0.9.62: sheet-wide outlier baseline (one sheet = one balance session; a
// sheet can hold more than one entry date).
// ---------------------------------------------------------------------------
TEST_SUITE("GatherOtherPricesForSpecies (sheet-wide, any date)") {
    TEST_CASE("includes the same species from every date and supplier, excludes other species") {
        std::vector<Entry> entries;
        Entry a; a.supplier = L"S1"; a.product = L"Flathead"; a.date = L"2026-09-30"; a.price = 12; entries.push_back(a);
        Entry b; b.supplier = L"S2"; b.product = L"Flathead"; b.date = L"2026-10-13"; b.price = 15; entries.push_back(b);
        Entry c; c.supplier = L"S1"; c.product = L"Rock flat"; c.date = L"2026-10-13"; c.price = 99; entries.push_back(c);
        auto prices = GatherOtherPricesForSpecies(entries, L"Flathead", -1);
        REQUIRE(prices.size() == 2);
        CHECK(prices[0] == doctest::Approx(12.0));
        CHECK(prices[1] == doctest::Approx(15.0));
    }
    TEST_CASE("excludeIndex leaves that entry's own price out") {
        std::vector<Entry> entries;
        Entry a; a.product = L"Flathead"; a.date = L"2026-09-30"; a.price = 50; entries.push_back(a);
        Entry b; b.product = L"Flathead"; b.date = L"2026-10-13"; b.price = 7;  entries.push_back(b);
        auto prices = GatherOtherPricesForSpecies(entries, L"Flathead", 0);
        REQUIRE(prices.size() == 1);
        CHECK(prices[0] == doctest::Approx(7.0));
    }
}

TEST_SUITE("ReevaluateOutlierFlagsForSpecies (sheet-wide, any date)") {
    TEST_CASE("Jack's real sheet (2026-10-14): Flathead $2.00 and $222.00 entered on a different date "
              "from six normal $12-$18 entries are both flagged; the normal ones are not") {
        std::vector<Entry> entries;
        auto add = [&](const wchar_t* sup, const wchar_t* prod, double kgs, double price, const wchar_t* date) {
            Entry e; e.supplier = sup; e.product = prod; e.kgs = kgs; e.price = price; e.date = date;
            entries.push_back(e);
        };
        add(L"J Brown", L"Flathead", 12, 12, L"2026-09-30");
        add(L"J Brown", L"Flathead", 12, 12, L"2026-09-30");
        add(L"J Brown", L"Flathead", 12, 12, L"2026-09-30");
        add(L"J Brown", L"Flathead", 12, 15, L"2026-09-30");
        add(L"J Brown", L"Flathead", 12, 15, L"2026-09-30");
        add(L"J Brown", L"Flathead", 12, 18, L"2026-09-30");
        add(L"Sandra J", L"Flathead", 12, 2, L"2026-10-13");
        add(L"Sandra J", L"Flathead", 1000, 222, L"2026-10-13");
        ReevaluateOutlierFlagsForSpecies(entries, L"Flathead");
        for (size_t i = 0; i < 6; i++) CHECK_FALSE(entries[i].priceFlagged);
        CHECK(entries[6].priceFlagged);  // $2.00
        CHECK(entries[7].priceFlagged);  // $222.00
    }
    TEST_CASE("Rock flat from the same sheet: only 4 prices in total (3 others each), "
              "so below the minimum - nothing flagged") {
        std::vector<Entry> entries;
        for (double p : {10.0, 10.0, 250.0, 12.0}) {
            Entry e; e.product = L"Rock flat"; e.date = L"2026-09-30"; e.price = p; entries.push_back(e);
        }
        ReevaluateOutlierFlagsForSpecies(entries, L"Rock flat");
        for (auto& e : entries) CHECK_FALSE(e.priceFlagged);
    }
    TEST_CASE("a Saturday-dated entry balanced alongside Monday's is compared against them") {
        std::vector<Entry> entries;
        for (double p : {11.0, 11.0, 11.0, 12.0}) {
            Entry e; e.product = L"Bonito"; e.date = L"2026-10-12"; e.price = p; entries.push_back(e); // Monday
        }
        Entry sat; sat.product = L"Bonito"; sat.date = L"2026-10-10"; sat.price = 111.0; entries.push_back(sat);
        ReevaluateOutlierFlagsForSpecies(entries, L"Bonito");
        CHECK(entries[4].priceFlagged);
        for (size_t i = 0; i < 4; i++) CHECK_FALSE(entries[i].priceFlagged);
    }
    TEST_CASE("other species are left untouched, and a fixed typo un-flags") {
        std::vector<Entry> entries;
        for (double p : {1111.0, 11.0, 11.0, 11.0, 111.0}) {
            Entry e; e.product = L"bonito"; e.date = L"2026-09-22"; e.price = p; entries.push_back(e);
        }
        Entry other; other.product = L"garfish"; other.date = L"2026-09-22"; other.price = 1111; other.priceFlagged = true;
        entries.push_back(other);
        ReevaluateOutlierFlagsForSpecies(entries, L"bonito");
        CHECK(entries[0].priceFlagged);
        CHECK(entries[5].priceFlagged); // garfish keeps whatever flag it had
        entries[0].price = 11.0;
        ReevaluateOutlierFlagsForSpecies(entries, L"bonito");
        CHECK_FALSE(entries[0].priceFlagged);
    }
}


// ---------------------------------------------------------------------------
// v0.9.63: mixed-date warning (CommitEntryForm asks before adding an entry
// whose date isn't already on the sheet).
// ---------------------------------------------------------------------------
namespace {
std::vector<Entry> SheetWithDates(std::initializer_list<const wchar_t*> dates) {
    std::vector<Entry> v;
    for (const wchar_t* d : dates) { Entry e; e.date = d; v.push_back(e); }
    return v;
}
}

TEST_SUITE("DistinctSheetDates / IsNewDateOnSheet") {
    TEST_CASE("distinct dates are unique and sorted") {
        auto sheet = SheetWithDates({L"2026-10-13", L"2026-09-30", L"2026-10-13", L"2026-09-30"});
        auto dates = DistinctSheetDates(sheet, -1);
        REQUIRE(dates.size() == 2);
        CHECK(dates[0] == L"2026-09-30");
        CHECK(dates[1] == L"2026-10-13");
    }
    TEST_CASE("an empty sheet never counts as a new date") {
        std::vector<Entry> empty;
        CHECK_FALSE(IsNewDateOnSheet(empty, L"2026-10-14", -1));
    }
    TEST_CASE("a date already on the sheet is not new") {
        auto sheet = SheetWithDates({L"2026-10-13", L"2026-10-13"});
        CHECK_FALSE(IsNewDateOnSheet(sheet, L"2026-10-13", -1));
    }
    TEST_CASE("yesterday's sheet + today's date is new") {
        auto sheet = SheetWithDates({L"2026-10-13", L"2026-10-13"});
        CHECK(IsNewDateOnSheet(sheet, L"2026-10-14", -1));
    }
    TEST_CASE("a sheet that already mixes dates (Saturday + Monday): either existing date is fine, a third is new") {
        auto sheet = SheetWithDates({L"2026-10-10", L"2026-10-12"});
        CHECK_FALSE(IsNewDateOnSheet(sheet, L"2026-10-10", -1));
        CHECK_FALSE(IsNewDateOnSheet(sheet, L"2026-10-12", -1));
        CHECK(IsNewDateOnSheet(sheet, L"2026-10-13", -1));
    }
    TEST_CASE("editing: the row being edited is ignored, so re-dating the only row never prompts") {
        auto sheet = SheetWithDates({L"2026-10-13"});
        CHECK_FALSE(IsNewDateOnSheet(sheet, L"2026-10-14", 0));
    }
    TEST_CASE("editing: other rows still count") {
        auto sheet = SheetWithDates({L"2026-10-13", L"2026-10-13"});
        CHECK(IsNewDateOnSheet(sheet, L"2026-10-14", 0));
        CHECK_FALSE(IsNewDateOnSheet(sheet, L"2026-10-13", 0));
    }
}

// v0.17.0: names differing only in capitals/spaces/punctuation are one supplier / species in every report.
TEST_CASE("Reports group lyons / Lyons as one supplier (v0.17.0)") {
    std::vector<Entry> v;
    auto add = [&](const wchar_t* s, const wchar_t* p, double kg, double pr) {
        Entry e; e.supplier = s; e.product = p; e.kgs = kg; e.price = pr; v.push_back(e);
    };
    add(L"lyons", L"Garfish", 10, 5);
    add(L"lyons", L"garfish", 5, 5);
    add(L"Lyons", L"Garfish", 2, 5);
    add(L"J Brown", L"S/Mullet", 4, 3);
    add(L"Jbrown", L"S/Mullet", 6, 3);

    auto sup = ComputeGroupedTotals(v, true);
    REQUIRE(sup.rows.size() == 2);
    CHECK(sup.rows[0].key == L"J Brown");        // tie (1 each): first seen
    CHECK(sup.rows[0].kgs == doctest::Approx(10));
    CHECK(sup.rows[1].key == L"lyons");             // 2 x lyons beats 1 x Lyons
    CHECK(sup.rows[1].kgs == doctest::Approx(17));
    CHECK(sup.grandAmt == doctest::Approx(sup.rows[0].amt + sup.rows[1].amt));

    auto sp = ComputeSpeciesStats(v);
    REQUIRE(sp.rows.size() == 2);                    // Garfish/garfish and S/Mullet
    CHECK(sp.rows[0].kgs == doctest::Approx(17));

    auto bd = BuildBreakdownData(v);
    REQUIRE(bd.size() == 2);
    REQUIRE(bd[1].products.size() == 1);
    CHECK(bd[1].products[0].prices.size() == 1);
    CHECK(bd[1].totalKgs == doctest::Approx(17));

    // Drill-down on the grouped row returns all three of lyons's entries.
    auto refs = BuildBreakdownRowRefs(bd);
    size_t found = 0;
    for (auto& r : refs)
        if (r.kind == BreakdownRowKind::SupplierTotal && r.supplier == L"lyons") {
            DrillDownResult d = ComputeDrillDown(v, r);
            CHECK(d.indices.size() == 3);
            CHECK(d.kgs == doctest::Approx(17));
            found++;
        }
    CHECK(found == 1);
}

TEST_CASE("GroupKey matches NameKey rules (v0.17.0)") {
    CHECK(GroupKey(L"Port Fish Co.") == L"portfishco");
    CHECK(GroupKey(L"S/Mlt") == GroupKey(L"Smlt"));
    CHECK(GroupKey(L"///") == L"///"); // no letters or digits: exact text
}

TEST_CASE("Reports prefer the master-list spelling (v0.17.0)") {
    std::vector<Entry> v;
    for (const wchar_t* s : { L"Jtgray", L"Jtgray", L"J T Gray" }) {
        Entry e; e.supplier = s; e.product = L"Garfish"; e.kgs = 1; e.price = 2; v.push_back(e);
    }
    PreferredSupplierSpellings() = { L"J T Gray" };
    auto r = ComputeGroupedTotals(v, true);
    PreferredSupplierSpellings().clear();
    REQUIRE(r.rows.size() == 1);
    CHECK(r.rows[0].key == L"J T Gray"); // not the more common "Jtgray"
    CHECK(r.rows[0].kgs == doctest::Approx(3));
}

TEST_CASE("FindNameByKeyPrefix: auto-complete ignoring spaces/punctuation (v0.17.1)") {
    const std::vector<std::wstring> names = { L"J T Gray", L"Jbrown", L"S/Mlt", L"Wgreen" };
    size_t c = 99;
    CHECK(FindNameByKeyPrefix(names, L"jtm", c) == L"J T Gray");
    CHECK(c == 5);                       // "J T M" typed, "oyce" is the suggestion
    CHECK(FindNameByKeyPrefix(names, L"smlt", c) == L"");   // whole name typed - nothing left to suggest
    CHECK(FindNameByKeyPrefix(names, L"sm", c) == L"S/Mlt");
    CHECK(c == 3);
    CHECK(FindNameByKeyPrefix(names, L"J T", c) == L"J T Gray"); // first in order wins
    CHECK(FindNameByKeyPrefix(names, L"x", c) == L"");
    CHECK(FindNameByKeyPrefix(names, L" / ", c) == L"");          // no letters or digits typed
}

TEST_SUITE("FilterEntries - v0.19.0 summary-tab filter") {
    static std::vector<Entry> Fx() {
        std::vector<Entry> v;
        Entry a; a.supplier = L"Alpha Fish"; a.product = L"Snapper"; a.kgs = 10; a.price = 5; v.push_back(a);
        Entry b; b.supplier = L"Beta Co"; b.product = L"Whiting"; b.kgs = 20; b.price = 3; v.push_back(b);
        Entry c; c.supplier = L"Alpha Fish"; c.product = L"Flathead"; c.kgs = 4; c.price = 8; v.push_back(c);
        return v;
    }
    TEST_CASE("blank or spaces-only filter keeps everything") {
        CHECK(FilterEntries(Fx(), L"").size() == 3);
        CHECK(FilterEntries(Fx(), L"   ").size() == 3);
    }
    TEST_CASE("matches supplier or species, any case, anywhere in the name") {
        CHECK(FilterEntries(Fx(), L"alpha").size() == 2);
        CHECK(FilterEntries(Fx(), L"WHIT").size() == 1);
        CHECK(FilterEntries(Fx(), L"  head ").size() == 1);
        CHECK(FilterEntries(Fx(), L"zzz").empty());
    }
    TEST_CASE("filtered totals add up only the matching entries") {
        auto r = ComputeGroupedTotals(FilterEntries(Fx(), L"alpha"), true);
        CHECK(r.grandKgs == doctest::Approx(14.0));
        CHECK(r.grandAmt == doctest::Approx(10 * 5 + 4 * 8));
    }
}

TEST_SUITE("RedateAllEntries v0.25.33") {
    TEST_CASE("every row gets the new date and only changed rows are counted") {
        std::vector<Entry> v(3);
        v[0].date = L"2026-12-07"; v[1].date = L"2026-12-07"; v[2].date = L"2026-12-05";
        v[0].price = 5; v[0].kgs = 2;
        CHECK(RedateAllEntries(v, L"2026-12-05") == 2);
        for (auto& e : v) CHECK(e.date == L"2026-12-05");
        CHECK(v[0].Total() == doctest::Approx(10));
        CHECK(RedateAllEntries(v, L"2026-12-05") == 0);
    }
    TEST_CASE("empty sheet and dateless rows") {
        std::vector<Entry> v;
        CHECK(RedateAllEntries(v, L"2026-12-05") == 0);
        v.resize(1);
        CHECK(RedateAllEntries(v, L"2026-12-05") == 1);
    }
}

TEST_SUITE("Entry date check at Finalize v0.25.44") {
    TEST_CASE("no mismatch when every entry carries the Finalize date") {
        std::vector<Entry> v(3);
        for (auto& e : v) e.date = L"2026-12-06";
        const EntryDateCheck c = CheckEntryDatesAgainst(v, L"2026-12-06");
        CHECK(c.total == 3);
        CHECK(c.other == 0);
        CHECK(c.noDate == 0);
        CHECK_FALSE(c.mismatch());
        CHECK(CheckEntryDatesAgainst({}, L"2026-12-06").mismatch() == false);
    }
    TEST_CASE("Monday entries finalized as Saturday are counted by date, commonest first") {
        std::vector<Entry> v(6);
        for (int i = 0; i < 4; i++) v[i].date = L"2026-12-07";
        v[4].date = L"2026-12-08";
        v[5].date = L"2026-12-06";
        const EntryDateCheck c = CheckEntryDatesAgainst(v, L"2026-12-06");
        CHECK(c.total == 6);
        CHECK(c.other == 5);
        CHECK(c.noDate == 0);
        CHECK(c.mismatch());
        REQUIRE(c.otherDates.size() == 2);
        CHECK(c.otherDates[0].first == L"2026-12-07");
        CHECK(c.otherDates[0].second == 4);
        CHECK(c.otherDates[1].first == L"2026-12-08");
    }
    TEST_CASE("entries with no date are counted separately and still warn") {
        std::vector<Entry> v(2);
        v[0].date = L"2026-12-06";
        const EntryDateCheck c = CheckEntryDatesAgainst(v, L"2026-12-06");
        CHECK(c.other == 0);
        CHECK(c.noDate == 1);
        CHECK(c.mismatch());
    }
    TEST_CASE("the warning text names the counts, the dates and the fix") {
        std::vector<Entry> v(3);
        v[0].date = L"2026-12-07";
        v[1].date = L"2026-12-07";
        v[2].date = L"2026-12-06";
        const EntryDateCheck c = CheckEntryDatesAgainst(v, L"2026-12-06");
        const std::wstring m = BuildEntryDateWarning(c, L"Sat 06/12/2026", [](const std::wstring& iso) { return L"<" + iso + L">"; });
        CHECK(m.find(L"2 of 3 entries are not dated Sat 06/12/2026") != std::wstring::npos);
        CHECK(m.find(L"2 entries dated <2026-12-07>") != std::wstring::npos);
        CHECK(m.find(L"Change Date of All Entries") != std::wstring::npos);
        CHECK(m.find(L"no date") == std::wstring::npos);
    }
    TEST_CASE("more than three other dates are summarised") {
        std::vector<Entry> v(5);
        v[0].date = L"2026-12-01";
        v[1].date = L"2026-12-02";
        v[2].date = L"2026-12-03";
        v[3].date = L"2026-12-04";
        v[4].date = L"2026-12-05";
        const EntryDateCheck c = CheckEntryDatesAgainst(v, L"2026-12-06");
        const std::wstring m = BuildEntryDateWarning(c, L"6 Dec", [](const std::wstring& iso) { return iso; });
        CHECK(m.find(L"2 other date(s)") != std::wstring::npos);
    }
}

#include "../src/core/CentralCopyLogic.h"
#include "../src/core/OpenCheckLogic.h"

TEST_SUITE("Central copy rules v0.25.45") {
    using namespace central_copy;
    TEST_CASE("hash: same bytes same fingerprint, different bytes different, always 16 hex digits") {
        CHECK(Fnv1a64Hex("abc") == Fnv1a64Hex("abc"));
        CHECK(Fnv1a64Hex("abc") != Fnv1a64Hex("abd"));
        CHECK(Fnv1a64Hex("").size() == 16);
        CHECK(Fnv1a64Hex("a") == "af63dc4c8601ec8c"); // the published FNV-1a 64 value for "a"
    }
    TEST_CASE("nothing on the server yet: copy") {
        CHECK(DecideAction(false, "", "aa", "") == Action::Copy);
        CHECK(DecideAction(false, "", "aa", "bb") == Action::Copy);
    }
    TEST_CASE("the server already has the same file: nothing to do") {
        CHECK(DecideAction(true, "aa", "aa", "") == Action::AlreadyThere);
        CHECK(DecideAction(true, "aa", "aa", "zz") == Action::AlreadyThere);
    }
    TEST_CASE("a correction: the server file is exactly what this PC sent before, our file has changed: replace") {
        CHECK(DecideAction(true, "old", "new", "old") == Action::Replace);
    }
    TEST_CASE("a different file for the same day that this PC did not send is never replaced") {
        CHECK(DecideAction(true, "theirs", "ours", "") == Action::Conflict);           // this PC never sent this day
        CHECK(DecideAction(true, "theirs", "ours", "old") == Action::Conflict);        // the server file changed since we sent ours
    }
    TEST_CASE("the ledger round-trips and ignores damaged lines") {
        Ledger l;
        l[L"2026-12-06"] = "0123456789abcdef";
        l[L"2026-12-07"] = "fedcba9876543210";
        const Ledger back = ParseLedger(BuildLedgerLines(l));
        CHECK(back == l);
        const Ledger bad = ParseLedger({ L"", L"nobar", L"|abc", L"2026-12-08|", L"2026-12-09|XYZ", L"2026-12-10|abc123" });
        CHECK(bad.size() == 1);
        CHECK(bad.at(L"2026-12-10") == "abc123");
    }
    TEST_CASE("only files named like a trading day are catch-up candidates") {
        CHECK(DayFromHistoryFileName(L"2026-12-06.fbd") == L"2026-12-06");
        CHECK(DayFromHistoryFileName(L"2026-12-06.fbd.tmp").empty());
        CHECK(DayFromHistoryFileName(L"backup_2026.fbd").empty());
        CHECK(DayFromHistoryFileName(L"2026_12-06.fbd").empty());
        CHECK(DayFromHistoryFileName(L"").empty());
    }
}

TEST_SUITE("Open-time safeguards v0.25.60") {
    using namespace open_check;
    static Entry MakeE(const wchar_t* sup, const wchar_t* prod, double kgs, double price, const wchar_t* date) {
        Entry e; e.supplier = sup; e.product = prod; e.kgs = kgs; e.price = price; e.date = date; return e;
    }
    static SheetInfo Info(const wchar_t* day, const char* fp, long long saved) {
        SheetInfo s; s.exists = true; s.day = day; s.fingerprint = fp; s.savedUnix = saved; return s;
    }

    TEST_CASE("SheetDay: the finalised day, else the newest entry date, else nothing") {
        std::vector<Entry> v = { MakeE(L"A", L"x", 1, 1, L"2026-12-14"), MakeE(L"B", L"y", 1, 1, L"2026-12-16"), MakeE(L"C", L"z", 1, 1, L"2026-12-15") };
        CHECK(SheetDay(v, L"") == L"2026-12-16");
        CHECK(SheetDay(v, L"2026-12-10") == L"2026-12-10");
        CHECK(SheetDay({}, L"").empty());
        std::vector<Entry> undated = { MakeE(L"A", L"x", 1, 1, L"") };
        CHECK(SheetDay(undated, L"").empty());
    }

    TEST_CASE("SheetFingerprint: same content is equal, any real change is different") {
        std::vector<Entry> a = { MakeE(L"Corbin", L"Catfish", 14.0, 5.0, L"2026-12-16") };
        std::vector<Entry> b = a;
        CHECK(SheetFingerprint(a, L"100", L"50") == SheetFingerprint(b, L"100", L"50"));
        CHECK(SheetFingerprint(a, L"100", L"50").size() == 16);
        b[0].kgs = 14.5;
        CHECK(SheetFingerprint(a, L"100", L"50") != SheetFingerprint(b, L"100", L"50"));
        b = a; b[0].price = 5.5;
        CHECK(SheetFingerprint(a, L"100", L"50") != SheetFingerprint(b, L"100", L"50"));
        b = a; b[0].supplier = L"Corbin2";
        CHECK(SheetFingerprint(a, L"100", L"50") != SheetFingerprint(b, L"100", L"50"));
        CHECK(SheetFingerprint(a, L"100", L"50") != SheetFingerprint(a, L"101", L"50"));
        CHECK(SheetFingerprint(a, L"100", L"50") != SheetFingerprint(a, L"100", L"51"));
        b = a; b.push_back(MakeE(L"J Hale", L"Bream", 1, 1, L"2026-12-16"));
        CHECK(SheetFingerprint(a, L"100", L"50") != SheetFingerprint(b, L"100", L"50"));
        // "ab"+"c" must differ from "a"+"bc"
        std::vector<Entry> p = { MakeE(L"ab", L"c", 1, 1, L"2026-12-16") }, q = { MakeE(L"a", L"bc", 1, 1, L"2026-12-16") };
        CHECK(SheetFingerprint(p, L"", L"") != SheetFingerprint(q, L"", L""));
    }

    TEST_CASE("IsNewerCopy: only a same-day, different, later copy counts") {
        const SheetInfo opened = Info(L"2026-12-16", "aaaa", 1000);
        CHECK(IsNewerCopy(opened, Info(L"2026-12-16", "bbbb", 2000)));      // later and different -> warn
        CHECK_FALSE(IsNewerCopy(opened, Info(L"2026-12-16", "aaaa", 2000))); // same content
        CHECK_FALSE(IsNewerCopy(opened, Info(L"2026-12-16", "bbbb", 900)));  // local is OLDER
        CHECK_FALSE(IsNewerCopy(opened, Info(L"2026-12-16", "bbbb", 1002))); // within the 2 s slack
        CHECK(IsNewerCopy(opened, Info(L"2026-12-16", "bbbb", 1003)));
        CHECK_FALSE(IsNewerCopy(opened, Info(L"2026-12-17", "bbbb", 2000))); // a different day
        CHECK_FALSE(IsNewerCopy(opened, Info(L"", "bbbb", 2000)));           // local day unknown
        CHECK_FALSE(IsNewerCopy(Info(L"", "aaaa", 1000), Info(L"2026-12-16", "bbbb", 2000))); // opened day unknown
        SheetInfo missing; // exists = false
        CHECK_FALSE(IsNewerCopy(opened, missing));
        CHECK_FALSE(IsNewerCopy(missing, Info(L"2026-12-16", "bbbb", 2000)));
        CHECK_FALSE(IsNewerCopy(opened, Info(L"2026-12-16", "bbbb", 0)));    // time unknown: never guess
    }

    TEST_CASE("DisplayDay") {
        CHECK(DisplayDay(L"2026-12-16") == L"16/12/2026");
        CHECK(DisplayDay(L"2026-01-05") == L"05/01/2026");
        CHECK(DisplayDay(L"nonsense") == L"nonsense");
        CHECK(DisplayDay(L"").empty());
    }
}

TEST_SUITE("Fee and distributed lines skip the price check v0.26.2") {
    static Entry Mk(const wchar_t* sup, double kgs, double price, LineType lt = LineType::Unset) {
        Entry e; e.supplier = sup; e.product = L"Mussels"; e.date = L"2026-12-17"; e.kgs = kgs; e.price = price; e.lineType = lt;
        return e;
    }

    TEST_CASE("a handling fee and a $0 distributed line are never flagged, and the sale lines stay unflagged") {
        std::vector<Entry> v;
        for (double p : {4.5, 4.6, 4.4, 4.5, 4.7}) v.push_back(Mk(L"Inlet Co", 100, p, LineType::Sale));
        v.push_back(Mk(L"Inlet Co", 225, 0.80, LineType::Fee));
        v.push_back(Mk(L"Inlet Co", 225, 0.0, LineType::Distributed));
        for (Entry& e : v) e.priceFlagged = true; // as if left over from an older version
        ReevaluateOutlierFlagsForSpecies(v, L"Mussels");
        for (const Entry& e : v) CHECK_FALSE(e.priceFlagged);
    }

    TEST_CASE("fee and distributed prices are left out of the baseline for the sale lines") {
        std::vector<Entry> v;
        for (double p : {4.5, 4.6, 4.4, 4.5}) v.push_back(Mk(L"A", 100, p, LineType::Sale));
        v.push_back(Mk(L"A", 100, 0.80, LineType::Fee));
        v.push_back(Mk(L"A", 100, 0.0, LineType::Distributed));
        const std::vector<double> base = GatherOtherPricesForSpecies(v, L"Mussels", -1);
        CHECK(base.size() == 4);
        for (double p : base) CHECK(p > 4.0);
    }

    TEST_CASE("a real mistyped sale price is still flagged") {
        std::vector<Entry> v;
        for (double p : {4.5, 4.6, 4.4, 4.5, 4.7}) v.push_back(Mk(L"A", 100, p, LineType::Sale));
        v.push_back(Mk(L"A", 100, 45.0, LineType::Sale));
        ReevaluateOutlierFlagsForSpecies(v, L"Mussels");
        CHECK(v.back().priceFlagged);
        CHECK_FALSE(v[0].priceFlagged);
    }

    TEST_CASE("marking a flagged sale line as a handling fee clears its flag once the species is re-checked") {
        std::vector<Entry> v;
        for (double p : {4.5, 4.6, 4.4, 4.5, 4.7}) v.push_back(Mk(L"A", 100, p, LineType::Sale));
        v.push_back(Mk(L"Inlet Co", 225, 0.80, LineType::Sale));
        ReevaluateOutlierFlagsForSpecies(v, L"Mussels");
        CHECK(v.back().priceFlagged);
        v.back().lineType = LineType::Fee;
        ReevaluateOutlierFlagsForSpecies(v, L"Mussels");
        CHECK_FALSE(v.back().priceFlagged);
    }

    TEST_CASE("ClearExemptLinePriceFlags clears old marks on fee and distributed lines only") {
        std::vector<Entry> v;
        v.push_back(Mk(L"A", 100, 45.0, LineType::Sale));
        v.push_back(Mk(L"A", 225, 0.80, LineType::Fee));
        v.push_back(Mk(L"A", 225, 0.0, LineType::Distributed));
        for (Entry& e : v) e.priceFlagged = true;
        ClearExemptLinePriceFlags(v);
        CHECK(v[0].priceFlagged);
        CHECK_FALSE(v[1].priceFlagged);
        CHECK_FALSE(v[2].priceFlagged);
    }

    TEST_CASE("finalising a day re-checks the species after a line becomes a handling fee") {
        std::vector<Entry> v;
        for (double p : {4.5, 4.6, 4.4, 4.5, 4.7}) v.push_back(Mk(L"A", 100, p, LineType::Sale));
        v.push_back(Mk(L"Inlet Co", 225, 0.80, LineType::Unset));
        v.back().priceFlagged = true;
        std::set<size_t> fee = { 5 };
        ApplyFinalizeLineTypes(v, std::vector<std::wstring>{ L"Inlet Co" }, &fee);
        CHECK(v.back().lineType == LineType::Fee);
        CHECK_FALSE(v.back().priceFlagged);
    }
}
