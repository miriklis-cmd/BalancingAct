// PgClient.h - step 5b of STAGE5_CONNECTIVITY_PLAN.md (v0.28.11). PORTABLE: no Windows calls here, so it is tested on any machine.
//
// In plain words: a thin, careful layer for talking to the PostgreSQL database through libpq, WITHOUT the app needing libpq at
// build time. The app finds libpq.dll beside its own exe at run time (PgClientWin.h) and hands the functions to this layer as a
// table of pointers (PgApi). Tests hand it a pretend table instead, so everything here can be tested with no database.
//
// What it gives the apps:
//   - PgConnectionSettings -> the exact connection parameters (a parameter list, never a built-up string, so nothing in a name or
//     password can break out of it). Every connection is made READ-ONLY at session level as well as by the read-only user's rights.
//   - PgCheckConnection(): connect, ask ONE question (server version, environment marker, number of stored days and their range,
//     time of the last load), close the connection, and return a report in plain words. Used by the "Test database connection"
//     button (step 5c). It never throws and never leaves a connection open.
//   - PgFriendlyConnectError(): turns libpq's technical message into a sentence a person can act on.
// What it never does: store or log the password (the copy in the settings is overwritten after use), or write to the database.
#pragma once

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

// The few libpq calls we use. Types are libpq's own (opaque handles as void*); the numbers below are libpq's stable constants.
struct PgApi {
    typedef void* (*ConnectParamsFn)(const char* const* keywords, const char* const* values, int expandDbname);
    typedef int (*StatusFn)(const void* conn);
    typedef char* (*ConnErrorFn)(const void* conn);
    typedef void* (*ExecFn)(void* conn, const char* command);
    typedef int (*ResultStatusFn)(const void* res);
    typedef int (*NtuplesFn)(const void* res);
    typedef char* (*GetValueFn)(const void* res, int row, int col);
    typedef int (*GetIsNullFn)(const void* res, int row, int col);
    typedef char* (*ResultErrorFn)(const void* res);
    typedef void (*ClearFn)(void* res);
    typedef void (*FinishFn)(void* conn);

    ConnectParamsFn connectParams = nullptr;   // PQconnectdbParams
    StatusFn status = nullptr;                 // PQstatus
    ConnErrorFn connError = nullptr;           // PQerrorMessage
    ExecFn exec = nullptr;                     // PQexec
    ResultStatusFn resultStatus = nullptr;     // PQresultStatus
    NtuplesFn ntuples = nullptr;               // PQntuples
    GetValueFn getValue = nullptr;             // PQgetvalue
    GetIsNullFn getIsNull = nullptr;           // PQgetisnull
    ResultErrorFn resultError = nullptr;       // PQresultErrorMessage
    ClearFn clear = nullptr;                   // PQclear
    FinishFn finish = nullptr;                 // PQfinish

    bool Complete() const {
        return connectParams && status && connError && exec && resultStatus && ntuples && getValue && getIsNull && resultError && clear && finish;
    }
};

const int kPgConnectionOk = 0;      // libpq CONNECTION_OK
const int kPgResultTuplesOk = 2;    // libpq PGRES_TUPLES_OK

struct PgConnectionSettings {
    std::string host = "127.0.0.1";   // the local end of the tunnel
    std::string port = "15433";
    std::string dbname;               // fbm_test or fbm_live
    std::string user;                 // fbm_read_test or fbm_read_live
    std::string password;
    int connectTimeoutSeconds = 5;
};

struct PgStatusReport {
    bool ok = false;
    std::string problem;              // plain words, when !ok
    std::string serverVersion;        // e.g. "PostgreSQL 18.7 ..."
    std::string environment;          // "test" or "live"
    int days = 0;                     // finalised days stored
    std::string firstDay, lastDay;    // YYYY-MM-DD, empty when none
    std::string lastLoad;             // when the last day was loaded; empty when never
};

inline std::string PgTrimMessage(const char* raw) {
    std::string s = raw ? raw : "";
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
    return s;
}

inline bool PgContains(const std::string& hay, const char* needle) { return hay.find(needle) != std::string::npos; }

// A sentence a person can act on. The raw libpq text is appended in brackets so nothing is hidden. libpq's messages never contain
// the password.
// libpq tries a secure and then a plain connection and reports both: the same line twice. Keep each distinct line once.
inline std::string PgDedupeLines(const std::string& raw) {
    std::vector<std::string> seen;
    std::string out;
    size_t pos = 0;
    while (pos <= raw.size()) {
        size_t end = raw.find('\n', pos);
        if (end == std::string::npos) end = raw.size();
        std::string line = raw.substr(pos, end - pos);
        pos = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty() || std::find(seen.begin(), seen.end(), line) != seen.end()) continue;
        seen.push_back(line);
        if (!out.empty()) out += "\n";
        out += line;
    }
    return out;
}

inline std::string PgFriendlyConnectError(const std::string& rawIn) {
    const std::string raw = PgDedupeLines(rawIn);
    std::string lead;
    if (PgContains(raw, "password authentication failed")) lead = "The database password was rejected. Check the user name and password.";
    else if (PgContains(raw, "permission denied for database") || PgContains(raw, "no pg_hba.conf entry")) lead = "That user is not allowed to use this database.";
    else if (PgContains(raw, "does not exist") && PgContains(raw, "database")) lead = "That database does not exist on the server.";
    else if (PgContains(raw, "Connection refused") || PgContains(raw, "could not connect") || PgContains(raw, "timeout expired") ||
             PgContains(raw, "Connection timed out") || PgContains(raw, "could not translate host name") || PgContains(raw, "server closed the connection"))
        lead = "Cannot reach the database. Is the tunnel to the Linux Dell running?";
    else if (PgContains(raw, "SSL")) lead = "The secure connection to the database failed.";
    else lead = "The database connection failed.";
    return raw.empty() ? lead : lead + " [" + raw + "]";
}

