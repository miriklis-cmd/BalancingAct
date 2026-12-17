#include "doctest_setup.h"
#include "doctest.h"
#include "../src/core/NameMaster.h"

static NameList MakeList(std::initializer_list<const wchar_t*> names) {
    NameList l;
    for (const wchar_t* n : names) NameListAdd(l, n, L"2026-01-01");
    return l;
}

TEST_SUITE("Name master list") {

TEST_CASE("CollapseNameSpaces trims and collapses") {
    CHECK(CollapseNameSpaces(L"  Port   Fish \t Co  ") == L"Port Fish Co");
    CHECK(CollapseNameSpaces(L"") == L"");
    CHECK(CollapseNameSpaces(L"   ") == L"");
}

TEST_CASE("NameKey ignores case, spaces and punctuation") {
    CHECK(NameKey(L"Port Fish Co.") == NameKey(L"port fish co"));
    CHECK(NameKey(L"Flathead (Sand)") == L"flatheadsand");
    CHECK(NameKey(L"...") == L"");
}

TEST_CASE("NameEditDistance counts a swap as one slip") {
    CHECK(NameEditDistance(L"snapper", L"snapper") == 0);
    CHECK(NameEditDistance(L"snaper", L"snapper") == 1);
    CHECK(NameEditDistance(L"snpaper", L"snapper") == 1);
    CHECK(NameEditDistance(L"abc", L"xyz") == 3);
}

TEST_CASE("ResolveName: exact, snapped and alias matches are silent") {
    NameList l = MakeList({ L"Barramundi", L"Snapper" });
    NameListMerge(l, { L"Barra", L"Barramundi" }, L"Barramundi", L"2026-01-02");

    NameResolution a = ResolveName(l, L"Snapper");
    CHECK(a.kind == NameMatch::Exact);

    NameResolution b = ResolveName(l, L"  snapper ");
    CHECK(b.kind == NameMatch::Snapped);
    CHECK(b.name == L"Snapper");

    NameResolution c = ResolveName(l, L"BARRA");
    CHECK(c.kind == NameMatch::Alias);
    CHECK(c.name == L"Barramundi");
}

TEST_CASE("ResolveName: Near for prefixes and small typos, New otherwise") {
    NameList l = MakeList({ L"Barramundi", L"Snapper", L"Gummy Shark" });

    NameResolution a = ResolveName(l, L"Barra");
    CHECK(a.kind == NameMatch::Near);
    REQUIRE(!a.similar.empty());
    CHECK(a.similar[0] == L"Barramundi");

    NameResolution b = ResolveName(l, L"Snpaer");
    CHECK(b.kind == NameMatch::Near);
    REQUIRE(!b.similar.empty());
    CHECK(b.similar[0] == L"Snapper");

    CHECK(ResolveName(l, L"Pomfret").kind == NameMatch::New);
    CHECK(ResolveName(l, L"Ba").kind == NameMatch::New);      // too short to compare
    CHECK(ResolveName(l, L"Cod").kind == NameMatch::New);
}

TEST_CASE("ResolveName: the start of an alias is a Near match for what it means") {
    NameList l = MakeList({ L"Black Flathead", L"Snapper" });
    NameListMerge(l, { L"Blk Flathead" }, L"Black Flathead", L"d");
    NameResolution r = ResolveName(l, L"Blk flat");
    CHECK(r.kind == NameMatch::Near);
    REQUIRE(r.similar.size() == 1);
    CHECK(r.similar[0] == L"Black Flathead");
    REQUIRE(r.similarVia.size() == 1);
    CHECK(r.similarVia[0] == L"Blk Flathead");
}

TEST_CASE("Near lists each name once even if the name and an alias both match") {
    NameList l = MakeList({ L"Black Flathead" });
    NameListMerge(l, { L"Black Flat" }, L"Black Flathead", L"d");
    NameResolution r = ResolveName(l, L"Black Fla");
    CHECK(r.kind == NameMatch::Near);
    CHECK(r.similar.size() == 1);
}

TEST_CASE("FindAliasStartingWith completes from aliases only, ignoring case") {
    NameList l = MakeList({ L"Black Flathead", L"Gummy Shark" });
    NameListMerge(l, { L"Blk Flathead" }, L"Black Flathead", L"d");
    NameListMerge(l, { L"Blk Flat" }, L"Black Flathead", L"d");
    CHECK(FindAliasStartingWith(l, L"blk fl") == L"Blk Flat");     // alphabetical: "blk flat" < "blk flathead"
    CHECK(FindAliasStartingWith(l, L"Blk Flath") == L"Blk Flathead");
    CHECK(FindAliasStartingWith(l, L"Blk Flathead").empty());        // nothing longer to complete to
    CHECK(FindAliasStartingWith(l, L"Gum").empty());                 // that is a name, not an alias
    CHECK(FindAliasStartingWith(l, L"").empty());
}

TEST_CASE("NameListAddAlias / RemoveAlias / AliasesOf") {
    NameList l = MakeList({ L"Black Flathead", L"Snapper" });
    CHECK(NameListAddAlias(l, L"  Blk   Flat ", L"Black Flathead") == AliasAddResult::Added);
    CHECK(NameListAddAlias(l, L"Dusky Flathead", L"Black Flathead") == AliasAddResult::Added);
    auto a = AliasesOf(l, L"Black Flathead");
    REQUIRE(a.size() == 2);
    CHECK(a[0] == L"Blk Flat");
    CHECK(AliasesOf(l, L"Snapper").empty());
    CHECK(ResolveName(l, L"blk flat").kind == NameMatch::Alias);
    CHECK(NameListAddAlias(l, L"", L"Snapper") == AliasAddResult::Empty);
    CHECK(NameListAddAlias(l, L"black-flathead", L"Black Flathead") == AliasAddResult::SameAsName);
    CHECK(NameListAddAlias(l, L"snapper", L"Black Flathead") == AliasAddResult::IsAName);
    CHECK(NameListAddAlias(l, L"X", L"Missing") == AliasAddResult::NoSuchName);
    // re-pointing replaces rather than duplicating
    CHECK(NameListAddAlias(l, L"BLK FLAT", L"Snapper") == AliasAddResult::Added);
    CHECK(l.aliases.size() == 2);
    CHECK(AliasesOf(l, L"Snapper").size() == 1);
    CHECK(NameListRemoveAlias(l, L"blk flat"));
    CHECK_FALSE(NameListRemoveAlias(l, L"blk flat"));
    CHECK_FALSE(NameListRemoveAlias(l, L""));
}

TEST_CASE("names.txt: supplier email is the 4th field, old 3-field lines still load") {
    NameMasterData d;
    NameListAdd(d.suppliers, L"Port Fish Co", L"2026-11-01");
    NameListAdd(d.suppliers, L"Eden Prawns", L"");
    d.suppliers.emails[L"Port Fish Co"] = L"a@b.com";
    d.suppliers.emails[L"Eden Prawns"] = L"c@d.com";   // no date: the line is "S|Eden Prawns||c@d.com"
    auto lines = BuildNameMasterLines(d);
    CHECK(lines[0] == L"S|Port Fish Co|2026-11-01|a@b.com");
    CHECK(lines[1] == L"S|Eden Prawns||c@d.com");
    NameMasterData e;
    ParseNameMasterLines(lines, e);
    CHECK(e.suppliers.emails == d.suppliers.emails);
    CHECK(e.suppliers.added[L"Port Fish Co"] == L"2026-11-01");

    NameMasterData old;
    ParseNameMasterLines({ L"S|Old Style|2026-01-01", L"S|Bad Mail|2026-01-01|not an address" }, old);
    CHECK(old.suppliers.names.size() == 2);   // the name with a bad address still loads
    CHECK(old.suppliers.emails.empty());      // ... but the address is dropped
}

TEST_CASE("Merging suppliers keeps the kept name's email, else the first found") {
    NameList l = MakeList({ L"A", L"B", L"C" });
    l.emails[L"B"] = L"b@x.com";
    l.emails[L"C"] = L"c@x.com";
    NameListMerge(l, { L"B", L"C" }, L"A", L"d");
    CHECK(l.emails.size() == 1);
    CHECK(l.emails[L"A"] == L"b@x.com");
    NameList m = MakeList({ L"A", L"B" });
    m.emails[L"A"] = L"a@x.com";
    m.emails[L"B"] = L"b@x.com";
    NameListMerge(m, { L"B" }, L"A", L"d");
    CHECK(m.emails[L"A"] == L"a@x.com");
    NameListRemove(m, L"A");
    CHECK(m.emails.empty());
}

TEST_CASE("MigrateLegacyEmails adds missing suppliers, never overwrites an address") {
    NameMasterData d;
    NameListAdd(d.suppliers, L"Known", L"2026-01-01");
    d.suppliers.emails[L"Known"] = L"keep@x.com";
    const int n = MigrateLegacyEmails(d, { L"Known|other@x.com", L"New One|n@x.com", L"junk", L"Bad|nope", L"|x@y.com", L"NoMail|" });
    CHECK(n == 1);
    CHECK(d.suppliers.emails[L"Known"] == L"keep@x.com");
    CHECK(d.suppliers.emails[L"New One"] == L"n@x.com");
    CHECK(NameListHas(d.suppliers, L"New One"));
    CHECK_FALSE(NameListHas(d.suppliers, L"Bad"));
}

TEST_CASE("SyncListEmails keeps only names in the list") {
    NameList l = MakeList({ L"A" });
    SyncListEmails(l, { { L"A", L"a@x.com" }, { L"Gone", L"g@x.com" }, { L"A2", L"" } });
    CHECK(l.emails.size() == 1);
    CHECK(l.emails[L"A"] == L"a@x.com");
}

TEST_CASE("ResolveName on an empty list is always New") {
    NameList l;
    NameResolution r = ResolveName(l, L"Anything");
    CHECK(r.kind == NameMatch::New);
    CHECK(r.name == L"Anything");
}

TEST_CASE("Near list is capped at 3 and ordered closest first") {
    NameList l = MakeList({ L"Whiting King George", L"Whiting", L"Whitings", L"Whiting Sand", L"Whiting School" });
    NameResolution r = ResolveName(l, L"Whiti");
    CHECK(r.kind == NameMatch::Near);
    CHECK(r.similar.size() == 3);
    CHECK(r.similar[0] == L"Whiting");
}

TEST_CASE("NameListMerge removes sources, keeps target, records aliases") {
    NameList l = MakeList({ L"Port Fish Co.", L"port fish co", L"Port Fish Co" });
    NameListMerge(l, { L"Port Fish Co.", L"port fish co", L"Port Fish Co" }, L"Port Fish Co.", L"2026-02-01");
    CHECK(l.names.size() == 1);
    CHECK(l.names[0] == L"Port Fish Co.");
    CHECK(l.aliases.empty()); // all differ only by case/punctuation, so snapping covers them
}

TEST_CASE("NameListMerge adds a missing target and aliases real variants") {
    NameList l = MakeList({ L"Barra", L"Bass" });
    NameListMerge(l, { L"Barra" }, L"Barramundi", L"2026-02-01");
    CHECK(NameListHas(l, L"Barramundi"));
    CHECK_FALSE(NameListHas(l, L"Barra"));
    CHECK(l.aliases[L"Barra"] == L"Barramundi");
}

TEST_CASE("merging again re-points existing aliases") {
    NameList l = MakeList({ L"Barra", L"Barramundi", L"Barramundi Fillet" });
    NameListMerge(l, { L"Barra" }, L"Barramundi", L"d");
    NameListMerge(l, { L"Barramundi" }, L"Barramundi Fillet", L"d");
    CHECK(l.aliases[L"Barra"] == L"Barramundi Fillet");
    CHECK(l.aliases[L"Barramundi"] == L"Barramundi Fillet");
}

TEST_CASE("adding a name on purpose cancels an alias for it") {
    NameList l = MakeList({ L"Barramundi" });
    NameListMerge(l, { L"Barra" }, L"Barramundi", L"d");
    CHECK(ResolveName(l, L"Barra").kind == NameMatch::Alias);
    NameListAdd(l, L"Barra", L"d");
    CHECK(ResolveName(l, L"Barra").kind == NameMatch::Exact);
    CHECK(l.aliases.empty());
}

TEST_CASE("NameListRemove drops the name and aliases pointing at it") {
    NameList l = MakeList({ L"Barramundi" });
    NameListMerge(l, { L"Barra" }, L"Barramundi", L"d");
    NameListRemove(l, L"Barramundi");
    CHECK(l.names.empty());
    CHECK(l.aliases.empty());
}

TEST_CASE("FindDuplicateNameGroups groups names that share a key") {
    auto g = FindDuplicateNameGroups({ L"port fish co", L"Eden Prawns", L"Port Fish Co", L"Port Fish Co." });
    REQUIRE(g.size() == 1);
    CHECK(g[0].size() == 3);
    CHECK(FindDuplicateNameGroups({ L"A", L"B" }).empty());
}

TEST_CASE("NameAddedRecently") {
    CHECK(NameAddedRecently(L"2026-11-06", L"2026-11-06", 7));
    CHECK(NameAddedRecently(L"2026-11-01", L"2026-11-06", 7));
    CHECK_FALSE(NameAddedRecently(L"2026-10-29", L"2026-11-06", 7));
    CHECK_FALSE(NameAddedRecently(L"2026-11-07", L"2026-11-06", 7)); // future
    CHECK_FALSE(NameAddedRecently(L"", L"2026-11-06", 7));
    CHECK(NameAddedRecently(L"2026-12-30", L"2027-01-02", 7));       // across a year boundary
}

TEST_CASE("names.txt lines round-trip") {
    NameMasterData d;
    NameListAdd(d.suppliers, L"Port Fish Co.", L"2026-11-01");
    NameListAdd(d.species, L"Barramundi", L"2026-11-02");
    NameListMerge(d.species, { L"Barra" }, L"Barramundi", L"2026-11-02");
    auto lines = BuildNameMasterLines(d);

    NameMasterData e;
    ParseNameMasterLines(lines, e);
    CHECK(e.suppliers.names == d.suppliers.names);
    CHECK(e.species.names == d.species.names);
    CHECK(e.species.aliases == d.species.aliases);
    CHECK(e.suppliers.added[L"Port Fish Co."] == L"2026-11-01");
}

TEST_CASE("ParseNameMasterLines skips bad lines and dangling aliases") {
    NameMasterData e;
    ParseNameMasterLines({ L"garbage", L"X|what|ever", L"S||2026-01-01", L"S|Good|2026-01-01", L"AS|Old|Missing",
                           L"P|Snapper", L"AP|Snap|Snapper" }, e);
    CHECK(e.suppliers.names.size() == 1);
    CHECK(e.suppliers.aliases.empty());   // "Missing" is not in the list
    CHECK(e.species.names.size() == 1);   // a line without a date still loads
    CHECK(e.species.aliases[L"Snap"] == L"Snapper");
}

}

