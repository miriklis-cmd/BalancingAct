# src/ - layered source layout (introduced v0.10.0)

| Folder | Holds | May depend on |
|---|---|---|
| `core/` | Pure logic, no Windows calls: parsing, aggregation, formatting, business rules, control limits, the `.fbd` file format in both directions (`ParseFbdContent` / `BuildFbdText`, v0.10.12), the master Supplier/Species name lists (`NameMaster.h`, v0.13.0) | nothing |
| `data/` | Anything that touches disk: file I/O, `.fbd` save/load, settings, recent files, supplier emails, master name lists (`names.txt`), autosave, backups, history | core |
| `services/` | Work done with the data: report rendering/printing, CSV export, email building, Finalize Day, entry operations | core, data |
| `forms/` | All windows and controls: main window + tabs, layout, refresh, popups, window procedures, entry point | everything below |

**Rule: dependencies only point downward.** `core` never knows about a window; `data` never calls
`MessageBox`; `services` never touches a control. That is what lets the UI layer be replaced (e.g. by
WinUI 3) without rewriting the rest.

Status: the split is done as far as is planned. `main.cpp` (still at the repo root) keeps the main window's
creation code, window procedure, entry point, entry-form actions, file operations and the Finalize Day popup. Moving the
rest (Finalize persistence, entry operations) is not scheduled. The WinUI edition under `winui/` shares `core/`, `data/` and `services/`.

`PlatformWin.h` is the single place that sets Windows macros and includes `<windows.h>`; include it (directly or via a
layer header) rather than `<windows.h>` itself.

Storage (`data/Storage`): exe-folder paths, settings, recent-files and supplier-email files, backup pruning.

Services (`services/`): `CsvExport` (Export to Excel / CSV; the Excel writer itself is `core/XlsxWriter.h` and the report sheets are `core/ReportSheets.h`), `Email` (supplier price email via mailto: and .eml, several addresses per supplier), `GmailDraft` (Gmail drafts; the pure part is `core/GmailCore.h`). `ReportRender` (Breakdown report to bitmaps, shared by Print Preview and printing), `PrintJob` (the print job and the preview page size; entries and Debtor/Cash text are parameters, so the WinUI edition shares it).

Shared files and checks (v0.25.45-0.25.60), all local-first and never blocking: `core/CentralCopyLogic.h` + `data/CentralCopy.h` (Finalise copies each finalised day to the central folder; catch-up), `core/NameSyncLogic.h` + `data/NameSync.h` (names.txt / mixedlots.txt kept in step between PCs), `core/OpenCheckLogic.h` + `data/OpenCheck.h` ("Saved <time>" and the newer-copy warning at Open). Name lists: `core/NameMaster.h` (the lists, aliases, mixed lots, the supplier email field) and `core/NameFindLogic.h` (the Manage Names Find box). `data/UserSettings.h` and `data/AutosaveShared.h` are the WinUI edition's settings and autosave paths (the Win32 edition uses `data/Storage.*`).

Settings, the Email Suppliers notes dialog and the Finalize "Handling fees?" tick list (`forms/SettingsWindow`, `forms/EmailNotesWindow` v0.24.0, `forms/HandlingFeeReviewWindow` v0.25.17): own window classes; the notes dialog runs a nested message loop and returns Create / Skip / Cancel plus the typed notes.

Popups (`forms/ManageNamesWindow`, `forms/PrintPreviewWindow`, `forms/DrillDownWindow`): the Manage Names, Print Preview and Breakdown drill-down (v0.12.6) windows. `forms/MainWindowApi.h` lists what the main window (still in `main.cpp`) provides to them.

Backups (`data/Backups`, v0.10.14): writing a timestamped rolling-backup snapshot to `backups\` - no UI; the failure popup stays in `main.cpp`.

Main window lists (`forms/MainWindowLists`, v0.10.8): the entry list, Overview / By Species / Breakdown lists, Supplier/Species combo refresh + autocomplete, and `RecalcTotals` (the balance badge). 

Main window layout (`forms/MainWindowLayout`, v0.10.9): `LayoutAll` (all control positions, DPI-scaled via `S()`), `ShowTab`, the button glyph icons, list row height, `FixComboBoxFirstPaint`, and the `MakeControl` / `AddColumn` / `InitFonts` helpers. Control creation (`WM_CREATE`), the window procedure and the entry point stay in `main.cpp`: stages 6c-6d were skipped on purpose because a WinUI 3 front end would replace them.

`forms/PopupPlacement.h` keeps popup windows inside the monitor work area (`FitPopupToWorkArea`).

Global state: document/persistence state is in `data/AppData`, window handles and UI state are in `forms/UiState`.

New `.cpp` files must be added to the source list in both build paths: `build_msvc.bat`
and `tests/win32_integration/run_integration_tests.ps1`.
