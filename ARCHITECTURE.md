# Architecture

Read this before making non-trivial changes to `main.cpp`. It exists
specifically so a fresh working session (human or AI) doesn't have to
rediscover the same mistakes that have already been made and fixed once.

## Big picture

Win32 C++ application, no external UI framework (no MFC, no WTL, no Qt) — plain
`CreateWindowExW` + a manual `WndProc` message loop. `main.cpp` (~3,500 lines) still holds the main window's
`WndProc`, startup, the entry-form actions, file operations and the Finalize Day popup; everything else has been split
into `src/` (see below).
The environment Claude works in has no MSVC and cannot run Windows code. It can compile and run the portable unit
tests (`tests/`, g++), but not `main.cpp` or the WinUI project, so every change to those is checked by careful reading
and structural verification (brace/paren balance, forward-declaration order, function uniqueness) and then built and
tested by Jack. Treat every edit with that level of care.

## Source layout and layering (v0.10.0)

The source is being split into `src/core`, `src/data`, `src/services` and `src/forms` - see
`src/README.md` for what each holds and the one rule: dependencies only point downward
(forms -> services -> data -> core). Do not add a Windows UI call to core/data/services code.
The split is done as far as is planned (`src/README.md`); code not yet moved still lives in `main.cpp`.

## Windows in the app

There are eight top-level windows, each with its own `WndProc`. The main window and the Finalize popup are in
`main.cpp`; Manage Names and Print Preview moved to `src/forms/` in v0.10.6, the Breakdown drill-down popup (v0.12.6), Settings and the Email notes dialog (v0.24.0) are in `src/forms/` too:

1. **Main window** (`WndProc`) — the tabbed interface (Data Entry, Total
   Overview, Breakdown, By Species). Controls for all four tabs are
   created once at startup and shown/hidden via `ShowTab()` rather than
   being created/destroyed per tab switch.
2. **Manage Names popup** (`ManageWndProc`, `src/forms/ManageNamesWindow.cpp`; rewritten v0.13.0: single-select list with tick boxes, master lists in `names.txt`, merge confirmation via Task Dialog loaded with `GetProcAddress` so a missing comctl32 v6 falls back to a MessageBox; the same file holds the entry-time checks `ResolveEntryNames` / `RecordEntryNames` that `CommitEntryForm` calls; its handles are file-local) — a plain owned window (not a
   real Win32 dialog resource), disables the main window while open.
3. **Print Preview popup** (`PreviewWndProc`, `src/forms/PrintPreviewWindow.cpp`) — same pattern as Manage
   Names.
4. **Finalize Day date-prompt popup** (`FinalizeWndProc`, added v0.9.40,
   ROADMAP.md item 3) — same pattern again, opened by the "Finalize Day"
   button on Tab 1 once Debtor+Cash balances.

5. **Breakdown drill-down popup** (`DrillWndProc`, `src/forms/DrillDownWindow.cpp`, v0.12.6) - opened by a
   double-click on a Breakdown tab row (`NM_DBLCLK` in `main.cpp`); a read-only list of the entries behind the row.
   Its handles and state are file-local to `DrillDownWindow.cpp` (not in `UiState.h`). The row-to-entries logic is
   core (`BuildBreakdownRowRefs`, `ComputeDrillDown`), so keep it in step with `RefreshBreakdownList`'s row order.
   Every failure in it is reported to the user (`ReportDrillFailure`), never swallowed.
   Header click sorts (`SortDrillDownIndices`, core); Esc closes via `SetWindowSubclass` on the list and Close button, because the
   popup is a plain window with no IDCANCEL handling.

6. **Settings window** (`src/forms/SettingsWindow.cpp`, v0.22.0) - tabbed (Email, Backups and flags, Display and printing,
   Data and about). Tab labels must not contain `&` (it is eaten as a mnemonic): use "and". Layout is fixed pixel
   positions through `S()`; the Email page is the tallest, so check it fits when adding a control.