TEST_CASE("GroupKey (reports) and NameKey (typing/merging) agree (v0.17.0)") {
    for (const wchar_t* s : { L"Port Fish Co.", L"S/Mlt", L"J T Gray", L"lyons", L"Lyons ", L"Wgreen" })
        CHECK(GroupKey(s) == NameKey(s));
}

TEST_SUITE("Mixed lots v0.25.36") {
    TEST_CASE("flags are matched by NameKey and kept in their own spelling") {
        MixedLotData d;
        CHECK(MixedLotAdd(d, L"Rock  x", L"2026-12-07"));
        CHECK(d.names.size() == 1);
        CHECK(d.names[0] == L"Rock x");
        CHECK(MixedLotFind(d, L"rock X") == L"Rock x");
        CHECK(MixedLotHas(d, L"ROCKX"));
        CHECK_FALSE(MixedLotHas(d, L"Rock"));
        CHECK_FALSE(MixedLotAdd(d, L"rock x", L"2026-12-08")); // already flagged
        CHECK_FALSE(MixedLotAdd(d, L"   ", L"2026-12-08"));
        CHECK(MixedLotRemove(d, L"ROCK x"));
        CHECK(d.names.empty());
        CHECK_FALSE(MixedLotRemove(d, L"rock x"));
    }
    TEST_CASE("suggestions: x as the last word, mix, & and the word and - never a plain name") {
        CHECK(LooksLikeMixedLotName(L"rock x"));
        CHECK(LooksLikeMixedLotName(L"Flounder X"));
        CHECK(LooksLikeMixedLotName(L"x"));
        CHECK(LooksLikeMixedLotName(L"Mixed"));
        CHECK(LooksLikeMixedLotName(L"Skate & Gar"));
        CHECK(LooksLikeMixedLotName(L"skate and gar"));
        CHECK_FALSE(LooksLikeMixedLotName(L"Gemfish H&G"));  // head and gutted is a form of one species
        CHECK_FALSE(LooksLikeMixedLotName(L"H & G Sardines"));
        CHECK(LooksLikeMixedLotName(L"fill & H&G"));         // the first & is still a real "and"
        CHECK(LooksLikeMixedLotName(L"Rock & Flat"));
        CHECK_FALSE(LooksLikeMixedLotName(L"Boxfish"));      // an x inside a word does not count
        CHECK_FALSE(LooksLikeMixedLotName(L"Barramundi"));
        CHECK_FALSE(LooksLikeMixedLotName(L"Sandy"));        // "and" inside a word does not count
        CHECK_FALSE(LooksLikeMixedLotName(L""));
        CHECK_FALSE(LooksLikeMixedLotName(L"rock gar pike")); // only Jack can say this one is a mix
    }
    TEST_CASE("file lines round-trip and bad lines are skipped") {
        MixedLotData d;
        MixedLotAdd(d, L"Mixed", L"2026-12-07");
        MixedLotAdd(d, L"rock x", L"");
        const std::vector<std::wstring> lines = BuildMixedLotLines(d);
        REQUIRE(lines.size() == 2);
        CHECK(lines[0] == L"M|Mixed|2026-12-07");
        CHECK(lines[1] == L"M|rock x|");
        MixedLotData back;
        ParseMixedLotLines({ L"M|Mixed|2026-12-07", L"junk", L"S|Port|2026-01-01", L"M||2026-01-01", L"M|rock x|", L"M|mixed|2026-12-09" }, back);
        REQUIRE(back.names.size() == 2);
        CHECK(back.names[0] == L"Mixed");
        CHECK(back.added[L"Mixed"] == L"2026-12-07");
        CHECK(back.names[1] == L"rock x");
    }
}