// The parameter list for PQconnectdbParams, as two parallel lists ending in a null entry.
struct PgParams {
    std::vector<std::string> keys, vals;
    std::vector<const char*> keyPtrs, valPtrs;
    void Add(const char* k, const std::string& v) { keys.push_back(k); vals.push_back(v); }
    void Finish() {
        keyPtrs.clear(); valPtrs.clear();
        for (size_t i = 0; i < keys.size(); i++) { keyPtrs.push_back(keys[i].c_str()); valPtrs.push_back(vals[i].c_str()); }
        keyPtrs.push_back(nullptr); valPtrs.push_back(nullptr);
    }
    void Wipe() {   // overwrite every value (the password among them) before the memory is freed
        for (std::string& v : vals) std::fill(v.begin(), v.end(), '\0');
    }
};

inline PgParams PgBuildParams(const PgConnectionSettings& s) {
    PgParams p;
    p.Add("host", s.host);
    p.Add("hostaddr", s.host);   // the host is always a numeric address (the local end of the tunnel): no name look-up at all (a look-up loads every Winsock name provider on the PC, e.g. Bonjour's)
    p.Add("port", s.port);
    p.Add("dbname", s.dbname);
    p.Add("user", s.user);
    p.Add("password", s.password);
    p.Add("connect_timeout", std::to_string(s.connectTimeoutSeconds < 1 ? 1 : s.connectTimeoutSeconds));
    p.Add("application_name", "FishBalance");
    p.Add("client_encoding", "UTF8");
    // We never use Kerberos. By default libpq looks for Kerberos credentials before connecting, and on Jack's PC that look-up crashed
    // inside krb5_64.dll (access violation, 2026-12-18). Switching it off also skips the whole GSS code path.
    p.Add("gssencmode", "disable");
    // belt and braces: even a user that could write is held read-only for this session, and a runaway query is cut off
    p.Add("options", "-c default_transaction_read_only=on -c statement_timeout=15000");
    return p;     // the caller calls Finish() once the object is where it will stay (the pointer lists point into the strings)
}

// Connect, ask one question, close. `expectedEnv` is "test" or "live" (the environment this app is meant to use); a different
// marker is reported as a problem, so a test app can never quietly show live figures or the other way round.
inline PgStatusReport PgCheckConnection(const PgApi& api, PgConnectionSettings settings, const std::string& expectedEnv) {
    PgStatusReport r;
    if (!api.Complete()) { r.problem = "The database library is not loaded."; return r; }
    PgParams params = PgBuildParams(settings);
    params.Finish();
    std::fill(settings.password.begin(), settings.password.end(), '\0');   // our copy is no longer needed
    void* conn = api.connectParams(params.keyPtrs.data(), params.valPtrs.data(), 0);
    params.Wipe();
    if (!conn) { r.problem = "The database library could not start a connection."; return r; }
    if (api.status(conn) != kPgConnectionOk) {
        r.problem = PgFriendlyConnectError(PgTrimMessage(api.connError(conn)));
        api.finish(conn);
        return r;
    }
    static const char* kQuery =
        "SELECT version(), (SELECT env FROM fbm.environment LIMIT 1), (SELECT count(*) FROM fbm.sheet), "
        "(SELECT coalesce(min(finalized_date)::text, '') FROM fbm.sheet), (SELECT coalesce(max(finalized_date)::text, '') FROM fbm.sheet), "
        "(SELECT coalesce(max(at)::text, '') FROM fbm.ingest_log)";
    void* res = api.exec(conn, kQuery);
    if (!res) {
        r.problem = "The database did not answer. " + PgTrimMessage(api.connError(conn));
        api.finish(conn);
        return r;
    }
    if (api.resultStatus(res) != kPgResultTuplesOk || api.ntuples(res) != 1) {
        const std::string raw = PgTrimMessage(api.resultError(res));
        if (PgContains(raw, "permission denied")) r.problem = "This user is not allowed to read the price history. [" + raw + "]";
        else if (PgContains(raw, "does not exist")) r.problem = "The price-history tables are not set up in this database. [" + raw + "]";
        else r.problem = "The database could not answer the question. [" + raw + "]";
        api.clear(res); api.finish(conn);
        return r;
    }
    auto field = [&](int col) -> std::string { return api.getIsNull(res, 0, col) ? std::string() : std::string(api.getValue(res, 0, col)); };
    const bool markerMissing = api.getIsNull(res, 0, 1) != 0;
    r.serverVersion = field(0);
    r.environment = field(1);
    r.days = std::atoi(field(2).c_str());
    r.firstDay = field(3);
    r.lastDay = field(4);
    r.lastLoad = field(5);
    api.clear(res);
    api.finish(conn);
    if (markerMissing) { r.problem = "This database has no environment marker, so it cannot be trusted as test or live."; return r; }
    if (!expectedEnv.empty() && r.environment != expectedEnv) {
        r.problem = "This is the " + r.environment + " database, but this app is set to use the " + expectedEnv + " database.";
        return r;
    }
    r.ok = true;
    return r;
}
