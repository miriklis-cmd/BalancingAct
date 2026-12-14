// FinalizeChecks.cpp - v0.25.44: checks made before a day is finalized in the WinUI app.
//
// This file is NOT compiled on its own: MainWindow.xaml.cpp #includes it at the very end (the same "unity include" rule as
// ManageNamesDialog.cpp and MixedLots.cpp). The logic (CheckEntryDatesAgainst / BuildEntryDateWarning) is in src/core and is
// shared with the Win32 app and covered by tests; this file only shows the dialog.

namespace winrt::FishBalanceWinUI::implementation
{
    // True = go ahead with Finalize (every entry carries the Finalize date, or Jack chose "Finalize anyway").
    // Sales History uses each entry's own date, so entries dated another day (typically the Date box was left on the
    // wrong day) are worth a warning; balances and totals never depend on it.
    winrt::Windows::Foundation::IAsyncOperation<bool> MainWindow::ConfirmEntryDates(std::wstring finalizeIso)
    {
        auto strong = get_strong();
        const EntryDateCheck check = CheckEntryDatesAgainst(m_entries, finalizeIso);
        if (!check.mismatch())
            co_return true;

        const std::wstring text = BuildEntryDateWarning(check, DisplayDate(finalizeIso),
                                                        [](const std::wstring& iso) { return DisplayDate(iso); });
        Controls::TextBlock body;
        body.Text(hstring{ text });
        body.TextWrapping(TextWrapping::Wrap);

        Controls::ContentDialog dlg;
        dlg.XamlRoot(RootGrid().XamlRoot());
        dlg.Title(box_value(L"Entry Dates"));
        dlg.Content(body);
        dlg.PrimaryButtonText(L"Finalise anyway");
        dlg.CloseButtonText(L"Cancel");
        dlg.DefaultButton(Controls::ContentDialogButton::Close);
        const Controls::ContentDialogResult dr = co_await dlg.ShowAsync();
        co_return !m_closed && dr == Controls::ContentDialogResult::Primary;
    }
}
