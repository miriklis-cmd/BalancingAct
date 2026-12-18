// PgClientWin.h - the Windows-only half of step 5b (v0.28.11): finds libpq.dll next to the app and hands its functions to PgClient.h.
// Header-only, so no project or build-script change is needed. Nothing in the apps includes it yet (step 5c will).
//
// Safe DLL loading: the DLL is loaded by FULL path from the app's own folder, and its own dependencies (OpenSSL etc.) are looked
// for in that same folder and in the system folders only. The current folder and PATH are never searched, so a stray libpq.dll
// elsewhere cannot be picked up. If anything is wrong the result is a plain sentence, never a crash.
#pragma once

#ifdef _WIN32

#include "PgClient.h"

#include <windows.h>
#include <string>

struct PgLibrary {
    HMODULE module = nullptr;
    PgApi api;
    std::string problem;      // plain words when loading failed
    bool Loaded() const { return module != nullptr && api.Complete(); }
    void Unload() {
        if (module) FreeLibrary(module);
        module = nullptr;
        api = PgApi();
    }
};

template <typename Fn>
inline bool PgBindFunction(HMODULE module, const char* name, Fn& target) {
    FARPROC p = GetProcAddress(module, name);
    if (!p) return false;
    target = reinterpret_cast<Fn>(p);
    return true;
}

// folder: the folder holding the exe (no trailing backslash needed). Looks for <folder>\libpq.dll.
inline bool PgLoadLibrary(const std::wstring& folder, PgLibrary& lib) {
    lib.Unload();
    lib.problem.clear();
    std::wstring path = folder;
    if (!path.empty() && path.back() != L'\\' && path.back() != L'/') path += L'\\';
    path += L"libpq.dll";
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        lib.problem = "libpq.dll was not found next to the app, so the database is not available.";
        return false;
    }
    HMODULE m = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!m) {
        const DWORD err = GetLastError();
        if (err == ERROR_BAD_EXE_FORMAT) lib.problem = "libpq.dll is the wrong kind for this app (32-bit versus 64-bit).";
        else if (err == ERROR_MOD_NOT_FOUND) lib.problem = "libpq.dll needs other DLL files that are missing from the app's folder.";
        else lib.problem = "libpq.dll could not be loaded (Windows error " + std::to_string(static_cast<unsigned long>(err)) + ").";
        return false;
    }
    PgApi a;
    const bool allFound =
        PgBindFunction(m, "PQconnectdbParams", a.connectParams) && PgBindFunction(m, "PQstatus", a.status) &&
        PgBindFunction(m, "PQerrorMessage", a.connError) && PgBindFunction(m, "PQexec", a.exec) &&
        PgBindFunction(m, "PQresultStatus", a.resultStatus) && PgBindFunction(m, "PQntuples", a.ntuples) &&
        PgBindFunction(m, "PQgetvalue", a.getValue) && PgBindFunction(m, "PQgetisnull", a.getIsNull) &&
        PgBindFunction(m, "PQresultErrorMessage", a.resultError) && PgBindFunction(m, "PQclear", a.clear) &&
        PgBindFunction(m, "PQfinish", a.finish);
    if (!allFound) {
        FreeLibrary(m);
        lib.problem = "libpq.dll is missing functions this app needs (wrong or damaged version).";
        return false;
    }
    lib.module = m;
    lib.api = a;
    return true;
}

#endif  // _WIN32
