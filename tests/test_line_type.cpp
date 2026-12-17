#include "doctest_setup.h"
#include "doctest.h"
#include "../src/core/FishBalanceCore.h"

static Entry Mk(const wchar_t* sup, const wchar_t* sp, double kgs, double price, LineType t = LineType::Unset) {
    Entry e;
    e.supplier = sup; e.product = sp; e.kgs = kgs; e.price = price; e.date = L"2026-12-01"; e.lineType = t;
    return e;
}

static std::wstring SaveOne(const Entry& e) {
    FbdSaveState s;
    s.entries.push_back(e);
    return BuildFbdText(s);
}

TEST_SUITE("Line type") {

TEST_CASE("FormatListDate follows the Settings date style") {
    CHECK(FormatListDate(L"2026-12-01", 0) == L"1 December 2026");
    CHECK(FormatListDate(L"2026-12-01", 1) == L"1 Dec 2026");
    CHECK(FormatListDate(L"2026-12-01", 2) == L"01/12/2026");
    CHECK(FormatListDate(L"2026-12-01", 9) == L"1 December 2026"); // out-of-range style = long
    CHECK(FormatListDate(L"", 2) == L"");                          // no date
    CHECK(FormatListDate(L"not a date", 2) == L"not a date");
}

TEST_CASE("Codes and labels round-trip; unknown code is Unset") {
    CHECK(LineTypeFromCode(LineTypeToCode(LineType::Sale)) == LineType::Sale);
    CHECK(LineTypeFromCode(LineTypeToCode(LineType::Fee)) == LineType::Fee);
    CHECK(LineTypeFromCode(LineTypeToCode(LineType::Distributed)) == LineType::Distributed);
    CHECK(LineTypeFromCode(L'X') == LineType::Unset);
    CHECK(std::wstring(LineTypeLabel(LineType::Unset)) == L"");
    CHECK(std::wstring(LineTypeLabel(LineType::Fee)) == L"Handling fee");
}

TEST_CASE("Unset rows are saved exactly as before (no extra field)") {
    Entry e = Mk(L"A", L"X", 10.0, 5.0);
    CHECK(SaveOne(e).find(L"A|X|10.0000|5.0000|2026-12-01||0\n") != std::wstring::npos);
    e.kgsExpr = L"5+5";
    CHECK(SaveOne(e).find(L"|0|5+5\n") != std::wstring::npos);
    e.book = L"Book1"; e.bookType = L'D';
    CHECK(SaveOne(e).find(L"|0|5+5|Book1|D\n") != std::wstring::npos);
}

TEST_CASE("A classified row without a book is saved with an 11th field and loads back") {
    Entry e = Mk(L"Inlet Co", L"Mussels", 40.0, 0.8, LineType::Fee);
    const std::wstring text = SaveOne(e);
    CHECK(text.find(L"Inlet Co|Mussels|40.0000|0.8000|2026-12-01||0||||F\n") != std::wstring::npos);
    FbdLoadResult r = ParseFbdContent(text);
    REQUIRE(r.ok);
    REQUIRE(r.entries.size() == 1);
    CHECK(r.entries[0].lineType == LineType::Fee);
    CHECK(r.entries[0].book.empty());
    CHECK(r.entries[0].kgsExpr.empty());
}

TEST_CASE("A classified row in a book with a sum round-trips every field") {
    Entry e = Mk(L"A", L"X", 72.0, 4.4, LineType::Sale);
    e.kgsExpr = L"24+24+24"; e.book = L"Cash1"; e.bookType = L'C';
    FbdLoadResult r = ParseFbdContent(SaveOne(e));
    REQUIRE(r.ok);
    REQUIRE(r.entries.size() == 1);
    CHECK(r.entries[0].lineType == LineType::Sale);
    CHECK(r.entries[0].kgsExpr == L"24+24+24");
    CHECK(r.entries[0].book == L"Cash1");
    CHECK(r.entries[0].bookType == L'C');
}

TEST_CASE("Old files load as Unset; an unknown line type code is dropped, not refused") {
    FbdLoadResult old = ParseFbdContent(L"DEBTOR=\nCASH=\nBEGIN\nA|X|10.0000|5.0000|2026-12-01||0||Book1|D\nEND\n");
    REQUIRE(old.ok);
    CHECK(old.entries[0].lineType == LineType::Unset);
    FbdLoadResult bad = ParseFbdContent(L"DEBTOR=\nCASH=\nBEGIN\nA|X|10.0000|5.0000|2026-12-01||0||||Z\nEND\n");
    REQUIRE(bad.ok);
    CHECK(bad.entries[0].lineType == LineType::Unset);
}

TEST_CASE("A row with a stray extra field is still rejected (12 fields)") {
    FbdLoadResult r = ParseFbdContent(L"DEBTOR=\nCASH=\nBEGIN\nA|X|10.0000|5.0000|2026-12-01||0||||S|extra\nEND\n");
    CHECK_FALSE(r.ok);
}

TEST_CASE("Price commit: 0 is Distributed; Distributed with a price goes back to Unset; others keep their type") {
    CHECK(LineTypeAfterPriceCommit(LineType::Unset, 0.0) == LineType::Distributed);
    CHECK(LineTypeAfterPriceCommit(LineType::Fee, 0.0) == LineType::Distributed);
    CHECK(LineTypeAfterPriceCommit(LineType::Distributed, 4.5) == LineType::Unset);
    CHECK(LineTypeAfterPriceCommit(LineType::Fee, 0.8) == LineType::Fee);
    CHECK(LineTypeAfterPriceCommit(LineType::Sale, 4.5) == LineType::Sale);
    CHECK(LineTypeAfterPriceCommit(LineType::Unset, 4.5) == LineType::Unset);
}

TEST_CASE("Holder supplier list parsing and matching") {
    auto h = ParseHolderSuppliers(L" Inlet Co ; Other Co;;\n Third");
    REQUIRE(h.size() == 3);
    CHECK(h[0] == L"Inlet Co");
    CHECK(h[1] == L"Other Co");
    CHECK(h[2] == L"Third");
    CHECK(JoinHolderSuppliers(h) == L"Inlet Co; Other Co; Third");
    CHECK(IsHolderSupplier(L"INLET CO", h));
    CHECK(IsHolderSupplier(L"other co.", h));
    CHECK_FALSE(IsHolderSupplier(L"Supplier A", h));
    CHECK(ParseHolderSuppliers(L"  ;  ").empty());
}

TEST_CASE("Holder suppliers text is cleaned to one line") {
    CHECK(CleanHolderSuppliersText(L"  Inlet Co ;; Other\nThird ") == L"Inlet Co; Other; Third");
    CHECK(CleanHolderSuppliersText(L"") == L"");
    CHECK(CleanHolderSuppliersText(L" ; ;") == L"");
    std::wstring many;
    for (int i = 0; i < 30; i++) many += L"S" + std::to_wstring(i) + L";";
    CHECK(ParseHolderSuppliers(CleanHolderSuppliersText(many)).size() == 20);
}

TEST_CASE("Rows to review: holder, unclassified, price above 0") {
    std::vector<Entry> v = {
        Mk(L"Inlet Co", L"Mussels", 40.0, 0.8),                 // 0 review
        Mk(L"Inlet Co", L"Flathead", 12.0, 10.5),               // 1 review
        Mk(L"Inlet Co", L"Mussels", 15.0, 0.0),                 // 2 $0 - no review
        Mk(L"Inlet Co", L"Mussels", 20.0, 0.8, LineType::Fee),  // 3 already marked
        Mk(L"Supplier A", L"Mussels", 40.0, 0.0),              // 4 not a holder
    };
    auto rows = HolderRowsToReview(v, {L"Inlet Co"});
    REQUIRE(rows.size() == 2);
    CHECK(rows[0] == 0);
    CHECK(rows[1] == 1);
}

TEST_CASE("Fee suggestion: kg equals one $0 row, or a supplier's $0 total, or the day's $0 total") {
    std::vector<Entry> v = {
        Mk(L"Supplier A", L"Mussels", 120.0, 0.0),
        Mk(L"Supplier A", L"Mussels", 60.0, 0.0),
        Mk(L"Supplier B", L"Sardines", 199.0, 0.0),
        Mk(L"Inlet Co", L"Mussels", 180.0, 0.8),   // 3 = supplier A total (120+60)
        Mk(L"Inlet Co", L"Sardines", 199.0, 0.8),  // 4 = one $0 row
        Mk(L"Inlet Co", L"Flathead", 12.0, 10.5),  // 5 genuine sale - no match
        Mk(L"Inlet Co", L"Mixed", 379.0, 1.0),     // 6 = whole day's $0 total (120+60+199)
        Mk(L"Inlet Co", L"Frozen", 99.5, 99.5),    // 7 no match
    };
    auto s = SuggestFeeRows(v, {L"Inlet Co"});
    REQUIRE(s.size() == 3);
    CHECK(s[0] == 3);
    CHECK(s[1] == 4);
    CHECK(s[2] == 6);
}

TEST_CASE("Fee suggestion ignores a day with no $0 rows") {
    std::vector<Entry> v = { Mk(L"Inlet Co", L"Mussels", 40.0, 0.8), Mk(L"Supplier A", L"X", 40.0, 5.0) };
    CHECK(SuggestFeeRows(v, {L"Inlet Co"}).empty());
}

TEST_CASE("Finalize stamping without a review leaves unreviewed holder rows Unset") {
    std::vector<Entry> v = {
        Mk(L"Supplier A", L"X", 10.0, 5.0),       // -> Sale
        Mk(L"Supplier A", L"Y", 10.0, 0.0),       // -> Distributed
        Mk(L"Inlet Co", L"Mussels", 40.0, 0.8),    // holder, unreviewed -> stays Unset
        Mk(L"Inlet Co", L"Mussels", 5.0, 0.0),     // $0 -> Distributed even for a holder
        Mk(L"Supplier B", L"Z", 3.0, 2.0, LineType::Fee), // already marked: untouched
    };
    int left = ApplyFinalizeLineTypes(v, {L"Inlet Co"}, nullptr);
    CHECK(left == 1);
    CHECK(v[0].lineType == LineType::Sale);
    CHECK(v[1].lineType == LineType::Distributed);
    CHECK(v[2].lineType == LineType::Unset);
    CHECK(v[3].lineType == LineType::Distributed);
    CHECK(v[4].lineType == LineType::Fee);
}

TEST_CASE("Finalize stamping with a review: ticked = Fee, unticked = Sale, nothing left Unset") {
    std::vector<Entry> v = {
        Mk(L"Inlet Co", L"Mussels", 40.0, 0.8),
        Mk(L"Inlet Co", L"Flathead", 12.0, 10.5),
        Mk(L"Supplier A", L"X", 10.0, 5.0),
    };
    std::set<size_t> fee = {0};
    int left = ApplyFinalizeLineTypes(v, {L"Inlet Co"}, &fee);
    CHECK(left == 0);
    CHECK(v[0].lineType == LineType::Fee);
    CHECK(v[1].lineType == LineType::Sale);
    CHECK(v[2].lineType == LineType::Sale);
}

TEST_CASE("No holder suppliers set: everything priced becomes Sale") {
    std::vector<Entry> v = { Mk(L"Inlet Co", L"Mussels", 40.0, 0.8) };
    CHECK(ApplyFinalizeLineTypes(v, {}, nullptr) == 0);
    CHECK(v[0].lineType == LineType::Sale);
}

TEST_CASE("Classified rows survive a save and reload of a whole sheet") {
    FbdSaveState s;
    s.entries = { Mk(L"A", L"X", 10.0, 5.0, LineType::Sale), Mk(L"B", L"Y", 7.0, 0.0, LineType::Distributed),
                  Mk(L"Inlet Co", L"Mussels", 17.0, 0.8, LineType::Fee), Mk(L"C", L"Z", 1.0, 1.0) };
    FbdLoadResult r = ParseFbdContent(BuildFbdText(s));
    REQUIRE(r.ok);
    REQUIRE(r.entries.size() == 4);
    CHECK(r.entries[0].lineType == LineType::Sale);
    CHECK(r.entries[1].lineType == LineType::Distributed);
    CHECK(r.entries[2].lineType == LineType::Fee);
    CHECK(r.entries[3].lineType == LineType::Unset);
}

}
