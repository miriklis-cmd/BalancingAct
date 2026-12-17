#include "doctest_setup.h"
#include "doctest.h"
#include "../src/core/ReportSheets.h"

namespace {
struct ZipItem { std::string name; std::string data; uint32_t crc; };
uint32_t Rd16(const std::string& s, size_t p) { return (unsigned char)s[p] | ((unsigned char)s[p + 1] << 8); }
uint32_t Rd32(const std::string& s, size_t p) { return Rd16(s, p) | (Rd16(s, p + 2) << 16); }
// Reads the zip back through its central directory, the way Excel does.
std::vector<ZipItem> ReadZip(const std::string& z) {
    std::vector<ZipItem> out;
    REQUIRE(z.size() > 22);
    const size_t end = z.size() - 22;
    REQUIRE(Rd32(z, end) == 0x06054b50u);
    const uint32_t n = Rd16(z, end + 10), cdOff = Rd32(z, end + 16);
    size_t p = cdOff;
    for (uint32_t i = 0; i < n; ++i) {
        REQUIRE(Rd32(z, p) == 0x02014b50u);
        ZipItem it;
        it.crc = Rd32(z, p + 16);
        const uint32_t csize = Rd32(z, p + 20), nlen = Rd16(z, p + 28), elen = Rd16(z, p + 30), clen = Rd16(z, p + 32), lo = Rd32(z, p + 42);
        it.name = z.substr(p + 46, nlen);
        REQUIRE(Rd32(z, lo) == 0x04034b50u);
        const uint32_t lnlen = Rd16(z, lo + 26), lelen = Rd16(z, lo + 28);
        it.data = z.substr(lo + 30 + lnlen + lelen, csize);
        out.push_back(it);
        p += 46 + nlen + elen + clen;
    }
    return out;
}
const ZipItem* Find(const std::vector<ZipItem>& v, const std::string& name) {
    for (const ZipItem& i : v) if (i.name == name) return &i;
    return nullptr;
}
Entry Mk(const wchar_t* sup, const wchar_t* sp, double kgs, double price) {
    Entry e; e.supplier = sup; e.product = sp; e.kgs = kgs; e.price = price; e.date = L"2026-12-17"; return e;
}
}

