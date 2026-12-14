// CentralFolder.cpp - v0.25.45: copying finalized days to the central folder on the Linux Dell (WinUI app).
//
// This file is NOT compiled on its own: MainWindow.xaml.cpp #includes it at the very end (the same "unity include" rule as
// MixedLots.cpp and FinalizeChecks.cpp). The rules and the file work are in src/core/CentralCopyLogic.h and
// src/data/CentralCopy.h, shared with the Win32 app and covered by tests; this file only calls them and shows the messages.

namespace winrt::FishBalanceWinUI::implementation
{
    // Called by FinalizeNow after the day is saved locally. Returns the sentence to show under the Finalize message ("" when
    // the central folder is not set); problem = true when the day did NOT reach the central folder.
    std::wstring MainWindow::CopyDayToCentral(const std::wstring& localFile, const std::wstring& isoDate, bool& problem)
    {
        const central_copy::DayResult r = central_copy::CopyDay(g_user.centralDir, localFile, isoDate, autosave_shared::DataDir());
        problem = r.kind == central_copy::Kind::Conflict || r.kind == central_copy::Kind::Unreachable ||
                  r.kind == central_copy::Kind::Failed;
        return central_copy::FinalizeNote(r, DisplayDate(isoDate));
    }

    // File > Copy Finalized Days to Central Folder. The WinUI app writes a day's record next to the saved file, so both that
    // folder's history and the shared data folder's history are looked at.
    void MainWindow::CopyFinalizedToCentral_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        std::vector<std::wstring> dirs;
        const size_t slash = m_currentFile.find_last_of(L"\\/");
        if (!m_currentFile.empty() && slash != std::wstring::npos)
            dirs.push_back(m_currentFile.substr(0, slash) + L"\\history");
        const std::wstring dataHistory = autosave_shared::DataDir() + L"\\history";
        if (dirs.empty() || _wcsicmp(dirs[0].c_str(), dataHistory.c_str()) != 0)
            dirs.push_back(dataHistory);

        central_copy::CatchUpSummary total;
        for (const std::wstring& d : dirs)
        {
            const central_copy::CatchUpSummary s = central_copy::CatchUp(g_user.centralDir, d, autosave_shared::DataDir());
            if (s.off || s.unreachable)
            {
                total = s;
                break;
            }
            total.copied += s.copied;
            total.replaced += s.replaced;
            total.already += s.already;
            total.failed += s.failed;
            total.conflicts.insert(total.conflicts.end(), s.conflicts.begin(), s.conflicts.end());
        }
        const bool problem = total.off || total.unreachable || !total.conflicts.empty() || total.failed > 0;
        MessageBoxW(Hwnd(), central_copy::CatchUpMessage(total).c_str(), L"Central Folder",
                    MB_OK | (problem ? MB_ICONWARNING : MB_ICONINFORMATION));
    }
}
