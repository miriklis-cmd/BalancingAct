# Roadmap

The current plan: where we are, what is next, what is not built, what is known broken, and the decisions on record.
Rewritten 2026-12-17 (v0.27.8; the other docs were brought into line in v0.27.9) after an audit of the code, the docs and the working chat. Everything older (the per-version
status log, the Phase A-E plan of 2026-11-20, the price-history specs, the Bucket C design notes) is kept word for word in
`ROADMAP_ARCHIVE.md` under "Moved from ROADMAP.md on 2026-12-17". What each version did: `CHANGELOG.md`. Manual checks still to do:
`Testing.md`.

**Names used in these docs.** "The Linux Dell" = the Dell Vostro laptop running Linux Mint (PostgreSQL, and the Samba share
`fbm`). "The 2008 R2 Dell" = the old domain controller; it holds no data. "The Lenovo" = Jack's PC. "The HP" = the second PC,
not yet in use. Real names, addresses and PC names are never written in the repository (it is public): use placeholders such
as `TAILSCALE IP` and made-up supplier names.

## Where we are (v0.28.28, 2026-12-19)

Two apps share the same logic in `src/` and `version.h`: the **Win32** app (`main.cpp`) and the **WinUI 3** app (`winui/`).
Jack builds both on Windows (`build_msvc.bat`, `/W4 /WX`) and runs `run_tests.bat`. Claude has no Windows compiler, so every
UI change reaches Jack unbuilt. Automated tests: **531 unit tests** (527 portable + 4 Windows-only) (doctest), **47 Windows integration tests**, **4** out-of-process
UI-automation tests (`tests/ui_automation/`).

### Built

- **Daily work:** entry, edit, delete and undo, Debtor / Cash balance check, four tabs (Data Entry, Total Overview, Breakdown,
  By Species), unusual-price flags (fee, distributed and mixed-lot lines are exempt), Filter boxes, drill-down, Change Date of All
  Entries, line types (Sale / Handling fee / Distributed $0), mixed lots, Manage Names with a Find box, autocomplete, Finalise Day
  with the date warning and the "Handling fees?" review.
- **Files:** autosave and crash recovery, rolling backups and Restore from Backup, "Saved <time>", PC name in the title bar, the
  newer-copy warning at Open, Kgs kept to one decimal.
