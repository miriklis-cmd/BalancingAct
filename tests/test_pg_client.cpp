#include "doctest_setup.h"
#include "doctest.h"
#include "../src/data/PgClient.h"
#ifdef _WIN32
#include "../src/data/PgClientWin.h"
#endif

#include <cstring>
#include <map>

// A pretend libpq: no database, no DLL. It records what it was asked and answers from the values below.
namespace {
struct Fake {
    bool noHandle = false;           // PQconnectdbParams returns null
    bool connectFails = false;
    std::string connectError;
    bool noResult = false;           // PQexec returns null
    bool queryFails = false;
    std::string queryError;
    std::vector<std::string> fields; // the one answer row
    std::vector<bool> nulls;
    std::map<std::string, std::string> asked;   // keyword -> value seen at connect
    std::string lastCommand;
    int connectCalls = 0, finishCalls = 0, clearCalls = 0, execCalls = 0;
    int connObj = 1, resObj = 2;
    std::string connErrBuf, resErrBuf;
    std::string valueBuf;
    void Reset() { *this = Fake(); GoodRow(); }
    void GoodRow() {
        fields = { "PostgreSQL 18.7 on x86_64", "test", "3", "2026-12-16", "2026-12-18", "2026-12-18 13:07:11+11" };
        nulls = { false, false, false, false, false, false };
    }
};
Fake g;

void* FakeConnect(const char* const* kw, const char* const* vals, int) {
    g.connectCalls++;
    for (int i = 0; kw[i] != nullptr; i++) g.asked[kw[i]] = vals[i];
    if (g.noHandle) return nullptr;
    return &g.connObj;
}
int FakeStatus(const void*) { return g.connectFails ? 1 : 0; }
char* FakeConnError(const void*) { g.connErrBuf = g.connectError + "\n"; return const_cast<char*>(g.connErrBuf.c_str()); }
void* FakeExec(void*, const char* cmd) { g.execCalls++; g.lastCommand = cmd; return g.noResult ? nullptr : &g.resObj; }
int FakeResultStatus(const void*) { return g.queryFails ? 7 : 2; }
int FakeNtuples(const void*) { return 1; }
char* FakeGetValue(const void*, int, int col) { g.valueBuf = g.fields[static_cast<size_t>(col)]; return const_cast<char*>(g.valueBuf.c_str()); }
int FakeGetIsNull(const void*, int, int col) { return g.nulls[static_cast<size_t>(col)] ? 1 : 0; }
char* FakeResultError(const void*) { g.resErrBuf = g.queryError + "\n"; return const_cast<char*>(g.resErrBuf.c_str()); }
void FakeClear(void*) { g.clearCalls++; }
void FakeFinish(void*) { g.finishCalls++; }

PgApi MakeApi() {
    PgApi a;
    a.connectParams = FakeConnect; a.status = FakeStatus; a.connError = FakeConnError; a.exec = FakeExec;
    a.resultStatus = FakeResultStatus; a.ntuples = FakeNtuples; a.getValue = FakeGetValue; a.getIsNull = FakeGetIsNull;
    a.resultError = FakeResultError; a.clear = FakeClear; a.finish = FakeFinish;
    return a;
}
PgConnectionSettings Settings() {
    PgConnectionSettings s;
    s.dbname = "fbm_test"; s.user = "fbm_read_test"; s.password = "pa'ss word;=\"x";
    return s;
}
}  // namespace

