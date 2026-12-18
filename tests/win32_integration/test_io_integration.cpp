// Windows integration tests - file loading (Phase 1 item 3).
//
// Exercises FishBalanceWin32IO.h's LoadFbdFileContent()/ReadAllBytes()
// against REAL files in a real, uniquely-named temporary directory - not
// synthetic in-memory strings handed straight to ParseFbdContent() the way
// the portable tests/test_fbd_loader.cpp suite already does. This is
// deliberately a different layer: test_fbd_loader.cpp already covers every
// FbdErrorCode variation exhaustively at the parse level (no I/O at all);
// this file proves the Win32 file-I/O boundary above it - GetFileAttributesW/
// fopen/fseek/fread and the size cap - behaves correctly against a genuine
// file on disk, without linking any of main.cpp's GUI code.
//
// "Snapshot the live in-memory document before a failed load, assert it's
// unchanged afterward" and "assert autosave is not modified by failed
// loading" require access to main.cpp's own globals (g_entries, etc.), which
// are declared `static` (internal linkage) and therefore unreachable from
// this separate translation unit - those two properties are instead proven
// directly inside main.cpp's own FBM_BUILDING_TESTS block (see the
// "File loading failures leave the live document and autosave untouched"
// TEST_SUITE there), compiled into this same executable.
#include "../doctest_setup.h"
#include "../doctest.h"

// <windows.h> defines min/max as macros unless this is set first, which
// silently mangles any std::min/std::max call in FishBalanceCore.h into a
// broken expression before the compiler ever sees it as a function call -
// main.cpp defines this itself (see its own top-of-file comment), but this
// is a separate translation unit that doesn't include main.cpp, so it needs
// its own copy of the same fix.
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <string>
#include <vector>

#include "../../src/core/FishBalanceCore.h"
#include "../../src/data/FishBalanceWin32IO.h"
#include "../../src/data/CentralCopy.h"
#include "../../src/data/OpenCheck.h"
#include "../../src/data/NameSync.h"

namespace {

// A fresh, uniquely-named, empty directory under the system temp path,
// removed (non-recursively - every test below writes at most one flat file
// into it) when the guard goes out of scope.
struct TempDir {
    std::wstring path;
    TempDir() {
        wchar_t base[MAX_PATH];
        GetTempPathW(MAX_PATH, base);
        wchar_t unique[MAX_PATH];
        GetTempFileNameW(base, L"fio", 0, unique);
        DeleteFileW(unique);
        CreateDirectoryW(unique, nullptr);
        path = unique;
    }
    ~TempDir() {
        // Best-effort: remove any file(s) this test wrote, then the directory.
        std::wstring pattern = path + L"\\*";
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                std::wstring name = fd.cFileName;
                if (name == L"." || name == L"..") continue;
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                    DeleteFileW((path + L"\\" + name).c_str());
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        RemoveDirectoryW(path.c_str());
    }
    std::wstring file(const wchar_t* name) const { return path + L"\\" + name; }
};

void WriteRawFile(const std::wstring& path, const std::string& bytes) {
    FILE* f = Win32IO_OpenFileW(path, L"wb");
    REQUIRE(f != nullptr);
    if (!bytes.empty()) {
        size_t written = fwrite(bytes.data(), 1, bytes.size(), f);
        REQUIRE(written == bytes.size());
    }
    fclose(f);
}

std::string Utf8(const std::wstring& w) { return WToUtf8(w); }

} // namespace