7. **Email notes dialog** (`src/forms/EmailNotesWindow.cpp`, v0.24.0; v0.27.0 adds a per-supplier "Don't email this supplier today" tick) - `ShowEmailNotesDialog(data, notes, dontEmailToday)` returns
   `Cancel`, `Skip` or `Create`; `dontEmailToday` is in/out (Cancel leaves it unchanged; Create and Skip return the final set). Own window class, disables the owner, runs a nested message loop with `IsDialogMessage`.
   Control IDs `ID_NOTES_*` are in `ControlIds.h`. The WinUI edition builds its own dialog in code in `DoEmailSuppliers`.
8. **Handling fees review** (`src/forms/HandlingFeeReviewWindow.cpp`, v0.25.17) - `ShowHandlingFeeReview(owner, entries, rows, suggested, holderNames, ticked)`, shown by the Finalize popup. Same lifecycle as the Email notes dialog with one difference: it disables and re-enables its **owner (the Finalize popup)**, never the main window, because the main window is already disabled by the Finalize popup and must stay so. A list view with check boxes (`LVS_EX_CHECKBOXES`; set a check state only AFTER the row is inserted), answers `DM_GETDEFID`. The WinUI edition does the same with a `ContentDialog` inside `ShowFinalizeDialog`.

All the popups follow the same lifecycle: `EnableWindow(mainWnd, FALSE)`
on creation (so the popup behaves modally without actually being a true
Win32 modal dialog), `EnableWindow(mainWnd, TRUE)` on the popup's own
`WM_DESTROY`. If you add another popup, follow this pattern exactly —
don't leave the main window disabled if the popup closes via an unusual
path.

## When a new feature should be a tab vs. a menu item (2026-09-05)

This came up concretely during the Price History feature discussion and
is worth recording as a general principle, not just a one-off decision.

**Every tab in this app answers the same underlying question**: "is
today's sale balanced correctly?" (See BUSINESS_RULES.md's "Business
model" section — the app's primary purpose is balancing today's sale:
making sure no product was lost, no price was recorded wrong, no fish
was attributed to the wrong supplier.) Data Entry, Total Overview,
Breakdown, and By Species are all different lenses on that one job, used
every session.

**A feature belongs in the tab row only if it's part of that same daily
job.** If a feature answers a *different* question — used occasionally,
not every session, and not about verifying today's balance — it belongs
behind a menu item opening a separate popup window instead, the same
pattern already established by Manage Names and Print Preview (see
"Windows in the app" above). Concrete test case: a tool for pricing an
unfamiliar species you haven't handled in a year is genuinely useful, but
it isn't part of "did today balance correctly" - it's an occasional,
separate lookup - so it belongs as a menu item + popup window, not a
fifth tab. A feature about *today's* result specifically (e.g. "did we
price better today than yesterday/last week/last month") is a closer
call, since it's still fundamentally about today - decide case by case
rather than assuming every price-related feature is automatically
"secondary tooling." Finalize Day (ROADMAP.md item 3) is the concrete
example of this: it's squarely about "did today balance correctly," so it
lives as a button directly on Tab 1 rather than a menu item, even though
confirming its date happens in a small popup window (see "Windows in the
app" above).

## Known gotchas (already caused real bugs — don't repeat them)

### `ListView_SetItemText` is a macro, not a function
It expands into several separate statements, not one expression. If you
pass a temporary's `.c_str()` directly (e.g.
`ListView_SetItemText(lv, i, col, SomeFunc().c_str())`), the temporary
`std::wstring` from `SomeFunc()` is destroyed at the end of the macro's
internal assignment statement — **before** the message that actually reads
the string runs. This is a use-after-free that produces garbled or blank
list contents, and it's exactly what happened in v0.8.1 (By Species tab).

**Always** bind the formatted string to a named variable first:
```cpp
// WRONG - dangling pointer, may render garbage or nothing
ListView_SetItemText(lv, i, 1, const_cast<LPWSTR>(FormatKg(x).c_str()));

// RIGHT - named variable outlives the macro's statements
std::wstring s = FormatKg(x);
ListView_SetItemText(lv, i, 1, const_cast<LPWSTR>(s.c_str()));
```
This does NOT apply to genuine function calls like `TextOutW` or
`SetWindowTextW` — those are real single-statement function calls, so a
temporary's lifetime correctly extends through the whole call. It's
specifically the multi-statement macros (`ListView_SetItemText` is the
one used here) that are dangerous.

