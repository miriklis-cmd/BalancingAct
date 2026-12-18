// DatabaseSettings.cpp - step 5c (v0.28.13): the "Price-history database" block on the Settings > Data & about page, with the
// "Test database connection" button. Kept out of SettingsDialog.cpp so that file stays short.
//
// This file is NOT a project item: MainWindow.xaml.cpp #includes it just before Forms/SettingsDialog.cpp (the same "unity include"
// rule as the other Forms files). The rules live in src/data/DbConnectionFile.h (portable, unit-tested), the Windows password
// protection in src/data/DbSecretWin.h, the library loading in src/data/PgClientWin.h and the check itself in src/data/PgClient.h.
//
// The button only READS: it connects as the read-only user through the SSH tunnel, asks one question and disconnects.
// The password is never shown, logged or kept in this window after the test.

namespace winrt::FishBalanceWinUI::implementation
{
    // The folder holding the exe: libpq.dll must sit there.
    static std::wstring DbExeFolder()
    {
        wchar_t buf[MAX_PATH * 2] = {};
        const DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(sizeof(buf) / sizeof(buf[0])));
        std::wstring p(buf, n);
        const size_t slash = p.find_last_of(L"\\/");
        return slash == std::wstring::npos ? std::wstring() : p.substr(0, slash);
    }

    // libpq.dll (and the Kerberos / OpenSSL DLLs it pulls in) is loaded ONCE and stays loaded until the app closes. Unloading it after
    // each test and loading it again for the next one crashed the app inside krb5_64.dll on the second press (2026-12-18).
    static PgLibrary g_pgLibrary;
    static std::mutex g_pgLibraryMutex;

    // Runs the check off the screen thread (a slow or unreachable tunnel must not freeze the app), then shows the answer.
    static winrt::fire_and_forget RunDatabaseTest(Controls::Button btn, Controls::TextBlock result, std::string env, std::string port, std::string password)
    {
        btn.IsEnabled(false);
        result.Text(L"Testing the connection...");
        winrt::apartment_context ui;
        co_await winrt::resume_background();
        PgStatusReport rep;
        if (!DbPortIsValid(port))
            rep.problem = "The port must be a number from 1 to 65535.";
        else if (password.empty())
            rep.problem = "Type the database password first.";
        else
        {
            std::lock_guard<std::mutex> hold(g_pgLibraryMutex);
            if (!g_pgLibrary.Loaded() && !PgLoadLibrary(DbExeFolder(), g_pgLibrary))
                rep.problem = g_pgLibrary.problem;
            else
            {
                PgConnectionSettings s;
                s.port = port;
                s.dbname = "fbm_" + env;
                s.user = "fbm_read_" + env;
                s.password = password;
                rep = PgCheckConnection(g_pgLibrary.api, s, env);   // deliberately NOT unloaded afterwards
            }
        }
        if (!password.empty())
            SecureZeroMemory(&password[0], password.size());
        const std::string text = DbDescribeReport(rep, env);
        co_await ui;
        result.Text(hstring{ Utf8ToW(text) });
        btn.IsEnabled(true);
    }

    // What the panel remembers while the dialog is open. Each database (Test, Live) has its own password: switching the choice clears
    // the box, and what was typed for the other database is kept aside (not lost) until OK or Cancel.
    struct DatabasePanelState
    {
        std::string pending[2];     // typed, not yet saved: [0] test, [1] live
        int shown = 0;              // which database the box currently belongs to
        bool hasSaved[2] = { false, false };
    };

    struct DatabasePanel
    {
        Controls::StackPanel panel{ nullptr };
        Controls::RadioButtons env{ nullptr };
        Controls::TextBox port{ nullptr };
        Controls::PasswordBox password{ nullptr };
        std::shared_ptr<DatabasePanelState> state = std::make_shared<DatabasePanelState>();
        DbConnectionConfig saved;
        bool hadFile = false;

        // Called after OK. Returns "" when all is well, otherwise a plain sentence. Writes the file only when something changed.
        std::string Save()
        {
            DbConnectionConfig now = saved;
            now.env = env.SelectedIndex() == 1 ? "live" : "test";
            const std::string p = WToUtf8(TrimW(ToStd(port.Text())));
            if (!DbPortIsValid(p))
                return "the port must be a number from 1 to 65535";
            now.port = p;
            state->pending[state->shown] = WToUtf8(ToStd(password.Password()));
            bool passwordChanged = false;
            std::string failure;
            for (int i = 0; i < 2; ++i)
            {
                std::string& typed = state->pending[i];
                if (typed.empty())
                    continue;
                std::string hex;
                const bool ok = DbProtect(typed, hex);
                SecureZeroMemory(&typed[0], typed.size());
                typed.clear();
                if (!ok)
                {
                    failure = "Windows could not protect the password";
                    continue;
                }
                now.SetPasswordFor(i == 1 ? "live" : "test", hex);
                passwordChanged = true;
            }
            if (!failure.empty())
                return failure;
            const bool changed = passwordChanged || now.env != saved.env || now.port != saved.port;
            if (!changed || (!hadFile && !passwordChanged))
                return std::string();   // nothing new, or nothing worth a file yet
            std::string problem;
            if (!DbConfigSave(now, problem))
            {
                while (!problem.empty() && problem.back() == '.')
                    problem.pop_back();
                return problem;
            }
            saved = now;
            hadFile = true;
            return std::string();
        }
    };

    static DatabasePanel MakeDatabasePanel()
    {
        DatabasePanel d;
        std::string loadProblem;
        d.hadFile = DbConfigLoad(d.saved, loadProblem);
        d.state->shown = d.saved.env == "live" ? 1 : 0;
        d.state->hasSaved[0] = d.saved.HasPasswordFor("test");
        d.state->hasSaved[1] = d.saved.HasPasswordFor("live");

        auto text = [](const wchar_t* t, double top, bool subtle) {
            Controls::TextBlock b;
            b.Text(t);
            b.TextWrapping(TextWrapping::Wrap);
            b.Margin(Thickness{ 0, top, 0, 4 });
            if (subtle)
            {
                b.Opacity(0.7);
                b.FontSize(12);
            }
            return b;
        };

        d.panel = Controls::StackPanel();
        d.panel.Spacing(2);
        d.panel.Children().Append(text(L"Price-history database (read-only)", 20, false));
        d.panel.Children().Append(text(L"Used for price history on this PC. It needs the SSH tunnel to the Linux Dell to be open, and libpq.dll "
                                       L"(64-bit) next to the app. Each database has its own password, kept encrypted for this Windows login in "
                                       L"%LOCALAPPDATA%\\BalancingAct, not in the data folder.", 0, true));

        d.env = Controls::RadioButtons();
        d.env.Items().Append(box_value(L"Test database"));
        d.env.Items().Append(box_value(L"Live database"));
        d.env.SelectedIndex(d.state->shown);
        d.panel.Children().Append(d.env);

        d.panel.Children().Append(text(L"Port (the local end of the tunnel)", 8, false));
        d.port = Controls::TextBox();
        d.port.Text(hstring{ Utf8ToW(d.saved.port) });
        d.port.MaxLength(5);
        d.port.Width(120);
        d.port.HorizontalAlignment(HorizontalAlignment::Left);
        d.panel.Children().Append(d.port);

        d.panel.Children().Append(text(L"Password of the read-only database user", 8, false));
        d.password = Controls::PasswordBox();
        d.password.MaxLength(100);
        d.password.Width(300);
        d.password.HorizontalAlignment(HorizontalAlignment::Left);
        if (d.state->hasSaved[d.state->shown])
            d.password.PlaceholderText(L"(saved - leave blank to keep it)");
        d.panel.Children().Append(d.password);

        Controls::Button test;
        test.Content(box_value(L"Test database connection"));
        test.Margin(Thickness{ 0, 8, 0, 0 });
        Controls::TextBlock result = text(L"", 6, false);
        result.IsTextSelectionEnabled(true);
        if (!loadProblem.empty())
            result.Text(hstring{ Utf8ToW(loadProblem) });

        const std::string savedBlobs[2] = { d.saved.passwordTest, d.saved.passwordLive };
        const std::shared_ptr<DatabasePanelState> st = d.state;
        Controls::PasswordBox pwBox = d.password;
        Controls::TextBox portBox = d.port;

        // Switching Test <-> Live: the password box belongs to one database, so put aside what was typed and show the other's.
        // The radio buttons are taken from "sender" (not captured) so a control and its own handler do not keep each other alive.
        d.env.SelectionChanged([st, pwBox, result](Windows::Foundation::IInspectable const& sender, Controls::SelectionChangedEventArgs const&) {
            const int now = sender.as<Controls::RadioButtons>().SelectedIndex() == 1 ? 1 : 0;
            if (now == st->shown)
                return;
            st->pending[st->shown] = WToUtf8(ToStd(pwBox.Password()));
            st->shown = now;
            pwBox.Password(hstring{ Utf8ToW(st->pending[now]) });
            pwBox.PlaceholderText(st->hasSaved[now] ? L"(saved - leave blank to keep it)" : L"");
            result.Text(L"");
        });

        test.Click([result, portBox, pwBox, st, savedBlobs](Windows::Foundation::IInspectable const& sender, RoutedEventArgs const&) {
            const int which = st->shown;
            const std::string e = which == 1 ? "live" : "test";
            const std::string p = WToUtf8(TrimW(ToStd(portBox.Text())));
            std::string pw = WToUtf8(ToStd(pwBox.Password()));
            if (pw.empty() && !savedBlobs[which].empty() && !DbUnprotect(savedBlobs[which], pw))
            {
                result.Text(L"The saved password cannot be read on this Windows login. Type it again.");
                return;
            }
            RunDatabaseTest(sender.as<Controls::Button>(), result, e, p, pw);
            if (!pw.empty())
                SecureZeroMemory(&pw[0], pw.size());
        });
        d.panel.Children().Append(test);
        d.panel.Children().Append(result);
        return d;
    }
}
