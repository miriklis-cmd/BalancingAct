// SharedLists.cpp - v0.25.49: keeping names.txt and mixedlots.txt in step with the other PC through the central folder (WinUI app).
//
// This file is NOT compiled on its own: MainWindow.xaml.cpp #includes it at the very end (the same "unity include" rule as
// MixedLots.cpp, FinalizeChecks.cpp and CentralFolder.cpp). The rules and the file work are in src/core/NameSyncLogic.h and
// src/data/NameSync.h, shared with the Win32 app and covered by tests; this file only calls them.

namespace winrt::FishBalanceWinUI::implementation
{
    namespace
    {
        std::wstring g_listSyncPausedFor; // the central folder setting the pause belongs to (a different folder is never paused)
        ULONGLONG g_listSyncPausedUntil = 0; // automatic syncs are skipped until this tick count (the Linux Dell was unreachable)
        bool g_listSyncRunning = false;
    }

    // Re-reads the two files after a sync rewrote them, and refreshes the Supplier / Species boxes.
    void MainWindow::ReloadListsFromDisk()
    {
        std::vector<std::wstring> lines;
        const std::wstring path = SharedFilePath(L"names.txt");
        const bool found = !path.empty() && ReadAllLines(path, lines);
        m_names = NameMasterData();
        if (found)
            ParseNameMasterLines(lines, m_names);
        m_names.fileExisted = found;
        LoadSupplierEmails();
        LoadMixedLots();
        RefreshNameLists();
    }

    // atStartup = true: only the files are synced (LoadNameMaster / LoadMixedLots read them straight afterwards).
    void MainWindow::SyncSharedLists(bool manual, std::wstring* manualMessage, bool atStartup)
    {
        if (g_listSyncRunning)
            return;
        if (g_user.centralDir.empty())
        {
            if (manualMessage)
                *manualMessage = name_sync::ManualMessage(name_sync::AllResult());
            return;
        }
        if (!manual && g_listSyncPausedUntil != 0 && GetTickCount64() < g_listSyncPausedUntil && g_listSyncPausedFor == g_user.centralDir)
            return;
        const std::wstring namesPath = SharedFilePath(L"names.txt");
        const std::wstring mixedPath = SharedFilePath(L"mixedlots.txt");
        if (namesPath.empty() || mixedPath.empty())
            return;

        g_listSyncRunning = true;
        const name_sync::AllResult r = name_sync::SyncAll(g_user.centralDir, autosave_shared::DataDir(), namesPath, mixedPath);
        g_listSyncRunning = false;
        g_listSyncPausedUntil = r.unreachable() ? GetTickCount64() + 5ULL * 60ULL * 1000ULL : 0;
        g_listSyncPausedFor = g_user.centralDir;

        if (r.localChanged() && !atStartup)
            ReloadListsFromDisk();
        if (r.merged() && !manual)
            MessageBoxW(atStartup ? nullptr : Hwnd(), name_sync::MergedNote().c_str(), L"Name Lists", MB_OK | MB_ICONINFORMATION);
        if (manualMessage)
            *manualMessage = name_sync::ManualMessage(r);
    }

    // File > Sync Name Lists with Central Folder
    void MainWindow::SyncNameLists_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        std::wstring msg;
        SyncSharedLists(true, &msg);
        const bool problem = g_user.centralDir.empty() || msg.find(L"could not") != std::wstring::npos;
        MessageBoxW(Hwnd(), msg.c_str(), L"Name Lists", MB_OK | (problem ? MB_ICONWARNING : MB_ICONINFORMATION));
    }
}