### DPI scaling
The manifest declares the app DPI-aware, which means Windows will **not**
auto-stretch the UI on higher-DPI displays. Every layout dimension must be
wrapped in `S(px)` (defined near the top of `main.cpp`), which scales by
the actual screen DPI queried at startup. A raw pixel literal in
`LayoutAll()` or `ManageWndProc`/`PreviewWndProc`'s `WM_SIZE` handler will
look fine at 100% scaling and clip text at 125%/150%/etc. This has already
caused a real bug (v0.8.0) — check any new layout code uses `S()`
consistently.

### `IsDialogMessage` and the default button
The main window relies on `IsDialogMessage()` in the message loop for
Tab/Enter keyboard navigation. For this to reliably click a "default"
button on Enter, the window must answer `DM_GETDEFID` itself (handled as a
case in `WndProc`) — a plain `CreateWindowExW` window doesn't get this for
free the way a real dialog resource would. There's also a belt-and-braces
explicit Enter-key interception in the message loop for the entry-form
fields specifically, so batch entry doesn't depend on that mechanism alone.

### Printer output must use a DIB, not a screen-compatible bitmap
`RenderReportPages()` renders each page into a `CreateDIBSection` bitmap
and sends it to the printer via `StretchDIBits`. Don't switch this to
`CreateCompatibleBitmap` + `BitBlt` to a printer DC — some printer drivers
silently fail or produce garbage output when blitting a screen-compatible
bitmap directly. DIBs + `StretchDIBits` are reliable across drivers and
this same rendering function is reused for both Print Preview (on-screen)
and actual printing — they can never visually diverge because they're
built from identical draw calls.

### `mailto:` and multiple suppliers
Don't fire several `ShellExecuteW("open", "mailto:...")` calls in a tight
loop, even with a delay between them — mail clients (Outlook especially)
don't reliably handle a second externally-triggered "compose" request
while the first is still open. `DoEmailSuppliers()` opens one draft at a
time and waits for explicit user confirmation before opening the next.
Also always check `ShellExecuteW`'s return value (`> 32` means success) —
it fails silently otherwise, which looked exactly like "nothing happens"
in an earlier bug. Since v0.27.0 a supplier can have several addresses: `BuildMailtoUri` puts the first in To and the rest in
`cc=`, and `BuildSupplierEml` writes `To:` and `Cc:` headers; each address is validated and encoded on its own (see "Supplier
email field" below).

### Combo boxes and clip styles (v0.10.10 - tried, made it worse, reverted)
Adding `WS_CLIPCHILDREN` to the main window and `WS_CLIPSIBLINGS` to the Supplier/Species combos to cure the
first-paint glitch made both combos vanish entirely on Jack's machine. Don't retry either flag without a
diagnostic first (e.g. logging what paints over the combo). The combo's window is created S(200) tall (its
drop-down height) and overlaps controls created after it, which may be why clipping hid it - untested theory.

### `near` (and `far`) are macros in `<windows.h>`
Don't use `near` as a member or variable name in any header that can be included next to `<windows.h>` (it broke `NameMaster.h` with a baffling
"declaration does not declare anything"). The member is called `similar`.

### Forward declarations and shared declarations
Functions are used before they're textually defined in a few places. `main.cpp` has a "Forward declarations"
block near the top for functions that stay in `main.cpp`. Functions the split-out forms call back into
(`RefreshAll`, `CancelEdit`, `MakeControl`, ...) are declared once, in `src/forms/MainWindowApi.h`; default
arguments (e.g. `RefreshAll(bool doAutosave = true)`) must be written in that one place only. Shared globals are
`extern` in `src/data/AppData.h` / `src/forms/UiState.h`. If you add a function called from code above its
definition, declare it in the right one of these rather than reordering large chunks of the file.

