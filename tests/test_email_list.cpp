#include "doctest_setup.h"
#include "doctest.h"
#include "../src/core/NameMaster.h"

namespace {
SupplierGroup OneSupplier(const wchar_t* name) {
    Entry e; e.supplier = name; e.product = L"Gummy Shark"; e.kgs = 10; e.price = 5; e.date = L"2026-12-17";
    const auto data = BuildBreakdownData({ e });
    REQUIRE(data.size() == 1);
    return data[0];
}
}

TEST_SUITE("Several addresses and don't-email v0.27.0") {
    TEST_CASE("one address, as before") {
        const EmailFieldParse p = ParseEmailField(L"jo@abc.com");
        CHECK(p.ok);
        CHECK_FALSE(p.field.dontEmail);
        REQUIRE(p.field.addresses.size() == 1);
        CHECK(p.field.addresses[0] == L"jo@abc.com");
    }

    TEST_CASE("commas, semicolons and spaces all separate addresses, in order") {
        for (const wchar_t* text : { L"a@x.com, b@y.com;c@z.com", L"a@x.com;b@y.com , c@z.com", L"  a@x.com   b@y.com\tc@z.com  ", L"a@x.com,,b@y.com;;c@z.com,", L"a@x.com\r\nb@y.com\nc@z.com" }) {
            const EmailFieldParse p = ParseEmailField(text);
            REQUIRE(p.ok);
            REQUIRE(p.field.addresses.size() == 3);
            CHECK(p.field.addresses[0] == L"a@x.com");
            CHECK(p.field.addresses[1] == L"b@y.com");
            CHECK(p.field.addresses[2] == L"c@z.com");
        }
    }

    TEST_CASE("the same address typed twice counts once (ignoring capitals)") {
        const EmailFieldParse p = ParseEmailField(L"a@x.com, A@X.com; b@y.com");
        REQUIRE(p.ok);
        CHECK(p.field.addresses.size() == 2);
    }

    TEST_CASE("empty text is fine and means no address") {
        CHECK(ParseEmailField(L"").ok);
        CHECK(ParseEmailField(L"   ").field.addresses.empty());
        CHECK_FALSE(HasEmailAddress(L""));
    }

    TEST_CASE("a bad address anywhere in the list is refused, naming it") {
        const EmailFieldParse p = ParseEmailField(L"a@x.com, not-an-email, b@y.com");
        CHECK_FALSE(p.ok);
        CHECK(p.error.find(L"not-an-email") != std::wstring::npos);
        CHECK_FALSE(ParseEmailField(L"Jo Bloggs <jo@abc.com>").ok); // pasted from a mail program
    }

    TEST_CASE("at most five addresses") {
        CHECK(ParseEmailField(L"a@x.com,b@x.com,c@x.com,d@x.com,e@x.com").ok);
        const EmailFieldParse p = ParseEmailField(L"a@x.com,b@x.com,c@x.com,d@x.com,e@x.com,f@x.com");
        CHECK_FALSE(p.ok);
        CHECK(p.error.find(L"5") != std::wstring::npos);
    }

    TEST_CASE("a leading ! means don't email, and the addresses are kept") {
        const EmailFieldParse p = ParseEmailField(L"!a@x.com; b@y.com");
        REQUIRE(p.ok);
        CHECK(p.field.dontEmail);
        CHECK(p.field.addresses.size() == 2);
        const EmailFieldParse bare = ParseEmailField(L"!");
        REQUIRE(bare.ok);
        CHECK(bare.field.dontEmail);
        CHECK(bare.field.addresses.empty());
        CHECK(DontEmailSupplier(L"  !"));
        CHECK_FALSE(DontEmailSupplier(L"a@x.com"));
        CHECK_FALSE(HasEmailAddress(L"!"));      // flagged but no address yet
        CHECK(HasEmailAddress(L"!a@x.com"));
    }

    TEST_CASE("an invalid list still reports the don't-email mark") {
        const EmailFieldParse p = ParseEmailField(L"!nonsense");
        CHECK_FALSE(p.ok);
        CHECK(p.field.dontEmail);
    }

    TEST_CASE("the stored text is tidy and parses back to the same thing") {
        EmailField f; f.dontEmail = true; f.addresses = { L"a@x.com", L"b@y.com" };
        CHECK(FormatEmailField(f) == L"!a@x.com; b@y.com");
        const EmailFieldParse back = ParseEmailField(FormatEmailField(f));
        REQUIRE(back.ok);
        CHECK(back.field.dontEmail);
        CHECK(back.field.addresses == f.addresses);
        EmailField none;
        CHECK(FormatEmailField(none).empty());
        none.dontEmail = true;
        CHECK(FormatEmailField(none) == L"!");
    }

    TEST_CASE("the Manage Names column text") {
        CHECK(EmailColumnText(L"") == L"no email saved");
        CHECK(EmailColumnText(L"a@x.com,b@y.com") == L"a@x.com; b@y.com");
        CHECK(EmailColumnText(L"!") == L"not emailed");
        CHECK(EmailColumnText(L"!a@x.com") == L"not emailed  (a@x.com)");
    }

    TEST_CASE("mailto: first address is To, the others are cc, each encoded on its own") {
        const MailtoBuildResult one = BuildMailtoUri(L"a@x.com", L"S", L"B");
        REQUIRE(one.ok);
        CHECK(one.uri == L"mailto:a@x.com?subject=S&body=B"); // unchanged for one address
        const MailtoBuildResult three = BuildMailtoUri(L"a@x.com; b@y.com, c@z.com", L"S", L"B");
        REQUIRE(three.ok);
        CHECK(three.uri == L"mailto:a@x.com?cc=b@y.com,c@z.com&subject=S&body=B");
        const MailtoBuildResult flagged = BuildMailtoUri(L"!a@x.com;b@y.com", L"S", L"B"); // the don't-email mark never reaches the link
        REQUIRE(flagged.ok);
        CHECK(flagged.uri == L"mailto:a@x.com?cc=b@y.com&subject=S&body=B");
        const MailtoBuildResult blank = BuildMailtoUri(L"", L"S", L"B");
        REQUIRE(blank.ok);
        CHECK(blank.uri == L"mailto:?subject=S&body=B");
    }

    TEST_CASE("mailto: an address that tries to add a parameter or recipient is refused") {
        CHECK_FALSE(BuildMailtoUri(L"a@x.com&bcc=evil@e.com", L"S", L"B").ok);
        CHECK_FALSE(BuildMailtoUri(L"a@x.com, b@y.com?cc=evil@e.com", L"S", L"B").ok);
        CHECK_FALSE(BuildMailtoUri(L"a@x.com, bad", L"S", L"B").ok);
    }

    TEST_CASE("draft email (Gmail / Outlook): To is the first address, Cc the rest, and nothing can inject a header") {
        const SupplierGroup sg = OneSupplier(L"Aldous");
        const EmlBuildResult r = BuildSupplierEml(sg, 9, L"17 Dec", L"a@x.com; b@y.com, c@z.com", L"Prices", false);
        REQUIRE(r.ok);
        CHECK(r.content.find("To: a@x.com\r\nCc: b@y.com, c@z.com\r\nSubject: ") == 0);
        const EmlBuildResult one = BuildSupplierEml(sg, 9, L"17 Dec", L"a@x.com", L"Prices", false);
        REQUIRE(one.ok);
        CHECK(one.content.find("Cc:") == std::string::npos);
        const EmlBuildResult blank = BuildSupplierEml(sg, 9, L"17 Dec", L"", L"Prices", false);
        REQUIRE(blank.ok);
        CHECK(blank.content.find("To: \r\nSubject: ") == 0);
        const EmlBuildResult inject = BuildSupplierEml(sg, 9, L"17 Dec", L"a@x.com\r\nBcc: evil@e.com", L"Prices", false);
        CHECK_FALSE(inject.ok);
        const EmlBuildResult unsent = BuildSupplierEml(sg, 9, L"17 Dec", L"!a@x.com, b@y.com", L"Prices", true);
        REQUIRE(unsent.ok);
        CHECK(unsent.content.find("X-Unsent: 1\r\nTo: a@x.com\r\nCc: b@y.com\r\n") == 0);
    }

    TEST_CASE("Email Suppliers: who starts ticked, and who is left to email") {
        std::vector<Entry> v;
        for (const wchar_t* s : { L"Aldous", L"Corbin", L"Inlet Co" }) {
            Entry e; e.supplier = s; e.product = L"Skate"; e.kgs = 1; e.price = 1; e.date = L"2026-12-17"; v.push_back(e);
        }
        const auto data = BuildBreakdownData(v);
        std::map<std::wstring, std::wstring> emails = { { L"Aldous", L"a@x.com" }, { L"Corbin", L"!b@y.com" }, { L"Inlet Co", L"!" } };
        const std::set<std::wstring> skip = DefaultDontEmailToday(data, emails);
        CHECK(skip.size() == 2);
        CHECK(skip.count(L"Corbin") == 1);
        CHECK(skip.count(L"Inlet Co") == 1);
        const auto left = SuppliersToEmail(data, skip);
        REQUIRE(left.size() == 1);
        CHECK(left[0].supplier == L"Aldous");
        // flipping it for today: a usually-emailed supplier skipped, a usually-skipped one emailed
        std::set<std::wstring> today = { L"Aldous" };
        const auto left2 = SuppliersToEmail(data, today);
        CHECK(left2.size() == 2);
        CHECK(SuppliersToEmail(data, std::set<std::wstring>{ L"Aldous", L"Corbin", L"Inlet Co" }).empty());
        CHECK(BulletList({ L"A", L"B" }) == L"  - A\n  - B\n");
    }

    TEST_CASE("names.txt keeps several addresses and the don't-email mark, and old lines still load") {
        NameMasterData d;
        ParseNameMasterLines({ L"S|Aldous|2026-12-01|jo@abc.com", L"S|Corbin|2026-12-01|!a@x.com,  b@y.com", L"S|Inlet Co|2026-12-01|!",
                               L"S|Bad|2026-12-01|!nonsense", L"S|Worse|2026-12-01|nonsense", L"S|Plain|2026-12-01" }, d);
        CHECK(d.suppliers.emails[L"Aldous"] == L"jo@abc.com");
        CHECK(d.suppliers.emails[L"Corbin"] == L"!a@x.com; b@y.com"); // tidied
        CHECK(d.suppliers.emails[L"Inlet Co"] == L"!");
        CHECK(d.suppliers.emails[L"Bad"] == L"!");                 // the bad list goes, the mark stays
        CHECK(d.suppliers.emails.count(L"Worse") == 0);            // the bad list goes
        CHECK(d.suppliers.emails.count(L"Plain") == 0);
        CHECK(NameListHas(d.suppliers, L"Worse"));                  // the supplier itself still loads
        // and it round-trips
        NameMasterData back;
        ParseNameMasterLines(BuildNameMasterLines(d), back);
        CHECK(back.suppliers.emails == d.suppliers.emails);
    }

    TEST_CASE("the don't-email mark follows a supplier through a merge like its address does") {
        NameMasterData d;
        ParseNameMasterLines({ L"S|Aldous|2026-12-01|!jo@abc.com", L"S|Aldus|2026-12-01" }, d);
        NameListMerge(d.suppliers, { L"Aldus" }, L"Aldous", L"2026-12-17");
        CHECK(d.suppliers.emails[L"Aldous"] == L"!jo@abc.com");
    }
}
