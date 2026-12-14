// Storage.h - paths and simple file persistence (data layer).
//
// v0.10.3 (main.cpp split stage 3). Two deliberate signature changes so this
// layer never calls up into the UI layer:
//   - LoadSettings(int dpi): was LoadSettings() calling the UI's S(); the
//     first-run default window size is now scaled with MulDiv(px, dpi, 96)
//     (identical result) using the dpi the caller passes (g_dpi).
//   - SaveSettingsFile(...): the file-writing half of the old SaveSettings();
//     main.cpp's SaveSettings() still reads the live window placement and
//     then calls this.
#pragma once

#include "../PlatformWin.h"
#include <string>
#include "AppData.h"

// Folder the exe lives in (or the test override); every data file is built from it.
void SetExeDirOverrideForTests(const std::wstring& dir);
std::wstring GetExeDir();
// v0.13.1: folder for the small lists shared by the Win32 and WinUI apps (emails.txt, names.txt):
// C:\BalancingAct\data, created on first use. If it cannot be created it falls back to the exe folder so
// the app still works. With a test override set, that override is used (tests never touch real data).
std::wstring GetSharedDataDir();
// v0.18.5: true when a file named portable.txt sits beside the exe. All data (names, settings, autosave, backups, history,
// recent files) then lives in a "data" folder beside the exe instead of C:\BalancingAct\data, so a copy of the app can be
// run for testing on any PC and removed by deleting its folder, leaving the real data folder untouched.
bool IsPortableMode();

std::wstring AutosavePath();
std::wstring SettingsPath();
std::wstring RecentFilesPath();
std::wstring EmailsPath();
std::wstring NamesPath();
std::wstring BackupDir();
std::wstring HistoryDir();

void LoadSettings(int dpi);
void SaveSettingsFile(int x, int y, int w, int h, bool maximized, const std::wstring& lastFile, bool dirtyAtExit = false);

void SaveRecentFiles();
void LoadRecentFiles();

void LoadSupplierEmails();
bool SaveSupplierEmails();

// v0.13.0 master name lists (names.txt). Load sets g_nameMaster.fileExisted from whether the file was there.
void LoadNameMaster();
bool SaveNameMaster();
void LoadMixedLots();   // v0.25.36: mixedlots.txt (beside names.txt)
bool SaveMixedLots();

// v0.25.49: the name lists are kept in step with the other PC through the central folder (<central>\shared\).
// SyncSharedNameLists() does it now (startup, Manage Names opening, the File menu item, and after every save); when the
// files on this PC were rewritten it reloads the lists in memory. `manualMessage` (optional) gets a plain-words result.
// An unreachable central folder is never an error; automatic calls then pause for a few minutes so a switched-off
// Linux Dell cannot slow the app down. g_nameSyncNotify (set by the window) shows the "combined" note and refreshes the boxes.
#include <functional>
void SyncSharedNameLists(bool manual, std::wstring* manualMessage = nullptr);
extern std::function<void(const std::wstring& note)> g_nameSyncNotify;
// Adds every distinct Supplier / Species in g_entries that is not already in the lists (dateISO "" = unknown).
// Returns true if anything was added.
bool AddSheetNamesToMaster(const std::wstring& dateISO);

void PruneOldBackups();
std::wstring CurrentFileLabelForBackup();
