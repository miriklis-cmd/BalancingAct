#include "doctest_setup.h"
#include "doctest.h"
#include "../src/data/DbConnectionFile.h"
#ifdef _WIN32
#include "../src/data/DbSecretWin.h"
#endif

// Step 5c (v0.28.13): the private database connection file and the plain-words result of "Test database connection".

TEST_SUITE("DbConnectionFile - the file's rules") {
    TEST_CASE("names follow from the environment") {
        DbConnectionConfig c;
        CHECK(c.DbName() == "fbm_test");
        CHECK(c.UserName() == "fbm_read_test");
        c.env = "live";
        CHECK(c.DbName() == "fbm_live");
        CHECK(c.UserName() == "fbm_read_live");
    }

    TEST_CASE("hex round trip, and bad hex is refused") {
        const std::vector<unsigned char> bytes = { 0x00, 0x01, 0x7f, 0x80, 0xff, 0xab };
        const std::string hex = DbHexEncode(bytes);
        CHECK(hex == "00017f80ffab");
        std::vector<unsigned char> back;
        CHECK(DbHexDecode(hex, back));
        CHECK(back == bytes);
        CHECK(DbHexDecode("00017F80FFAB", back));          // upper case is fine
        CHECK_FALSE(DbHexDecode("", back));
        CHECK_FALSE(DbHexDecode("abc", back));             // odd length
        CHECK_FALSE(DbHexDecode("zz", back));
        CHECK(back.empty());
    }

    TEST_CASE("port and environment checks") {
        CHECK(DbPortIsValid("1"));
        CHECK(DbPortIsValid("15433"));
        CHECK(DbPortIsValid("65535"));
        CHECK_FALSE(DbPortIsValid(""));
        CHECK_FALSE(DbPortIsValid("0"));
        CHECK_FALSE(DbPortIsValid("65536"));
        CHECK_FALSE(DbPortIsValid("123456"));
        CHECK_FALSE(DbPortIsValid("15a33"));
        CHECK_FALSE(DbPortIsValid("-5"));
        CHECK(DbEnvIsValid("test"));
        CHECK(DbEnvIsValid("live"));
        CHECK_FALSE(DbEnvIsValid("Test"));
        CHECK_FALSE(DbEnvIsValid(""));
        CHECK_FALSE(DbEnvIsValid("fbm_live"));
    }

    TEST_CASE("text round trip keeps everything") {
        DbConnectionConfig c;
        c.env = "live";
        c.port = "15999";
        c.passwordTest = "0102abcdef";
        c.passwordLive = "ff00";
        DbConnectionConfig back;
        std::string problem;
        CHECK(DbConfigFromText(DbConfigToText(c), back, problem));
        CHECK(problem.empty());
        CHECK(back.env == "live");
        CHECK(back.port == "15999");
        CHECK(back.passwordTest == "0102abcdef");
        CHECK(back.passwordLive == "ff00");
        CHECK(back.PasswordFor("test") == "0102abcdef");
        CHECK(back.PasswordFor("live") == "ff00");
    }

    TEST_CASE("a file with no password reads back with none") {
        DbConnectionConfig c;
        DbConnectionConfig back;
        std::string problem;
        CHECK(DbConfigFromText(DbConfigToText(c), back, problem));
        CHECK_FALSE(back.HasPasswordFor("test"));
        CHECK_FALSE(back.HasPasswordFor("live"));
        CHECK(DbConfigToText(c).find("password=") == std::string::npos);
    }

    TEST_CASE("each database keeps its own password") {
        DbConnectionConfig c;
        CHECK_FALSE(c.HasPasswordFor("test"));
        c.SetPasswordFor("live", "aa11");
        CHECK(c.HasPasswordFor("live"));
        CHECK_FALSE(c.HasPasswordFor("test"));
        c.SetPasswordFor("test", "bb22");
        CHECK(c.PasswordFor("test") == "bb22");
        CHECK(c.PasswordFor("live") == "aa11");
        const std::string t = DbConfigToText(c);
        CHECK(t.find("password.test=bb22") != std::string::npos);
        CHECK(t.find("password.live=aa11") != std::string::npos);
    }

    TEST_CASE("a file from 0.28.13 to 0.28.20 (one plain password= line) is read as the test database's password") {
        DbConnectionConfig back;
        std::string problem;
        CHECK(DbConfigFromText("format=1\nenv=test\nport=15433\npassword=0a0b\n", back, problem));
        CHECK(back.passwordTest == "0a0b");
        CHECK(back.passwordLive.empty());
    }

    TEST_CASE("windows line endings, blank lines, comments and unknown keys are fine") {
        DbConnectionConfig back;
        std::string problem;
        const std::string text = "# note\r\n\r\nformat=1\r\nfuture=whatever\r\nenv=test\r\nport=15433\r\n";
        CHECK(DbConfigFromText(text, back, problem));
        CHECK(back.env == "test");
        CHECK(back.port == "15433");
    }

    TEST_CASE("a damaged or foreign file is refused with a plain sentence") {
        DbConnectionConfig back;
        std::string problem;
        CHECK_FALSE(DbConfigFromText("", back, problem));
        CHECK_FALSE(problem.empty());
        CHECK_FALSE(DbConfigFromText("env=test\nport=15433\n", back, problem));          // no format line
        CHECK_FALSE(DbConfigFromText("format=2\nenv=test\n", back, problem));            // newer format
        CHECK_FALSE(DbConfigFromText("format=1\nenv=production\n", back, problem));
        CHECK_FALSE(DbConfigFromText("format=1\nport=99999\n", back, problem));
        CHECK_FALSE(DbConfigFromText("format=1\npassword=xyz\n", back, problem));
        CHECK(problem.find("password") != std::string::npos);
    }

    TEST_CASE("a refused file leaves the caller's config untouched") {
        DbConnectionConfig keep;
        keep.env = "live";
        keep.port = "15999";
        std::string problem;
        CHECK_FALSE(DbConfigFromText("format=1\nenv=test\nport=bad\n", keep, problem));
        CHECK(keep.env == "live");
        CHECK(keep.port == "15999");
    }

    TEST_CASE("the file never holds a readable password or the database user name") {
        DbConnectionConfig c;
        c.passwordTest = "deadbeef";
        const std::string t = DbConfigToText(c);
        CHECK(t.find("fbm_read") == std::string::npos);
        CHECK(t.find("host") == std::string::npos);
    }
}

