// ManageNamesDialog.cpp - D6 (WinUI form split), step 5 (v0.25.36): Tools > Manage Supplier / Species Names, moved out of
// MainWindow.xaml.cpp with NO behaviour change (the code is byte for byte the same; only its file changed).
//
// This file is NOT a project item that is compiled on its own: MainWindow.xaml.cpp #includes it at the very end (the same
// "unity include" rule as SettingsDialog.cpp), after every helper it uses (ToStd, g_user, EnsureNamesSeeded, ...) is declared.
// ShowManageNames is a member of MainWindow; its declaration is in MainWindow.xaml.h.

namespace winrt::FishBalanceWinUI::implementation
{
    // Tools > Manage Supplier / Species Names: the same design as the Win32 popup (ManageNamesWindow.cpp, v0.14.x).
    // Click a name to view or edit it; tick boxes only to merge. Names, aliases and dates live in names.txt in the shared
    // data folder (the same file the Win32 app uses); entries on the open sheet are changed too. One level of Undo.
    // A ContentDialog cannot open another ContentDialog, so the merge options are an inline panel, not a pop-up.
    winrt::fire_and_forget MainWindow::ShowManageNames()
    {
        auto strong = get_strong();
        EnsureNamesSeeded();

        struct Row
        {
            std::wstring name;
            int entries = 0;
            std::wstring email;
            std::wstring aliases;
            bool inMaster = false;
            bool recent = false;
            bool ticked = false;
            bool isMixed = false; // v0.25.43: species only - a mixed lot (mixedlots.txt, see Forms/MixedLots.cpp)
        };
        struct UndoSnap
        {
            bool valid = false;
            std::vector<Entry> entries;
            NameMasterData master;
            MixedLotData mixed; // v0.25.43
            std::map<std::wstring, std::wstring> emails;
            bool dirty = false;
        };
        struct State
        {
            bool isSupplier = true;
            bool populating = false;
            bool settingText = false;
            std::vector<Row> rows;
            std::vector<Controls::CheckBox> checks;
            std::vector<std::wstring> dupGroup;
            std::vector<std::wstring> mergeNames;
            std::vector<Controls::RadioButton> keepRadios;
            UndoSnap undo;

            Controls::TextBox findBox{ nullptr };          // v0.26.0: Find box (jumps to the first match, Enter = next)
            Controls::TextBlock findInfo{ nullptr };
            std::function<void(bool)> doFind;
            Controls::StackPanel header{ nullptr };
            Controls::ListView list{ nullptr };
            Controls::TextBlock dupLabel{ nullptr };
            Controls::Button dupBtn{ nullptr };
            Controls::StackPanel dupPanel{ nullptr };
            Controls::TextBlock tickLabel{ nullptr };
            Controls::Button mergeBtn{ nullptr };
            Controls::StackPanel mergePanel{ nullptr };
            Controls::TextBlock mergeInfo{ nullptr };
            Controls::StackPanel mergeRadios{ nullptr };
            Controls::CheckBox mergeSame{ nullptr };
            Controls::Button mergeOk{ nullptr };
            Controls::Button mergeCancel{ nullptr };
            Controls::TextBox nameBox{ nullptr };
            Controls::Button renameBtn{ nullptr };
            Controls::Button listBtn{ nullptr };
            Controls::StackPanel mixedPanel{ nullptr };   // v0.25.43: "Lot type:" row (species only)
            Controls::TextBlock mixedInfo{ nullptr };
            Controls::Button mixedBtn{ nullptr };
            Controls::StackPanel emailPanel{ nullptr };
            Controls::TextBox emailBox{ nullptr };
            Controls::CheckBox dontEmail{ nullptr };      // v0.27.0: "Don't email" (kept with the address in the supplier's email field)
            Controls::Button saveEmail{ nullptr };
            Controls::ComboBox aliasBox{ nullptr };
            Controls::Button aliasAdd{ nullptr };
            Controls::Button aliasRem{ nullptr };
            Controls::TextBlock status{ nullptr };
            Controls::Button undoBtn{ nullptr };

            std::function<void()> buildRows;
            std::function<void(const std::wstring&)> populate;
            std::function<void()> refresh;
            std::function<void()> updateRename;
            std::function<void()> takeSnapshot;
            std::function<void(const std::vector<std::wstring>&, const std::wstring&, bool, bool)> executeMerge;
            std::function<void()> beginMerge;
            std::function<void()> doMerge;
            std::function<void()> doTickDuplicates;
            std::function<void()> doRename;
            std::function<void()> doSaveEmail;
            std::function<void()> doToggleMixed;
            std::function<void()> doListBtn;
            std::function<void()> doAddAlias;
            std::function<void()> doRemoveAlias;
            std::function<void()> doUndo;
            std::function<void(const std::wstring&)> setStatus;
        };
        auto st = std::make_shared<State>();

        // Column widths (pixels), shared by the header and the rows. The email column is collapsed for species.
        const double kWCheck = 34, kWName = 200, kWEntries = 62, kWEmail = 300, kWAlias = 170, kWNote = 130;

        auto makeCell = [](const std::wstring& text, double width, bool bold) {
            Controls::TextBlock tb;
            tb.Text(hstring{ text });
            tb.Width(width);
            tb.TextTrimming(TextTrimming::CharacterEllipsis);
            tb.VerticalAlignment(VerticalAlignment::Center);
            tb.Margin(ThicknessHelper::FromLengths(0, 0, 8, 0));
            if (bold)
                tb.FontWeight(Windows::UI::Text::FontWeights::SemiBold());
            return tb;
        };

        // ---- controls -----------------------------------------------------------------------------------------
        Controls::RadioButton rbSupplier;
        rbSupplier.Content(box_value(L"Suppliers"));
        rbSupplier.GroupName(L"ManageNamesKind");
        rbSupplier.IsChecked(true);
        Controls::RadioButton rbSpecies;
        rbSpecies.Content(box_value(L"Species"));
        rbSpecies.GroupName(L"ManageNamesKind");
        Controls::StackPanel kind;
        kind.Orientation(Controls::Orientation::Horizontal);
        kind.Spacing(16);
        kind.Children().Append(rbSupplier);
        kind.Children().Append(rbSpecies);
        // v0.26.0: typing jumps to the first name containing the text (name or "also known as"); Enter goes to the next match.
        st->findBox = Controls::TextBox();
        st->findBox.PlaceholderText(L"Find a name...");
        st->findBox.Width(220);
        st->findBox.MaxLength(255);
        st->findInfo = Controls::TextBlock();
        st->findInfo.Opacity(0.8);
        st->findInfo.VerticalAlignment(VerticalAlignment::Center);
        kind.Children().Append(st->findBox);
        kind.Children().Append(st->findInfo);

        st->dupLabel = Controls::TextBlock();
        st->dupLabel.TextWrapping(TextWrapping::Wrap);
        st->dupLabel.VerticalAlignment(VerticalAlignment::Center);
        st->dupBtn = Controls::Button();
        st->dupBtn.Content(box_value(L"Tick these"));
        st->dupPanel = Controls::StackPanel();
        st->dupPanel.Orientation(Controls::Orientation::Horizontal);
        st->dupPanel.Spacing(12);
        st->dupPanel.Children().Append(st->dupLabel);
        st->dupPanel.Children().Append(st->dupBtn);

        Controls::TextBlock hint;
        hint.Text(L"Click a name to view or edit it. Tick boxes only when you want to merge names.");
        hint.Opacity(0.8);

        st->header = Controls::StackPanel();
        st->header.Orientation(Controls::Orientation::Horizontal);
        st->header.Margin(ThicknessHelper::FromLengths(12, 0, 0, 0));
        st->list = Controls::ListView();
        st->list.SelectionMode(Controls::ListViewSelectionMode::Single);
        // Small laptop screens: shrink the list so the merge panel and the rows below it are reachable.
        // As tall as the window allows (it was a fixed 220 = about 3 rows); rows are also made more compact below.
        st->list.Height((std::max)(200.0, RootGrid().ActualHeight() - 600.0));
        st->list.Resources().Insert(box_value(L"ListViewItemMinHeight"), box_value(34.0));
        st->list.BorderThickness(ThicknessHelper::FromUniformLength(1));
        st->list.BorderBrush(Media::SolidColorBrush{ Microsoft::UI::ColorHelper::FromArgb(255, 0xE3, 0xE8, 0xEF) });

        st->tickLabel = Controls::TextBlock();
        st->tickLabel.VerticalAlignment(VerticalAlignment::Center);
        st->mergeBtn = Controls::Button();
        st->mergeBtn.Content(box_value(L"Merge ticked..."));
        Controls::StackPanel tickRow;
        tickRow.Orientation(Controls::Orientation::Horizontal);
        tickRow.Spacing(16);
        tickRow.Children().Append(st->tickLabel);
        tickRow.Children().Append(st->mergeBtn);

        // Inline merge options (hidden until Merge ticked is pressed).
        st->mergeInfo = Controls::TextBlock();
        st->mergeInfo.TextWrapping(TextWrapping::Wrap);
        st->mergeRadios = Controls::StackPanel();
        st->mergeSame = Controls::CheckBox();
        st->mergeSame.Content(box_value(L"They are the same thing spelled differently: also remove the other names from the list "
                                        L"and correct them automatically from now on"));
        st->mergeOk = Controls::Button();
        st->mergeOk.Content(box_value(L"Merge"));
        st->mergeOk.Style(Application::Current().Resources().Lookup(box_value(L"AccentButtonStyle")).as<Style>());
        st->mergeCancel = Controls::Button();
        st->mergeCancel.Content(box_value(L"Cancel"));
        Controls::StackPanel mergeBtns;
        mergeBtns.Orientation(Controls::Orientation::Horizontal);
        mergeBtns.Spacing(8);
        mergeBtns.Children().Append(st->mergeOk);
        mergeBtns.Children().Append(st->mergeCancel);
        st->mergePanel = Controls::StackPanel();
        st->mergePanel.Spacing(6);
        st->mergePanel.Padding(ThicknessHelper::FromUniformLength(10));
        st->mergePanel.BorderThickness(ThicknessHelper::FromUniformLength(1));
        st->mergePanel.BorderBrush(Media::SolidColorBrush{ Microsoft::UI::ColorHelper::FromArgb(255, 0x9A, 0xB4, 0xD8) });
        st->mergePanel.Visibility(Visibility::Collapsed);
        st->mergePanel.Children().Append(st->mergeInfo);
        st->mergePanel.Children().Append(st->mergeRadios);
        st->mergePanel.Children().Append(st->mergeSame);
        st->mergePanel.Children().Append(mergeBtns);

        auto makeLabel = [](const wchar_t* text) {
            Controls::TextBlock t;
            t.Text(text);
            t.Width(110);
            t.VerticalAlignment(VerticalAlignment::Center);
            return t;
        };

        st->nameBox = Controls::TextBox();
        st->nameBox.MaxLength(static_cast<int32_t>(kMaxSupplierSpeciesLength));
        st->nameBox.Width(330);
        st->renameBtn = Controls::Button();
        st->renameBtn.Content(box_value(L"Rename"));
        st->listBtn = Controls::Button();
        st->listBtn.Content(box_value(L"Remove from list"));
        Controls::StackPanel nameRow;
        nameRow.Orientation(Controls::Orientation::Horizontal);
        nameRow.Spacing(8);
        nameRow.Children().Append(makeLabel(L"Name:"));
        nameRow.Children().Append(st->nameBox);
        nameRow.Children().Append(st->renameBtn);
        nameRow.Children().Append(st->listBtn);

        // v0.25.43: Lot type row (species only): a mixed lot is kept out of names.txt, so out of the suggestions.
        st->mixedInfo = Controls::TextBlock();
        st->mixedInfo.VerticalAlignment(VerticalAlignment::Center);
        st->mixedInfo.Width(330);
        st->mixedInfo.TextWrapping(TextWrapping::Wrap);
        st->mixedBtn = Controls::Button();
        st->mixedBtn.Content(box_value(L"Make mixed lot"));
        st->mixedPanel = Controls::StackPanel();
        st->mixedPanel.Orientation(Controls::Orientation::Horizontal);
        st->mixedPanel.Spacing(8);
        st->mixedPanel.Children().Append(makeLabel(L"Lot type:"));
        st->mixedPanel.Children().Append(st->mixedInfo);
        st->mixedPanel.Children().Append(st->mixedBtn);

        st->emailBox = Controls::TextBox();
        st->emailBox.MaxLength(static_cast<int32_t>(kMaxEmailFieldLength));
        st->emailBox.Width(460);                      // v0.27.11: wide, and wraps onto more lines, so a list of several addresses can be read
        st->emailBox.TextWrapping(TextWrapping::Wrap);
        st->emailBox.MaxHeight(96);
        st->emailBox.PlaceholderText(L"one or more addresses, separated by commas");
        st->dontEmail = Controls::CheckBox();
        st->dontEmail.Content(box_value(L"Don't email"));
        st->saveEmail = Controls::Button();
        st->saveEmail.Content(box_value(L"Save Email"));
        st->emailPanel = Controls::StackPanel();
        st->emailPanel.Orientation(Controls::Orientation::Horizontal);
        st->emailPanel.Spacing(8);
        st->emailPanel.Children().Append(makeLabel(L"Email:"));
        st->emailPanel.Children().Append(st->emailBox);
        st->emailPanel.Children().Append(st->dontEmail);
        st->emailPanel.Children().Append(st->saveEmail);
        st->dontEmail.VerticalAlignment(VerticalAlignment::Top);   // v0.27.11: stay at the top when the box grows taller
        st->saveEmail.VerticalAlignment(VerticalAlignment::Top);

        st->aliasBox = Controls::ComboBox();
        st->aliasBox.IsEditable(true);
        st->aliasBox.Width(330);
        st->aliasAdd = Controls::Button();
        st->aliasAdd.Content(box_value(L"Add alias"));
        st->aliasRem = Controls::Button();
        st->aliasRem.Content(box_value(L"Remove alias"));
        Controls::StackPanel aliasRow;
        aliasRow.Orientation(Controls::Orientation::Horizontal);
        aliasRow.Spacing(8);
        aliasRow.Children().Append(makeLabel(L"Also known as:"));
        aliasRow.Children().Append(st->aliasBox);
        aliasRow.Children().Append(st->aliasAdd);
        aliasRow.Children().Append(st->aliasRem);

        st->status = Controls::TextBlock();
        st->status.TextWrapping(TextWrapping::Wrap);
        st->status.Opacity(0.85);
        st->undoBtn = Controls::Button();
        st->undoBtn.Content(box_value(L"Undo"));

        Controls::StackPanel panel;
        panel.Spacing(8);
        panel.MinWidth(700);
        panel.Children().Append(kind);
        panel.Children().Append(st->dupPanel);
        panel.Children().Append(hint);
        panel.Children().Append(st->header);
        panel.Children().Append(st->list);
        panel.Children().Append(tickRow);
        panel.Children().Append(st->mergePanel);
        panel.Children().Append(nameRow);
        panel.Children().Append(st->mixedPanel);
        panel.Children().Append(st->emailPanel);
        panel.Children().Append(aliasRow);
        panel.Children().Append(st->status);
        panel.Children().Append(st->undoBtn);

        // ---- helpers ------------------------------------------------------------------------------------------
        auto curList = [this, st]() -> NameList& { return st->isSupplier ? m_names.suppliers : m_names.species; };

        st->setStatus = [st](const std::wstring& text) { st->status.Text(hstring{ text }); };

        st->takeSnapshot = [this, st]() {
            ClearUndoDelete(); // a rename / merge rewrites the rows: an old Undo Delete would no longer fit
            st->undo.valid = true;
            st->undo.entries = m_entries;
            st->undo.master = m_names;
            st->undo.mixed = m_mixed;
            st->undo.emails = m_supplierEmails;
            st->undo.dirty = m_dirty;
        };

        // Rows = every name in the master list + any name on the open sheet that is not in the list yet.
        st->buildRows = [this, st]() {
            st->rows.clear();
            const NameList& list = st->isSupplier ? m_names.suppliers : m_names.species;
            std::map<std::wstring, int> counts;
            for (const Entry& e : m_entries)
                counts[st->isSupplier ? e.supplier : e.product]++;
            const std::wstring today = TodayIso();
            std::set<std::wstring> seen;
            auto addRow = [&](const std::wstring& name, bool inMaster) {
                Row r;
                r.name = name;
                auto c = counts.find(name);
                r.entries = (c == counts.end()) ? 0 : c->second;
                if (st->isSupplier)
                {
                    auto em = m_supplierEmails.find(name);
                    if (em != m_supplierEmails.end())
                        r.email = em->second;
                }
                r.inMaster = inMaster;
                r.isMixed = !st->isSupplier && MixedLotHas(m_mixed, name);
                if (inMaster)
                {
                    auto a = list.added.find(name);
                    r.recent = a != list.added.end() && NameAddedRecently(a->second, today, 7);
                }
                const std::vector<std::wstring> al = AliasesOf(list, name);
                for (size_t i = 0; i < al.size(); ++i)
                    r.aliases += (i ? L", " : L"") + al[i];
                st->rows.push_back(r);
            };
            for (const std::wstring& n : list.names)
                if (seen.insert(n).second)
                    addRow(n, true);
            // v0.25.43: mixed lots are not in names.txt but are listed (even with no entries on this sheet) so they can be
            // renamed, merged or made normal again.
            if (!st->isSupplier)
                for (const std::wstring& n : m_mixed.names)
                    if (seen.insert(n).second)
                        addRow(n, false);
            for (const auto& kv : counts)
                if (!kv.first.empty() && seen.insert(kv.first).second)
                    addRow(kv.first, false);
            std::sort(st->rows.begin(), st->rows.end(), [](const Row& a, const Row& b) {
                return std::make_pair(NameKey(a.name), a.name) < std::make_pair(NameKey(b.name), b.name);
            });
        };

        // Enables/disables and fills everything below and around the list from the selection and ticks.
        st->refresh = [this, st]() {
            const int32_t selRaw = st->list.SelectedIndex();
            const int sel = (selRaw >= 0 && static_cast<size_t>(selRaw) < st->rows.size()) ? static_cast<int>(selRaw) : -1;
            int ticked = 0;
            for (const Row& r : st->rows)
                if (r.ticked)
                    ++ticked;

            st->tickLabel.Text(hstring{ ticked == 0 ? std::wstring(L"Nothing ticked") : std::to_wstring(ticked) + L" ticked" });
            st->mergeBtn.Content(box_value(hstring{ ticked >= 2 ? L"Merge ticked (" + std::to_wstring(ticked) + L")..." : std::wstring(L"Merge ticked...") }));
            st->mergeBtn.IsEnabled(ticked >= 2);
            if (ticked < 2)
                st->mergePanel.Visibility(Visibility::Collapsed);

            st->settingText = true;
            st->nameBox.Text(hstring{ sel >= 0 ? st->rows[static_cast<size_t>(sel)].name : std::wstring() });
            {
                // v0.27.0: the addresses go in the box, "don't email" in the tick box
                const std::wstring stored = sel >= 0 ? st->rows[static_cast<size_t>(sel)].email : std::wstring();
                const EmailFieldParse pe = ParseEmailField(stored);
                st->emailBox.Text(hstring{ pe.ok ? JoinEmailAddresses(pe.field.addresses) : stored });
                st->dontEmail.IsChecked(pe.field.dontEmail);
            }
            st->settingText = false;
            st->nameBox.IsEnabled(sel >= 0);
            st->emailPanel.Visibility(st->isSupplier ? Visibility::Visible : Visibility::Collapsed);
            st->emailBox.IsEnabled(sel >= 0 && st->isSupplier);
            st->saveEmail.IsEnabled(sel >= 0 && st->isSupplier);
            st->dontEmail.IsEnabled(sel >= 0 && st->isSupplier);

            // v0.25.43: the Lot type row (species only)
            st->mixedPanel.Visibility(st->isSupplier ? Visibility::Collapsed : Visibility::Visible);
            if (!st->isSupplier)
            {
                if (sel < 0)
                {
                    st->mixedInfo.Text(L"");
                    st->mixedBtn.Content(box_value(L"Make mixed lot"));
                }
                else if (st->rows[static_cast<size_t>(sel)].isMixed)
                {
                    st->mixedInfo.Text(L"A mixed lot: kept out of the Species suggestions.");
                    st->mixedBtn.Content(box_value(L"Make normal species"));
                }
                else
                {
                    st->mixedInfo.Text(LooksLikeMixedLotName(st->rows[static_cast<size_t>(sel)].name)
                                           ? L"A normal species. This name looks like a mixed lot - is it?" : L"A normal species.");
                    st->mixedBtn.Content(box_value(L"Make mixed lot"));
                }
                st->mixedBtn.IsEnabled(sel >= 0);
            }

            if (sel < 0)
            {
                st->listBtn.Content(box_value(L"Remove from list"));
                st->listBtn.IsEnabled(false);
            }
            else if (!st->rows[static_cast<size_t>(sel)].inMaster)
            {
                st->listBtn.Content(box_value(L"Add to list"));
                st->listBtn.IsEnabled(true);
            }
            else
            {
                st->listBtn.Content(box_value(L"Remove from list"));
                st->listBtn.IsEnabled(st->rows[static_cast<size_t>(sel)].entries == 0); // a name this sheet uses can't just vanish
            }
            st->undoBtn.IsEnabled(st->undo.valid);

            // Aliases: the drop-down lists this name's aliases (pick one to remove it); type a new one to add it.
            st->aliasBox.Items().Clear();
            const bool aliasOk = sel >= 0 && st->rows[static_cast<size_t>(sel)].inMaster;
            bool hasAliases = false;
            if (aliasOk)
            {
                const NameList& list = st->isSupplier ? m_names.suppliers : m_names.species;
                for (const std::wstring& a : AliasesOf(list, st->rows[static_cast<size_t>(sel)].name))
                {
                    st->aliasBox.Items().Append(box_value(hstring{ a }));
                    hasAliases = true;
                }
            }
            st->aliasBox.Text(L"");
            st->aliasBox.IsEnabled(aliasOk);
            st->aliasAdd.IsEnabled(aliasOk);
            st->aliasRem.IsEnabled(aliasOk && hasAliases);
            st->updateRename();

            // Duplicates strip
            std::vector<std::wstring> names;
            for (const Row& r : st->rows)
                names.push_back(r.name);
            auto groups = FindDuplicateNameGroups(names);
            st->dupGroup = groups.empty() ? std::vector<std::wstring>() : groups[0];
            if (st->dupGroup.size() > 1)
            {
                std::wstring text = L"Possible duplicates:  ";
                for (size_t i = 0; i < st->dupGroup.size(); ++i)
                {
                    if (i)
                        text += L"  /  ";
                    text += st->dupGroup[i];
                }
                st->dupLabel.Text(hstring{ text });
                st->dupPanel.Visibility(Visibility::Visible);
            }
            else
            {
                st->dupPanel.Visibility(Visibility::Collapsed);
            }
        };

        st->updateRename = [st]() {
            const int32_t selRaw = st->list.SelectedIndex();
            bool can = false;
            if (selRaw >= 0 && static_cast<size_t>(selRaw) < st->rows.size())
            {
                const std::wstring typed = CollapseNameSpaces(ToStd(st->nameBox.Text()));
                can = !typed.empty() && typed != st->rows[static_cast<size_t>(selRaw)].name;
            }
            st->renameBtn.IsEnabled(can);
        };

        // Rebuilds the list. `selectName` (if still present) stays selected so the boxes below keep showing it.
        st->populate = [this, st, kWCheck, kWName, kWEntries, kWEmail, kWAlias, kWNote, makeCell](const std::wstring& selectName) {
            st->populating = true;
            st->list.Items().Clear();
            st->checks.clear();
            st->mergePanel.Visibility(Visibility::Collapsed);
            st->buildRows();

            const double emailW = st->isSupplier ? kWEmail : 0.0;
            st->header.Children().Clear();
            st->header.Children().Append(makeCell(L"", kWCheck, true));
            st->header.Children().Append(makeCell(L"Name", kWName, true));
            st->header.Children().Append(makeCell(L"Entries", kWEntries, true));
            if (st->isSupplier)
                st->header.Children().Append(makeCell(L"Email", emailW, true));
            st->header.Children().Append(makeCell(L"Also known as", kWAlias, true));
            st->header.Children().Append(makeCell(L"", kWNote, true));

            int selectIdx = -1;
            for (size_t i = 0; i < st->rows.size(); ++i)
            {
                const Row& r = st->rows[i];
                Controls::StackPanel line;
                line.Orientation(Controls::Orientation::Horizontal);

                Controls::CheckBox cb;
                cb.Width(kWCheck);
                cb.MinWidth(0);
                cb.MinHeight(24);
                cb.Checked([st, i](auto&&, auto&&) {
                    if (st->populating || i >= st->rows.size())
                        return;
                    st->rows[i].ticked = true;
                    st->mergePanel.Visibility(Visibility::Collapsed); // the choice list would be out of date
                    st->refresh();
                });
                cb.Unchecked([st, i](auto&&, auto&&) {
                    if (st->populating || i >= st->rows.size())
                        return;
                    st->rows[i].ticked = false;
                    st->mergePanel.Visibility(Visibility::Collapsed);
                    st->refresh();
                });
                st->checks.push_back(cb);
                line.Children().Append(cb);
                line.Children().Append(makeCell(r.name, kWName, false));
                line.Children().Append(makeCell(std::to_wstring(r.entries), kWEntries, false));
                if (st->isSupplier)
                {
                    // v0.27.11: hover shows the whole list when the column is too narrow
                    auto emailCell = makeCell(EmailColumnText(r.email), emailW, false);
                    if (!r.email.empty())
                        Controls::ToolTipService::SetToolTip(emailCell, box_value(hstring{ EmailColumnText(r.email) }));
                    line.Children().Append(emailCell);
                }
                line.Children().Append(makeCell(r.aliases, kWAlias, false));
                std::wstring note = r.isMixed ? (r.inMaster ? L"mixed lot, in list" : L"mixed lot")
                                  : (!r.inMaster ? L"not in list" : (r.recent ? L"new" : L""));
                if (!st->isSupplier && !r.isMixed && LooksLikeMixedLotName(r.name))
                    note += (note.empty() ? L"mixed lot?" : L", mixed lot?");
                line.Children().Append(makeCell(note, kWNote, false));
                st->list.Items().Append(line);
                if (!selectName.empty() && r.name == selectName)
                    selectIdx = static_cast<int>(i);
            }
            st->list.SelectedIndex(selectIdx);
            if (selectIdx >= 0)
                st->list.ScrollIntoView(st->list.Items().GetAt(static_cast<uint32_t>(selectIdx)));
            st->populating = false;
            st->refresh();
        };

        // Folds `sources` into `target` on the open sheet, in the master list and (suppliers) in the email list.
        // alsoList false = fix the entries only: names stay in the list, no alias is recorded, emails are untouched.
        st->executeMerge = [this, st, curList](const std::vector<std::wstring>& sources, const std::wstring& target,
                                               bool isRename, bool alsoList) {
            st->takeSnapshot();

            // v0.25.43 (as Win32, v0.25.36): a rename of a mixed lot keeps it a mixed lot under the new name; a merge into a
            // mixed lot stays one; a merge into an ordinary species makes it ordinary. A mixed lot never goes in names.txt.
            bool mixedTarget = false;
            bool mixedChanged = false;
            if (!st->isSupplier)
            {
                bool anySourceMixed = false;
                for (const std::wstring& s : sources)
                    if (MixedLotHas(m_mixed, s))
                        anySourceMixed = true;
                mixedTarget = MixedLotHas(m_mixed, target) || (isRename && anySourceMixed);
                for (const std::wstring& s : sources)
                    if (s != target && MixedLotRemove(m_mixed, s))
                        mixedChanged = true;
                if (mixedTarget && MixedLotAdd(m_mixed, target, TodayIso()))
                    mixedChanged = true;
            }

            bool emailsChanged = false;
            if (st->isSupplier && alsoList)
            {
                std::wstring keptEmail;
                auto t = m_supplierEmails.find(target);
                if (t != m_supplierEmails.end())
                    keptEmail = t->second;
                for (const std::wstring& s : sources)
                {
                    if (s == target)
                        continue;
                    auto it = m_supplierEmails.find(s);
                    if (keptEmail.empty() && it != m_supplierEmails.end())
                        keptEmail = it->second;
                    if (it != m_supplierEmails.end())
                    {
                        m_supplierEmails.erase(it);
                        emailsChanged = true;
                    }
                }
                if (!keptEmail.empty())
                {
                    auto t2 = m_supplierEmails.find(target);
                    if (t2 == m_supplierEmails.end() || t2->second != keptEmail)
                    {
                        m_supplierEmails[target] = keptEmail;
                        emailsChanged = true;
                    }
                }
            }

            int changed = 0;
            for (Entry& e : m_entries)
            {
                std::wstring& field = st->isSupplier ? e.supplier : e.product;
                if (field == target)
                    continue;
                for (const std::wstring& s : sources)
                {
                    if (field == s)
                    {
                        field = target;
                        ++changed;
                        break;
                    }
                }
            }

            if (mixedTarget)
            {
                // names.txt is left alone - a mixed lot is not a species-list name.
            }
            else if (alsoList)
                NameListMerge(curList(), sources, target, TodayIso());
            else
                NameListAdd(curList(), target, TodayIso()); // the kept name must be in the list (no-op if it is)
            const bool masterSaved = SaveNameMaster() && (!mixedChanged || SaveMixedLots());
            const bool emailsSaved = emailsChanged ? SaveSupplierEmails() : true;

            if (changed > 0)
            {
                MarkDirty();
                EndEditMode(); // a half-edited row could still carry an old spelling
                RefreshList();
                Recalculate();
            }
            RefreshNameLists();
            st->populate(target);

            const std::wstring entriesText = std::to_wstring(changed) + (changed == 1 ? L" entry" : L" entries");
            std::wstring status;
            if (!alsoList)
                status = L"Changed " + entriesText + L" to \"" + target + L"\". The other names are still in the list.";
            else if (isRename)
                status = L"Renamed \"" + sources[0] + L"\" to \"" + target + L"\". " + entriesText + L" updated.";
            else
                status = L"Merged " + std::to_wstring(sources.size()) + L" names into \"" + target + L"\". " + entriesText + L" updated.";
            st->setStatus(status);
            if (!masterSaved || !emailsSaved)
                MessageBoxW(Hwnd(),
                            L"The change was made, but names.txt could not be written. It will be lost when the "
                            L"app closes unless a later save succeeds. Check that neither file is open in another program.",
                            L"Save Failed", MB_OK | MB_ICONWARNING);
        };

        // Shows the inline merge options for the ticked names.
        st->beginMerge = [st]() {
            st->mergeNames.clear();
            std::vector<int> counts;
            int best = 0;
            int total = 0;
            std::vector<std::wstring> distinctEmails;
            std::wstring emailLines;
            bool listMerge = true;
            const Row* first = nullptr;
            for (const Row& r : st->rows)
            {
                if (!r.ticked)
                    continue;
                if (!first)
                    first = &r;
                st->mergeNames.push_back(r.name);
                counts.push_back(r.entries);
                total += r.entries;
                if (counts.back() > counts[static_cast<size_t>(best)])
                    best = static_cast<int>(counts.size()) - 1;
                if (r.inMaster && NameKey(r.name) != NameKey(first->name))
                    listMerge = false; // two genuinely different names in the list: probably a real name typed by mistake
                if (r.isMixed)
                    listMerge = false; // v0.25.43: a mixed lot is fixed on the sheet only - no alias, no list change
                if (st->isSupplier && !r.email.empty())
                {
                    if (std::find(distinctEmails.begin(), distinctEmails.end(), r.email) == distinctEmails.end())
                        distinctEmails.push_back(r.email);
                    emailLines += L"\n  " + r.name + L"  -  " + EmailColumnText(r.email);
                }
            }
            if (st->mergeNames.size() < 2)
                return;
            std::wstring info = L"Merge " + std::to_wstring(st->mergeNames.size()) +
                                L" names into one. Choose the name to keep; entries on this sheet using the other names are changed to it.";
            if (distinctEmails.size() > 1)
                info += L"\n\nThese suppliers have different email addresses:" + emailLines +
                        L"\n\nThe kept supplier's address is used (or the first one above, if it has none), when the "
                        L"box below is ticked. You can change it afterwards.";
            st->mergeInfo.Text(hstring{ info });
            st->mergeRadios.Children().Clear();
            st->keepRadios.clear();
            for (size_t i = 0; i < st->mergeNames.size(); ++i)
            {
                Controls::RadioButton rb;
                rb.GroupName(L"MergeKeepGroup");
                rb.Content(box_value(hstring{ st->mergeNames[i] + L"   (" + std::to_wstring(total - counts[i]) +
                                              (total - counts[i] == 1 ? L" entry" : L" entries") + L" would change)" }));
                rb.IsChecked(static_cast<int>(i) == best);
                st->mergeRadios.Children().Append(rb);
                st->keepRadios.push_back(rb);
            }
            st->mergeSame.IsChecked(listMerge);
            st->mergePanel.Visibility(Visibility::Visible);
        };

        st->doMerge = [st]() {
            if (st->mergeNames.size() < 2)
                return;
            size_t keep = 0;
            for (size_t i = 0; i < st->keepRadios.size(); ++i)
            {
                if (st->keepRadios[i].IsChecked().Value())
                {
                    keep = i;
                    break;
                }
            }
            const bool alsoList = st->mergeSame.IsChecked().Value();
            const std::vector<std::wstring> names = st->mergeNames;
            st->mergePanel.Visibility(Visibility::Collapsed);
            st->executeMerge(names, names[keep], false, alsoList);
        };

        // Find: nothing is hidden or rebuilt, so ticks chosen for a merge survive while finding the next name.
        st->doFind = [st](bool next) {
            const std::wstring typed(st->findBox.Text());
            std::vector<std::wstring> names, aliases;
            for (const Row& r : st->rows)
            {
                names.push_back(r.name);
                aliases.push_back(r.aliases);
            }
            const name_find::Hits hits = name_find::FindHits(names, aliases, typed);
            st->findInfo.Text(hstring{ name_find::InfoText(typed, hits) });
            const int target = name_find::PickTarget(hits, next, st->list.SelectedIndex());
            if (target < 0)
                return;
            st->list.SelectedIndex(target);
            st->list.ScrollIntoView(st->list.Items().GetAt(static_cast<uint32_t>(target)));
        };

        st->doTickDuplicates = [st]() {
            st->populating = true; // the Checked handlers must not each refresh the whole window
            for (size_t i = 0; i < st->rows.size() && i < st->checks.size(); ++i)
            {
                const bool want = std::find(st->dupGroup.begin(), st->dupGroup.end(), st->rows[i].name) != st->dupGroup.end();
                st->rows[i].ticked = want;
                st->checks[i].IsChecked(want);
            }
            st->populating = false;
            st->refresh();
        };

        st->doRename = [this, st]() {
            const int32_t selRaw = st->list.SelectedIndex();
            if (selRaw < 0 || static_cast<size_t>(selRaw) >= st->rows.size())
                return;
            const std::wstring oldName = st->rows[static_cast<size_t>(selRaw)].name;
            const int oldEntries = st->rows[static_cast<size_t>(selRaw)].entries;
            const std::wstring newName = CollapseNameSpaces(ToStd(st->nameBox.Text()));
            if (newName.empty() || newName == oldName)
                return;
            if (newName.find(L'|') != std::wstring::npos)
            {
                MessageBoxW(Hwnd(), L"Names can't contain the '|' character - it's used internally as a separator when saving.",
                            L"Invalid Name", MB_OK | MB_ICONWARNING);
                return;
            }
            // Typing a name that is already in the list (even just in different capitals) means "merge into that one".
            std::wstring existing;
            const std::wstring newKey = NameKey(newName);
            for (const Row& r : st->rows)
            {
                if (r.name != oldName && (r.name == newName || (!newKey.empty() && NameKey(r.name) == newKey)))
                {
                    existing = r.name;
                    break;
                }
            }
            if (!existing.empty())
            {
                const std::wstring msg = L"\"" + existing + L"\" is already in the list.\n\nMerge \"" + oldName + L"\" into \"" +
                                         existing + L"\"? " + std::to_wstring(oldEntries) + (oldEntries == 1 ? L" entry" : L" entries") +
                                         L" will change.";
                if (MessageBoxW(Hwnd(), msg.c_str(), L"Merge Names", MB_YESNO | MB_ICONQUESTION) != IDYES)
                    return;
                st->executeMerge({ oldName }, existing, false, !st->rows[static_cast<size_t>(selRaw)].isMixed); // entries only for a mixed lot
                return;
            }
            st->executeMerge({ oldName }, newName, true, true);
        };

        st->doSaveEmail = [this, st]() {
            const int32_t selRaw = st->list.SelectedIndex();
            if (!st->isSupplier || selRaw < 0 || static_cast<size_t>(selRaw) >= st->rows.size())
                return;
            const std::wstring supplier = st->rows[static_cast<size_t>(selRaw)].name;
            const std::wstring typed = TrimW(ToStd(st->emailBox.Text()));
            // v0.27.0: several addresses (commas or semicolons; the first is the To address, the rest are Cc) and a "Don't email" tick.
            if (typed.find(L'|') != std::wstring::npos || typed.find(L'!') != std::wstring::npos)
            {
                MessageBoxW(Hwnd(), L"Email addresses can't contain the '|' or '!' characters.", L"Invalid Email", MB_OK | MB_ICONWARNING);
                return;
            }
            const EmailFieldParse parsed = ParseEmailField(typed);
            if (!parsed.ok)
            {
                MessageBoxW(Hwnd(), (parsed.error + L"\n\nSeparate several addresses with commas or semicolons.").c_str(), L"Invalid Email",
                            MB_OK | MB_ICONWARNING);
                return;
            }
            const std::vector<EmailEndingWarning> oddEndings = FindUnusualEmailEndings(parsed.field.addresses); // v0.27.12: warn, never block
            if (!oddEndings.empty() &&
                MessageBoxW(Hwnd(), EmailEndingWarningText(oddEndings).c_str(), L"Check the Email Address", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
                return;
            EmailField toStore = parsed.field;
            toStore.dontEmail = st->dontEmail.IsChecked().Value();
            const std::wstring email = FormatEmailField(toStore); // "" = nothing to store; "!" = no address yet but never emailed
            if (email.empty())
                m_supplierEmails.erase(supplier);
            else
            {
                m_supplierEmails[supplier] = email;
                // the address is stored on the supplier's names.txt line, so the supplier must be in the list
                NameListAdd(m_names.suppliers, supplier, TodayIso());
            }
            const bool saved = SaveSupplierEmails();
            st->populate(supplier);
            st->setStatus(email.empty() ? L"Email cleared." : (toStore.dontEmail ? L"Saved - this supplier will not be emailed." : L"Email saved."));
            if (!saved)
                MessageBoxW(Hwnd(),
                            L"Could not save the email address to disk - the change is still in memory for this "
                            L"session, but will be lost when the app closes unless the save succeeds. Check that "
                            L"names.txt isn't open in another program and try again.",
                            L"Save Failed", MB_OK | MB_ICONWARNING);
        };

        // v0.25.43: Make mixed lot / Make normal species (species only), same rules as the Win32 window. Making a lot mixed takes
        // the name out of names.txt (its aliases go with it) - except "Mixed" itself, which stays so the alias "x" can point at it.
        st->doToggleMixed = [this, st]() {
            const int32_t selRaw = st->list.SelectedIndex();
            if (st->isSupplier || selRaw < 0 || static_cast<size_t>(selRaw) >= st->rows.size())
                return;
            const Row row = st->rows[static_cast<size_t>(selRaw)];
            std::wstring status;
            st->takeSnapshot();
            if (row.isMixed)
            {
                MixedLotRemove(m_mixed, row.name);
                NameListAdd(m_names.species, row.name, TodayIso());
                status = L"\"" + row.name + L"\" is now a normal species and is in the list.";
            }
            else
            {
                MixedLotAdd(m_mixed, row.name, TodayIso());
                status = L"\"" + row.name + L"\" is now a mixed lot.";
                if (NameKey(row.name) != NameKey(L"Mixed") && NameListHas(m_names.species, row.name))
                {
                    const std::vector<std::wstring> gone = AliasesOf(m_names.species, row.name);
                    NameListRemove(m_names.species, row.name);
                    status += L" It was taken out of the species list";
                    if (!gone.empty())
                        status += L" (" + std::to_wstring(gone.size()) + (gone.size() == 1 ? L" alias" : L" aliases") + L" went with it)";
                    status += L".";
                }
            }
            const bool saved = SaveMixedLots() && SaveNameMaster();
            RefreshNameLists(); // the Species drop-down and the unusual-price marks follow the flag
            RefreshList();
            Recalculate();
            st->populate(row.name);
            st->setStatus(status);
            if (!saved)
                MessageBoxW(Hwnd(), L"Could not save the names files. The change is in memory only until a later save succeeds.",
                            L"Save Failed", MB_OK | MB_ICONWARNING);
        };

        st->doListBtn = [this, st, curList]() {
            const int32_t selRaw = st->list.SelectedIndex();
            if (selRaw < 0 || static_cast<size_t>(selRaw) >= st->rows.size())
                return;
            const Row row = st->rows[static_cast<size_t>(selRaw)];
            std::wstring status;
            bool removed = false;
            if (!row.inMaster)
            {
                NameListAdd(curList(), row.name, TodayIso());
                status = L"\"" + row.name + L"\" added to the list.";
            }
            else if (row.entries == 0)
            {
                NameListRemove(curList(), row.name);
                if (st->isSupplier)
                    m_supplierEmails.erase(row.name); // the address lives on the list line, so it goes too
                status = L"\"" + row.name + L"\" removed from the list.";
                removed = true;
            }
            else
                return;
            const bool saved = SaveNameMaster();
            RefreshNameLists();
            st->populate(removed ? std::wstring() : row.name);
            st->setStatus(status);
            if (!saved)
                MessageBoxW(Hwnd(), L"Could not save names.txt. The change is in memory only until a later save succeeds.",
                            L"Save Failed", MB_OK | MB_ICONWARNING);
        };

        st->doAddAlias = [this, st, curList]() {
            const int32_t selRaw = st->list.SelectedIndex();
            if (selRaw < 0 || static_cast<size_t>(selRaw) >= st->rows.size() || !st->rows[static_cast<size_t>(selRaw)].inMaster)
                return;
            const std::wstring name = st->rows[static_cast<size_t>(selRaw)].name;
            const std::wstring typed = CollapseNameSpaces(ToStd(st->aliasBox.Text()));
            std::wstring movedFrom;
            std::wstring replacedSpelling; // same spelling ignoring capitals/spaces/punctuation: replaced, not added
            for (const auto& kv : curList().aliases)
            {
                if (NameKey(kv.first) != NameKey(typed))
                    continue;
                if (kv.second != name)
                    movedFrom = kv.second;
                else if (kv.first != typed)
                    replacedSpelling = kv.first;
            }
            const UndoSnap previous = st->undo;
            st->takeSnapshot();
            const AliasAddResult res = NameListAddAlias(curList(), typed, name);
            if (res != AliasAddResult::Added)
            {
                st->undo = previous; // nothing changed - keep whatever Undo was there before
                switch (res)
                {
                case AliasAddResult::Empty: st->setStatus(L"Type the other spelling first, then press Add alias."); break;
                case AliasAddResult::SameAsName: st->setStatus(L"\"" + typed + L"\" is already this name (capitals and spacing are matched automatically)."); break;
                case AliasAddResult::IsAName: st->setStatus(L"\"" + typed + L"\" is already a name in the list - tick both and use Merge instead."); break;
                default: st->setStatus(L"That name is not in the list."); break;
                }
                return;
            }
            const bool saved = SaveNameMaster();
            st->populate(name);
            st->setStatus(L"\"" + typed + L"\" will now be read as \"" + name + L"\"." +
                          (movedFrom.empty() ? std::wstring() : L" (It used to mean \"" + movedFrom + L"\".)") +
                          (replacedSpelling.empty() ? std::wstring() : L" It replaced \"" + replacedSpelling + L"\" - spellings that differ only in capitals, spaces or punctuation count as the same."));
            if (!saved)
                MessageBoxW(Hwnd(), L"Could not save names.txt. The change is in memory only until a later save succeeds.",
                            L"Save Failed", MB_OK | MB_ICONWARNING);
        };

        st->doRemoveAlias = [this, st, curList]() {
            const int32_t selRaw = st->list.SelectedIndex();
            if (selRaw < 0 || static_cast<size_t>(selRaw) >= st->rows.size() || !st->rows[static_cast<size_t>(selRaw)].inMaster)
                return;
            const Row row = st->rows[static_cast<size_t>(selRaw)];
            const std::vector<std::wstring> mine = AliasesOf(curList(), row.name);
            if (mine.empty())
                return;
            const std::wstring typed = CollapseNameSpaces(ToStd(st->aliasBox.Text()));
            std::wstring target;
            if (typed.empty())
            {
                if (mine.size() == 1)
                    target = mine[0];
                else
                {
                    st->setStatus(L"Pick which one to remove from the drop-down box (" + row.aliases + L").");
                    return;
                }
            }
            else
            {
                for (const std::wstring& a : mine)
                    if (NameKey(a) == NameKey(typed))
                        target = a;
                if (target.empty())
                {
                    st->setStatus(L"\"" + typed + L"\" is not one of this name's other spellings (" + row.aliases + L").");
                    return;
                }
            }
            st->takeSnapshot();
            NameListRemoveAlias(curList(), target);
            const bool saved = SaveNameMaster();
            st->populate(row.name);
            st->setStatus(L"\"" + target + L"\" is no longer read as \"" + row.name + L"\".");
            if (!saved)
                MessageBoxW(Hwnd(), L"Could not save names.txt. The change is in memory only until a later save succeeds.",
                            L"Save Failed", MB_OK | MB_ICONWARNING);
        };

        st->doUndo = [this, st]() {
            if (!st->undo.valid)
                return;
            EndEditMode();
            ClearUndoDelete();
            m_entries = st->undo.entries;
            m_names = st->undo.master;
            m_mixed = st->undo.mixed;
            m_supplierEmails = st->undo.emails;
            m_dirty = st->undo.dirty;
            st->undo.valid = false;
            const bool a = SaveNameMaster() && SaveMixedLots();
            const bool b = SaveSupplierEmails();
            UpdateTitle();
            RefreshNameLists();
            RefreshList();
            Recalculate();
            st->populate(std::wstring());
            st->setStatus(L"Undone.");
            if (!a || !b)
                MessageBoxW(Hwnd(), L"The change was undone on screen, but names.txt could not be written.",
                            L"Save Failed", MB_OK | MB_ICONWARNING);
        };

        // ---- wiring -------------------------------------------------------------------------------------------
        st->findBox.TextChanged([st](auto&&, auto&&) { st->doFind(false); });
        st->findBox.PreviewKeyDown([st](Windows::Foundation::IInspectable const&, Input::KeyRoutedEventArgs const& e) {
            if (e.Key() == Windows::System::VirtualKey::Enter)
            {
                st->doFind(true);
                e.Handled(true); // not the dialog's default (Close) button
            }
        });
        rbSupplier.Checked([st](auto&&, auto&&) {
            st->isSupplier = true;
            st->findBox.Text(L""); // a different list: start the Find box afresh
            st->populate(std::wstring());
            st->setStatus(L"");
        });
        rbSpecies.Checked([st](auto&&, auto&&) {
            st->isSupplier = false;
            st->findBox.Text(L"");
            st->populate(std::wstring());
            st->setStatus(L"");
        });
        st->list.SelectionChanged([st](auto&&, auto&&) {
            if (!st->populating)
                st->refresh();
        });
        st->nameBox.TextChanged([st](auto&&, auto&&) {
            if (!st->settingText)
                st->updateRename();
        });
        st->dupBtn.Click([st](auto&&, auto&&) { st->doTickDuplicates(); });
        st->mergeBtn.Click([st](auto&&, auto&&) { st->beginMerge(); });
        st->mergeOk.Click([st](auto&&, auto&&) { st->doMerge(); });
        st->mergeCancel.Click([st](auto&&, auto&&) { st->mergePanel.Visibility(Visibility::Collapsed); });
        st->renameBtn.Click([st](auto&&, auto&&) { st->doRename(); });
        st->listBtn.Click([st](auto&&, auto&&) { st->doListBtn(); });
        st->saveEmail.Click([st](auto&&, auto&&) { st->doSaveEmail(); });
        st->dontEmail.Click([st](auto&&, auto&&) { st->doSaveEmail(); }); // v0.27.0: the tick takes effect straight away
        st->mixedBtn.Click([st](auto&&, auto&&) { st->doToggleMixed(); });
        st->aliasAdd.Click([st](auto&&, auto&&) { st->doAddAlias(); });
        st->aliasRem.Click([st](auto&&, auto&&) { st->doRemoveAlias(); });
        st->undoBtn.Click([st](auto&&, auto&&) { st->doUndo(); });

        st->populate(std::wstring());

        Controls::ContentDialog dlg;
        dlg.Opened([st](auto&&, auto&&) { st->findBox.Focus(FocusState::Programmatic); }); // v0.26.0: just start typing a name
        dlg.XamlRoot(RootGrid().XamlRoot());
        dlg.Title(box_value(L"Manage Supplier / Species Names"));
        // Scrolls when the window is short (laptop): the merge options used to be cut off with no way to reach them.
        Controls::ScrollViewer panelScroll;
        panelScroll.VerticalScrollBarVisibility(Controls::ScrollBarVisibility::Auto);
        panelScroll.HorizontalScrollBarVisibility(Controls::ScrollBarVisibility::Disabled);
        panelScroll.MaxHeight((std::max)(260.0, RootGrid().ActualHeight() - 170.0));
        panelScroll.Content(panel);
        dlg.Content(panelScroll);
        dlg.CloseButtonText(L"Close");
        dlg.DefaultButton(Controls::ContentDialogButton::Close);
        dlg.Resources().Insert(box_value(L"ContentDialogMaxWidth"), box_value(1100.0)); // wide enough for the list columns
        // The dialog's own default height cap (756) was what forced a scroll bar on big monitors; follow the window instead.
        dlg.Resources().Insert(box_value(L"ContentDialogMaxHeight"), box_value((std::max)(500.0, RootGrid().ActualHeight() - 20.0)));
        co_await dlg.ShowAsync();
        // Break the State <-> lambda reference cycles.
        st->buildRows = nullptr;
        st->populate = nullptr;
        st->doFind = nullptr;
        st->refresh = nullptr;
        st->updateRename = nullptr;
        st->takeSnapshot = nullptr;
        st->executeMerge = nullptr;
        st->beginMerge = nullptr;
        st->doMerge = nullptr;
        st->doTickDuplicates = nullptr;
        st->doRename = nullptr;
        st->doSaveEmail = nullptr;
        st->doToggleMixed = nullptr;
        st->doListBtn = nullptr;
        st->doAddAlias = nullptr;
        st->doRemoveAlias = nullptr;
        st->doUndo = nullptr;
        st->setStatus = nullptr;
    }
}