TEST_SUITE("Mixed lots have no unusual-price check v0.25.39") {
    TEST_CASE("an exempt species gets no baseline, so nothing is flagged") {
        std::vector<Entry> v;
        for (double p : { 8.0, 8.0, 8.0, 8.0, 1.0 }) { Entry e; e.product = L"Mixed"; e.price = p; v.push_back(e); }
        for (double p : { 8.0, 8.0, 8.0, 8.0, 1.0 }) { Entry e; e.product = L"Snapper"; e.price = p; v.push_back(e); }
        g_isOutlierExempt = [](const std::wstring& n) { return GroupKey(n) == GroupKey(L"Mixed"); };
        ReevaluateOutlierFlagsForSpecies(v, L"Mixed");
        ReevaluateOutlierFlagsForSpecies(v, L"Snapper");
        g_isOutlierExempt = nullptr;
        for (int i = 0; i < 5; i++) CHECK_FALSE(v[i].priceFlagged);   // Mixed: the $1 is fine
        CHECK(v[9].priceFlagged);                                       // Snapper: the $1 is still unusual
    }
}

TEST_CASE("AliasTargetOf finds a complete alias only v0.25.42") {
    NameList l = MakeList({ L"Mixed", L"Xmas Crabs" });
    NameListAddAlias(l, L"x", L"Mixed");
    CHECK(AliasTargetOf(l, L"x") == L"Mixed");
    CHECK(AliasTargetOf(l, L"X") == L"Mixed");
    CHECK(AliasTargetOf(l, L"xm").empty());
    CHECK(AliasTargetOf(l, L"Xmas Crabs").empty());   // a name, not an alias
    CHECK(AliasTargetOf(l, L"").empty());
}