### Adding a source file
A new `.cpp` must be added to both build paths: `build_msvc.bat` (`SOURCES`) and `tests/win32_integration/run_integration_tests.ps1`
(`$appSources`). (The MinGW and CMake builds were removed in v0.23.4 - they had never been run by Jack.) The WinUI edition does
not list `src/` files in its project except `GmailDraft.cpp`; see "The WinUI edition" below.

### File dialogs remember the last folder
The classic `GetOpenFileNameW` ignores `lpstrInitialDir` after the first use in a process, and on some systems the
"pre-fill the file name with the folder" workaround does not hold either. Restore from Backup uses
`IFileOpenDialog` + `SetFolder` (v0.10.16) which always opens where told; fall back to the classic dialog only if
the modern one cannot be created. File > Open and Save As still use the classic dialog on purpose (opening in the
last-used folder is the wanted behaviour there).

### Supplier email field (v0.27.0): one string, three jobs

A supplier's email is still ONE string per supplier (`g_supplierEmails` / `m_supplierEmails` / `NameList.emails`), so rename,
merge, remove, undo and the shared-list sync all carry it without change. The string holds up to 5 addresses separated by "; "
and may start with "!" meaning "don't email" (a bare "!" = flagged, no address). Always go through the helpers in
`FishBalanceCore.h` (`ParseEmailField`, `FormatEmailField`, `HasEmailAddress`, `DontEmailSupplier`, `EmailColumnText`,
`DefaultDontEmailToday`, `SuppliersToEmail`); never split the string by hand. A blank address does NOT mean "don't email" - such a
supplier still gets a draft with a blank To line. The names file loader validates the field and keeps the "!" even if the
addresses are invalid. Never put `|`, `!` or a line break in the visible address box (Manage Names rejects them).

### Local-first shared files (v0.25.45-0.25.60)

The central folder (a Samba share on the Linux Dell) is only ever a destination or a second copy: entry, autosave, Save and
Finalise must never wait for it. Everything that touches it returns a result instead of throwing, gives up quickly when it is
unreachable (a 3 second check; automatic syncs then pause for five minutes), and never replaces a different record. The pieces:
`src/core/CentralCopyLogic.h` and `src/data/CentralCopy.h` (Finalise copy and catch-up), `src/core/NameSyncLogic.h` and
`src/data/NameSync.h` (names.txt / mixedlots.txt: take, send or combine, using the fingerprint of the shared file this PC last saw
in `shared_sync.txt`), `src/core/OpenCheckLogic.h` and `src/data/OpenCheck.h` ("Saved <time>" and the newer-copy warning at Open).
Both apps call the same shared code; only the screens differ. New file work for the central folder goes in `src/data`, with the
decision in a pure `src/core` function that has unit tests.

### Excel export (v0.26.4)

`src/core/XlsxWriter.h` writes a stored (uncompressed) zip and the OOXML parts by hand; cells are inline strings or numbers, NEVER
formulas (a note starting with "=" must show as text), sheet names are sanitised, and the CRC32 must stay correct or Excel
reports a corrupt file. `src/core/ReportSheets.h` builds the four report sheets from the entries, using the same grouping as the
screens. `CsvExport.*` picks the writer by file extension. Validate any change by opening the result in Excel or LibreOffice.

### Unusual-price flag exemptions (v0.26.2)

`IsPriceCheckExemptLine` (a Fee or Distributed line, or price under 0.00005) is left out of the baseline and never flagged
(`GatherOtherPricesForSpecies`, `ReevaluateOutlierFlagsForSpecies`). `ClearExemptLinePriceFlags` runs when a file loads (Win32
`LoadFromFile`; WinUI inside `ClearMixedLotPriceFlags`), and marking a line as fee or sale re-evaluates its species. Keep any new
way of changing a line's type or price going through the same re-evaluation.

## The WinUI edition (`winui/`, v0.23.x)

A second front end for the same data and the same logic. Both apps read and write the same files in `C:\BalancingAct\data` and share one version number (`version.h`).

