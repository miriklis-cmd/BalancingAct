// SettingsDialog.cpp - D6 (WinUI form split), step 1 (v0.25.7): Tools > Settings and the list text size, moved out of
// MainWindow.xaml.cpp with NO behaviour change.
//
// This file is NOT a project item: MainWindow.xaml.cpp #includes it (the same "unity include" rule as
// src/services/PrintJob.cpp and friends), after the helpers it uses (ToStd, g_user, g_listFontSize, ...) are declared.
// The functions are members of MainWindow; their declarations are in MainWindow.xaml.h.

namespace winrt::FishBalanceWinUI::implementation
{
    // List text size: the lists inherit FontSize, so this takes effect at once (the Win32 app needs a restart).
    // Column widths are fixed in the XAML, so at Large / Extra large a long name may be cut short.
    void MainWindow::ApplyListTextSize()
    {
        const double pct = static_cast<double>(ClampTextPercent(g_user.textPercent)) / 100.0;
        const double fs = 14.0 * pct;
        g_listFontSize = fs;                 // list rows (built in code) - they pick it up when the lists are rebuilt
        EntriesList().FontSize(fs);          // list headers inherit it straight away
        OvList().FontSize(fs);
        BooksList().FontSize(fs);
        BreakdownList().FontSize(fs);
        SpeciesList().FontSize(fs);
    }