TEST_SUITE("PgClient - connection check") {
    TEST_CASE("a good database gives a full, ok report and the connection is closed") {
        g.Reset();
        PgStatusReport r = PgCheckConnection(MakeApi(), Settings(), "test");
        CHECK(r.ok);
        CHECK(r.problem.empty());
        CHECK(r.serverVersion == "PostgreSQL 18.7 on x86_64");
        CHECK(r.environment == "test");
        CHECK(r.days == 3);
        CHECK(r.firstDay == "2026-12-16");
        CHECK(r.lastDay == "2026-12-18");
        CHECK(r.lastLoad == "2026-12-18 13:07:11+11");
        CHECK(g.connectCalls == 1); CHECK(g.execCalls == 1);
        CHECK(g.finishCalls == 1); CHECK(g.clearCalls == 1);
    }
    TEST_CASE("the connection parameters: read-only session, timeouts, UTF-8, password passed as a value not text") {
        g.Reset();
        PgCheckConnection(MakeApi(), Settings(), "test");
        CHECK(g.asked["host"] == "127.0.0.1");
        CHECK(g.asked["port"] == "15433");
        CHECK(g.asked["dbname"] == "fbm_test");
        CHECK(g.asked["user"] == "fbm_read_test");
        CHECK(g.asked["password"] == "pa'ss word;=\"x");      // awkward characters arrive untouched
        CHECK(g.asked["connect_timeout"] == "5");
        CHECK(g.asked["client_encoding"] == "UTF8");
        CHECK(g.asked["application_name"] == "FishBalance");
        CHECK(g.asked["hostaddr"] == g.asked["host"]);   // numeric address, no name look-up
        CHECK(g.asked["gssencmode"] == "disable");   // 0.28.20: libpq's Kerberos look-up crashed on a real PC
        CHECK(g.asked["options"].find("default_transaction_read_only=on") != std::string::npos);
        CHECK(g.asked["options"].find("statement_timeout") != std::string::npos);
    }
    TEST_CASE("the only statement sent is one SELECT") {
        g.Reset();
        PgCheckConnection(MakeApi(), Settings(), "");
        CHECK(g.lastCommand.rfind("SELECT", 0) == 0);
        CHECK(g.lastCommand.find("INSERT") == std::string::npos);
        CHECK(g.lastCommand.find("UPDATE") == std::string::npos);
        CHECK(g.lastCommand.find("DELETE") == std::string::npos);
        CHECK(g.lastCommand.find(';') == std::string::npos);
    }
    TEST_CASE("the caller's password copy is wiped and the report never contains it") {
        g.Reset(); g.connectFails = true; g.connectError = "connection to server failed: password authentication failed for user \"fbm_read_test\"";
        PgConnectionSettings s = Settings();
        PgStatusReport r = PgCheckConnection(MakeApi(), s, "test");
        CHECK_FALSE(r.ok);
        CHECK(r.problem.find("pa'ss word") == std::string::npos);
        CHECK(r.problem.find("password was rejected") != std::string::npos);
    }
    TEST_CASE("a wrong environment is a problem, so test and live cannot be mixed up") {
        g.Reset(); g.fields[1] = "live";
        PgStatusReport r = PgCheckConnection(MakeApi(), Settings(), "test");
        CHECK_FALSE(r.ok);
        CHECK(r.problem.find("live database") != std::string::npos);
        CHECK(r.problem.find("test database") != std::string::npos);
        CHECK(g.finishCalls == 1);
    }
    TEST_CASE("no environment marker is a problem") {
        g.Reset(); g.nulls[1] = true;
        PgStatusReport r = PgCheckConnection(MakeApi(), Settings(), "test");
        CHECK_FALSE(r.ok);
        CHECK(r.problem.find("no environment marker") != std::string::npos);
    }
    TEST_CASE("an empty database reports zero days without inventing dates") {
        g.Reset(); g.fields[2] = "0"; g.fields[3] = ""; g.fields[4] = ""; g.fields[5] = "";
        PgStatusReport r = PgCheckConnection(MakeApi(), Settings(), "test");
        CHECK(r.ok);
        CHECK(r.days == 0);
        CHECK(r.firstDay.empty()); CHECK(r.lastDay.empty()); CHECK(r.lastLoad.empty());
    }
    TEST_CASE("connection refused: friendly words and the connection is still closed") {
        g.Reset(); g.connectFails = true; g.connectError = "connection to server at \"127.0.0.1\", port 15433 failed: Connection refused";
        PgStatusReport r = PgCheckConnection(MakeApi(), Settings(), "test");
        CHECK_FALSE(r.ok);
        CHECK(r.problem.find("tunnel") != std::string::npos);
        CHECK(r.problem.find("Connection refused") != std::string::npos);   // the raw text is kept in brackets
        CHECK(g.finishCalls == 1);
        CHECK(g.execCalls == 0);
    }
    TEST_CASE("no handle at all, and a library that is not loaded") {
        g.Reset(); g.noHandle = true;
        CHECK_FALSE(PgCheckConnection(MakeApi(), Settings(), "test").ok);
        PgApi empty;
        PgStatusReport r = PgCheckConnection(empty, Settings(), "test");
        CHECK_FALSE(r.ok);
        CHECK(r.problem.find("not loaded") != std::string::npos);
    }
    TEST_CASE("query problems are explained and nothing is left open") {
        g.Reset(); g.queryFails = true; g.queryError = "ERROR:  permission denied for table sheet";
        PgStatusReport r = PgCheckConnection(MakeApi(), Settings(), "test");
        CHECK_FALSE(r.ok);
        CHECK(r.problem.find("not allowed to read") != std::string::npos);
        CHECK(g.finishCalls == 1); CHECK(g.clearCalls == 1);

        g.Reset(); g.queryFails = true; g.queryError = "ERROR:  schema \"fbm\" does not exist";
        r = PgCheckConnection(MakeApi(), Settings(), "test");
        CHECK(r.problem.find("not set up") != std::string::npos);

        g.Reset(); g.noResult = true; g.connectError = "server closed the connection unexpectedly";
        r = PgCheckConnection(MakeApi(), Settings(), "test");
        CHECK_FALSE(r.ok);
        CHECK(g.finishCalls == 1);
    }
    TEST_CASE("friendly wording for the usual failures") {
        CHECK(PgFriendlyConnectError("FATAL:  password authentication failed for user \"x\"").find("password was rejected") != std::string::npos);
        CHECK(PgFriendlyConnectError("FATAL:  permission denied for database \"fbm_live\"").find("not allowed") != std::string::npos);
        CHECK(PgFriendlyConnectError("FATAL:  database \"nope\" does not exist").find("does not exist") != std::string::npos);
        CHECK(PgFriendlyConnectError("timeout expired").find("tunnel") != std::string::npos);
        // libpq reports its secure and plain attempts separately: the same line twice is shown once
        const std::string twice = PgFriendlyConnectError("connection failed: FATAL:  password authentication failed\nconnection failed: FATAL:  password authentication failed\n");
        CHECK(twice.find("password was rejected") != std::string::npos);
        CHECK(twice.find("FATAL", twice.find("FATAL") + 1) == std::string::npos);
        CHECK(PgDedupeLines("a\nb\na\n\nb \nc") == "a\nb\nc");
        CHECK(PgDedupeLines("") == "");
        CHECK(PgFriendlyConnectError("SSL error: certificate verify failed").find("secure connection") != std::string::npos);
        CHECK(PgFriendlyConnectError("something odd").find("failed") != std::string::npos);
        CHECK(PgFriendlyConnectError("").find('[') == std::string::npos);
    }
    TEST_CASE("PgApi::Complete needs every function") {
        PgApi a = MakeApi();
        CHECK(a.Complete());
        a.clear = nullptr;
        CHECK_FALSE(a.Complete());
    }
    TEST_CASE("timeout is never below one second") {
        PgConnectionSettings s = Settings(); s.connectTimeoutSeconds = 0;
        PgParams p = PgBuildParams(s);
        bool found = false;
        for (size_t i = 0; i < p.keys.size(); i++) if (p.keys[i] == "connect_timeout") { found = true; CHECK(p.vals[i] == "1"); }
        CHECK(found);
    }
}

#ifdef _WIN32
TEST_SUITE("PgClientWin - finding libpq.dll (Windows only)") {
    TEST_CASE("a folder with no libpq.dll fails politely") {
        PgLibrary lib;
        CHECK_FALSE(PgLoadLibrary(L"C:\\this\\folder\\does\\not\\exist", lib));
        CHECK_FALSE(lib.Loaded());
        CHECK(lib.problem.find("not found") != std::string::npos);
        lib.Unload();   // harmless when nothing is loaded
    }
}
#endif
