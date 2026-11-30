// AutosaveRecovery.cpp - D6 (WinUI form split), step 2 (v0.25.9): putting a loaded sheet on screen (ApplyParsedFile,
// including the half-typed row), start-up recovery from autosave.fbd, the debounced autosave, the final autosave at
// exit, and collecting the window's state for saving (GatherSaveState). Moved out of MainWindow.xaml.cpp with NO
// behaviour change.
//
// This file is NOT a project item: MainWindow.xaml.cpp #includes it INSIDE its `namespace winrt::FishBalanceWinUI::
// implementation { ... }` block, at the spot where this code used to be, so every helper it used before is still
// visible to it exactly as before. It therefore has no namespace line and no #includes of its own.
// The members are declared in MainWindow.xaml.h as always.

    // Puts a parsed .fbd into the window. `path` becomes the open file (empty = unsaved sheet); `dirty` says whether
    // the sheet differs from what is on disk (true for work recovered from autosave).
    void MainWindow::ApplyParsedFile(const FbdLoadResult& f, const std::wstring& path, bool dirty, const std::wstring& statusNote)
    {
        ClearUndoDelete();
        m_emailedThisSheet = false;
        m_suppressDirty = true;
        EndEditMode();
        m_entries = f.entries;
        SetCurrentBook(f.draftBook, f.draftBookType); // the book new entries go into
        DebtorBox().Text(hstring{ f.debtor });
        CashBox().Text(hstring{ f.cash });
        m_baseDebtor = f.debtor;
        m_baseCash = f.cash;

        // The half-typed "Add Entry" form is saved in the file too - put it back.
        ClearForm();
        SupplierBox().Text(hstring{ f.draftSupplier });
        SpeciesBox().Text(hstring{ f.draftSpecies });
        KgsBox().Text(hstring{ f.draftKgs });
        PriceBox().Text(hstring{ f.draftPrice });
        NotesBox().Text(hstring{ f.draftNotes });
        if (!f.draftDate.empty())
            SetPickerDate(DateBox(), f.draftDate);
        FilterBox().Text(L"");
        if (OvFilterBox()) OvFilterBox().Text(L""); // the shared summary filter (B3) is cleared with the sheet; its handler syncs the other two
        m_suppressDirty = false;

        m_currentFile = path;
        m_finalizedDate = f.finalizedDate;
        m_allowMixedDates = false; // a different sheet - ask again if its dates get mixed
        m_dirty = dirty;
        ApplyLockState();

        RefreshNameLists();
        // v0.24.11: put the half-typed supplier / species back once more after the drop-down lists were rebuilt (a rebuild
        // can blank text that is not one of the listed names).
        if (!f.draftSupplier.empty())
            SupplierBox().Text(hstring{ f.draftSupplier });
        if (!f.draftSpecies.empty())
            SpeciesBox().Text(hstring{ f.draftSpecies });
        // v0.24.12: the saved text IS in the combo's Text, but an unfocused editable ComboBox shows its selected item, not
        // its Text (Jack: the boxes looked blank until he clicked in them). Select the matching list item now, and again
        // shortly after the window has drawn. Never over typed text, and a clear / new sheet (m_nameGen) cancels it.
        ShowDraftInCombo(SupplierBox(), f.draftSupplier);
        ShowDraftInCombo(SpeciesBox(), f.draftSpecies);
        if (!f.draftSupplier.empty() || !f.draftSpecies.empty())
        {
            const int gen = m_nameGen;
            const std::wstring wantSupplier = f.draftSupplier;
            const std::wstring wantSpecies = f.draftSpecies;
            auto weakSelf = get_weak();
            for (const int delayMs : { 300, 1500 })
            {
                auto timer = DispatcherQueue().CreateTimer();
                timer.Interval(std::chrono::milliseconds(delayMs));
                timer.IsRepeating(false);
                auto token = std::make_shared<winrt::event_token>();
                *token = timer.Tick([weakSelf, gen, wantSupplier, wantSpecies, timer, token](auto&&, auto&&) {
                    timer.Tick(*token);
                    auto self = weakSelf.get();
                    if (!self || self->m_closed || self->m_nameGen != gen)
                        return;
                    // Only while the box is still empty (not typed into since).
                    if (ShouldReapplyDraftToBox(ToStd(self->SupplierBox().Text()).empty(), self->SupplierBox().SelectedIndex(),
                                                TypedComboText(self->SupplierBox()), wantSupplier))
                        ShowDraftInCombo(self->SupplierBox(), wantSupplier);
                    if (ShouldReapplyDraftToBox(ToStd(self->SpeciesBox().Text()).empty(), self->SpeciesBox().SelectedIndex(),
                                                TypedComboText(self->SpeciesBox()), wantSpecies))
                        ShowDraftInCombo(self->SpeciesBox(), wantSpecies);
                });
                timer.Start();
            }
        }
        RefreshList();
        Recalculate();
        UpdateTitle();
        SetStatus(OpenedStatusMessage(statusNote, m_entries.size(),
                                      m_finalizedDate.empty() ? std::wstring() : DisplayDate(m_finalizedDate), f.skippedLines), false);
    }

    // ----------------------------------------------------------------------------------------------------------
    // Autosave / recovery / rolling backups in the SHARED data folder (C:\BalancingAct\data) - the same autosave.fbd
    // and backups\ folder the Win32 app uses, so work started in one app can be recovered by the other.
    // Only ONE running copy owns autosave.fbd (the first to start, see AutosaveShared.h); a second copy starts blank
    // and does not touch it.
    // ----------------------------------------------------------------------------------------------------------
    void MainWindow::RecoverFromAutosave()
    {
        const std::wstring dir = autosave_shared::DataDir();
        m_autosaveOwner = autosave_shared::TryAcquireOwnership(dir);
        if (!m_autosaveOwner)
        {
            m_autosaveReady = true; // ready, but not the owner: ScheduleAutosave / AutosaveNow do nothing
            MessageBoxW(Hwnd(),
                L"Another copy of Fish Balance Manager (this app or the Win32 one) is already open and is using the automatic "
                L"backup (autosave).\n\nThis window starts with a blank sheet and will NOT autosave or recover anything. "
                L"Save your work with File > Save As, or close the other copy first.",
                L"Another Copy Is Open", MB_OK | MB_ICONINFORMATION);
            return;
        }

        const std::wstring path = dir + L"\\autosave.fbd";
        const DWORD attrs = GetFileAttributesW(path.c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY))
        {
            LoadFbdFileResult res = LoadFbdFileContent(path);
            if (!res.ok)
            {
                // Keep the unreadable file for a manual rescue instead of letting the next autosave overwrite it.
                const std::wstring kept = dir + L"\\autosave_unreadable_" + std::to_wstring(GetTickCount64()) + L".fbd";
                MoveFileExW(path.c_str(), kept.c_str(), 0);
                MessageBoxW(Hwnd(),
                    (L"The last automatic backup (autosave.fbd) could not be read: " + res.errorMessage +
                     L"\n\nIt has been kept as " + kept + L" so nothing is lost. Starting with a blank sheet.").c_str(),
                    L"Autosave Could Not Be Loaded", MB_OK | MB_ICONWARNING);
            }
            else
            {
                const FbdLoadResult& f = res.parsed;
                const bool hasContent = SheetHasContent(f);
                // B4 (v0.25.0): Settings > Data and about > "When the app starts".
                StartupAction startupAction = DecideStartupAction(g_user.startupMode, hasContent, SheetIsFromEarlierDay(f.entries, TodayIso()));
                if (startupAction == StartupAction::Ask)
                {
                    const std::wstring newest = NewestEntryDate(f.entries);
                    const std::wstring question =
                        L"The sheet from your last session has entries dated " + DisplayDate(newest) + L" (" +
                        std::to_wstring(f.entries.size()) + (f.entries.size() == 1 ? L" entry" : L" entries") +
                        L"), which is an earlier day.\n\nYes = carry on with that sheet\nNo = start a new blank sheet (the old one is kept; "
                        L"File > Restore from Backup brings it back)";
                    startupAction = MessageBoxW(Hwnd(), question.c_str(), L"Start-up", MB_YESNO | MB_ICONQUESTION) == IDYES
                                        ? StartupAction::Resume : StartupAction::Blank;
                }
                if (hasContent && startupAction == StartupAction::Blank)
                {
                    // Keep the old sheet where Restore from Backup finds it before the next autosave overwrites autosave.fbd.
                    const std::wstring bdir = dir + L"\\backups";
                    CreateDirectoryW(bdir.c_str(), nullptr);
                    SYSTEMTIME st;
                    GetLocalTime(&st);
                    wchar_t name[96];
                    swprintf(name, 96, L"\\backup_%04d%02d%02d_%02d%02d%02d_%03d_previous-sheet.fbd", st.wYear, st.wMonth, st.wDay,
                             st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
                    if (CopyFileW(path.c_str(), (bdir + name).c_str(), TRUE))
                        SetStatus(L"Started a new blank sheet. The previous sheet is kept: File > Restore from Backup (previous-sheet).", false);
                    else
                    {
                        // Could not keep it: do NOT throw it away - resume it instead.
                        startupAction = StartupAction::Resume;
                    }
                }
                if (hasContent && startupAction != StartupAction::Blank)
                {
                    // Same identity rule as the Win32 app (F1): link the recovered sheet to a named file only when the
                    // autosave's own SOURCE_FILE agrees with settings.txt's LASTFILE; otherwise it is an unsaved sheet.
                    const std::wstring lastFile = autosave_shared::ReadSetting(dir, L"LASTFILE");
                    const bool dirtyAtExit = autosave_shared::ReadSetting(dir, L"DIRTY") == L"1";
                    const AutosaveRecoveryDecision d = DecideAutosaveRecovery(false, f.hasSourceFile, f.sourceFile, lastFile);
                    const bool linked = d.outcome == AutosaveRecoveryOutcome::MatchedNamedFile;
                    // Unsaved sheet, or a named file whose app was closed with unsaved changes: counts as unsaved.
                    const bool dirty = RecoveredSheetIsDirty(linked, dirtyAtExit);
                    ApplyParsedFile(f, linked ? d.resultingCurrentFile : std::wstring(), dirty,
                        RecoveredStatusNote(f.entries.size(), linked));
                }
            }
        }
        m_autosaveReady = true;
        ScheduleAutosave();
    }

    void MainWindow::ScheduleAutosave()
    {
        if (!m_autosaveReady || !m_autosaveOwner || m_closed)
            return;
        try
        {
            if (!m_autosaveTimer)
            {
                m_autosaveTimer = DispatcherQueue().CreateTimer();
                m_autosaveTimer.Interval(std::chrono::milliseconds(1500));
                m_autosaveTimer.IsRepeating(false);
                auto weak = get_weak();
                m_autosaveTimer.Tick([weak](auto&&, auto&&) {
                    if (auto self = weak.get())
                        if (!self->m_closed)
                            self->AutosaveNow();
                });
            }
            m_autosaveTimer.Stop(); // debounce: restart the countdown on every change
            m_autosaveTimer.Start();
        }
        catch (winrt::hresult_error const&) {}
    }

    // Writes autosave.fbd (with SOURCE_FILE= so the Win32 app can tell which file the sheet belongs to) and, every few
    // minutes when something changed, a snapshot into the shared backups\ folder (newest N kept, like the Win32 app (Settings: how often / how many)).
    void MainWindow::AutosaveNow()
    {
        if (!m_autosaveReady || !m_autosaveOwner || m_closed)
            return;
        try
        {
            // GatherSaveState also resets the "clean" Debtor/Cash baseline - an autosave is not a save, so put it back.
            const std::wstring keepD = m_baseDebtor, keepC = m_baseCash;
            FbdSaveState s = GatherSaveState(m_finalizedDate);
            m_baseDebtor = keepD;
            m_baseCash = keepC;
            s.includeSourceFile = true;
            s.sourceFile = m_currentFile;
            const std::string content = WToUtf8(BuildFbdText(s));

            const std::wstring dir = autosave_shared::DataDir();
            std::wstring err;
            if (WriteFileAtomicUtf8(dir + L"\\autosave.fbd", content, &err))
                m_autosaveFailWarned = false;
            else if (!m_autosaveFailWarned)
            {
                m_autosaveFailWarned = true;
                SetStatus(L"Warning: automatic backup (autosave.fbd) could not be saved: " + err + L" - use File > Save.", true);
            }

            const ULONGLONG now = GetTickCount64();
            if (m_lastBackupTick == 0 || now - m_lastBackupTick >= static_cast<ULONGLONG>(ClampBackupMinutes(g_user.backupMinutes)) * 60ULL * 1000ULL)
            {
                m_lastBackupTick = now;
                if (content != m_lastBackupContent)
                {
                    const std::wstring bdir = dir + L"\\backups";
                    CreateDirectoryW(bdir.c_str(), nullptr);
                    std::wstring label = L"unsaved";
                    if (!m_currentFile.empty())
                    {
                        const size_t slash = m_currentFile.find_last_of(L"\\/");
                        std::wstring n = (slash == std::wstring::npos) ? m_currentFile : m_currentFile.substr(slash + 1);
                        const size_t dot = n.find_last_of(L'.');
                        if (dot != std::wstring::npos)
                            n = n.substr(0, dot);
                        if (!n.empty())
                            label = n;
                    }
                    SYSTEMTIME st;
                    GetLocalTime(&st);
                    std::wstring bpath;
                    for (int counter = 0; counter < 1000; ++counter)
                    {
                        bpath = bdir + L"\\" + BuildBackupFileName(st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute,
                                                                 st.wSecond, st.wMilliseconds, label, counter);
                        if (GetFileAttributesW(bpath.c_str()) == INVALID_FILE_ATTRIBUTES)
                            break;
                    }
                    std::wstring ignored;
                    if (WriteFileAtomicUtf8(bpath, content, &ignored))
                    {
                        m_lastBackupContent = content;
                        // Prune: names start with a sortable timestamp, so oldest sort first. Keep the newest 50.
                        std::vector<std::wstring> names;
                        WIN32_FIND_DATAW fd{};
                        HANDLE h = FindFirstFileW((bdir + L"\\backup_*.fbd").c_str(), &fd);
                        if (h != INVALID_HANDLE_VALUE)
                        {
                            do
                            {
                                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                                    names.push_back(fd.cFileName);
                            } while (FindNextFileW(h, &fd));
                            FindClose(h);
                        }
                        const size_t keepN = static_cast<size_t>(ClampBackupKeep(g_user.backupKeep));
                        if (names.size() > keepN)
                        {
                            std::sort(names.begin(), names.end());
                            for (size_t i = 0; i < names.size() - keepN; ++i)
                                _wremove((bdir + L"\\" + names[i]).c_str());
                        }
                    }
                    else
                        m_lastBackupTick = 0; // retry at the next autosave
                }
            }
        }
        catch (winrt::hresult_error const&) {}
    }

    // Last autosave on the way out, plus LASTFILE / DIRTY in settings.txt so the next start (either app) knows whether
    // the recovered sheet has unsaved changes. Called once, when the exit is going ahead and the controls still exist.
    void MainWindow::ShutdownAutosave()
    {
        if (m_shutdownDone)
            return;
        m_shutdownDone = true;
        if (!m_autosaveReady || !m_autosaveOwner)
            return;
        AutosaveNow();
        const std::wstring dir = autosave_shared::DataDir();
        autosave_shared::WriteSetting(dir, L"LASTFILE", m_currentFile);
        autosave_shared::WriteSetting(dir, L"DIRTY", m_dirty ? L"1" : L"0");
    }

    // Everything a save writes, gathered from the window (mirrors main.cpp's BuildFbdSaveContent).
    FbdSaveState MainWindow::GatherSaveState(const std::wstring& finalizedDate)
    {
        FbdSaveState s;
        s.debtor = ToStd(DebtorBox().Text());
        s.cash = ToStd(CashBox().Text());
        m_baseDebtor = s.debtor; // what is about to be written is the new clean baseline
        m_baseCash = s.cash;
        s.finalizedDate = finalizedDate;
        s.draftSupplier = TypedComboText(SupplierBox());
        s.draftSpecies = TypedComboText(SpeciesBox());
        s.draftKgs = ToStd(KgsBox().Text());
        s.draftPrice = ToStd(PriceBox().Text());
        s.draftNotes = ToStd(NotesBox().Text());
        s.hasDraftDate = true;
        s.draftDate = DateFromPicker(DateBox());
        s.entries = m_entries;
        s.draftBook = m_currentBook;
        s.draftBookType = m_currentBookType;
        return s;
    }