    // Tools > Settings: one tabbed dialog; OK saves to settings.txt (same keys as the Win32 app's Settings window) and applies.
    winrt::fire_and_forget MainWindow::ShowSettings()
    {
        // Copies of everything used after the first co_await live in this coroutine's own frame.
        MainWindow* const self = this;
        const UserSettings before = g_user;

        auto label = [](const wchar_t* text, double topMargin = 12.0) {
            Controls::TextBlock t;
            t.Text(text);
            t.TextWrapping(TextWrapping::Wrap);
            t.Margin(Thickness{ 0, topMargin, 0, 4 });
            return t;
        };
        auto note = [](const wchar_t* text) {
            Controls::TextBlock t;
            t.Text(text);
            t.TextWrapping(TextWrapping::Wrap);
            t.Opacity(0.7);
            t.FontSize(12);
            t.Margin(Thickness{ 0, 6, 0, 0 });
            return t;
        };
        auto radios = [](std::initializer_list<const wchar_t*> items, int selected) {
            Controls::RadioButtons rb;
            for (const wchar_t* i : items)
                rb.Items().Append(box_value(hstring{ i }));
            rb.SelectedIndex(selected);
            return rb;
        };
        auto textBox = [](const std::wstring& text, int maxLen) {
            Controls::TextBox tb;
            tb.Text(hstring{ text });
            tb.MaxLength(maxLen);
            return tb;
        };
        auto page = []() {
            Controls::StackPanel p;
            p.Spacing(2);
            p.Padding(Thickness{ 4, 4, 12, 4 });
            return p;
        };
        // Tall enough to show a whole tab on a normal monitor, shorter on a laptop (then it scrolls).
        const double svHeight = (std::max)(280.0, (std::min)(620.0, RootGrid().ActualHeight() - 300.0));
        auto scroller = [svHeight](Controls::StackPanel const& content) {
            Controls::ScrollViewer sv;
            sv.Content(content);
            sv.VerticalScrollBarVisibility(Controls::ScrollBarVisibility::Auto);
            sv.HorizontalScrollBarVisibility(Controls::ScrollBarVisibility::Disabled);
            sv.Height(svHeight);
            return sv;
        };
        auto numberBox = [](double value, double lo, double hi) {
            Controls::NumberBox nb;
            nb.Minimum(lo);
            nb.Maximum(hi);
            nb.Value(value);
            nb.SmallChange(1);
            nb.SpinButtonPlacementMode(Controls::NumberBoxSpinButtonPlacementMode::Inline);
            nb.Width(150);
            nb.HorizontalAlignment(HorizontalAlignment::Left);
            return nb;
        };

        // ---- Email ----
        const int modeIdx = before.emailMode == EmailMode::Eml ? 1 : (before.emailMode == EmailMode::Gmail ? 2 : 0);
        auto rbMode = radios({ L"Open in my mail program (mailto) - plain text",
                               L"Outlook draft with a price table (.eml) - needs classic Outlook",
                               L"Gmail draft - saved in the Gmail Drafts folder, nothing is sent" }, modeIdx);
        auto tbAccount = textBox(before.gmailAccount, 150);
        tbAccount.Header(box_value(L"Gmail account (optional)"));
        Controls::Button forget;
        forget.Content(box_value(L"Forget this PC's Gmail sign-in"));
        forget.Margin(Thickness{ 0, 8, 0, 0 });
        forget.Click([self](Windows::Foundation::IInspectable const&, RoutedEventArgs const&) {
            if (self->m_closed)
                return;
            if (!GmailHasSavedSignIn())
            {
                MessageBoxW(self->Hwnd(), L"This PC has no saved Gmail sign-in.", L"Gmail", MB_OK | MB_ICONINFORMATION);
                return;
            }
            if (MessageBoxW(self->Hwnd(),
                    L"Forget this PC's saved Gmail sign-in? You will be asked to sign in to Google again the next time you "
                    L"create Gmail drafts. (Your Google account is not changed.)",
                    L"Gmail", MB_YESNO | MB_ICONQUESTION) == IDYES)
                GmailForgetSignIn();
        });
        const EmailWording shown = ResolveEmailWording(before.emailSubject, before.emailIntro, before.emailSignoff, before.emailSignature);
        auto tbSubject = textBox(shown.subject, 150);
        tbSubject.Header(box_value(L"Subject  ({supplier} and {date} are filled in for each email)"));
        auto tbIntro = textBox(shown.intro, 150);
        tbIntro.Header(box_value(L"Opening line  (the date and a colon follow it)"));
        auto tbSignoff = textBox(shown.signoff, 150);
        tbSignoff.Header(box_value(L"Sign-off"));
        auto tbSignature = textBox(L"", 600); // v0.24.0: optional, several lines
        tbSignature.Header(box_value(L"Signature  (name, company, phone - up to 8 lines; empty = none)"));
        tbSignature.AcceptsReturn(true);   // BEFORE the text is set: a single-line TextBox cuts the text at the first line break
        tbSignature.TextWrapping(TextWrapping::Wrap);
        tbSignature.MinHeight(96);
        tbSignature.Text(hstring{ NewlinesToCrlf(shown.signature) });

        auto emailPage = page();
        emailPage.Children().Append(label(L"How should \"Email All Suppliers\" open each email?", 4));
        emailPage.Children().Append(rbMode);
        emailPage.Children().Append(tbAccount);
        emailPage.Children().Append(forget);
        emailPage.Children().Append(label(L"Wording (used by all three methods). Leave a box blank to use the standard wording."));
        emailPage.Children().Append(tbSubject);
        Controls::StackPanel gap1; gap1.Height(6); emailPage.Children().Append(gap1);
        emailPage.Children().Append(tbIntro);
        Controls::StackPanel gap2; gap2.Height(6); emailPage.Children().Append(gap2);
        emailPage.Children().Append(tbSignoff);
        Controls::StackPanel gap3; gap3.Height(6); emailPage.Children().Append(gap3);
        emailPage.Children().Append(tbSignature);
        emailPage.Children().Append(note(L"Emails carry the sheet date (the date on the entries), not the day you send them."));

        // ---- Backups & price flags ----
        auto nbMinutes = numberBox(ClampBackupMinutes(before.backupMinutes), 1, 60);
        auto nbKeep = numberBox(ClampBackupKeep(before.backupKeep), 10, 500);
        const int sensIdx = ClampOutlierSensitivity(before.outlierSensitivity);
        auto rbSens = radios({ L"Relaxed - only flag prices that are far from the others",
                               L"Normal (recommended)",
                               L"Strict - flag smaller differences too" }, sensIdx);
        auto backupPage = page();
        backupPage.Children().Append(label(L"Backups", 4));
        // Labels are separate text blocks: a NumberBox header wraps at the width of the box (150), which squashed them.
        backupPage.Children().Append(label(L"Take a backup snapshot at most every (minutes, only if something changed)", 6));
        backupPage.Children().Append(nbMinutes);
        backupPage.Children().Append(label(L"Keep the most recent (snapshots; older ones are deleted)", 14));
        backupPage.Children().Append(nbKeep);
        backupPage.Children().Append(label(L"Price flagging (possible typo in a price)", 20));
        backupPage.Children().Append(rbSens);
        backupPage.Children().Append(note(L"A price is only checked once there are at least 4 other prices for that species on the sheet. "
                                          L"Changing this re-checks every entry on the current sheet straight away."));
        // v0.25.16: suppliers whose rows are reviewed at Finalize (they carry both real sales and handling fees).
        auto tbHolders = textBox(before.holderSuppliers, 600);
        backupPage.Children().Append(label(L"Handling fees (sales history)", 20));
        backupPage.Children().Append(label(L"Suppliers to review at Finalise (separate names with ;)", 6));
        backupPage.Children().Append(tbHolders);
        backupPage.Children().Append(note(L"At Finalise, every priced entry from these suppliers is listed so you can tick the ones that are handling fees. "
                                          L"Leave it empty to turn the review off."));
        // ---- Display & printing ----
        const int tp = ClampTextPercent(before.textPercent);
        auto rbText = radios({ L"Normal", L"Large (125%)", L"Extra large (150%)" }, tp == 125 ? 1 : (tp == 150 ? 2 : 0));
        const int ds = ClampDateStyle(before.dateStyle);
        auto rbDate = radios({ L"18 November 2026", L"18 Nov 2026", L"18/11/2026" }, ds);
        auto rbListDate = radios({ L"18 November 2026", L"18 Nov 2026", L"18/11/2026" }, ClampDateStyle(before.listDateStyle)); // v0.25.21
        Controls::ComboBox cbPrinter;
        cbPrinter.Header(box_value(L"Printer"));
        cbPrinter.Width(360);
        cbPrinter.Items().Append(box_value(L"Windows default printer"));
        const std::vector<std::wstring> printers = ListInstalledPrinters();
        int printerSel = 0;
        for (size_t i = 0; i < printers.size(); ++i)
        {
            cbPrinter.Items().Append(box_value(hstring{ printers[i] }));
            if (printers[i] == before.printer)
                printerSel = static_cast<int>(i) + 1;
        }
        cbPrinter.SelectedIndex(printerSel);
        Controls::ComboBox cbPaper;
        cbPaper.Header(box_value(L"Paper"));
        cbPaper.Width(200);
        for (const wchar_t* t : { L"Printer default", L"A4", L"A3" })
            cbPaper.Items().Append(box_value(hstring{ t }));
        cbPaper.SelectedIndex(ClampPrintPaper(before.printPaper));
        Controls::ComboBox cbOrient;
        cbOrient.Header(box_value(L"Orientation"));
        cbOrient.Width(200);
        for (const wchar_t* t : { L"Printer default", L"Portrait", L"Landscape" })
            cbOrient.Items().Append(box_value(hstring{ t }));
        cbOrient.SelectedIndex(ClampPrintOrientation(before.printOrientation));
        auto displayPage = page();
        displayPage.Children().Append(label(L"Text size in the lists", 4));
        displayPage.Children().Append(rbText);
        displayPage.Children().Append(note(L"Only the tables change size, as in the Win32 app. The tabs, buttons, entry form and status bar stay as they are."));
        displayPage.Children().Append(label(L"Date format in emails"));
        displayPage.Children().Append(rbDate);
        displayPage.Children().Append(label(L"Date format in the entries list"));
        displayPage.Children().Append(rbListDate);
        displayPage.Children().Append(label(L"Printing - where the Print dialog and Print Preview start", 20));
        displayPage.Children().Append(cbPrinter);
        Controls::StackPanel gap4; gap4.Height(8); displayPage.Children().Append(gap4);
        displayPage.Children().Append(cbPaper);
        Controls::StackPanel gap5; gap5.Height(8); displayPage.Children().Append(gap5);
        displayPage.Children().Append(cbOrient);
        displayPage.Children().Append(note(L"You can still change anything in the Print dialog. If the saved printer is no longer installed, the "
                                           L"Windows default printer is used. To make a PDF, choose \"Microsoft Print to PDF\" as the printer."));

        // ---- Data folder & about ----
        auto tbPath = textBox(autosave_shared::DataDir(), 500);
        tbPath.IsReadOnly(true);
        Controls::Button openFolder;
        openFolder.Content(box_value(L"Open folder"));
        openFolder.Margin(Thickness{ 0, 8, 0, 0 });
        openFolder.Click([self](Windows::Foundation::IInspectable const&, RoutedEventArgs const&) {
            ShellExecuteW(nullptr, L"open", autosave_shared::DataDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        });
        auto dataPage = page();
        // B4 (v0.25.0): same order as the StartupMode values (0 resume, 1 ask if from an earlier day, 2 blank).
        auto rbStartup = radios({ L"Always carry on with the last sheet",
                                  L"Carry on, but ask first if the sheet is from an earlier day",
                                  L"Always start with a blank sheet" }, ClampStartupMode(before.startupMode));
        dataPage.Children().Append(label(L"When the app starts", 4));
        dataPage.Children().Append(rbStartup);
        dataPage.Children().Append(note(L"Starting blank never loses anything: the last sheet is kept in the backups folder first "
                                        L"(File > Restore from Backup, \"previous-sheet\"). The Win32 app does not use this setting yet."));
        dataPage.Children().Append(label(L"Your data folder (entries, backups, names, settings)", 20));
        dataPage.Children().Append(tbPath);
        dataPage.Children().Append(openFolder);
        // v0.25.53: the central folder (v0.25.45) is on the Data & about page, the same page as in the Win32 app.
        auto tbCentral = textBox(before.centralDir, 260);
        dataPage.Children().Append(label(L"Central folder on the Linux Dell", 20));
        dataPage.Children().Append(label(L"Folder (for example \\\\server-name\\fbm); leave blank to switch the central copy off", 6));
        dataPage.Children().Append(tbCentral);
        dataPage.Children().Append(note(L"After a day is finalised and saved on this PC, a copy goes into the history folder there. "
                                        L"A different record for the same day is never replaced. The Supplier and Species lists are also kept in step with the other PC through its shared folder."));
        auto dbPanel = MakeDatabasePanel();   // v0.28.13 (step 5c): Forms/DatabaseSettings.cpp
        dataPage.Children().Append(dbPanel.panel);
        dataPage.Children().Append(label(L"Fish Balance Manager (WinUI) v" APP_VERSION, 24));
        dataPage.Children().Append(note(L"These settings are saved in settings.txt in the data folder and are shared with the Win32 app."));

        Controls::Pivot pivot;
        const std::pair<const wchar_t*, Controls::StackPanel> tabs[4] = {
            { L"Email", emailPage }, { L"Backups & flags", backupPage }, { L"Display & printing", displayPage }, { L"Data & about", dataPage } };
        for (const auto& t : tabs)
        {
            Controls::PivotItem pi;
            pi.Header(box_value(hstring{ t.first }));
            pi.Content(scroller(t.second));
            pivot.Items().Append(pi);
        }
        pivot.MinWidth(680);
        pivot.Resources().Insert(box_value(L"PivotHeaderItemFontSize"), box_value(16.0)); // default 24 pushed the last tabs off the edge

        Controls::ContentDialog dlg;
        dlg.XamlRoot(RootGrid().XamlRoot());
        dlg.Title(box_value(L"Settings"));
        dlg.Content(pivot);
        dlg.PrimaryButtonText(L"OK");
        dlg.CloseButtonText(L"Cancel");
        dlg.DefaultButton(Controls::ContentDialogButton::Primary);
        dlg.Resources().Insert(box_value(L"ContentDialogMaxWidth"), box_value(780.0)); // default 548 cut the text boxes off at the right
        // The default height cap (756) was clipping the bottom of the tab (the last note line was cut off).
        dlg.Resources().Insert(box_value(L"ContentDialogMaxHeight"), box_value((std::max)(500.0, RootGrid().ActualHeight() - 20.0)));
        const Controls::ContentDialogResult result = co_await dlg.ShowAsync();
        if (self->m_closed || result != Controls::ContentDialogResult::Primary)
            co_return;

        // ---- OK: read everything back, clamp, save, apply ----
        UserSettings now;
        const int mi = rbMode.SelectedIndex();
        now.emailMode = mi == 1 ? EmailMode::Eml : (mi == 2 ? EmailMode::Gmail : EmailMode::Mailto);
        now.gmailAccount = TrimW(ToStd(tbAccount.Text()));
        // A box left at the standard wording (or blank) is stored as blank, like the Win32 window does.
        const EmailWording def;
        auto keepIfCustom = [](const std::wstring& raw, const std::wstring& fallback) {
            const std::wstring cleaned = CleanWordingLine(raw, fallback);
            return cleaned == fallback ? std::wstring() : cleaned;
        };
        now.emailSubject = keepIfCustom(ToStd(tbSubject.Text()), def.subject);
        now.emailIntro = keepIfCustom(ToStd(tbIntro.Text()), def.intro);
        now.emailSignoff = keepIfCustom(ToStd(tbSignoff.Text()), def.signoff);
        // v0.24.0: several lines, stored on one line ("\n" for a line break); empty = no signature.
        now.emailSignature = EncodeMultiline(CleanMultiline(ToStd(tbSignature.Text()), 8, 150));
        auto intOf = [](Controls::NumberBox const& nb, int fallback) {
            const double v = nb.Value();
            return std::isnan(v) ? fallback : static_cast<int>(v + 0.5);
        };
        now.backupMinutes = ClampBackupMinutes(intOf(nbMinutes, before.backupMinutes));
        now.backupKeep = ClampBackupKeep(intOf(nbKeep, before.backupKeep));
        now.outlierSensitivity = ClampOutlierSensitivity(rbSens.SelectedIndex());
        now.holderSuppliers = CleanHolderSuppliersText(ToStd(tbHolders.Text()));
        now.centralDir = TrimW(ToStd(tbCentral.Text()));
        const int ti = rbText.SelectedIndex();
        now.textPercent = ti == 1 ? 125 : (ti == 2 ? 150 : 100);
        now.dateStyle = ClampDateStyle(rbDate.SelectedIndex());
        now.listDateStyle = ClampDateStyle(rbListDate.SelectedIndex());
        now.startupMode = ClampStartupMode(rbStartup.SelectedIndex());
        const int ps = cbPrinter.SelectedIndex();
        now.printer = (ps >= 1 && static_cast<size_t>(ps - 1) < printers.size()) ? printers[static_cast<size_t>(ps) - 1] : std::wstring();
        now.printPaper = ClampPrintPaper(cbPaper.SelectedIndex());
        now.printOrientation = ClampPrintOrientation(cbOrient.SelectedIndex());

        g_user = now;
        SaveUserSettings(autosave_shared::DataDir(), g_user);
        const std::string dbProblem = dbPanel.Save();
        self->ApplyListTextSize();
        if (now.textPercent != before.textPercent)
        {
            // Rebuild the lists so the rows pick up the new size.
            self->RefreshList();
            self->RefreshOverview();
            self->RefreshBooks();
            self->RefreshBreakdown();
            self->RefreshBySpecies();
        }

        if (now.listDateStyle != before.listDateStyle)
        {
            self->RefreshList();   // the Date column and the finalized banner use the new style
            self->ApplyLockState();
        }

        if (now.outlierSensitivity != before.outlierSensitivity)
        {
            g_outlierFence = OutlierFenceForSensitivity(now.outlierSensitivity);
            // Re-judge every entry on the sheet against the new fence, so the flags match straight away.
            std::vector<bool> flagsBefore;
            for (const Entry& e : self->m_entries)
                flagsBefore.push_back(e.priceFlagged);
            std::vector<std::wstring> done;
            for (size_t i = 0; i < self->m_entries.size(); ++i)
            {
                const std::wstring key = GroupKey(self->m_entries[i].product);
                if (std::find(done.begin(), done.end(), key) != done.end())
                    continue;
                done.push_back(key);
                ReevaluateOutlierFlagsForSpecies(self->m_entries, self->m_entries[i].product);
            }
            bool changed = false;
            for (size_t i = 0; i < self->m_entries.size() && i < flagsBefore.size(); ++i)
                if (self->m_entries[i].priceFlagged != flagsBefore[i])
                    changed = true;
            if (changed)
            {
                self->MarkDirty();
                self->RefreshList();
                self->Recalculate();
            }
        }
        if (dbProblem.empty())
            self->SetStatus(L"Settings saved.", false);
        else
            self->SetStatus(L"Settings saved, but not the database details: " + Utf8ToW(dbProblem) + L".", true);
    }
}