TEST_SUITE("Windows integration - file loading (Phase 1 item 3)") {

TEST_CASE("missing file is reported as not found, not silently empty") {
    TempDir dir;
    LoadFbdFileResult r = LoadFbdFileContent(dir.file(L"does_not_exist.fbd"));
    CHECK_FALSE(r.ok);
    CHECK(r.errorMessage.find(L"does not exist") != std::wstring::npos);
}

TEST_CASE("a genuinely oversized file is rejected before being fully read") {
    TempDir dir;
    std::wstring path = dir.file(L"oversized.fbd");
    // kMaxReadableFileBytes is 100MB (FishBalanceWin32IO.h) - write one byte
    // past it. This is a real file on a real disk, not a mocked size, so the
    // whole read path (GetFileAttributesW, fopen, fseek/ftell) is exercised
    // exactly as it would be for a genuinely oversized document.
    FILE* f = Win32IO_OpenFileW(path, L"wb");
    REQUIRE(f != nullptr);
    std::string chunk(1024 * 1024, 'A'); // 1MB chunk, written repeatedly
    for (int i = 0; i < 100; i++) {
        REQUIRE(fwrite(chunk.data(), 1, chunk.size(), f) == chunk.size());
    }
    REQUIRE(fwrite("X", 1, 1, f) == 1); // the one byte that pushes it over 100MB
    fclose(f);

    LoadFbdFileResult r = LoadFbdFileContent(path);
    CHECK_FALSE(r.ok);
    CHECK(r.errorMessage.find(L"100MB limit") != std::wstring::npos);
}

TEST_CASE("invalid UTF-8 is rejected rather than silently mangled") {
    TempDir dir;
    std::wstring path = dir.file(L"bad_utf8.fbd");
    // 0xFF is not a valid UTF-8 lead byte in any position. The literal is
    // split after \xFE so MSVC doesn't greedily consume the following 'b'
    // as part of the hex escape (\x takes as many hex digits as follow it,
    // and 'b' is a valid one - \xFEb overflows a char and fails to compile).
    std::string bytes = "DEBTOR=100\nCASH=0\nBEGIN\n\xFF\xFE" "broken\nEND\n";
    WriteRawFile(path, bytes);

    LoadFbdFileResult r = LoadFbdFileContent(path);
    CHECK_FALSE(r.ok);
    CHECK(r.errorMessage.find(L"UTF-8") != std::wstring::npos);
}

TEST_CASE("missing BEGIN/END markers are rejected") {
    TempDir dir;
    std::wstring path = dir.file(L"no_markers.fbd");
    WriteRawFile(path, Utf8(L"DEBTOR=100\nCASH=0\n"));

    LoadFbdFileResult r = LoadFbdFileContent(path);
    CHECK_FALSE(r.ok);
    CHECK(r.errorMessage.find(L"BEGIN") != std::wstring::npos);
}

TEST_CASE("a duplicate BEGIN is rejected") {
    TempDir dir;
    std::wstring path = dir.file(L"dup_begin.fbd");
    WriteRawFile(path, Utf8(L"DEBTOR=0\nCASH=0\nBEGIN\nBEGIN\nEND\n"));

    LoadFbdFileResult r = LoadFbdFileContent(path);
    CHECK_FALSE(r.ok);
}

TEST_CASE("a misordered END before BEGIN is rejected") {
    TempDir dir;
    std::wstring path = dir.file(L"end_before_begin.fbd");
    WriteRawFile(path, Utf8(L"DEBTOR=0\nCASH=0\nEND\nBEGIN\n"));

    LoadFbdFileResult r = LoadFbdFileContent(path);
    CHECK_FALSE(r.ok);
}

TEST_CASE("a malformed data row (wrong field count) is rejected") {
    TempDir dir;
    std::wstring path = dir.file(L"malformed_row.fbd");
    // A real row needs Supplier|Species|Kgs|Price|Date|Notes|Flag (7 fields)
    // - this one is missing several.
    WriteRawFile(path, Utf8(L"DEBTOR=0\nCASH=0\nBEGIN\nOnlyTwo|Fields\nEND\n"));

    LoadFbdFileResult r = LoadFbdFileContent(path);
    CHECK_FALSE(r.ok);
}

TEST_CASE("a non-numeric Kgs field is rejected") {
    TempDir dir;
    std::wstring path = dir.file(L"bad_number.fbd");
    WriteRawFile(path, Utf8(L"DEBTOR=0\nCASH=0\nBEGIN\nSupplier|Species|notANumber|5.0|2026-01-01||0\nEND\n"));

    LoadFbdFileResult r = LoadFbdFileContent(path);
    CHECK_FALSE(r.ok);
}

TEST_CASE("excessive records (over kMaxEntryRecords) are rejected") {
    TempDir dir;
    std::wstring path = dir.file(L"too_many_records.fbd");

    std::string content = "DEBTOR=0\nCASH=0\nBEGIN\n";
    // One row over the documented cap (FishBalanceCore.h's kMaxEntryRecords).
    // A real file with 100,001 short rows - large but well within what a
    // single WriteFile call handles comfortably in a test.
    std::string row = "Supplier|Species|1.0|1.0|2026-01-01||0\n";
    content.reserve(content.size() + row.size() * (kMaxEntryRecords + 1) + 8);
    for (size_t i = 0; i < kMaxEntryRecords + 1; i++) content += row;
    content += "END\n";
    WriteRawFile(path, content);

    LoadFbdFileResult r = LoadFbdFileContent(path);
    CHECK_FALSE(r.ok);
    CHECK(r.errorMessage.find(std::to_wstring(kMaxEntryRecords)) != std::wstring::npos);
}

TEST_CASE("a single line over kMaxLineLength is rejected") {
    TempDir dir;
    std::wstring path = dir.file(L"line_too_long.fbd");
    std::string longNotes(kMaxLineLength + 10, 'x');
    std::string content = "DEBTOR=0\nCASH=0\nBEGIN\nSupplier|Species|1.0|1.0|2026-01-01|" + longNotes + "|0\nEND\n";
    WriteRawFile(path, content);

    LoadFbdFileResult r = LoadFbdFileContent(path);
    CHECK_FALSE(r.ok);
}

TEST_CASE("stray content outside BEGIN/END is rejected") {
    TempDir dir;
    std::wstring path = dir.file(L"stray_content.fbd");
    WriteRawFile(path, Utf8(L"DEBTOR=0\nCASH=0\nsome unexpected line\nBEGIN\nEND\n"));

    LoadFbdFileResult r = LoadFbdFileContent(path);
    CHECK_FALSE(r.ok);
}

TEST_CASE("a valid file with no entries loads successfully") {
    TempDir dir;
    std::wstring path = dir.file(L"empty_but_valid.fbd");
    WriteRawFile(path, Utf8(L"DEBTOR=0\nCASH=0\nBEGIN\nEND\n"));

    LoadFbdFileResult r = LoadFbdFileContent(path);
    REQUIRE(r.ok);
    CHECK(r.parsed.entries.empty());
}

TEST_CASE("a valid file with entries round-trips through the real file system") {
    TempDir dir;
    std::wstring path = dir.file(L"valid.fbd");
    WriteRawFile(path, Utf8(
        L"DEBTOR=100\nCASH=50\nBEGIN\n"
        L"Acme Fish|Salmon|10.5000|8.0000|2026-09-30|fresh|0\n"
        L"END\n"));

    LoadFbdFileResult r = LoadFbdFileContent(path);
    REQUIRE(r.ok);
    REQUIRE(r.parsed.entries.size() == 1);
    CHECK(r.parsed.entries[0].supplier == L"Acme Fish");
    CHECK(r.parsed.entries[0].product == L"Salmon");
    CHECK(r.parsed.debtor == L"100");
    CHECK(r.parsed.cash == L"50");
}

} // TEST_SUITE

