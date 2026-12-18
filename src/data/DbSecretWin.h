// DbSecretWin.h - step 5c (v0.28.13): the Windows half of the database connection file.
//   - DbProtect / DbUnprotect: the password is encrypted with Windows' per-user protection (DPAPI). Only the same Windows login on the
//     same PC can decrypt it; copying the file to another PC or user gives nothing usable.
//   - DbConfigPath: %LOCALAPPDATA%\BalancingAct\database.txt - deliberately NOT the data folder (too easy to delete or copy by accident).
//   - DbConfigLoad / DbConfigSave: read and write that file (write to a temporary name, then replace).
// Header-only. Links crypt32 through the pragma below, so no project change is needed.
#pragma once

#ifdef _WIN32

#include "DbConnectionFile.h"

#include <windows.h>
#include <wincrypt.h>
#include <string>
#include <vector>

#pragma comment(lib, "crypt32.lib")

inline bool DbProtect(const std::string& plain, std::string& hexOut) {
    hexOut.clear();
    if (plain.empty()) return false;
    static const char kEntropy[] = "BalancingAct database v1";
    DATA_BLOB in{ static_cast<DWORD>(plain.size()), reinterpret_cast<BYTE*>(const_cast<char*>(plain.data())) };
    DATA_BLOB entropy{ static_cast<DWORD>(sizeof(kEntropy) - 1), reinterpret_cast<BYTE*>(const_cast<char*>(kEntropy)) };
    DATA_BLOB out{ 0, nullptr };
    if (!CryptProtectData(&in, L"BalancingAct database", &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;
    std::vector<unsigned char> bytes(out.pbData, out.pbData + out.cbData);
    LocalFree(out.pbData);
    hexOut = DbHexEncode(bytes);
    return true;
}

// Returns false when the text is not valid or was protected by another Windows user / PC. The caller must wipe plainOut after use.
inline bool DbUnprotect(const std::string& hex, std::string& plainOut) {
    plainOut.clear();
    std::vector<unsigned char> bytes;
    if (!DbHexDecode(hex, bytes)) return false;
    static const char kEntropy[] = "BalancingAct database v1";
    DATA_BLOB in{ static_cast<DWORD>(bytes.size()), bytes.data() };
    DATA_BLOB entropy{ static_cast<DWORD>(sizeof(kEntropy) - 1), reinterpret_cast<BYTE*>(const_cast<char*>(kEntropy)) };
    DATA_BLOB out{ 0, nullptr };
    if (!CryptUnprotectData(&in, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;
    plainOut.assign(reinterpret_cast<char*>(out.pbData), out.cbData);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return true;
}

inline std::wstring DbConfigFolder() {
    wchar_t buf[MAX_PATH * 2] = {};
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, static_cast<DWORD>(sizeof(buf) / sizeof(buf[0])));
    if (n == 0 || n >= sizeof(buf) / sizeof(buf[0])) return std::wstring();
    return std::wstring(buf) + L"\\BalancingAct";
}

inline std::wstring DbConfigPath() {
    const std::wstring f = DbConfigFolder();
    return f.empty() ? std::wstring() : f + L"\\database.txt";
}

// true = a valid file was read into cfg. false with empty problem = no file yet (not an error). false with a problem = unreadable.
inline bool DbConfigLoad(DbConnectionConfig& cfg, std::string& problem) {
    problem.clear();
    const std::wstring path = DbConfigPath();
    if (path.empty()) return false;
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    char buf[4096];
    DWORD got = 0;
    const BOOL ok = ReadFile(h, buf, sizeof(buf), &got, nullptr);
    CloseHandle(h);
    if (!ok) { problem = "The database connection file could not be read."; return false; }
    return DbConfigFromText(std::string(buf, got), cfg, problem);
}

inline bool DbConfigSave(const DbConnectionConfig& cfg, std::string& problem) {
    problem.clear();
    const std::wstring folder = DbConfigFolder(), path = DbConfigPath();
    if (path.empty()) { problem = "Windows did not say where this user's private folder is."; return false; }
    CreateDirectoryW(folder.c_str(), nullptr);   // fine if it already exists
    const std::wstring tmp = path + L".tmp";
    const std::string text = DbConfigToText(cfg);
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) { problem = "The database connection file could not be written."; return false; }
    DWORD wrote = 0;
    const BOOL ok = WriteFile(h, text.data(), static_cast<DWORD>(text.size()), &wrote, nullptr);
    CloseHandle(h);
    if (!ok || wrote != text.size() || !MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp.c_str());
        problem = "The database connection file could not be written.";
        return false;
    }
    return true;
}

#endif  // _WIN32