- **Shared files (local-first, never blocks):** Finalise copies each finalised day to the central folder on the Linux Dell, with a
  catch-up menu item; `names.txt` and `mixedlots.txt` are kept in step through `<central>\shared\`.
- **Output:** Print Preview (Win32 window; WinUI full-window panel with a Size box), Print / PDF of the Breakdown, Export to Excel
  (a sheet per report; CSV still available), Help > About.
- **Email:** mailto, .eml or Gmail drafts; per-supplier notes and signature; several addresses per supplier (first = To, the rest = Cc);
  "Don't email" (permanent in Manage Names, plus a per-run tick on the Email Notes screen); a supplier with no address still gets a
  draft with a blank To line.

### Tested and passed by Jack

The Regression pass (13 checks, both apps); 0.25.12-0.25.14; 0.25.60 (title bar, saved time, Newer Copy and Discard boxes);
0.26.0 (Find box, Merge, WinUI Esc); 0.26.1 (WinUI Print Preview panel, accepted); 0.26.2 (fee and $0 lines stay unflagged), 0.26.3 (Size box) and 0.26.5 (printout, About), all 2026-12-17; 0.26.4 (Excel export); a real printer;
the unit tests. The Samba share works from the Lenovo over the LAN and over Tailscale (2026-12-14).

### Built, waiting for Jack's tests (all listed in `Testing.md`)

- **Newest:** 0.28.0 (Stage 4 first part: sheet to rows + fingerprint and the Sales History counting rules, unit tested only; nothing for Jack to hand-test), 0.27.17 (Win32 hover tooltip on cut-off Email cells), 0.27.14 (WinUI menu access keys, Alt then a letter), 0.27.13 (Win32 Manage Names columns fit the window), 0.27.12 (warns, never blocks, on an email ending like ".ocm"), 0.27.11 (wider Email box and column in Manage Names, found in 0.27.0 testing), 0.27.0 (email lists and Don't email), 0.27.7 (holder-supplier default now empty - Lenovo
  checked 2026-12-17; the HP still to check once it has the app), and a green `run_tests.bat` including the integration suite (0.27.7 fixed a test that still expected
  the old 255-character email limit).
- **Older, never ticked:** 0.25.15-0.25.17 (Kgs one decimal, line types, Win32 "Handling fees?" list); 0.25.19-0.25.42 (layout,
  dates, Change Date, mixed lots, autocomplete); 0.25.43-0.25.59 (WinUI mixed lots, Finalise warning, central copy, shared lists,
  start-up speed away from the share). Jack has used much of this in daily use but has not ticked it, so it is unknown.
- **Old "Still to check":** Gmail failure paths, an exe-only copy, WinUI backup settings, signature doubling in each mail mode.

## Next, in order

1. **Jack: the tests above.** Build both apps, run `run_tests.bat` (unit and integration), then work through `Testing.md`. Report
   any compile error or failed check; fixes come as 0.27.x.
2. **Jack: the production housekeeping** (in "Production plan" below): Samba test from the HP; move the Linux Dell to a cable
   and tell Claude the new address; backup drive; clear the Lenovo's test history before it uses the real share.
3. **Claude: Stage 4** (code and tests, no server). First part DONE in 0.28.0 (`src/core/SalesRows.h`): finalised sheet to rows and
   fingerprint, the name key, weighted average, and the sale / fee / distributed / mixed-lot counting rules, all unit tested.
   Still to do: the migration files and runner, and the consolidation copy-in step. Both need the schema decisions in
   `POSTGRES_INTEGRATION_PROPOSAL.md`, so they wait for Jack's go-ahead on the database design.
4. **Claude and Jack: Stage 0 inventory scans.** A: the finalised files on the Lenovo (`tools\stage0_scan_fbd.ps1`). C: PC facts
   (Windows version, Tailscale, ODBC driver) on both PCs. B: the Linux Dell. Read-only. Jack runs each and pastes the result.
5. **Claude and Jack: WinUI installable on the HP (D2).** The package is signed with a temporary key and installs only through
   Visual Studio; the HP needs a certificate it trusts, or another route.
6. **Both: the final regression pass** on the final build, on both PCs; then the HP goes live.
7. **PostgreSQL, step by step** (design: `POSTGRES_INTEGRATION_PROPOSAL.md`; connection plan: `STAGE5_CONNECTIVITY_PLAN.md`).
   DONE 2026-12-18: Stage 0 inventory (Linux Dell, Lenovo, central folder); Stage 2 (`fbm_test` and `fbm_live`, four users; passed
   on PostgreSQL 18.7); migration 0001 (tables) applied to `fbm_test` and verified; the loader (`tools/fbm_ingest.sh`, `fbm_loader`)
   loaded the three real days into `fbm_test`, figures cross-checked against the scan; home test: SSH over Tailscale and a tunnel
   work from the Lenovo. `fbm_live` is still empty and untouched.
   Decided 2026-12-18: the apps read the database through an SSH tunnel (Route A); read-only users for PCs; the library is loaded
   at run time from the app's folder; the password is Windows-encrypted and kept in `%LOCALAPPDATA%\BalancingAct\`; the Linux Dell
   loads days by itself with a folder watcher plus an hourly safety check; a "Load now" button; the Win32 app (32-bit) reads the
   database too, after WinUI.
   NEXT, each with Jack's go: **5a** read-only user (`tools/stage5a_dell.sh` and migration 0002; APPLIED to `fbm_test` and verified on 18.7 on 2026-12-18; real-login check 6 also passed, Testing.md 0.28.8: DONE); **5b** library loader in the code (WRITTEN 0.28.11: `src/data/PgClient.h` and `PgClientWin.h`, 13 tests; the Windows half is first compiled by Jack's `run_tests.bat`); **5c** "Test database
   connection" button in WinUI Settings (WRITTEN 0.28.13: `DbConnectionFile.h`, `DbSecretWin.h`, `Forms/DatabaseSettings.cpp`, `tools/install_libpq.ps1`; TESTED and PASSED by Jack 2026-12-18, checks 1 to 13 of Testing.md 0.28.13; follow-up 0.28.22 (a password per database, plain-words result) also PASSED, 7 of 7; all of it tested at home over Tailscale); **5d** locked-down tunnel account, one key per PC (APPROVED by Jack 2026-12-19, scripts written and rehearsed 0.28.25, refined after BinTracker's review in 0.28.26 (`verify`, `setfrom`, Lenovo Tailscale /32 only): `tools/stage5d_dell.sh`, `stage5d_pc.ps1`; BinTracker's reviewer has no objection; Jack to run Testing.md 0.28.26; nothing created on the Linux Dell yet); **5e** the app manages its own tunnel;
   **5g** the folder watcher on the Linux Dell (own plan first); **5h** Load now button; **5f** the same for the Win32 app.
   Then Price Guide (item 8) and the first load of `fbm_live` (its own plan and go).
8. **Price Guide tab (Stage 8) - COMMITTED, to be built after 5c; every item below is to be implemented** (Jack, 2026-12-18; all money
   figures are GROSS sales and labelled so). Jack's wishes:
   - When did we last sell species X? When did we last have supplier X? What did they send us?
   - Price guide for species X, all suppliers or one picked supplier, over: last month, last 5 years, last financial year
     (1 July - 30 June), last calendar year.
   - Kilos sold for any period (by species, supplier, week, month) and year-on-year comparison (needs a full year of data; no
     Excel import, so it starts working a year after 16 December 2026).
   - Total dollars sold for species X this year; total dollars for supplier X.
   - Compare today's prices with the same time last year (same data limit).
   - Projection of next month's prices from this month so far, or from the same time last year: always shown as an estimate with
     its method and the number of days it rests on, and refused when there are too few days.
   Ideas Jack accepted for implementation (all from the rows already stored):
   - Best price for a species by supplier, side by side.
   - "Is this price normal?" at entry/Finalise: compare with the species' recent range and flag a line well outside it.
   - Price by month, and the season pattern once a full year exists.
   - Does price move with supply (price on high-kilo versus low-kilo days).
   - Top ten species and suppliers by kilos or gross sales, with each one's share of the total.
   - Busiest days (kilos by weekday and month).
   - Suppliers who have gone quiet (no delivery for N days); new suppliers and how they grew; delivery frequency.
   - Handling fees and distributed product per supplier and period.
   - A warning at entry when a supplier sends a species we have never had from them.
   Rules that apply: price 0 (distributed) and fees are never in price figures; mixed lots never count toward one species' price but do
   count in a supplier's dollars and kilos (`BUSINESS_RULES.md`); results are labelled "kg sold", never "kg sent".

## Backlog (not scheduled)

**Features**
- **Sales History / Price Guide tab** (now COMMITTED: see "Next, in order" item 8; layout agreed from a mock-up 2026-12-01, nothing built): highest price for a
  species this year, this year against last, kg sold per week / month / year, when last sold and at what price, a price graph;
  supplier questions (kg sold per supplier and species, gross sales). Data begins only when production starts. Results are labelled
  "kg sold", never "kg sent". Spec and open points: archive, "Specs for features not yet built", and `POSTGRES_INTEGRATION_PROPOSAL.md`
  section 13. The old flat-file "price history per species" idea (item 5) is superseded by this.
- **Highlight the cheapest supplier per species** (Breakdown or By Species tab).
- **Print / PDF for Total Overview and By Species** (only the Breakdown prints today; the menu reads "Print Breakdown...").
- **Stock tracking: received (manifests) vs sold vs not sold** - flagged for a v2 discussion (Jack: "too complicated at the
  moment"). Design sketch in the archive (E1b).
- **WinUI dark theme** (a Win32 dark theme was built and removed in 0.9.34-0.9.39).
- **Win32 start-up behaviour setting** (Resume / Ask / Blank; WinUI has it, Win32 does not).
- Ideas, not scoped: multi-sheet comparison, sheet-level notes, a Today dashboard tab, double-click `.fbd` association, a splash
  screen, forcing light drop-down menu colours in WinUI (a plain-colour best attempt is in 0.25.53; not confirmed on the Lenovo).
- **Encrypting `.fbd` / `emails.txt` / `settings.txt`** - v2 only; plaintext by decision for v1. Design: `NETWORK_ARCHITECTURE.md`.

**Housekeeping and robustness**
- **D2 installer / packaging** (see Next, step 5).
- **D5 test coverage:** `src/` logic is covered; WinUI-only code (settings, recent files, window placement, dialogs) is not. Move
  testable logic into `src/` with tests when it next changes.
- **D5a UI-test helper cleanup** (small, not started): move `Find` / `DumpTree` / `ShowTab` out of `tests/ui_automation/FilterBoxTests.cs`
  into one shared helper; read each element in its own try/catch; cap the element count; start each run with a fresh dump file; dump only
  after the retry has failed. Jack builds it (no .NET SDK here).
- **D6 WinUI layering, in progress:** Settings, autosave / recovery, summary tabs, Manage Names, mixed lots, shared lists, central
  folder and Finalise checks are in `Forms/`. Still inside `MainWindow.xaml.cpp` (about 3,600 lines, was about 4,500): Print Preview,
  Finalise dialog, About, the Email Notes dialog and the email run, the Breakdown drill-down. Move one when it is next edited.
- **D3 Win32 plumbing (audit F16-F22):** unchecked window-creation results, message-loop error, main-window position not clamped to
  monitors on restore, no `WM_DPICHANGED`. Low priority: WinUI replaces this plumbing.
- **B6** check the WinUI menus against Win32 once more (Email All Suppliers is on a button, not in a menu).
- **Bucket C** (multi-machine file locking, read-only mode, shared hosting): designed in `NETWORK_ARCHITECTURE.md`, mostly superseded by
  the local-first plan above; the "dropped for now" list covers what is no longer planned.
- **1.0** only when Jack decides the app is ready for release. Suggested bar: production running on both PCs, the regression pass
  clean on both apps, a second-machine install working (D2).

## Known problems

- **Win32 repaint glitches** (combo boxes drawn in pieces; entries list blank after opening a file or resizing): **probably fixed
  2026-12-02**, one clean test session. Causes and fixes: 0.25.28 (combo child edit) and 0.25.30 (list repaint order). Do NOT retry
  the window clip-style flags without a log. The opt-in `/paintlog` diagnostic stays in (`FishBalanceManager.exe /paintlog` writes
  `paintlog.txt` in the data folder). WinUI never had it.
- **WinUI drop-down menus** looked dull grey on the Lenovo; 0.25.53 is a best attempt, not confirmed.
- **Under Visual Studio only:** a WinUI "exit exception" from VS's own XAML inspector (`WinUITap.dll`); not seen outside the debugger.
- **Public repository:** it was made free of business data, real names and addresses on 2026-12-17 (history rewritten; see Decisions).
  Old commit links may keep working on github.com for a while; GitHub Support can clear cached views.

## Decisions on record

- **Versioning (2026-12-17):** the middle number goes up for each new feature (0.26.0, 0.27.0); the last number is for fixes and small
  changes; 1.0 = release-ready. (The older rule, "the split and its fixes are 0.10.x", is history.) Any change after a delivery gets a
  new version number and a new zip name, even docs only.
- **Layering** (`src/README.md`): forms -> services -> data -> core; nothing points back up; no Windows UI call in core / data / services.
- Every new `.cpp` goes into both build paths (`build_msvc.bat`, `tests/win32_integration/run_integration_tests.ps1`). `CsvExport.cpp`,
  `PrintJob.cpp`, `ReportRender.cpp` and `Email.cpp` are `#include`d into the WinUI `MainWindow.xaml.cpp` (unity include), not project items.