TEST_SUITE("DbConnectionFile - the test result in plain words") {
    TEST_CASE("a failure starts with Not connected and carries the reason") {
        PgStatusReport r;
        r.problem = "The tunnel is not open.";
        CHECK(DbDescribeReport(r, "test") == "Not connected. The tunnel is not open.");
    }

    TEST_CASE("a good answer with several days") {
        PgStatusReport r;
        r.ok = true;
        r.serverVersion = "PostgreSQL 18.7";
        r.days = 3;
        r.firstDay = "2026-12-16";
        r.lastDay = "2026-12-18";
        r.lastLoad = "2026-12-18 21:00";
        const std::string t = DbDescribeReport(r, "test");
        CHECK(t.find("Connected to the test database (read-only).") == 0);
        CHECK(t.find("Server: PostgreSQL 18.7") != std::string::npos);
        CHECK(t.find("3 finalised days are stored (2026-12-16 to 2026-12-18).") != std::string::npos);
        CHECK(t.find("Last load: 18 Dec 2026, 9:00 pm.") != std::string::npos);
    }

    TEST_CASE("the server line is shortened to the product and version") {
        CHECK(DbShortServerVersion("PostgreSQL 18.7 (Ubuntu 18.7-1.pgdg24.04+5) on x86_64-pc-linux-gnu, compiled by gcc (Ubuntu 13.3.0) 13.3.0, 64-bit") == "PostgreSQL 18.7");
        CHECK(DbShortServerVersion("PostgreSQL 18.7 on x86_64-pc-linux-gnu") == "PostgreSQL 18.7");
        CHECK(DbShortServerVersion("PostgreSQL 18.7, something") == "PostgreSQL 18.7");
        CHECK(DbShortServerVersion("PostgreSQL 18.7") == "PostgreSQL 18.7");
        CHECK(DbShortServerVersion("") == "");
    }

    TEST_CASE("the last-load time is shown in plain words") {
        CHECK(DbFriendlyTime("2026-12-18 13:07:11.80949+11") == "18 Dec 2026, 1:07 pm");
        CHECK(DbFriendlyTime("2026-01-05 00:05:00+11") == "5 Jan 2026, 12:05 am");
        CHECK(DbFriendlyTime("2026-06-30 12:00:00") == "30 Jun 2026, 12:00 pm");
        CHECK(DbFriendlyTime("2026-06-30T23:59:59Z") == "30 Jun 2026, 11:59 pm");
        CHECK(DbFriendlyTime("yesterday") == "yesterday");           // not a time: shown unchanged
        CHECK(DbFriendlyTime("2026-13-01 10:00:00") == "2026-13-01 10:00:00");
        CHECK(DbFriendlyTime("") == "");
    }

    TEST_CASE("the report uses the short server line and the friendly time") {
        PgStatusReport r;
        r.ok = true;
        r.serverVersion = "PostgreSQL 18.7 (Ubuntu) on x86_64";
        r.days = 2;
        r.firstDay = "2026-12-16";
        r.lastDay = "2026-12-17";
        r.lastLoad = "2026-12-18 13:07:11.8+11";
        const std::string t = DbDescribeReport(r, "test");
        CHECK(t.find("Server: PostgreSQL 18.7\n") != std::string::npos);
        CHECK(t.find("Last load: 18 Dec 2026, 1:07 pm.") != std::string::npos);
        CHECK(t.find("Ubuntu") == std::string::npos);
    }

    TEST_CASE("one day, and an empty database") {
        PgStatusReport r;
        r.ok = true;
        r.days = 1;
        r.firstDay = r.lastDay = "2026-12-16";
        CHECK(DbDescribeReport(r, "live").find("1 finalised day is stored (2026-12-16).") != std::string::npos);
        PgStatusReport e;
        e.ok = true;
        CHECK(DbDescribeReport(e, "live").find("No finalised days are stored yet.") != std::string::npos);
        CHECK(DbDescribeReport(e, "live").find("Last load") == std::string::npos);
    }
}