// ---------------------------------------------------------------------------
// v0.25.45: copying finalized days to the central folder (src/data/CentralCopy.h), against real folders.
// "central" stands in for \\server-name\fbm; "local" is this PC's history folder; "data" holds central_sent.txt.
// ---------------------------------------------------------------------------
namespace {
struct CentralFixture {
    TempDir central, local, data;
    std::wstring centralHistory() const { return central.path + L"\\history"; }
    CentralFixture() {}
    ~CentralFixture() {
        {
            const std::wstring keep = centralHistory() + L"\\replaced";
            WIN32_FIND_DATAW kd;
            HANDLE kh = FindFirstFileW((keep + L"\\*").c_str(), &kd);
            if (kh != INVALID_HANDLE_VALUE) {
                do {
                    std::wstring n = kd.cFileName;
                    if (n != L"." && n != L"..") DeleteFileW((keep + L"\\" + n).c_str());
                } while (FindNextFileW(kh, &kd));
                FindClose(kh);
            }
            RemoveDirectoryW(keep.c_str());
        }
        std::wstring pattern = centralHistory() + L"\\*";
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                std::wstring n = fd.cFileName;
                if (n != L"." && n != L"..") DeleteFileW((centralHistory() + L"\\" + n).c_str());
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        RemoveDirectoryW(centralHistory().c_str());
    }
    std::wstring localFile(const wchar_t* day) const { return local.path + L"\\" + day + L".fbd"; }
    std::wstring centralFile(const wchar_t* day) const { return centralHistory() + L"\\" + day + L".fbd"; }
    std::string readCentral(const wchar_t* day) const { std::string s; ReadAllBytes(centralFile(day), s); return s; }
};
}