- **Both apps stay (2026-11-04, updated 2026-11-20).** WinUI is the main app for new features; Win32 stays in use and gets features when
  they are cheap (shared code), otherwise bug fixes only. WinUI 3 needs Windows 10 1809+; keep Win7-kernel compatibility cheap in
  shared code and do not test on Windows 7 until Jack decides.
- **Finalise Day:** rules in `BUSINESS_RULES.md` and `CHANGELOG.md` `[0.9.40]`. **Unusual-price flag:** Tukey fences, IQR floor of 20% of the
  median, silent, live per species and day (`[0.9.19]`-`[0.9.23]`); fee, distributed ($0) and mixed-lot lines are exempt (0.26.2).
- **Line types (2026-12-01):** per-row Sale / Handling fee / Distributed; price 0 = Distributed; a holder supplier is a Settings list
  (default empty since 0.27.7). **Mixed lots** are flagged per NAME in Manage Names, stored in `mixedlots.txt`, never in `names.txt`.
- **Production data** begins only when the app is used in production; older data is not imported. Test sheets never reach the database.
- **Email (2026-12-17):** staff use Gmail drafts. A blank address does NOT mean "don't email". Several addresses per supplier, first
  = To, rest = Cc. "Don't email" is stored with the address, so it follows rename, merge, undo and sync.