#include "../src/core/NameSyncLogic.h"
#include "../src/core/NameFindLogic.h"

TEST_SUITE("Shared name lists v0.25.49") {
    using namespace name_sync;
    TEST_CASE("which side changed decides what happens") {
        CHECK(Decide(false, "", false, "", "") == Action::Nothing);           // nothing anywhere
        CHECK(Decide(false, "", true, "L", "") == Action::PushLocal);         // shared file missing: create it
        CHECK(Decide(true, "S", false, "", "") == Action::TakeShared);        // new PC: take the shared lists
        CHECK(Decide(true, "X", true, "X", "") == Action::Nothing);           // identical
        CHECK(Decide(true, "S", true, "L", "") == Action::Merge);             // never synced, they differ
        CHECK(Decide(true, "B", true, "L", "B") == Action::PushLocal);        // only this PC changed
        CHECK(Decide(true, "S", true, "B", "B") == Action::TakeShared);       // only the other PC changed
        CHECK(Decide(true, "S", true, "L", "B") == Action::Merge);            // both changed
    }
    TEST_CASE("merging keeps names either PC added, this PC's spelling and order first") {
        NameMasterData a, b;
        NameListAdd(a.suppliers, L"Corbin", L"2026-01-01");
        NameListAdd(a.suppliers, L"Port Fish Co.", L"2026-01-02");
        NameListAdd(b.suppliers, L"port fish co", L"2026-01-02");   // same name, different spelling
        NameListAdd(b.suppliers, L"Yardley Sea Farms", L"2026-02-01");
        NameListAdd(a.species, L"Snapper", L"2026-01-01");
        NameListAdd(b.species, L"Whiting", L"2026-02-02");
        const NameMasterData m = MergeNames(a, b);
        REQUIRE(m.suppliers.names.size() == 3);
        CHECK(m.suppliers.names[0] == L"Corbin");
        CHECK(m.suppliers.names[1] == L"Port Fish Co.");   // this PC's spelling, not added twice
        CHECK(m.suppliers.names[2] == L"Yardley Sea Farms");
        CHECK(m.species.names.size() == 2);
    }
    TEST_CASE("merging fills in a missing email and date, never overwrites this PC's") {
        NameMasterData a, b;
        NameListAdd(a.suppliers, L"Corbin", L"");
        NameListAdd(a.suppliers, L"Jevans and Son", L"2026-01-01");
        a.suppliers.emails[L"Jevans and Son"] = L"mine@example.com";
        NameListAdd(b.suppliers, L"Corbin", L"2026-03-03");
        b.suppliers.emails[L"Corbin"] = L"corbin@example.com";
        NameListAdd(b.suppliers, L"Jevans and Son", L"2026-01-01");
        b.suppliers.emails[L"Jevans and Son"] = L"theirs@example.com";
        const NameMasterData m = MergeNames(a, b);
        CHECK(m.suppliers.added.at(L"Corbin") == L"2026-03-03");
        CHECK(m.suppliers.emails.at(L"Corbin") == L"corbin@example.com");
        CHECK(m.suppliers.emails.at(L"Jevans and Son") == L"mine@example.com");
    }
    TEST_CASE("merging aliases: added when the target exists, this PC's wins, a real name is never shadowed") {
        NameMasterData a, b;
        NameListAdd(a.species, L"Snapper", L"");
        NameListAdd(b.species, L"Snapper", L"");
        NameListAdd(b.species, L"Whiting", L"");
        b.species.aliases[L"snaper"] = L"Snapper";
        b.species.aliases[L"whiting"] = L"Snapper";      // would shadow the real name Whiting once it is merged in
        b.species.aliases[L"lost"] = L"Nothing Here";    // target not in the list
        a.species.aliases[L"snaper"] = L"Snapper";
        const NameMasterData m = MergeNames(a, b);
        CHECK(m.species.aliases.size() == 1);
        CHECK(m.species.aliases.at(L"snaper") == L"Snapper");
    }
    TEST_CASE("mixed lots merge by name key") {
        MixedLotData a, b;
        MixedLotAdd(a, L"rock x", L"2026-12-01");
        MixedLotAdd(b, L"Rock X", L"2026-12-02");
        MixedLotAdd(b, L"flounder x", L"2026-12-03");
        const MixedLotData m = MergeMixed(a, b);
        REQUIRE(m.names.size() == 2);
        CHECK(m.names[0] == L"rock x");
        CHECK(m.names[1] == L"flounder x");
    }
}