TEST_SUITE("Windows integration - central copy v0.25.45") {

TEST_CASE("a finalized day is copied, then recognised as already there, then a correction replaces it") {
    CentralFixture f;
    WriteRawFile(f.localFile(L"2026-12-06"), "record one");
    auto r = central_copy::CopyDay(f.central.path, f.localFile(L"2026-12-06"), L"2026-12-06", f.data.path);
    CHECK(r.kind == central_copy::Kind::Copied);
    CHECK(f.readCentral(L"2026-12-06") == "record one");

    r = central_copy::CopyDay(f.central.path, f.localFile(L"2026-12-06"), L"2026-12-06", f.data.path);
    CHECK(r.kind == central_copy::Kind::AlreadyThere);

    WriteRawFile(f.localFile(L"2026-12-06"), "record one, corrected"); // Un-finalize, fix, Finalize again on the same PC
    r = central_copy::CopyDay(f.central.path, f.localFile(L"2026-12-06"), L"2026-12-06", f.data.path);
    CHECK(r.kind == central_copy::Kind::Replaced);
    CHECK(f.readCentral(L"2026-12-06") == "record one, corrected");

    // The safety net: the record that was replaced is kept, so a correction made on the wrong date can be put back.
    int kept = 0;
    std::string keptBytes;
    WIN32_FIND_DATAW kd;
    HANDLE kh = FindFirstFileW((f.centralHistory() + L"\\replaced\\2026-12-06_*.fbd").c_str(), &kd);
    if (kh != INVALID_HANDLE_VALUE) {
        do {
            ++kept;
            ReadAllBytes(f.centralHistory() + L"\\replaced\\" + kd.cFileName, keptBytes);
        } while (FindNextFileW(kh, &kd));
        FindClose(kh);
    }
    CHECK(kept == 1);
    CHECK(keptBytes == "record one");
}

TEST_CASE("a different record for the same day from another PC is never replaced") {
    CentralFixture f;
    CreateDirectoryW(f.centralHistory().c_str(), nullptr);
    WriteRawFile(f.centralFile(L"2026-12-07"), "the other PC's record");
    WriteRawFile(f.localFile(L"2026-12-07"), "this PC's record");
    const auto r = central_copy::CopyDay(f.central.path, f.localFile(L"2026-12-07"), L"2026-12-07", f.data.path);
    CHECK(r.kind == central_copy::Kind::Conflict);
    CHECK(f.readCentral(L"2026-12-07") == "the other PC's record");
    CHECK_FALSE(central_copy::FinalizeNote(r, L"7 Dec").empty());
}

TEST_CASE("a central record changed by hand after this PC sent it is also left alone") {
    CentralFixture f;
    WriteRawFile(f.localFile(L"2026-12-08"), "sent");
    CHECK(central_copy::CopyDay(f.central.path, f.localFile(L"2026-12-08"), L"2026-12-08", f.data.path).kind == central_copy::Kind::Copied);
    WriteRawFile(f.centralFile(L"2026-12-08"), "edited on the server");
    WriteRawFile(f.localFile(L"2026-12-08"), "sent again, changed");
    CHECK(central_copy::CopyDay(f.central.path, f.localFile(L"2026-12-08"), L"2026-12-08", f.data.path).kind == central_copy::Kind::Conflict);
    CHECK(f.readCentral(L"2026-12-08") == "edited on the server");
}

TEST_CASE("off when no folder is set; unreachable when the folder is missing; the local file is never touched") {
    CentralFixture f;
    WriteRawFile(f.localFile(L"2026-12-09"), "local");
    CHECK(central_copy::CopyDay(L"", f.localFile(L"2026-12-09"), L"2026-12-09", f.data.path).kind == central_copy::Kind::Off);
    CHECK(central_copy::CopyDay(f.central.path + L"\\not_there", f.localFile(L"2026-12-09"), L"2026-12-09", f.data.path).kind == central_copy::Kind::Unreachable);
    std::string back;
    REQUIRE(ReadAllBytes(f.localFile(L"2026-12-09"), back) == ReadBytesError::Ok);
    CHECK(back == "local");
}

TEST_CASE("catch-up copies the missing days, skips identical ones, leaves a different one alone, ignores other files") {
    CentralFixture f;
    CreateDirectoryW(f.centralHistory().c_str(), nullptr);
    WriteRawFile(f.localFile(L"2026-12-01"), "a");
    WriteRawFile(f.localFile(L"2026-12-02"), "b");
    WriteRawFile(f.localFile(L"2026-12-03"), "c");
    WriteRawFile(f.local.path + L"\\notes.fbd", "not a day");
    WriteRawFile(f.centralFile(L"2026-12-02"), "b");          // already there, identical
    WriteRawFile(f.centralFile(L"2026-12-03"), "different");  // someone else's
    const auto s = central_copy::CatchUp(f.central.path, f.local.path, f.data.path);
    CHECK(s.copied == 1);
    CHECK(s.already == 1);
    REQUIRE(s.conflicts.size() == 1);
    CHECK(s.conflicts[0] == L"2026-12-03");
    CHECK(f.readCentral(L"2026-12-01") == "a");
    CHECK(f.readCentral(L"2026-12-03") == "different");
    const auto again = central_copy::CatchUp(f.central.path, f.local.path, f.data.path);
    CHECK(again.copied == 0);
    CHECK(again.already == 2);
}

TEST_CASE("catch-up says so when the central folder cannot be reached") {
    CentralFixture f;
    WriteRawFile(f.localFile(L"2026-12-01"), "a");
    const auto s = central_copy::CatchUp(f.central.path + L"\\not_there", f.local.path, f.data.path);
    CHECK(s.unreachable);
    CHECK(s.copied == 0);
}

} // TEST_SUITE