- **Public repository (2026-12-17):** the GitHub repo is public. Nothing private goes in it: no `.fbd`, `names.txt`, `emails.txt`,
  `settings.txt`, credentials, real supplier names, real addresses or PC names (`push_update.ps1` blocks data and secret files; the
  docs use placeholders). History was rewritten once on 2026-11-27 (a saved sheet) and again on 2026-12-17 (names and addresses).
- **Data folder:** `C:\BalancingAct\data` (a hard-coded path rather than `%LOCALAPPDATA%` is the decision).
- **Google sign-in:** the Google Cloud project's audience is Internal (own Workspace), so sign-in does not expire after 7 days. Do
  not click "Make external".

## Explicitly decided against (for now)

- **GST toggle:** fresh fish is GST-free in Australia.
- **Automatic / SMTP email sending:** needs stored email credentials, a bigger security surface than this tool should take on. Draft-only
  (mailto, .eml, Gmail draft; the person reviews and sends) was chosen.
- **Full keyboard shortcut set** (Ctrl+S, Ctrl+P ...): declined early on; could be revisited.
- **MinGW and CMake builds:** removed in 0.23.4; only MSVC is built.
- **A supplier-level exclusion list for fees:** does not work (the same supplier carries sales and fees), so line types are per row.

## Where the detail lives

| Question | File |
|---|---|
| What did version X do? | `CHANGELOG.md` |
| What must I click to check a build? | `Testing.md` |
| How do the rules work (balance, Finalise, flags, email)? | `BUSINESS_RULES.md` |
| What is in each data file? | `DATA_FORMATS.md` |
| How is the code laid out; what bugs must not return? | `ARCHITECTURE.md`, `src/README.md`, `winui/README.md` |
| How do we work together (build, zip, git)? | `DevelopmentWorkflow.md` |
| Security issues found and fixed | `SecurityHardeningRegister.md`, `AuditFindings_2026-09-30.md` |
| The Linux Dell share and the database plan | `LINUX_DELL_FILE_SHARE_SETUP.md`, `POSTGRES_INTEGRATION_PROPOSAL.md`, `NETWORK_ARCHITECTURE.md` |
| Old plans and old status notes | `ROADMAP_ARCHIVE.md` |