- **Shared (compiled by both):** everything in `src/core`, `src/data` (`AutosaveShared.h`, `FishBalanceWin32IO.h`, `UserSettings.h`, `NameSync.h`, `CentralCopy.h`, `OpenCheck.h`) and `src/services` (print, report render, CSV, email, Gmail). New logic goes here, with tests, so both apps get it.
- **WinUI only:** `winui/FishBalanceWinUI/` - `MainWindow.xaml` (layout), `MainWindow.xaml.cpp` (the screens and dialogs, about 3,600 lines after the D6 pieces moved out to `Forms/` (Settings, autosave recovery, summary tabs, Manage Names, mixed lots, shared lists, central folder, Finalise checks) - Settings, autosave recovery, the summary tabs and, from v0.25.36, Manage Names - the equivalent of the Win32 `forms/` layer; splitting the rest is on the roadmap, Phase D6), `App.*`.
- **Unity includes:** `ReportRender.cpp`, `PrintJob.cpp`, `CsvExport.cpp` and `Email.cpp` are `#include`d into `MainWindow.xaml.cpp` rather than added as project items (they must not be added to the project as well). `GmailDraft.cpp` is the exception - it needs winsock before windows.h, so it IS a project item with precompiled headers off.
- **Deploying:** a packaged WinUI app only runs after Visual Studio deploys it (package identity); build and deploy from `winui/FishBalanceWinUI.slnx`. A copy deployed from another folder must be removed first (`Get-AppxPackage -Name <guid> | Remove-AppxPackage`).
- **Windows 11 print dialog:** the Windows dialog ignores a pre-selected printer, so WinUI has its own Print dialog and prints straight to the chosen printer (`PrintBreakdownJobDirect`); Win32 keeps the classic dialog by forcing it with a print hook when a printer is chosen.
- **Print Preview is a full-window overlay, not a ContentDialog (v0.26.1).** A ContentDialog is stuck at about 550 px wide and cannot
  be widened. `PrintPreviewOverlay` is a Grid spanning the window (background copied from the root grid) with a top bar (heading,
  Previous / Next, a Size box 25-200%, Print, Close) and a ScrollViewer around the page image. Esc closes it, `release()` breaks the
  reference cycles, and `FindNamedElement(RootGrid(), L"PrintPreviewOverlay")` guards against opening it twice.
- **Per-app settings:** window position uses separate keys (`WUI*` for WinUI) so the apps never move each other's window.

## Data flow

- `g_entries: std::vector<Entry>` is the single source of truth for the
  current sheet's data. Each `Entry` also carries a `LineType` (v0.25.16: Unset / Sale / Fee / Distributed) for Sales History only - it never feeds a total, balance, report or CSV; new entries are Unset (price 0 = Distributed) until Finalize stamps them (`ApplyFinalizeLineTypes` in core; the holder-supplier review feeds it). Saved as an optional 11th `.fbd` field. Every tab/report is derived from it on demand via
  `RefreshAll()` → `RefreshEntriesList()`, `RefreshOverviewList()`,
  `RefreshBySpeciesList()`, `RefreshBreakdownList()`.
- `RefreshAll()` (now in `src/forms/MainWindowLists.cpp`) also autosaves to `autosave.fbd` — this runs on
  every data change, so it should stay cheap. Don't add expensive work to the refresh path without considering this.
- The text of a saved `.fbd` file is built by `BuildFbdText()` in `src/core/FishBalanceCore.h` (tested); the
  disk write is `WriteFileAtomicUtf8` (`src/data/FishBalanceWin32IO.h`); rolling backups are `src/data/Backups.*`.
- `BuildBreakdownData()` groups `g_entries` into
  `Supplier → Species → Price` and is reused by the Breakdown tab, the
  printed report, and the CSV export's Breakdown section — keep it as the
  one place that grouping logic lives.

## Build

