// fbm_loader - reads finalised-day files (.fbd) and writes the SQL that stores them in the Fish Balance database.
// It NEVER touches a database or changes a file: it only reads the folder it is given and prints SQL to standard output.
// A report goes to standard error. Run it through tools/fbm_ingest.sh, which pipes the SQL into psql.
//
//   fbm_loader --env test|live --dir <folder with the day files> --known <file> [--host <label>] [--label <label>] [--report-only]
//
//   --known   a text file with one line per day already in the database:  date|fingerprint|version|entry_count
//   Only files directly in --dir named like 2026-12-16.fbd are read. Sub-folders (such as "replaced") are never entered.
//
// Build (any machine with g++):  g++ -std=c++17 -O2 -DUNICODE -D_UNICODE -I src/core tools/fbm_loader.cpp -o fbm_loader
#include "IngestSql.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

static bool ReadFile(const fs::path& p, std::string& data) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss; ss << f.rdbuf();
    if (f.bad()) return false;
    data = ss.str();
    return true;
}

static bool IsDayFileName(const std::string& n) {   // YYYY-MM-DD.fbd
    if (n.size() != 14 || n.compare(10, 4, ".fbd") != 0) return false;
    for (size_t i = 0; i < 10; i++) {
        if (i == 4 || i == 7) { if (n[i] != '-') return false; }
        else if (n[i] < '0' || n[i] > '9') return false;
    }
    return true;
}

int main(int argc, char** argv) {
    std::string env, dir, knownPath, host = "unknown", label = "central";
    bool reportOnly = false;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        auto next = [&](std::string& dst) { if (i + 1 < argc) dst = argv[++i]; };
        if (a == "--env") next(env); else if (a == "--dir") next(dir); else if (a == "--known") next(knownPath);
        else if (a == "--host") next(host); else if (a == "--label") next(label); else if (a == "--report-only") reportOnly = true;
        else { std::fprintf(stderr, "Unknown option: %s\n", a.c_str()); return 2; }
    }
    if ((env != "test" && env != "live") || dir.empty()) {
        std::fprintf(stderr, "Usage: fbm_loader --env test|live --dir <folder> --known <file> [--host <label>] [--label <label>] [--report-only]\n");
        return 2;
    }

    std::map<std::string, KnownDay> known;
    if (!knownPath.empty()) {
        std::ifstream kf(knownPath);
        if (!kf) { std::fprintf(stderr, "Cannot read the --known file.\n"); return 1; }
        std::string line;
        while (std::getline(kf, line)) {
            if (line.empty()) continue;
            std::vector<std::string> f; std::stringstream ss(line); std::string part;
            while (std::getline(ss, part, '|')) f.push_back(part);
            if (f.size() != 4 || f[1].size() != 64) { std::fprintf(stderr, "Unexpected line in the --known file; stopping.\n"); return 1; }
            KnownDay k; k.fingerprint = f[1]; k.version = std::atoi(f[2].c_str()); k.entryCount = std::atoi(f[3].c_str());
            known[f[0]] = k;
        }
    }

    std::error_code ec;
    std::vector<fs::path> files;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code ec2;
        if (it->is_regular_file(ec2) && IsDayFileName(it->path().filename().string())) files.push_back(it->path());
    }
    if (ec) { std::fprintf(stderr, "Cannot list the folder (permission?).\n"); return 1; }
    std::sort(files.begin(), files.end());
    std::fprintf(stderr, "Folder holds %zu day file(s). Environment: %s. Database already holds %zu day(s).\n", files.size(), env.c_str(), known.size());
    if (files.empty()) { std::fprintf(stderr, "Nothing to do (no files). Stopping: an empty folder is treated as a problem, not as 'delete everything'.\n"); return 1; }

    int nInsert = 0, nReplace = 0, nSame = 0, nSkipped = 0;
    std::set<std::string> seen;
    for (const fs::path& p : files) {
        const std::string name = p.filename().string();
        std::string bytes; std::wstring text;
        if (!ReadFile(p, bytes)) { std::fprintf(stderr, "  %s : SKIPPED - could not be read\n", name.c_str()); nSkipped++; continue; }
        if (!StrictUtf8ToWide(bytes, text)) { std::fprintf(stderr, "  %s : SKIPPED - not valid UTF-8 text\n", name.c_str()); nSkipped++; continue; }
        const FbdLoadResult parsed = ParseFbdContent(text);
        const IngestDay day = PrepareIngestDay(name, parsed);
        if (!day.ok) { std::fprintf(stderr, "  %s : SKIPPED - %s\n", name.c_str(), day.problem.c_str()); nSkipped++; continue; }
        const std::string dateKey = PortableWToUtf8(day.finalizedDate);
        seen.insert(dateKey);
        const IngestAction act = DecideIngest(day, known);
        const char* what = act == IngestAction::Insert ? "NEW - will be added" : act == IngestAction::Replace ? "CHANGED - will replace the stored day" : "already stored, unchanged";
        std::fprintf(stderr, "  %s : %zu lines, %s", name.c_str(), day.rows.size(), what);
        if (day.rowsWithoutDate > 0) std::fprintf(stderr, ", %d without an entry date", day.rowsWithoutDate);
        if (day.rowsDateDiffers > 0) std::fprintf(stderr, ", %d with an entry date different from the day", day.rowsDateDiffers);
        std::fprintf(stderr, "\n");
        if (act == IngestAction::None) { nSame++; continue; }
        if (act == IngestAction::Insert) nInsert++; else nReplace++;
        std::string sql;
        if (!BuildIngestSql(day, act, known, env, host, label, sql)) { std::fprintf(stderr, "  %s : internal error building SQL; stopping.\n", name.c_str()); return 1; }
        if (!reportOnly) std::fputs(sql.c_str(), stdout);
    }
    int dbOnly = 0;
    for (const auto& k : known) if (!seen.count(k.first)) dbOnly++;
    if (dbOnly > 0) std::fprintf(stderr, "Note: %d day(s) are in the database but not in this folder. They are left alone (never deleted by this tool).\n", dbOnly);
    std::fprintf(stderr, "Summary: %d to add, %d to replace, %d unchanged, %d skipped.%s\n", nInsert, nReplace, nSame, nSkipped, reportOnly ? " (report only: no SQL written)" : "");
    return nSkipped > 0 ? 3 : 0;
}