TEST_SUITE("Excel export v0.26.4") {
    TEST_CASE("the zip checksum is the standard one") {
        CHECK(xlsx::Crc32("123456789") == 0xCBF43926u);
        CHECK(xlsx::Crc32("") == 0u);
    }

    TEST_CASE("a workbook is a readable zip with the parts Excel needs, and every checksum matches") {
        xlsx::Sheet a; a.name = L"One"; a.rows.push_back({ xlsx::Text(L"x") });
        xlsx::Sheet b; b.name = L"Two"; b.rows.push_back({ xlsx::Num(1.5, xlsx::Fmt::Kg) });
        const auto files = ReadZip(xlsx::BuildWorkbook({ a, b }));
        for (const char* n : { "[Content_Types].xml", "_rels/.rels", "xl/workbook.xml", "xl/_rels/workbook.xml.rels", "xl/styles.xml",
                               "xl/worksheets/sheet1.xml", "xl/worksheets/sheet2.xml" })
            CHECK(Find(files, n) != nullptr);
        for (const ZipItem& f : files) CHECK(xlsx::Crc32(f.data) == f.crc);
        const ZipItem* wb = Find(files, "xl/workbook.xml");
        REQUIRE(wb);
        CHECK(wb->data.find("name=\"One\"") != std::string::npos);
        CHECK(wb->data.find("name=\"Two\"") != std::string::npos);
    }

    TEST_CASE("text is written as a string, never a formula, and is escaped") {
        xlsx::Sheet s; s.name = L"S";
        s.rows.push_back({ xlsx::Text(L"=1+1"), xlsx::Text(L"A & B <c> \"q\""), xlsx::Text(std::wstring(L"bad\x01 char")) });
        const auto files = ReadZip(xlsx::BuildWorkbook({ s }));
        const std::string x = Find(files, "xl/worksheets/sheet1.xml")->data;
        CHECK(x.find("<f>") == std::string::npos);
        CHECK(x.find("t=\"inlineStr\"") != std::string::npos);
        CHECK(x.find(">=1+1<") != std::string::npos);
        CHECK(x.find("A &amp; B &lt;c&gt; &quot;q&quot;") != std::string::npos);
        CHECK(x.find("bad char") != std::string::npos); // the control character is dropped
    }

    TEST_CASE("sheet names are made legal") {
        CHECK(xlsx::SheetName(L"By Species", 0) == L"By Species");
        CHECK(xlsx::SheetName(L"a/b:c*d?e[f]g\\h", 0) == L"a b c d e f g h");
        CHECK(xlsx::SheetName(L"", 2) == L"Sheet3");
        CHECK(xlsx::SheetName(std::wstring(40, L'x'), 0).size() == 31);
    }

    TEST_CASE("column letters and plain decimal numbers") {
        CHECK(xlsx::ColumnLetters(0) == "A");
        CHECK(xlsx::ColumnLetters(25) == "Z");
        CHECK(xlsx::ColumnLetters(26) == "AA");
        CHECK(xlsx::NumberText(12.5) == "12.5");
        CHECK(xlsx::NumberText(38.75000000000001) == "38.75");
        CHECK(xlsx::NumberText(0) == "0");
    }

    TEST_CASE("the report workbook has one sheet per report, with the right totals") {
        std::vector<Entry> v = { Mk(L"Aldous", L"Spanner Crab", 10, 5.0), Mk(L"Aldous", L"Spanner Crab", 20, 6.0),
                                 Mk(L"Corbin", L"Catfish", 4, 2.5) };
        const auto sheets = BuildReportSheets(v);
        REQUIRE(sheets.size() == 4);
        CHECK(sheets[0].name == L"Entries");
        CHECK(sheets[1].name == L"Overview by Supplier");
        CHECK(sheets[2].name == L"By Species");
        CHECK(sheets[3].name == L"Breakdown");
        CHECK(sheets[0].rows.size() == 1 + 3);
        // Overview: two suppliers + header + grand total
        REQUIRE(sheets[1].rows.size() == 4);
        const auto& grand = sheets[1].rows.back();
        CHECK(grand[0].text == L"GRAND TOTAL");
        CHECK(grand[1].number == doctest::Approx(34.0));
        CHECK(grand[2].number == doctest::Approx(10 * 5.0 + 20 * 6.0 + 4 * 2.5));
        CHECK(grand[0].bold);
    }

    TEST_CASE("Breakdown: supplier totals are bold and shaded, species totals are plain") {
        std::vector<Entry> v = { Mk(L"Aldous", L"Spanner Crab", 10, 5.0), Mk(L"Corbin", L"Catfish", 4, 2.5) };
        const auto sheets = BuildReportSheets(v);
        const xlsx::Sheet& bd = sheets[3];
        bool sawSpeciesTotal = false, sawSupplierTotal = false;
        for (const auto& row : bd.rows) {
            if (row[1].text == L"Spanner Crab Total") { sawSpeciesTotal = true; CHECK_FALSE(row[1].bold); CHECK_FALSE(row[4].bold); }
            if (row[1].text == L"SUPPLIER TOTAL") { sawSupplierTotal = true; CHECK(row[1].bold); CHECK(row[1].shaded); CHECK(row[4].bold); }
        }
        CHECK(sawSpeciesTotal);
        CHECK(sawSupplierTotal);
    }

    TEST_CASE("an empty sheet still exports") {
        const auto sheets = BuildReportSheets({});
        REQUIRE(sheets.size() == 4);
        const auto files = ReadZip(xlsx::BuildWorkbook(sheets));
        CHECK(files.size() == 3 + 4 + 2);
    }
}