`FishBalanceCore.h` exists as a separate, platform-independent header: it holds the
parsing/aggregation/formatting/email-wording logic pulled out of `main.cpp` specifically so it can be covered by a real,
compiler-verified automated test suite (`tests/`, doctest-based, 456 unit cases - see
README.md's "Note on testing" and Testing.md). Claude runs it with g++ in its own environment; Jack runs it with
MSVC via `run_tests.bat`/`run_tests.ps1`. That suite is real
coverage, not a substitute for the steps below - it just covers the
portable half of the codebase. A second suite (`tests/win32_integration/`,
also run by `run_tests.bat`; 47 cases) exercises the Win32 file I/O, the shared-list and central-copy code against real folders, and
the control length limits for real, but
window/printing behavior is still checked by hand. All build paths use the
same warning gate (MSVC `/W4 /WX`). MSVC is the only build.

For everything in `main.cpp` itself (window creation, message handling,
printing, file dialogs - code that can't be unit-tested without a Win32
environment), all correctness checking on Claude's end is done by:
1. Reading the diff carefully against the specific gotchas above.
2. A structural balance check (parens/braces, accounting for string and
   char literals) run after every edit.
3. Grepping for each new/changed function to confirm it's defined exactly
   once and used consistently.

None of this substitutes for an actual compile — always build and run
after a batch of changes, and report back anything the compiler flags.
See README.md for the build (MSVC) and `winui/README.md` for the WinUI edition.

### `app.rc` — deleted 2026-09-05, do not re-add

An old, vestigial file (`1 24 "app.manifest"` — raw RC syntax to
**embed** the manifest as a resource) was found still sitting in the
repo, unreferenced by any build. This directly
conflicts with the deliberate approach every build used: the
manifest was shipped as an external side-by-side file (superseded in v0.18.6:
it is now embedded via `app_icon.rc`, `1 24 "app.manifest"`, with
`/MANIFEST:NO` kept so the linker adds no second one). `app.rc` wasn't doing
anything active, but its presence was a latent footgun — if it were ever
added to a build's sources without this context, it would silently
reintroduce the exact manifest conflict already engineered around,
likely surfacing as confusing, hard-to-trace lost ListView theming
rather than an obvious build error. Confirmed unused by checking all
the build files directly (every build file referenced only `app_icon.rc`) before deleting -
don't re-add it.

## Database connection (v0.28.13, step 5c)

- The WinUI Settings block "Price-history database" is built in `Forms/DatabaseSettings.cpp` (unity-included before `SettingsDialog.cpp`). The test runs on a background thread (`resume_background`, back on the screen thread with an `apartment_context`) so an unreachable tunnel never freezes the window. The button is taken from `sender` in its own handler (not captured) so the button and handler do not keep each other alive.
- The password is never stored in `settings.txt` or the data folder. It is encrypted with `CryptProtectData` (current-user scope, fixed entropy string) and kept as hex in `%LOCALAPPDATA%\BalancingAct\database.txt`. Plain copies are wiped with `SecureZeroMemory` after use.
- Never use `small`, `near`, `far`, `interface`, `min` or `max` as an identifier in code the WinUI build compiles: the Windows headers define them as macros (0.28.15: `small` broke the build).
- libpq is loaded once per run and never unloaded (`g_pgLibrary` in `DatabaseSettings.cpp`): unloading it and loading it again crashed inside `krb5_64.dll` on the second press of the Test button (2026-12-18). `hostaddr` is passed so libpq does no host-name look-up (a look-up loads every Winsock name provider on the PC, e.g. Bonjour's `mdnsNSP.dll`).
- Connection setting `gssencmode=disable` is mandatory: without it libpq calls into Kerberos (`krb5_64.dll`) before connecting and that crashed the app on the first real test (2026-12-18). Do not remove it.
- `libpq.dll` is loaded from the exe's own folder by full path (`PgClientWin.h`). It is copied there by `tools/install_libpq.ps1`; it is a binary, ignored by git. libpq version actually used (recorded 2026-12-18): **18.6, 64-bit, copied by `install_libpq.ps1` from the `runtime` folder of the pgAdmin 4 install on the Lenovo** (10 files: libpq, libssl-3-x64, libcrypto-3-x64, libintl-8, libiconv-2, zlib1 and the 4 Kerberos DLLs). It must be kept in step with security fixes in PostgreSQL releases: pgAdmin updates will not update the copies already placed next to the app.
