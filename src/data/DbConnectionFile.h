// DbConnectionFile.h - step 5c (v0.28.13): the small private file that says how this PC reaches the price-history database.
// Portable (no Windows calls) so the rules can be unit-tested. The Windows half (where the file lives, the password protection) is
// DbSecretWin.h.
//
// What is stored: which database (test or live), the local tunnel port, and the password of the READ-ONLY database user, already
// protected by Windows for this PC user (the protected bytes are written as hex). Host, database name and user name are not stored:
// the host is always the local end of the SSH tunnel, and the names follow from the environment (fbm_test / fbm_read_test, ...).
// This file is NOT in the data folder and never goes to GitHub (see privacy_scan.sh and .gitignore).
#pragma once

#include "PgClient.h"

#include <cstddef>
#include <string>
#include <vector>

struct DbConnectionConfig {
    std::string env = "test";             // "test" or "live"
    std::string port = "15433";           // local end of the tunnel
    std::string passwordTest, passwordLive;   // hex of the Windows-protected bytes, one per database; empty = none saved
    std::string DbName() const { return "fbm_" + env; }
    std::string UserName() const { return "fbm_read_" + env; }
    const std::string& PasswordFor(const std::string& e) const { return e == "live" ? passwordLive : passwordTest; }
    void SetPasswordFor(const std::string& e, const std::string& hex) { (e == "live" ? passwordLive : passwordTest) = hex; }
    bool HasPasswordFor(const std::string& e) const { return !PasswordFor(e).empty(); }
};

inline std::string DbHexEncode(const std::vector<unsigned char>& bytes) {
    static const char* digits = "0123456789abcdef";
    std::string s;
    s.reserve(bytes.size() * 2);
    for (unsigned char b : bytes) { s += digits[b >> 4]; s += digits[b & 15]; }
    return s;
}

inline bool DbHexDecode(const std::string& hex, std::vector<unsigned char>& out) {
    out.clear();
    if (hex.empty() || hex.size() % 2 != 0) return false;
    auto val = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (size_t i = 0; i < hex.size(); i += 2) {
        const int hi = val(hex[i]), lo = val(hex[i + 1]);
        if (hi < 0 || lo < 0) { out.clear(); return false; }
        out.push_back(static_cast<unsigned char>(hi * 16 + lo));
    }
    return true;
}

// 1 to 65535, digits only.
inline bool DbPortIsValid(const std::string& port) {
    if (port.empty() || port.size() > 5) return false;
    for (char c : port) if (c < '0' || c > '9') return false;
    const int n = std::atoi(port.c_str());
    return n >= 1 && n <= 65535;
}

inline bool DbEnvIsValid(const std::string& env) { return env == "test" || env == "live"; }

inline std::string DbConfigToText(const DbConnectionConfig& c) {
    std::string t = "# BalancingAct database connection (read-only user). Private to this PC user: do not copy or share.\n";
    t += "format=1\n";
    t += "env=" + c.env + "\n";
    t += "port=" + c.port + "\n";
    if (!c.passwordTest.empty()) t += "password.test=" + c.passwordTest + "\n";
    if (!c.passwordLive.empty()) t += "password.live=" + c.passwordLive + "\n";
    return t;
}

// Returns false with a plain-words problem when the text cannot be trusted (the caller then treats it as "not set up").
inline bool DbConfigFromText(const std::string& text, DbConnectionConfig& out, std::string& problem) {
    DbConnectionConfig c;
    bool sawFormat = false;
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq), val = line.substr(eq + 1);
        if (key == "format") {
            if (val != "1") { problem = "The database connection file is from a different version of the app."; return false; }
            sawFormat = true;
        } else if (key == "env") {
            if (!DbEnvIsValid(val)) { problem = "The database connection file names an unknown database (it must be test or live)."; return false; }
            c.env = val;
        } else if (key == "port") {
            if (!DbPortIsValid(val)) { problem = "The database connection file has an invalid port number."; return false; }
            c.port = val;
        } else if (key == "password" || key == "password.test" || key == "password.live") {
            std::vector<unsigned char> bytes;
            if (!DbHexDecode(val, bytes)) { problem = "The saved database password is damaged; type it again."; return false; }
            // plain "password=" is the single password written by 0.28.13 to 0.28.20: it was the test database's
            (key == "password.live" ? c.passwordLive : c.passwordTest) = val;
        }
    }
    if (!sawFormat) { problem = "The database connection file is not recognised."; return false; }
    out = c;
    return true;
}

// "PostgreSQL 18.7 (Ubuntu 18.7-1...) on x86_64-pc-linux-gnu, compiled by gcc ..." -> "PostgreSQL 18.7"
inline std::string DbShortServerVersion(const std::string& full) {
    size_t cut = full.size();
    for (const char* marker : { " (", " on ", "," }) {
        const size_t p = full.find(marker);
        if (p != std::string::npos && p < cut) cut = p;
    }
    std::string s = full.substr(0, cut);
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

// "2026-12-18 13:07:11.80949+11" -> "18 Dec 2026, 1:07 pm". Anything that does not look like that is returned unchanged.
inline std::string DbFriendlyTime(const std::string& raw) {
    auto num = [&](size_t pos, size_t len, int& out) {
        if (pos + len > raw.size()) return false;
        int v = 0;
        for (size_t i = 0; i < len; i++) { const char c = raw[pos + i]; if (c < '0' || c > '9') return false; v = v * 10 + (c - '0'); }
        out = v;
        return true;
    };
    int y = 0, mo = 0, d = 0, h = 0, mi = 0;
    if (raw.size() < 16 || !num(0, 4, y) || raw[4] != '-' || !num(5, 2, mo) || raw[7] != '-' || !num(8, 2, d) ||
        (raw[10] != ' ' && raw[10] != 'T') || !num(11, 2, h) || raw[13] != ':' || !num(14, 2, mi) || mo < 1 || mo > 12 || h > 23 || mi > 59)
        return raw;
    static const char* months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    const int h12 = h % 12 == 0 ? 12 : h % 12;
    return std::to_string(d) + " " + months[mo - 1] + " " + std::to_string(y) + ", " + std::to_string(h12) + ":" +
           (mi < 10 ? "0" : "") + std::to_string(mi) + (h < 12 ? " am" : " pm");
}

// The result of "Test database connection", in plain words (one short paragraph per line).
inline std::string DbDescribeReport(const PgStatusReport& r, const std::string& env) {
    if (!r.ok) return "Not connected. " + r.problem;
    std::string t = "Connected to the " + env + " database (read-only).\n";
    if (!r.serverVersion.empty()) t += "Server: " + DbShortServerVersion(r.serverVersion) + "\n";
    if (r.days <= 0) {
        t += "No finalised days are stored yet.";
    } else {
        t += std::to_string(r.days) + (r.days == 1 ? " finalised day is stored" : " finalised days are stored");
        if (!r.firstDay.empty() && !r.lastDay.empty()) {
            t += r.firstDay == r.lastDay ? " (" + r.firstDay + ")" : " (" + r.firstDay + " to " + r.lastDay + ")";
        }
        t += ".";
        if (!r.lastLoad.empty()) t += "\nLast load: " + DbFriendlyTime(r.lastLoad) + ".";
    }
    return t;
}
