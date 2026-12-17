// MixedLots.cpp - v0.25.43: mixed lots in the WinUI app (the same rules as the Win32 app, v0.25.36 - v0.25.40).
//
// A mixed lot is a species name such as "rock x" or "mixed" that Jack keeps OUT of names.txt (so it never clutters the
// suggestions) and that has no unusual-price check. The names live in mixedlots.txt in the shared data folder, in the
// same format as the Win32 app (MixedLotData and its parse/build code are in src/core/NameMaster.h).
//
// This file is NOT compiled on its own: MainWindow.xaml.cpp #includes it at the very end (the same "unity include" rule as
// ManageNamesDialog.cpp). Everything here is a member of MainWindow; the declarations are in MainWindow.xaml.h.

namespace winrt::FishBalanceWinUI::implementation
{
    namespace
    {
        // The unusual-price hook (FishBalanceCore.h) is a plain function pointer, so it reaches this window's data through this.
        MixedLotData* g_mixedForHook = nullptr;
    }

    void MainWindow::LoadMixedLots()
    {
        m_mixed = MixedLotData();
        const std::wstring path = SharedFilePath(L"mixedlots.txt");
        if (!path.empty())
        {
            std::vector<std::wstring> lines;
            if (ReadAllLines(path, lines))
                ParseMixedLotLines(lines, m_mixed);
        }
        g_mixedForHook = &m_mixed;
        // A mixed lot is several species in one line, so "unusual price" means nothing for it.
        g_isOutlierExempt = [](const std::wstring& n) { return g_mixedForHook != nullptr && MixedLotHas(*g_mixedForHook, n); };
    }

    bool MainWindow::SaveMixedLots()
    {
        const std::wstring path = SharedFilePath(L"mixedlots.txt");
        if (path.empty())
            return false;
        std::string content;
        for (const std::wstring& l : BuildMixedLotLines(m_mixed))
            content += WToUtf8(l) + "\n";
        const bool ok = WriteFileAtomicUtf8(path, content);
        if (ok)
            SyncSharedLists(false); // v0.25.49: send the change to the central folder (best effort)
        return ok;
    }

    // A species name that is already a mixed lot is accepted quietly (shown in its saved spelling). Returns true if it was one.
    bool MainWindow::AcceptMixedLotName(Controls::ComboBox const& box, const std::wstring& typed)
    {
        const std::wstring lot = MixedLotFind(m_mixed, typed);
        if (lot.empty())
            return false;
        if (ToStd(box.Text()) != lot)
            box.Text(hstring{ lot });
        return true;
    }

    // Add Entry asks this for a species name that is new (not in the list, not a mixed lot). Yes = it joins the species list
    // (and the suggestions); "Mixed lot" = the entry is saved as normal but the name stays out of names.txt.
    winrt::Windows::Foundation::IAsyncOperation<int> MainWindow::AskNewSpecies(std::wstring name)
    {
        auto strong = get_strong();
        Controls::ContentDialog dlg;
        dlg.XamlRoot(RootGrid().XamlRoot());
        dlg.Title(box_value(L"New Species?"));
        dlg.Content(box_value(hstring{ L"\"" + name + L"\" is a new species name.\n\n"
            L"Add to species list = it will appear in the suggestions.\n"
            L"Mixed lot = the entry is saved as normal; the name stays out of the suggestions.\n"
            L"Cancel = go back and edit." }));
        dlg.PrimaryButtonText(L"Add to species list");
        dlg.SecondaryButtonText(L"Mixed lot");
        dlg.CloseButtonText(L"Cancel");
        dlg.DefaultButton(Controls::ContentDialogButton::Primary);
        const Controls::ContentDialogResult dr = co_await dlg.ShowAsync();
        if (m_closed || dr == Controls::ContentDialogResult::None)
            co_return 0;
        if (dr == Controls::ContentDialogResult::Secondary)
        {
            m_pendingMixedLot = name; // flagged by RecordEntryNames once the entry has really been added
            co_return 2;
        }
        co_return 1;
    }

    // Called once the entry has been added: a name just called a mixed lot is flagged and saved now.
    void MainWindow::FlagPendingMixedLot(const std::wstring& species, const std::wstring& dateIso)
    {
        if (!m_pendingMixedLot.empty() && NameKey(m_pendingMixedLot) == NameKey(species))
        {
            if (MixedLotAdd(m_mixed, species, dateIso))
                SaveMixedLots();
        }
        m_pendingMixedLot.clear();
    }

    // Mixed lots have no unusual-price check, so a mark left from an older file or an earlier name goes.
    // v0.26.2: neither do handling-fee and distributed lines, so a mark on one of those (older file) goes too.
    void MainWindow::ClearMixedLotPriceFlags()
    {
        ClearExemptLinePriceFlags(m_entries);
        for (Entry& e : m_entries)
            if (e.priceFlagged && MixedLotHas(m_mixed, e.product))
                e.priceFlagged = false;
    }
}