#ifdef _WIN32
TEST_SUITE("DbSecretWin - password protection and the file (Windows only)") {
    TEST_CASE("protect and unprotect round trip, and the text is not readable") {
        const std::string secret = "pa'ss word;=\"x";
        std::string hex, back;
        REQUIRE(DbProtect(secret, hex));
        CHECK_FALSE(hex.empty());
        CHECK(hex.find("pa'ss") == std::string::npos);
        REQUIRE(DbUnprotect(hex, back));
        CHECK(back == secret);
    }

    TEST_CASE("nothing to protect, bad text, and text that is not protected data all fail politely") {
        std::string hex, plain;
        CHECK_FALSE(DbProtect("", hex));
        CHECK_FALSE(DbUnprotect("", plain));
        CHECK_FALSE(DbUnprotect("not hex", plain));
        CHECK_FALSE(DbUnprotect("00112233", plain));   // valid hex, but not something Windows protected
        CHECK(plain.empty());
    }

    TEST_CASE("save and load use LOCALAPPDATA, and a missing file is not an error") {
        wchar_t oldVal[MAX_PATH * 2] = {};
        const DWORD oldLen = GetEnvironmentVariableW(L"LOCALAPPDATA", oldVal, static_cast<DWORD>(sizeof(oldVal) / sizeof(oldVal[0])));
        wchar_t tmp[MAX_PATH] = {};
        GetTempPathW(MAX_PATH, tmp);
        const std::wstring root = std::wstring(tmp) + L"fbm_dbtest_" + std::to_wstring(GetCurrentProcessId());
        CreateDirectoryW(root.c_str(), nullptr);
        SetEnvironmentVariableW(L"LOCALAPPDATA", root.c_str());

        DbConnectionConfig c, none;
        std::string problem;
        CHECK_FALSE(DbConfigLoad(none, problem));
        CHECK(problem.empty());                        // no file yet is not a problem

        c.env = "live";
        c.port = "15999";
        std::string hex;
        REQUIRE(DbProtect("secret1", hex));
        c.SetPasswordFor("live", hex);
        REQUIRE(DbConfigSave(c, problem));
        DbConnectionConfig back;
        REQUIRE(DbConfigLoad(back, problem));
        CHECK(back.env == "live");
        CHECK(back.port == "15999");
        CHECK(back.passwordLive == hex);
        CHECK(back.passwordTest.empty());
        std::string plain;
        CHECK(DbUnprotect(back.PasswordFor("live"), plain));
        CHECK(plain == "secret1");

        c.port = "15433";                              // saving again replaces the file
        REQUIRE(DbConfigSave(c, problem));
        REQUIRE(DbConfigLoad(back, problem));
        CHECK(back.port == "15433");

        DeleteFileW(DbConfigPath().c_str());
        RemoveDirectoryW(DbConfigFolder().c_str());
        RemoveDirectoryW(root.c_str());
        if (oldLen > 0 && oldLen < sizeof(oldVal) / sizeof(oldVal[0])) SetEnvironmentVariableW(L"LOCALAPPDATA", oldVal);
        else SetEnvironmentVariableW(L"LOCALAPPDATA", nullptr);
    }
}
#endif
