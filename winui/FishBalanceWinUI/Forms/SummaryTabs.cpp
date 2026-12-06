// SummaryTabs.cpp - D6 (WinUI form split), step 4 (v0.25.11): the three summary tabs - Total Overview, Breakdown (and its
// "Entries Behind This Row" drill-down), By Species - and the one Filter they share (B3). Moved out of MainWindow.xaml.cpp
// with NO behaviour change: SumFilter_TextChanged, RefreshOverview, RefreshBreakdown, BreakdownList_DoubleTapped,
// ShowDrillDown, RefreshBySpecies.
//
// This file is NOT a project item: MainWindow.xaml.cpp #includes it INSIDE its `namespace winrt::FishBalanceWinUI::
// implementation { ... }` block (same rule as AutosaveRecovery.cpp), so it has no namespace line and no #includes of its own.
// The decisions in here (what the filter text means, the grand-total label, which entries the screen was built from) live
// in FishBalanceCore.h with unit tests; this file only draws.

    // v0.25.12: Esc in any of the four Filter boxes (the entries list's and the three summary tabs') clears it. Clearing fires
    // the box's own TextChanged, so the lists refresh and the three summary boxes stay in step as for typing.
    void MainWindow::FilterBox_KeyDown(Windows::Foundation::IInspectable const& sender, Input::KeyRoutedEventArgs const& e)
    {
        if (e.Key() != Windows::System::VirtualKey::Escape)
            return;
        if (auto box = sender.try_as<Controls::TextBox>())
        {
            if (!box.Text().empty())
                box.Text(L"");
            e.Handled(true);
        }
    }

    // B3 (v0.25.0): the three summary tabs share one filter (same as the Win32 app since v0.19.0): typing in one box
    // copies the text to the other two and redraws the three reports. The entries list keeps its own filter.
    void MainWindow::SumFilter_TextChanged(Windows::Foundation::IInspectable const& sender,
                                           Controls::TextChangedEventArgs const&)
    {
        if (m_closed || m_syncingSumFilter)
            return;
        auto box = sender.try_as<Controls::TextBox>();
        if (!box)
            return;
        // WinUI raises TextChanged later (not inside Text()), so a flag cannot stop the echo from the boxes we copy into.
        // Instead: a box whose text already equals the shared filter has nothing new to say (this is what made the caret jump).
        if (!SummaryFilterBoxChanged(ToStd(box.Text()), m_summaryFilter))
            return;
        m_syncingSumFilter = true;
        m_summaryFilter = ToStd(box.Text());
        auto put = [&](Controls::TextBox const& other) {
            if (other && other != box && ToStd(other.Text()) != m_summaryFilter)
                other.Text(hstring{ m_summaryFilter });
        };
        put(OvFilterBox());
        put(BkFilterBox());
        put(SpFilterBox());
        m_syncingSumFilter = false;
        RefreshOverview(); // also redraws Breakdown and By Species
    }

    // Total Overview list: same aggregation as the Win32 app (ComputeGroupedTotals by supplier,
    // sorted, with a GRAND TOTAL row at the end). Uses the entries that pass the shared summary Filter (all of them when it is empty).
    void MainWindow::RefreshOverview()
    {
        if (m_closed || !OvList())
            return;
        OvList().Items().Clear();
        const GroupedTotalsResult totals = ComputeGroupedTotals(FilterEntries(m_entries, m_summaryFilter), true);
        for (const GroupedTotal& row : totals.rows)
        {
            const std::wstring cells[3] = { row.key, FormatKg(row.kgs), FormatMoney(row.amt) };
            OvList().Items().Append(MakeOverviewRow(cells, false));
        }
        const std::wstring grand[3] = { GrandTotalLabel(m_summaryFilter), FormatKg(totals.grandKgs), FormatMoney(totals.grandAmt) };
        OvList().Items().Append(MakeOverviewRow(grand, true));
        RefreshBreakdown();
        RefreshBySpecies();
    }

    // Breakdown tab: same BuildBreakdownData grouping the Win32 list, the print report and the CSV use.
    // m_bkRefs / m_bkItemRef remember what each row adds up, for the double-click drill-down.
    void MainWindow::RefreshBreakdown()
    {
        if (m_closed || !BreakdownList())
            return;
        BreakdownList().Items().Clear();
        m_bkRefs.clear();
        m_bkItemRef.clear();

        const std::vector<SupplierGroup> data = BuildBreakdownData(FilterEntries(m_entries, m_summaryFilter));
        const std::vector<BreakdownRowRef> refs = BuildBreakdownRowRefs(data);
        size_t next = 0; // refs are in exactly the order the rows are added below
        auto addRef = [&]() {
            m_bkItemRef.push_back(static_cast<int>(m_bkRefs.size()));
            m_bkRefs.push_back(refs.at(next++));
        };

        for (const SupplierGroup& sg : data)
        {
            const std::wstring head[4] = { sg.supplier, L"", L"", L"" };
            BreakdownList().Items().Append(MakeBreakdownRow(head, 0));
            m_bkItemRef.push_back(-1);
            for (const ProductGroup& pg : sg.products)
            {
                for (const PriceLine& pl : pg.prices)
                {
                    const std::wstring cells[4] = { pg.species, FormatMoney(pl.price), FormatKg(pl.kgs), FormatMoney(pl.amt) };
                    BreakdownList().Items().Append(MakeBreakdownRow(cells, 1));
                    addRef();
                }
                const std::wstring tot[4] = { pg.species + L" Total", L"", FormatKg(pg.totalKgs), FormatMoney(pg.totalAmt) };
                BreakdownList().Items().Append(MakeBreakdownRow(tot, 2));
                addRef();
            }
            const std::wstring stot[4] = { sg.supplier + L" Total", L"", FormatKg(sg.totalKgs), FormatMoney(sg.totalAmt) };
            BreakdownList().Items().Append(MakeBreakdownRow(stot, 3));
            addRef();
        }
    }

    void MainWindow::BreakdownList_DoubleTapped(Windows::Foundation::IInspectable const&,
                                                Input::DoubleTappedRoutedEventArgs const&)
    {
        if (m_closed)
            return;
        const int item = BreakdownList().SelectedIndex();
        if (item < 0 || static_cast<size_t>(item) >= m_bkItemRef.size() || m_bkItemRef[static_cast<size_t>(item)] < 0)
            return; // nothing selected, or a supplier heading
        ShowDrillDown(m_bkRefs.at(static_cast<size_t>(m_bkItemRef[static_cast<size_t>(item)])));
    }

    // Read-only list of the entries a Breakdown row adds up (same core ComputeDrillDown as the Win32
    // popup). Click a column header to sort (again to flip); Close / Esc closes it.
    winrt::fire_and_forget MainWindow::ShowDrillDown(BreakdownRowRef ref)
    {
        auto strong = get_strong();

        struct State
        {
            std::vector<Entry> entries; // snapshot: the dialog is modal, nothing edits the sheet meanwhile
            BreakdownRowRef ref;
            DrillSortKey key = DrillSortKey::Default;
            bool asc = true;
            Controls::ListView list{ nullptr };
            Controls::TextBlock total{ nullptr };
            std::vector<Controls::TextBlock> heads;
            std::function<void()> fill;
        };
        auto st = std::make_shared<State>();
        st->entries = FilterEntries(m_entries, m_summaryFilter); // the rows on screen were built from the filtered entries
        st->ref = ref;

        const wchar_t* const names[6] = { L"Supplier", L"Species", L"Date", L"Kgs", L"Price ($/kg)", L"Total ($)" };
        const DrillSortKey keys[6] = { DrillSortKey::Supplier, DrillSortKey::Species, DrillSortKey::Date,
                                       DrillSortKey::Kgs, DrillSortKey::Price, DrillSortKey::Total };
        const double widths[6] = { 2.0, 2.0, 1.6, 1.2, 1.4, 1.6 };

        auto makeRow = [&widths](const std::wstring (&cells)[6]) {
            Controls::Grid g;
            for (int i = 0; i < 6; ++i)
            {
                Controls::ColumnDefinition cd;
                cd.Width(GridLength{ widths[i], GridUnitType::Star });
                g.ColumnDefinitions().Append(cd);

                Controls::TextBlock tb;
                tb.Text(hstring{ cells[i] });
                tb.VerticalAlignment(VerticalAlignment::Center);
                tb.HorizontalAlignment(i >= 3 ? HorizontalAlignment::Right : HorizontalAlignment::Left);
                tb.TextTrimming(TextTrimming::CharacterEllipsis);

                Controls::Border cell;
                cell.Padding(ThicknessHelper::FromLengths(10, 0, 10, 0));
                cell.BorderThickness(ThicknessHelper::FromLengths(0, 0, i < 5 ? 1 : 0, 1));
                cell.BorderBrush(Media::SolidColorBrush{ Microsoft::UI::ColorHelper::FromArgb(255, 0xE3, 0xE8, 0xEF) });
                cell.Child(tb);
                Controls::Grid::SetColumn(cell, i);
                g.Children().Append(cell);
            }
            return g;
        };

        // Header: click a cell to sort by it.
        Controls::Grid head;
        head.Background(Media::SolidColorBrush{ Microsoft::UI::ColorHelper::FromArgb(255, 0xF0, 0xF3, 0xF8) });
        for (int i = 0; i < 6; ++i)
        {
            Controls::ColumnDefinition cd;
            cd.Width(GridLength{ widths[i], GridUnitType::Star });
            head.ColumnDefinitions().Append(cd);

            Controls::TextBlock tb;
            tb.Text(names[i]);
            tb.HorizontalAlignment(i >= 3 ? HorizontalAlignment::Right : HorizontalAlignment::Left);
            st->heads.push_back(tb);

            Controls::Border cell;
            cell.Background(Media::SolidColorBrush{ Microsoft::UI::Colors::Transparent() }); // so the whole cell takes the click
            cell.Padding(ThicknessHelper::FromLengths(10, 3, 10, 3));
            cell.BorderThickness(ThicknessHelper::FromLengths(0, 0, i < 5 ? 1 : 0, 1));
            cell.BorderBrush(Media::SolidColorBrush{ Microsoft::UI::ColorHelper::FromArgb(255, 0xE3, 0xE8, 0xEF) });
            cell.Child(tb);
            const DrillSortKey key = keys[i];
            cell.Tapped([st, key](auto&&, auto&&) {
                if (st->key == key)
                    st->asc = !st->asc;
                else
                {
                    st->key = key;
                    st->asc = true;
                }
                st->fill();
            });
            Controls::Grid::SetColumn(cell, i);
            head.Children().Append(cell);
        }

        st->list = Controls::ListView();
        st->list.SelectionMode(Controls::ListViewSelectionMode::None);
        st->list.BorderThickness(ThicknessHelper::FromUniformLength(1));
        st->list.BorderBrush(Media::SolidColorBrush{ Microsoft::UI::ColorHelper::FromArgb(255, 0xE3, 0xE8, 0xEF) });
        {
            st->list.ItemContainerStyle(Content().as<FrameworkElement>().Resources().Lookup(box_value(L"TightListItemStyle")).as<Style>());
        }
        st->total = Controls::TextBlock();
        st->total.FontWeight(Windows::UI::Text::FontWeights::SemiBold());
        st->total.TextWrapping(TextWrapping::Wrap);

        // The list is as tall as its rows (24 px each), up to what fits in the window, so short lists have no
        // empty gap and long ones scroll. 240 = title, header, total line, Close button and dialog padding.
        const double maxListHeight = (std::max)(150.0, RootGrid().ActualHeight() - 240.0);
        st->fill = [st, makeRow, names, keys, maxListHeight]() {
            DrillDownResult res = ComputeDrillDown(st->entries, st->ref);
            SortDrillDownIndices(st->entries, res.indices, st->key, st->asc);
            st->list.Items().Clear();
            for (size_t idx : res.indices)
            {
                const Entry& e = st->entries[idx];
                const std::wstring cells[6] = { e.supplier, e.product, e.date, FormatKg(e.kgs), FormatMoney(e.price),
                                                FormatMoney(e.Total()) };
                st->list.Items().Append(makeRow(cells));
            }
            st->list.Height((std::min)(maxListHeight, static_cast<double>(res.indices.size()) * 24.0 + 6.0));
            for (int i = 0; i < 6; ++i)
            {
                std::wstring t = names[i];
                if (st->key == keys[i])
                    t += st->asc ? L"  \u25B2" : L"  \u25BC";
                st->heads[static_cast<size_t>(i)].Text(hstring{ t });
            }
            // Same wording as the Win32 popup, so the figures can be compared with the Breakdown row by eye.
            st->total.Text(hstring{ L"Total:  " + std::to_wstring(res.indices.size()) +
                                    (res.indices.size() == 1 ? L" entry" : L" entries") + L"   |   " +
                                    FormatKg(res.kgs) + L" kg   |   " + FormatMoney(res.amt) });
        };
        st->fill();

        Controls::StackPanel panel;
        panel.Spacing(6);
        panel.MinWidth(760);
        panel.Children().Append(head);
        panel.Children().Append(st->list);
        panel.Children().Append(st->total);

        std::wstring title = ref.supplier;
        if (ref.kind != BreakdownRowKind::SupplierTotal)
            title += L" - " + ref.species;
        if (ref.kind == BreakdownRowKind::Price)
            title += L" at " + FormatMoney(ref.price) + L"/kg";

        Controls::ContentDialog dlg;
        dlg.XamlRoot(RootGrid().XamlRoot());
        dlg.Title(box_value(hstring{ title }));
        dlg.Content(panel);
        dlg.CloseButtonText(L"Close");
        dlg.DefaultButton(Controls::ContentDialogButton::Close);
        dlg.Resources().Insert(box_value(L"ContentDialogMaxWidth"), box_value(1000.0)); // default 548 is too narrow for six columns
        co_await dlg.ShowAsync();
        st->fill = nullptr; // break the State <-> lambda reference cycle
    }
    // By Species tab: same ComputeSpeciesStats as the Win32 list. Always uses ALL entries, not the filtered view.
    void MainWindow::RefreshBySpecies()
    {
        if (m_closed || !SpeciesList())
            return;
        SpeciesList().Items().Clear();
        const SpeciesStatsResult stats = ComputeSpeciesStats(FilterEntries(m_entries, m_summaryFilter));
        for (const SpeciesStat& row : stats.rows)
        {
            const std::wstring cells[7] = { row.species, FormatKg(row.kgs), FormatMoney(row.amt),
                                            FormatMoney(row.avgPrice), FormatMoney(row.wtdAvgPrice), FormatMoney(row.maxPrice), FormatMoney(row.minPrice) };
            SpeciesList().Items().Append(MakeSpeciesRow(cells, false));
        }
        const std::wstring grand[7] = { GrandTotalLabel(m_summaryFilter), FormatKg(stats.grandKgs), FormatMoney(stats.grandAmt), L"", L"", L"", L"" };
        SpeciesList().Items().Append(MakeSpeciesRow(grand, true));
    }
    namespace
    {
        // Same picker as the Win32 app's PickFileInFolderModern: the classic dialog ignores the start folder after its first
        // use, IFileOpenDialog::SetFolder always opens where it is told. 1 = picked, 0 = cancelled, -1 = unusable.
        int PickBackupFile(HWND owner, const std::wstring& folder, std::wstring& outPath)
        {
            const HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
            const bool uninit = SUCCEEDED(hrInit); // already initialised another way: just use it
            int result = -1;
            IFileOpenDialog* dlg = nullptr;
            if (SUCCEEDED(CoCreateInstance(__uuidof(FileOpenDialog), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))) && dlg)
            {
                COMDLG_FILTERSPEC filters[] = {
                    { L"Fish Balance Backups (*.fbd)", L"*.fbd" },
                    { L"All Files (*.*)", L"*.*" },
                };
                DWORD opts = 0;
                dlg->GetOptions(&opts);
                dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_FILEMUSTEXIST);
                dlg->SetFileTypes(2, filters);
                dlg->SetFileTypeIndex(1);
                dlg->SetDefaultExtension(L"fbd");
                IShellItem* folderItem = nullptr;
                if (SUCCEEDED(SHCreateItemFromParsingName(folder.c_str(), nullptr, IID_PPV_ARGS(&folderItem))) && folderItem)
                {
                    dlg->SetFolder(folderItem);
                    folderItem->Release();
                }
                const HRESULT hr = dlg->Show(owner);
                if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED))
                    result = 0;
                else if (SUCCEEDED(hr))
                {
                    IShellItem* item = nullptr;
                    if (SUCCEEDED(dlg->GetResult(&item)) && item)
                    {
                        PWSTR path = nullptr;
                        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path)
                        {
                            outPath = path;
                            CoTaskMemFree(path);
                            result = 1;
                        }
                        item->Release();
                    }
                }
                dlg->Release();
            }
            if (uninit)
                CoUninitialize();
            return result;
        }
    }