TEST_SUITE("Find box in Manage Names v0.26.0") {
    using namespace name_find;
    static const std::vector<std::wstring> kNames = { L"Calamari", L"Catfish", L"Flathead", L"Gummy Shark", L"King George Whiting", L"Sand Whiting", L"Whiting" };
    static const std::vector<std::wstring> kAliases = { L"", L"", L"Blk Flat, Dusky Flathead", L"", L"KG Whiting", L"", L"" };

    TEST_CASE("Clean trims and lower-cases; blank means nothing to find") {
        CHECK(Clean(L"  GuMmy ") == L"gummy");
        CHECK(Clean(L"   ").empty());
        CHECK(Clean(L"").empty());
        CHECK(FindHits(kNames, kAliases, L"   ").all.empty());
    }

    TEST_CASE("matches are found anywhere in the name, ignoring case, in list order") {
        const Hits h = FindHits(kNames, kAliases, L"whit");
        REQUIRE(h.all.size() == 3);
        CHECK(h.all[0] == 4); // King George Whiting
        CHECK(h.all[1] == 5); // Sand Whiting
        CHECK(h.all[2] == 6); // Whiting
        CHECK(h.startsWith == 6); // only "Whiting" STARTS with it
    }

    TEST_CASE("typing selects the name that starts with the text in preference to one that only contains it") {
        const Hits h = FindHits(kNames, kAliases, L"whiting");
        CHECK(PickTarget(h, false, -1) == 6);
        const Hits g = FindHits(kNames, kAliases, L"sha");
        CHECK(PickTarget(g, false, -1) == 3);
        const Hits c = FindHits(kNames, kAliases, L"ca"); // Calamari and Catfish both start with it: the first
        CHECK(PickTarget(c, false, -1) == 0);
    }

    TEST_CASE("the text is also matched against the also-known-as spellings") {
        const Hits h = FindHits(kNames, kAliases, L"blk fl");
        REQUIRE(h.all.size() == 1);
        CHECK(h.all[0] == 2);
        CHECK(h.startsWith == -1); // matched through the alias, not the start of the name
        CHECK(PickTarget(h, false, -1) == 2);
        const Hits k = FindHits(kNames, kAliases, L"kg");
        REQUIRE(k.all.size() == 1);
        CHECK(k.all[0] == 4);
    }

    TEST_CASE("Enter goes to the next match and wraps round to the first") {
        const Hits h = FindHits(kNames, kAliases, L"whit"); // rows 4, 5, 6
        CHECK(PickTarget(h, true, 4) == 5);
        CHECK(PickTarget(h, true, 5) == 6);
        CHECK(PickTarget(h, true, 6) == 4); // wrapped
        CHECK(PickTarget(h, true, -1) == 4); // nothing selected yet
        CHECK(PickTarget(h, true, 0) == 4);  // selected row before the first match
    }

    TEST_CASE("no match selects nothing and says so") {
        const Hits h = FindHits(kNames, kAliases, L"zzz");
        CHECK(h.all.empty());
        CHECK(PickTarget(h, false, 3) == -1);
        CHECK(PickTarget(h, true, 3) == -1);
        CHECK(InfoText(L"zzz", h) == L"No match");
    }

    TEST_CASE("the note beside the box") {
        CHECK(InfoText(L"", FindHits(kNames, kAliases, L"")).empty());
        CHECK(InfoText(L"gummy", FindHits(kNames, kAliases, L"gummy")) == L"1 match");
        CHECK(InfoText(L"whit", FindHits(kNames, kAliases, L"whit")) == L"3 matches (Enter = next)");
    }

    TEST_CASE("aliases list shorter than names is tolerated") {
        const Hits h = FindHits(kNames, std::vector<std::wstring>{}, L"flat");
        REQUIRE(h.all.size() == 1);
        CHECK(h.all[0] == 2);
    }
}