// ---------------------------------------------------------------------------
// v0.25.49: shared name lists (src/data/NameSync.h) against real folders.
// "central" stands in for \\TAILSCALE IP\fbm; "data" is this PC's data folder (local names.txt + shared_sync.txt).
// ---------------------------------------------------------------------------
namespace {
struct NameSyncFixture {
    TempDir central, data;
    std::wstring sharedDir() const { return central.path + L"\\shared"; }
    std::wstring sharedFile() const { return sharedDir() + L"\\names.txt"; }
    std::wstring localFile() const { return data.path + L"\\names.txt"; }
    std::wstring localMixed() const { return data.path + L"\\mixedlots.txt"; }
    ~NameSyncFixture() {
        for (const wchar_t* n : { L"names.txt", L"mixedlots.txt" }) DeleteFileW((sharedDir() + L"\\" + n).c_str());
        RemoveDirectoryW(sharedDir().c_str());
    }
    name_sync::FileResult sync() const {
        return name_sync::SyncFile(central.path, L"names.txt", localFile(), data.path, name_sync::MergeNamesBytes);
    }
    std::string read(const std::wstring& p) const { std::string s; ReadAllBytes(p, s); return s; }
};
}

TEST_SUITE("Windows integration - shared name lists v0.25.49") {

TEST_CASE("first sync sends this PC's list up, a second one finds nothing to do") {
    NameSyncFixture f;
    WriteRawFile(f.localFile(), "S|Corbin|2026-01-01\nP|Snapper|2026-01-01\n");
    CHECK(f.sync().outcome == name_sync::Outcome::Sent);
    CHECK(f.read(f.sharedFile()) == f.read(f.localFile()));
    CHECK(f.sync().outcome == name_sync::Outcome::InSync);
}

TEST_CASE("a new PC with no list takes the shared one") {
    NameSyncFixture f;
    CreateDirectoryW(f.sharedDir().c_str(), nullptr);
    WriteRawFile(f.sharedFile(), "S|Corbin|2026-01-01\n");
    const auto r = f.sync();
    CHECK(r.outcome == name_sync::Outcome::Took);
    CHECK(f.read(f.localFile()) == "S|Corbin|2026-01-01\n");
}

TEST_CASE("only the other PC changed: this PC takes the change, deletes included") {
    NameSyncFixture f;
    WriteRawFile(f.localFile(), "S|Corbin|2026-01-01\nS|Old Name|2026-01-02\n");
    REQUIRE(f.sync().outcome == name_sync::Outcome::Sent);
    WriteRawFile(f.sharedFile(), "S|Corbin|2026-01-01\n"); // the other PC deleted "Old Name"
    CHECK(f.sync().outcome == name_sync::Outcome::Took);
    CHECK(f.read(f.localFile()) == "S|Corbin|2026-01-01\n");
}

TEST_CASE("only this PC changed: the shared copy is updated") {
    NameSyncFixture f;
    WriteRawFile(f.localFile(), "S|Corbin|2026-01-01\n");
    REQUIRE(f.sync().outcome == name_sync::Outcome::Sent);
    WriteRawFile(f.localFile(), "S|Corbin|2026-01-01\nS|Yardley|2026-02-02\n");
    CHECK(f.sync().outcome == name_sync::Outcome::Sent);
    CHECK(f.read(f.sharedFile()) == f.read(f.localFile()));
}

TEST_CASE("both PCs changed: the lists are combined into both files") {
    NameSyncFixture f;
    WriteRawFile(f.localFile(), "S|Corbin|2026-01-01\n");
    REQUIRE(f.sync().outcome == name_sync::Outcome::Sent);
    WriteRawFile(f.localFile(), "S|Corbin|2026-01-01\nS|Added Here|2026-03-01\n");
    WriteRawFile(f.sharedFile(), "S|Corbin|2026-01-01\nS|Added There|2026-03-02\n");
    const auto r = f.sync();
    CHECK(r.outcome == name_sync::Outcome::Merged);
    const std::string merged = f.read(f.localFile());
    CHECK(merged.find("Added Here") != std::string::npos);
    CHECK(merged.find("Added There") != std::string::npos);
    CHECK(merged == f.read(f.sharedFile()));
    CHECK(f.sync().outcome == name_sync::Outcome::InSync);
}

TEST_CASE("off with no folder set; unreachable with a missing folder; this PC's list is never touched") {
    NameSyncFixture f;
    WriteRawFile(f.localFile(), "S|Corbin|2026-01-01\n");
    CHECK(name_sync::SyncFile(L"", L"names.txt", f.localFile(), f.data.path, name_sync::MergeNamesBytes).outcome == name_sync::Outcome::Off);
    CHECK(name_sync::SyncFile(f.central.path + L"\\nowhere", L"names.txt", f.localFile(), f.data.path, name_sync::MergeNamesBytes).outcome == name_sync::Outcome::Unreachable);
    CHECK(f.read(f.localFile()) == "S|Corbin|2026-01-01\n");
}

TEST_CASE("mixed lots sync the same way") {
    NameSyncFixture f;
    WriteRawFile(f.localMixed(), "M|rock x|2026-12-01\n");
    const auto r = name_sync::SyncFile(f.central.path, L"mixedlots.txt", f.localMixed(), f.data.path, name_sync::MergeMixedBytes);
    CHECK(r.outcome == name_sync::Outcome::Sent);
    CHECK(f.read(f.sharedDir() + L"\\mixedlots.txt") == "M|rock x|2026-12-01\n");
}

TEST_CASE("a network path that does not answer is given up on after the wait, not after Windows gives up") {
    // a local folder answers at once, a missing one is "no"
    TempDir d;
    CHECK(central_copy::IsDirectoryWithin(d.path));
    CHECK_FALSE(central_copy::IsDirectoryWithin(d.path + L"\\nowhere"));
    // an address nothing answers on: must come back "no" within a few seconds (the 1.5 s wait, plus slack)
    const ULONGLONG t0 = GetTickCount64();
    CHECK_FALSE(central_copy::IsDirectoryWithin(L"\\\\10.255.255.1\\fbm", 1500));
    CHECK(GetTickCount64() - t0 < 5000);
}

TEST_CASE("both lists together wait only once when the central folder does not answer") {
    NameSyncFixture f;
    const ULONGLONG t0 = GetTickCount64();
    const name_sync::AllResult r = name_sync::SyncAll(L"\\\\10.255.255.1\\fbm", f.data.path, f.localFile(), f.localMixed());
    CHECK(r.unreachable());
    CHECK(GetTickCount64() - t0 < 5500); // one 3 s wait, not two
}

TEST_CASE("the combined sync sends both lists (names and mixed lots)") {
    NameSyncFixture f;
    WriteRawFile(f.localFile(), "S|Corbin|2026-01-01\n");
    WriteRawFile(f.localMixed(), "M|rock x|2026-12-01\n");
    const name_sync::AllResult r = name_sync::SyncAll(f.central.path, f.data.path, f.localFile(), f.localMixed());
    CHECK(r.names.outcome == name_sync::Outcome::Sent);
    CHECK(r.mixed.outcome == name_sync::Outcome::Sent);
    CHECK(f.read(f.sharedDir() + L"\\mixedlots.txt") == "M|rock x|2026-12-01\n");
}

TEST_CASE("switching to a different central folder combines the lists, it never replaces this PC's list") {
    NameSyncFixture f;   // folder A
    TempDir other;       // folder B, with its own different list
    WriteRawFile(f.localFile(), "S|Corbin|2026-01-01\nS|Mine|2026-01-01\n");
    CHECK(f.sync().outcome == name_sync::Outcome::Sent); // this PC and folder A now agree
    CreateDirectoryW((other.path + L"\\shared").c_str(), nullptr);
    WriteRawFile(other.path + L"\\shared\\names.txt", "S|Corbin|2026-01-01\nS|Theirs|2026-01-01\n");
    const auto r = name_sync::SyncFile(other.path, L"names.txt", f.localFile(), f.data.path, name_sync::MergeNamesBytes);
    CHECK(r.outcome == name_sync::Outcome::Merged);
    const std::string mine = f.read(f.localFile());
    CHECK(mine.find("Mine") != std::string::npos);   // not lost
    CHECK(mine.find("Theirs") != std::string::npos); // and the other folder's name is added
    DeleteFileW((other.path + L"\\shared\\names.txt").c_str());
    RemoveDirectoryW((other.path + L"\\shared").c_str());
}

// ---- v0.25.60: Open-time safeguards (saved time, PC name, newer-copy warning) ----------------------------------------
static void WriteSheetFile(const std::wstring& path, const std::vector<Entry>& entries, bool asAutosave, long long savedUnix) {
    FbdSaveState st;
    st.debtor = L"1000";
    st.cash = L"500";
    st.entries = entries;
    st.includeSourceFile = asAutosave;
    st.sourceFile = L"C:\\somewhere\\x.fbd";
    std::wstring err;
    REQUIRE(WriteFileAtomicUtf8(path, WToUtf8(BuildFbdText(st)), &err));
    // stamp the file's last-write time
    HANDLE h = CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(h != INVALID_HANDLE_VALUE);
    ULARGE_INTEGER u;
    u.QuadPart = static_cast<unsigned long long>(savedUnix + 11644473600LL) * 10000000ULL;
    FILETIME ft;
    ft.dwLowDateTime = u.LowPart;
    ft.dwHighDateTime = u.HighPart;
    REQUIRE(SetFileTime(h, nullptr, nullptr, &ft));
    CloseHandle(h);
}

static Entry SheetEntry(const wchar_t* kgsPrice, const wchar_t* day) {
    Entry e;
    e.supplier = L"Corbin";
    e.product = L"Catfish";
    e.kgs = wcscmp(kgsPrice, L"a") == 0 ? 14.0 : 15.0;
    e.price = 5.0;
    e.date = day;
    return e;
}

struct OpenCheckFixture {
    TempDir dir;
    std::wstring opened, autosave, historyDir, current;
    OpenCheckFixture() {
        opened = dir.path + L"\\handover.fbd";
        autosave = dir.path + L"\\autosave.fbd";
        historyDir = dir.path + L"\\history";
        current = dir.path + L"\\current.fbd";
        CreateDirectoryW(historyDir.c_str(), nullptr);
    }
    ~OpenCheckFixture() {
        DeleteFileW(opened.c_str());
        DeleteFileW(autosave.c_str());
        DeleteFileW(current.c_str());
        DeleteFileW((historyDir + L"\\2026-12-16.fbd").c_str());
        RemoveDirectoryW(historyDir.c_str());
    }
    open_check::NewerCopyResult Check() { return open_check::CheckForNewerLocalCopy(opened, current, autosave, { historyDir }); }
};

TEST_CASE("open check: a newer, different autosave of the same day is flagged") {
    OpenCheckFixture f;
    WriteSheetFile(f.opened, { SheetEntry(L"a", L"2026-12-16") }, false, 1800000000);
    WriteSheetFile(f.autosave, { SheetEntry(L"b", L"2026-12-16") }, true, 1800003600);
    const auto r = f.Check();
    CHECK(r.newer);
    CHECK(r.day == L"2026-12-16");
    CHECK(r.localSaved == 1800003600);
    CHECK(r.openedSaved == 1800000000);
    CHECK_FALSE(open_check::WarningText(r).empty());
}

TEST_CASE("open check: the same content (an autosave of the same sheet) is not flagged, nor is an older or other-day copy") {
    OpenCheckFixture f;
    WriteSheetFile(f.opened, { SheetEntry(L"a", L"2026-12-16") }, false, 1800000000);
    WriteSheetFile(f.autosave, { SheetEntry(L"a", L"2026-12-16") }, true, 1800003600); // same entries, only the bookkeeping lines differ
    CHECK_FALSE(f.Check().newer);
    WriteSheetFile(f.autosave, { SheetEntry(L"b", L"2026-12-16") }, true, 1799990000); // different but OLDER
    CHECK_FALSE(f.Check().newer);
    WriteSheetFile(f.autosave, { SheetEntry(L"b", L"2026-12-17") }, true, 1800003600); // newer but another day
    CHECK_FALSE(f.Check().newer);
}

TEST_CASE("open check: a finalised record of the day that is newer and different is flagged") {
    OpenCheckFixture f;
    WriteSheetFile(f.opened, { SheetEntry(L"a", L"2026-12-16") }, false, 1800000000);
    WriteSheetFile(f.historyDir + L"\\2026-12-16.fbd", { SheetEntry(L"b", L"2026-12-16") }, false, 1800003600);
    const auto r = f.Check();
    CHECK(r.newer);
    CHECK(r.what.find(L"finalised") != std::wstring::npos);
}

TEST_CASE("open check: opening the file that is already open is not checked against the autosave; no copies at all is fine") {
    OpenCheckFixture f;
    WriteSheetFile(f.opened, { SheetEntry(L"a", L"2026-12-16") }, false, 1800000000);
    CHECK_FALSE(f.Check().newer); // nothing else exists
    WriteSheetFile(f.autosave, { SheetEntry(L"b", L"2026-12-16") }, true, 1800003600);
    f.current = f.opened; // the file being opened IS the current file
    CHECK_FALSE(f.Check().newer);
    // an unreadable opened file never warns
    open_check::NewerCopyResult r = open_check::CheckForNewerLocalCopy(f.dir.path + L"\\missing.fbd", L"", f.autosave, { f.historyDir });
    CHECK_FALSE(r.newer);
}

TEST_CASE("saved stamp and PC name") {
    OpenCheckFixture f;
    WriteSheetFile(f.opened, { SheetEntry(L"a", L"2026-12-16") }, false, 1800000000);
    const std::wstring stamp = open_check::SavedStamp(f.opened);
    CHECK_FALSE(stamp.empty());
    CHECK((stamp.find(L" am") != std::wstring::npos || stamp.find(L" pm") != std::wstring::npos));
    CHECK(open_check::SavedStamp(L"\\\\server\\share\\x.fbd").empty()); // a network path is not asked
    CHECK(open_check::SavedStamp(L"").empty());
    CHECK(open_check::FormatLocal(0).empty());
    CHECK_FALSE(open_check::ComputerNameShort().empty());
}

} // TEST_SUITE
