# Roadmap

This is the current plan: where we are, what is next, what is not built, and what is known broken. The long history
(every version's test checklist, the 0.9.x status notes) is frozen in `ROADMAP_ARCHIVE.md`; version-by-version detail
is in `CHANGELOG.md`; manual checks still to do are in `Testing.md`.

## Where we are (v0.27.7, 2026-12-17)

Share tests so far (2026-12-14): the Linux Dell share works from the Lenovo over the LAN and over Tailscale (`TAILSCALE IP`). The HP test is still to do.

### Status at a glance (checked against the code and docs, 2026-12-17; this block is the current truth, the per-version notes below are history)

**Built (both apps unless noted):** Finalise date warning; Finalise copy to the Linux Dell plus the catch-up menu item; shared `names.txt` / `mixedlots.txt` through `<central>\shared\` (0.25.49-0.25.55); start-up speed and sync-pause fixes (0.25.50-0.25.52); "Saved <time>", PC name in the title bar and the newer-copy warning at Open (0.25.60); mixed lots in both apps; Find box in Manage Names; Print Preview Size box; fee and $0 lines skip the unusual-price check; Excel export; printout supplier totals; several email addresses per supplier and Don't email (0.27.0).

**Tested and passed by Jack, 2026-12-17 (ticked in Testing.md):** 0.25.60 (title bar, saved time, Newer Copy and Discard boxes), 0.26.0 (Find box, Merge, WinUI Esc), 0.26.1 (WinUI Print Preview panel, accepted), 0.26.4 (Excel export), the Regression pass, and the unit test suite.

**Built but Jack has not ticked the checks yet (Testing.md):** 0.26.2 (fee and $0 lines - confirm the Mussels lines stay unflagged); 0.25.15-0.25.17 (Kgs one decimal, line types, Win32 Finalise "Handling fees?" list); 0.25.43-0.25.49 (WinUI mixed lots, Finalise warning, central copy, shared lists); 0.25.50-0.25.59; 0.26.3 Size box; 0.26.5 printout and About; 0.27.0 email checks. Also the older "Still to check" items (Gmail failure paths, exe-only copy, WinUI backups; a real printer passed 2026-12-17).

**Still to build (production bar):** Stage 4 (finalised sheet to rows, name key, weighted average, sale / fee / distributed / mixed-lot counting rules, with tests); Stage 0 inventory scans (A: finalised files on the Lenovo, C: PC facts on both PCs); WinUI installable on the HP (D2, needs a certificate the HP trusts); the final regression pass on both PCs; then the PostgreSQL stages. Optional features not started: cheapest-supplier highlight, Print / PDF for Total Overview and By Species, price trend per species.

**Jack's side:** Samba test from the HP; move the Linux Dell to a cable and tell Claude the new address (each PC's central-folder path then changes); buy the backup drive; before the Lenovo uses the real share for good, move its old test days out of `C:\BalancingAct\data\history`, delete `C:\BalancingAct\data\central_sent.txt`, and move any test finalised days out. The central folder currently set on the Lenovo is `\\TAILSCALE IP\fbm`.

### Version history (newest first; "not yet tested" notes are as written at the time)

**v0.27.0:** several email addresses per supplier (first = To, rest = Cc) and "Don't email" (permanent in Manage Names, plus a per-run tick on the Email Notes screen). **v0.26.5:** printout supplier total = bold + thin black line only (band and thick rule removed); Win32 About shorter and grouped. **v0.26.4:** Excel export (a sheet per report); printout supplier totals bold + band + thick rule, species totals plain. **v0.26.3:** Print Preview Size box (25%-200%). **v0.26.2:** fee and distributed lines skip the unusual-price check. **v0.26.1:** WinUI Print Preview is a full-window scrolling panel. **v0.26.0:** Find box in Manage Supplier / Species Names (both apps). **v0.25.60:** "Saved <time>" in the status bar, PC name in the title bar, and the newer-copy warning at Open (both apps). Checks: Testing.md "0.25.60 checks". **v0.25.59:** Win32 Manage Names closes on Esc from any control. **v0.25.58:** smaller Print Preview heading, bigger page. **v0.25.57:** second attempt at the WinUI Print Preview size (width limit lifted in two places). **v0.25.56:** bigger Breakdown Report text; Book Total line shows debtor + cash = total. **v0.25.55:** the shared-lists memory belongs to one central folder (switching folders no longer replaces this PC's lists). **v0.25.54:** WinUI Print Preview page is bigger. **v0.25.53:** WinUI central-folder box moved to Data & about; plain-colour drop-down menus (best attempt). **v0.25.52:** fixes a slip in 0.25.51 (mixed lots left out of the combined sync). **v0.25.51:** one 3 second check instead of two 4 second ones when the central folder is not reachable. **v0.25.50:** the central-folder check gives up after 4 seconds (the app no longer hangs at start-up with Tailscale off) and the automatic-sync pause follows the folder setting. **v0.25.49:** shared name lists: names.txt and mixedlots.txt are kept in step between the PCs through `<central>\shared\` (take / send / combine, never blocks). Checks: Testing.md "0.25.49 checks".

**v0.25.48:** Australian spelling on screen (Finalise, Finalised, unrecognised). Checks: Testing.md "0.25.48 checks".

**v0.25.47:** Esc cancels the Settings and Finalize Day windows (Win32). Checks: Testing.md "0.25.47 checks".

**v0.25.46:** from testing 0.25.45: Enter clicks OK in the Settings and Finalize Day windows (Win32); the Settings colour no longer takes a tinted pixel (it once turned pale blue); a central record replaced by a correction is kept in `history\replaced`; reworded "different record" message. Checks: Testing.md "0.25.46 checks".

**v0.25.45:** Finalize copies each finalized day to the central folder on the Linux Dell (never replacing a different record), plus File > Copy Finalized Days to Central Folder to catch up (both apps). The Linux Dell's Samba share is set up and passes the home-network test from the Lenovo; the Tailscale test (from home) and the HP test are still to do. Not built or tested by Jack yet. Checks: Testing.md "0.25.45 checks". Still to build from the agreed plan: shared names.txt / mixedlots.txt on the Linux Dell, "Saved <time>" and the newer-copy warning at Open, PC name in the title bar.

**v0.25.44:** Finalize warns when entry dates differ from the Finalize date (both apps). Not built or tested by Jack yet. Checks: Testing.md "0.25.44 checks". The two-PC production plan agreed today is in "Plan agreed with Jack, 2026-12-09" below.

**v0.25.43:** WinUI now knows mixed lots (new `Forms/MixedLots.cpp`; Manage Names Lot type; no price check; names.txt kept clean). Not built or tested by Jack yet. Checks: Testing.md "0.25.43 checks (WinUI)". (Shared lists since 0.25.49.)

**v0.25.42:** autocomplete leaves a complete alias alone ("x" no longer becomes "Xmas Crabs"), no re-complete after a typed space ("cala x"); integration smoke test fixed for the new-species question. Checks: Testing.md "0.25.42 checks".

**v0.25.41:** Win32 Settings window label and radio-button grey bars fixed (same method as the main window). Checks: Testing.md "0.25.41 checks".


**v0.25.40:** names that look like mixed lots skip the "did you mean" question (Win32).


**v0.25.39:** mixed lots get no unusual-price marks (Win32; WinUI with its mixed-lot work). Checks: Testing.md "0.25.39 checks".


**v0.25.38:** the mixed-lot suggestion ignores H&G (see CHANGELOG). Mixed lots otherwise as v0.25.37 below.


**v0.25.37:** mixed lots, Win32 only (own file `mixedlots.txt`, new-species question at entry, Manage Names Lot type row). **Not yet in the WinUI edition** (it still adds every new name to `names.txt` silently and does not read `mixedlots.txt`): next step. Open: how `mixedlots.txt` is shared between PCs (same folder rule as `names.txt`, to be decided with the second-PC install). Checks: Testing.md "0.25.37 checks".

**v0.25.36:**

**v0.25.36:** D6 step 5 (WinUI Manage Names moved to its own file, no behaviour change; Jack builds and checks Manage Names still works). Next, agreed with Jack 2026-12-07: mixed-lot flag, stored in a SEPARATE private file, never in `names.txt` (so autocomplete is not polluted); design questions open (see chat).

**v0.25.35:**

**v0.25.35:** Win32 Data Entry: field names as placeholders inside the boxes (label rows removed, list taller), Reconciliation caption lifted. Checks: Testing.md "0.25.35 checks".

**v0.25.34:** Win32 tidy-up step 2 (minimum window size, equal button row, centred labels). Still to do: list row heights across tabs (waiting on Jack's answer about the taller Total Overview / Breakdown rows). Checks: Testing.md "0.25.34 checks".

**v0.25.33:** Edit > Change Date of All Entries (both apps). Jack's 0.25.32 label-bar fix confirmed: grey bars gone on first open. Checks: Testing.md "0.25.33 checks".



**v0.25.31:** Win32 label bars removed (step 1 of the Win32 tidy-up; spacing/fonts not touched). Checks: Testing.md "0.25.31 checks".

**v0.25.30:** list-blank-after-open fix from the paint log (list no longer drawn early). Combos drew correctly in the 0.25.29 log. Needs Jack's several-opens test.

**v0.25.29:** `/paintlog` diagnostic for the Win32 repaint problems (list blank after opening a file; combos after resize). Waiting for Jack's paintlog.txt before any further fix.

**v0.25.28:** combo workaround now also repaints the combo's child edit (from Jack's resize recording). If the boxes still break, next step is the logging diagnostic build.

**v0.25.27:** printout: single black line between last supplier Total and GRAND TOTAL.

**v0.25.26:** combo workaround also after resize (guess). 0.25.25: list stays drawn on resize (confirmed by Jack).

**v0.25.25:** no stray divider stub above GRAND TOTAL in the printout. Win32 list blank/partial paint (after open, and after resizing the window) still open: 0.25.24 is the first attempt; if resizing still breaks it, the first suspect to remove is the v0.25.19 "last column fills" call in MainWindowLayout.cpp.

**v0.25.24:** Win32 entries list repaint after load/layout (guess for the blank list seen after opening a file). Not confirmed: needs several launches/file opens to judge.

**v0.25.23:** printout total rows have no Supplier|Species divider (long names run across).

**v0.25.22:** printout grid lines darker; no extra line between suppliers. 0.25.16-0.25.21 tested on Jack's machine and working.

**v0.25.21:** By Species ignores $0 and fee rows in price figures, Kgs excludes fee rows, new Weighted Avg column; separate date style for the entries list. Checks: Testing.md "0.25.21 checks".

**v0.25.20:** dates in the entries list follow Settings > Date format in both apps; WinUI list columns rebalanced (Species wider); Win32 last list column fills the width. Checks: Testing.md "0.25.20 checks". **Asked, not done:** make the Win32 layout look tidier like WinUI (first step: the grey label bars; WinUI-style rounded controls are not possible without a rewrite). Jack said leave the WinUI Reconciliation panel and Type column alone.

**v0.25.19:** the current-book box moved next to Start Book... in both apps (layout only). Checks: Testing.md "0.25.19 checks".

**v0.25.18:** Win32 build fix for 0.25.17 (missing include in `HandlingFeeReviewWindow.h`); the 0.25.17 text below still applies.

**v0.25.17 (2026-12-01, not yet built or tested by Jack):** the Win32 Finalize Day popup now has the same "Handling fees?" tick list as WinUI (new `src/forms/HandlingFeeReviewWindow.cpp`); replaces the 0.25.16 one-line warning. Checks: Testing.md "0.25.17 checks".

**v0.25.16 (2026-12-01, not yet built or tested by Jack): line type for Sales History.** Entries can be Sale / Handling fee / Distributed ($0): optional 11th `.fbd` field, price 0 = Distributed, right-click "Mark as handling fee / sale" on several rows at once, a Type column, a Finalize review of holder-supplier rows (default Inlet Co; the list is a setting in both apps) with fee-looking rows pre-ticked (WinUI; Win32 warns and leaves them unclassified), 16 new tests (386). Totals, balances and reports are unchanged. Files saved with a classified row cannot be opened by v0.25.15 or older. Checks: Testing.md "0.25.16 checks". **Next on this thread:** mixed-or-combined lot flag in Manage Names, then the shared-names-file save check, then PostgreSQL Stage 0 (needs Jack's approval).

**v0.25.15 (2026-12-01, not yet built or tested by Jack):** Kgs enforced to one decimal place in entry and in the `.fbd` loader (Jack's rule). Run `tools\check_kgs_decimals.ps1` before installing. Checks: Testing.md "0.25.15 checks".

**Latest (2026-12-01):** v0.25.12-0.25.14 tested OK on Win32 by Jack: Breakdown cell borders on screen, Esc clears a Filter box, cell borders on the Breakdown printout / PDF / preview (shared renderer). Still to test: the same Esc in the four WinUI Filter boxes, WinUI print borders, `dotnet test`. D6 steps 1-4 are done; the next D6 piece is not chosen yet. GitHub is at 0.25.8 (0.25.9-0.25.14 not pushed).

**v0.25.1 built and tested "working" by Jack 2026-11-29 (the Filter-box caret fix; the other 0.25.0 checks are listed in Testing.md).** **v0.25.0 (B3/B4):** B3 WinUI filter boxes on Overview / Breakdown / By Species (plus a Breakdown double-click fix in both apps) and B4 start-up behaviour setting (WinUI). Everything from 0.24.6 to 0.24.16 (crash recovery, half-typed row recovery, backups warning, Finalize wording, Win32 text size, push guard, history clean-up) was tested OK by Jack on both apps except the items still open in Testing.md. Still open: Win32 Species/Supplier combo glitch (diagnostic build planned after the testing is finished).

**Older note (v0.24.5, 2026-11-25):**

**v0.24.x (email notes and signature) tested OK by Jack on both apps, 2026-11-25.** What is in it: a per-supplier notes dialog shown every time before the emails are made (NOT SOLD / UP / DOWN, free text, starts blank, Skip asks first if notes were typed); a signature kept separate from the sign-off (several lines, under the sign-off); a warning before a second set of emails for the same sheet. WinUI and Win32 both have all three. Gmail drafts are the mode in daily use. **Still to check (needs the other machine):** whether mailto and .eml mail programs add their own signature on top of ours (Testing.md "v0.24.0 checks"). v0.24.4 (Win32 Settings > Email page was cut off) is written, not yet run by Jack.

**Before that:** v0.23.4 (WinUI Restore from Backup, MinGW/CMake builds removed) and v0.23.3 (Phase A housekeeping) tested OK; Win32 and WinUI regression passes clean (2026-11-23); WinUI Print dialog, Undo Delete, About, Recent Files, window position and Export to CSV done (v0.23.1-0.23.2). Both apps share `src/`, `version.h` and the data folder `C:\BalancingAct\data`; WinUI is the main app, Win32 is still used (D1). 353 unit tests.

Older status notes (v0.10 to v0.23.2) were moved to `ROADMAP_ARCHIVE.md` on 2026-11-25.

**Design note to settle with the shared-repository (Postgres) work - names, aliases and emails are reference data (Jack, 2026-11-06; no actual lists belong in this file or the repo):**
- Eventually shared tables (suppliers with email, species, aliases) read by every machine and by the analysis side; `names.txt` / `emails.txt` are the simple version of the same data.
- Put all reading/writing of them behind one small data-layer interface (file today, database later) so the location becomes a setting; both apps already share `src/data`. DECIDED (Jack, 2026-11-06): `names.txt`, `emails.txt`, `settings.txt` and `recent.txt` live in `C:\BalancingAct\data` (v0.13.1, Win32; WinUI reads the same `emails.txt`, reads `names.txt` too from step 9).
- Keep a local cached copy per PC so a machine still works when the share/server is down (the Win 7 box especially).
- Several machines: adding a name should read-merge-write atomically (adds combine); rename/merge is riskier, so allow Manage Names on one PC only.
- Installed under Program Files, nothing may be written beside the exe: autosave, settings, recent files, backups, history and these lists all move to a ProgramData (or AppData) folder at install time - separate roadmap item.
- Analysis wants more than clean spelling: never delete aliases (old files map through them on import); room for dates/retired flags; many names embed a form (frozen, smoked, live, whole, H&G, fillets), so later split into base species + form.

## Plan agreed with Jack, 2026-12-09: going to production with two PCs, then PostgreSQL

Facts: production has not started; neither app is on the HP yet (only the Lenovo has test sheets). Both PCs can finalize a day; a day often STARTS on the HP and FINISHES on the Lenovo (sometimes at home). Staff are not technical, so it must be easy. The Linux Dell (PostgreSQL box) and the 2008 R2 server are both on 24/7; the 2008 R2 box holds no data. OneDrive is already shared by both PCs (one account). Jack wants a backup hard drive. Both apps go on the HP (Win32 preferred by Jack; staff who have seen WinUI prefer it).

Decisions:
- **Files stay local-first** (entry, autosave and Finalize never depend on a network or on PostgreSQL). No live sync, no background copying: the Linux Dell must not be hit all the time.
- **Mid-day handover = Save As to the shared OneDrive folder, Open on the other PC** (already works). Autosave and `C:\BalancingAct\data` must never be inside OneDrive. Safeguards (BUILT in v0.25.60, waiting for Jack's checks): the status bar shows "Saved <time>" (from the file itself, no format change); the PC name in the title bar; a warning when opening a file while this PC has a NEWER copy of the same day. Staff rule: save to the OneDrive folder, wait for the green tick, then open on the other PC; set the folder to "Always keep on this device".
- **Finalize** saves locally as now, then copies the finalized file to the central history folder on the Linux Dell (best effort, never blocks Finalize, never overwrites a DIFFERENT file for the same date; if the Linux Dell is off it says "not copied yet" and a catch-up menu item copies the missing days later).
- **Finalize warns when entry dates differ from the Finalize date** (Jack agreed; this is the 17b policy in the PostgreSQL proposal, default = warn).
- **Finalized data stays on OUR server, not in Microsoft's cloud (Jack, 2026-12-09).** OneDrive is used ONLY to carry the working sheet between the two PCs (Save As there, Open on the other PC; Jack already does this). Finalized history, `names.txt`, `mixedlots.txt` and the database live on the Linux Dell. An idea to put all shared files in OneDrive was considered and declined for this reason.
- **Central folder on the Linux Dell** (plain Samba share, standalone Samba account, not joined to the 2008 R2 domain; reachable from the office LAN and Tailscale only). It holds finalized history, `names.txt` and `mixedlots.txt` (each PC keeps a local copy and works without the Linux Dell; adds are read-merge-written). Needs Jack's approval to install Samba and open the firewall port; commands to be written for Jack to run. Only a plain file copy to the share is relied on (the lock / rename / dead-connection tests of the heavier design are not needed). Fallback if Samba disappoints: a cheap NAS.
- **PostgreSQL does NOT block production.** Finalize never depends on it and the files are the source of truth, so going live first loses nothing: the database loads every finalized day from the central folder later. Keep test sheets out of the live history folder; start the HP with an empty `history\`.
- **libpq** is Jack's lean; decide after Stage 0 step C5. **Backups:** Jack will get an external drive (files + a pg_dump).
- **Dropped for now** (build only if it hurts): background sync to the Linux Dell, take-over / read-only mode, offline compare-and-merge, the original-file archive and conflict labels, a per-day lock.

Plain-words glossary for the PostgreSQL proposal's stages: **Stage 0** = read-only inventory (A: finalized files; C: PC facts such as Windows version, Tailscale, ODBC driver; B: the Linux Dell). **Stage 4** = code and tests with no server (finalized sheet -> rows, the name key, weighted average, sale / fee / distributed / mixed-lot counting rules).

Production bar (before the HP goes live; DONE: Finalise date warning, Finalise copy + catch-up, shared names, Open-time warnings and PC name. STILL OPEN: both apps installable on the HP, Stage 4 / Stage 0, the regression pass, the unticked checks, backup drive. Full list as agreed 2026-12-09): Finalize date warning; Finalize copy to the Linux Dell + catch-up item; shared names with local copy; Open-time "Saved <time>" + newer-copy warning + PC name in the title bar; both apps installable on the HP (WinUI needs a certificate the HP trusts, D2); the Regression pass on the final build on both PCs; the unticked 0.25.15-0.25.17 checks; backup drive. Order: Finalize warning -> Samba share + Finalize copy -> shared names -> Open warnings / PC name -> Stage 4 -> Stage 0 A (Lenovo) and C (both PCs) -> PostgreSQL stages.

## Next, in order (full audit 2026-11-20, v0.23.2)

The old "Next" list (split stages, WinUI prototype steps) is finished or history; it is in `ROADMAP_ARCHIVE.md` and `CHANGELOG.md`. This is the plan from here. Each phase can be done in any order unless a note says otherwise.

**Phase A - housekeeping (ALL DONE, closed 2026-11-25)**
- A1. DONE (checked on GitHub 2026-11-25). Root-folder duplicates of `FishBalanceCore.h` and `FishBalanceWin32IO.h` are OLD copies (1,739 vs 2,503 lines for Core). Nothing builds from them (`main.cpp`, `src/` and the tests all include the `src/` versions), but a future include could silently pick up stale code. `FishBalanceControlLimits.h` at the root is an identical copy. Delete the three root copies (`git rm`); `tools/fbd_breakdown.cpp` already builds with `-I src/core`.
- A2. DONE (checked on GitHub 2026-11-25). The `docs/` folder holds older copies of `CHANGELOG.md` and `ROADMAP.md` (about 130 lines behind). Decide whether it is needed; if not, delete it so there is one source of truth.
- A3. DONE (checked on GitHub 2026-11-25). `COMMIT_MESSAGE.txt` is stale (still v0.13.0); `push_update.ps1` builds the message from `CHANGELOG.md`. Delete it.
- A4. DONE v0.23.3. The shared data folder was defined twice: `DataDir()` in `AutosaveShared.h` (used by WinUI) and `GetSharedDataDir()` in `Storage.cpp` (Win32). Unify so the two apps cannot drift apart.
- A5. DONE v0.23.3. Docs drift: audit finding F7 (data beside the exe) is done in practice - the data lives in `C:\BalancingAct\data` (v0.13.2) - so mark it closed (a hard-coded path rather than `%LOCALAPPDATA%` is the decision on record); `README.md` / `ARCHITECTURE.md` should describe the WinUI edition and `winui/`; `AuditFindings_2026-09-30.md` open-items table to be refreshed.
- A6. DONE (Jack, 2026-11-23: Win32 and WinUI clean). A "Regression pass" of 13 checks is now at the top of `Testing.md` (v0.23.3). `Testing.md` was cleaned up in v0.24.5: the old per-version lists are gone and 19 checks that only Jack can do remain under "Still to check".
- A8. ~~Remove the real saved sheet from the public GitHub history~~ - **DONE 2026-11-27** (history rewritten and force-pushed; `push_update.ps1` also blocks `.fbd`/data/secret files). See SecurityHardeningRegister item 21 and DevelopmentWorkflow "Git history cleanup".
- A7. DONE v0.23.4: `build_mingw.bat`, `CMakeLists.txt` and `CMakeSettings.json` removed (never run by Jack); MSVC is the build. Docs updated. Jack deletes the three files (command in the delivery message).

**Phase B - WinUI catch-up (the app Jack will use daily)**
- B1. DONE v0.23.4 (tested OK by Jack 2026-11-25). Restore from Backup (file picker in `backups\`, safety snapshot of the current sheet first).
- B2. Crash-recovery named file. (The "exit exception" seen when running WinUI under Visual Studio is thrown from VS's own XAML inspector, `WinUITap.dll`, with no app frames in the stack; Jack saw it twice, 2026-11-23. Not pursued unless it shows when run outside the debugger.)
- B3. ~~Filter box on Total Overview, Breakdown and By Species in WinUI~~ - **DONE v0.25.2, tested OK by Jack 2026-11-29**.
- B4. ~~Start-up behaviour setting~~ - **DONE v0.25.2 (WinUI), tested OK by Jack 2026-11-29**: Resume / Ask if the sheet is from an earlier day (default) / Blank. Win32 not done (a later, cheap port).
- B5. Dark theme (WinUI only).
- B6. Check the WinUI menus against Win32 once more after B1-B3 (Email All Suppliers is on a button, not in a menu).

**Phase C - new features (both apps share the logic in `src/`)**
- C1. Highlight the cheapest supplier per species.
- C2. Print / PDF for Total Overview and By Species (only Breakdown prints today).
- C3. Price history / trend per species (needs a storage decision first: a database or the existing `history\` files; spec below).
- C4. Ideas, not scoped: multi-sheet comparison, sheet-level notes, a Today dashboard tab, double-click `.fbd` association.

**Phase D - delivery and robustness**
- D1. **Decided 2026-11-20: WinUI is the main app; Win32 is still used.** New features go in `src/` (shared) and WinUI first; Win32 gets them when it is cheap (shared code) and otherwise bug fixes only. F16-F22 (D3) are therefore low priority.
- D2. Installer / packaging: the WinUI package is signed with a temporary key, so it only installs on this PC through Visual Studio. A second machine needs a proper signing certificate or a different packaging route.
- D3. If Win32 stays: F16-F22 as one small stage (unchecked window-creation results, message-loop error, main-window position not clamped to monitors on restore, no `WM_DPICHANGED`). WinUI already checks the saved position is on a screen.
- D4. DONE (checked 2026-11-20): the Google project's audience is **Internal** (own Workspace organisation), so sign-in does not expire after 7 days and no Google verification is needed. Only accounts on that domain can sign in. Do not click "Make external".
- D5. (Update 2026-11-29: out-of-process UI tests exist now, `tests/ui_automation/`, 4 passing; see Testing.md.) Test coverage: `src/` logic is covered (353 tests) but WinUI-only code (settings, recent files, window placement, dialogs) has none. Move the logic that can be tested (recent-list handling, placement validation) into `src/` with tests when it next changes.
- D5a. **UI-test helper cleanup (audit 2026-12-01, not started; small).** `DumpTree` and `Find` live inside `tests/ui_automation/FilterBoxTests.cs` as private helpers, so every new test class would copy them. Problems found by reading the code: (1) the dump is built in memory and written once at the end, and one element that throws while being read (a stale element, `IsOffscreen`) aborts the whole dump, leaving only "dump failed" and losing the useful part; (2) `ui_dump.txt` is appended to on every failure and never cleared, so old and new dumps mix; (3) it walks every element of the window with no cap, which can be slow when a sheet with hundreds of rows is open; (4) `ShowTab` calls it after a single immediate look, before the retry that `Find` does, so a passing test can still write a misleading dump. Fix when the next UI test is added (the line-type right-click and Finalize review are good candidates): move `Find`/`DumpTree`/`ShowTab` into one shared helper class, read each element in its own try/catch, cap the element count, start each test run with a fresh file, and dump only after the retry has failed. Cannot be compiled by Claude (no .NET SDK), so Jack builds it.
- D6. **IN PROGRESS (started 2026-11-29, v0.25.7): step 1 Settings dialog done and tested OK by Jack 2026-11-29 (`Forms/SettingsDialog.cpp`); step 2 start-up/recovery/autosave moved in v0.25.9; v0.25.10 adds unit tests for its decisions (D5), tested OK by Jack 2026-11-30; step 4 summary tabs + shared filter moved in v0.25.11 (`Forms/SummaryTabs.cpp`, tested OK by Jack 2026-12-01) (`Forms/AutosaveRecovery.cpp`, tested OK by Jack 2026-11-29). Next: the three summary tabs + shared filter, Manage Names, Print, Drill-down, About.** WinUI should be layered like Win32 (it already shares core/data/services in `src/`; its forms layer is the problem). `winui/.../MainWindow.xaml.cpp` was about 4,500 lines in one file and is about 4,090 after the first three pieces (checked 2026-12-01); split it into `winui/.../Forms/` pieces (Manage Names, Settings, Print, About, Drill-down) one dialog at a time, starting next time one of them is edited. Decided 2026-11-20: WinUI is the main app, Win32 stays in use. Keep the unity-include rule for `PrintJob.cpp` / `ReportRender.cpp` / `Email.cpp` / `CsvExport.cpp` in mind (they are included in this file, not project items).

**Phase E - later / only if decided**
- E1. Multi-machine, shared hosting, encryption (Bucket C, designed in `NETWORK_ARCHITECTURE.md`, nothing built).
- E1a. DONE v0.24.0-0.24.3 (both apps; tested OK 2026-11-25): per-supplier email notes dialog, separate multi-line signature, already-emailed warning, Skip asks before discarding typed notes. Open question: whether mailto / .eml mail programs add their own signature on top of ours (Testing.md v0.24.0 checks).
- E1b. **Stock tracking: received (manifests) vs sold vs not sold - FLAGGED FOR A v2 DISCUSSION (Jack, 2026-11-23: "too complicated at the moment").** Background: fishermen send manifests (paper or electronic, every supplier a different layout: kgs per species only, or boxes + kgs, or kgs + boxes + sizes + grades); Jack checks them before the sale starts, unsold fish is sold the next day, the day after, or (frozen) much later, and at the end of the day a not-sold list is made and used to reconcile that what was received equals what was sold. The app has only the sale lines, so it cannot know what is unsold. Design sketch (not agreed, not started): a stock file in the data folder with one running balance per supplier + species; a Received entry section (kgs per species from the manifest, boxes / sizes / grades only as a free-text note); Finalize Day takes the day's sales off the balance (so a sale of fish that arrived days ago still counts); each supplier's email lists their current balance as "not sold"; an end-of-day check compares the physical count with the balance and flags any species that differs. Limits: a total per supplier + species, not per lot; negative balance is flagged, not guessed; frozen vs fresh kept apart by species name ("Snapper (frozen)"); electronic manifests could later be pasted or imported. Needs a decision on the file format first, and both apps would have to read it. Interim: the per-supplier "Not sold" note at email time (see CHANGELOG once built).
- E2. **1.0** only when Jack decides it is ready for prime-time release. Suggested bar: Phase A done, Phase B done, the Testing.md regression pass clean on both apps, a second-machine install working (D2).

## Not built yet

- **Price history / trend per species** (item 5 spec below) - table first, chart second.
- **Highlight cheapest supplier per species** (Breakdown or By Species tab).
- **Print / PDF for the Total Overview and By Species tabs** - only Breakdown prints today.
- ~~Filter / search on the summary tabs~~ - done in v0.19.0 (Win32) and v0.25.0 (WinUI, tested OK 2026-11-29).
- **Multi-machine, encryption, shared hosting (Bucket C)** - designed in `NETWORK_ARCHITECTURE.md`, nothing built.
- **Encrypting `.fbd` / `emails.txt` / `settings.txt`** - v2 only; plaintext by decision for v1.
- **Audit items still open** (`AuditFindings_2026-09-30.md`): F7 (data files live next to the exe, not in
  `%LOCALAPPDATA%`), F16-F22 (unchecked Win32 call results, message-loop error, no monitor clamp for the main window
  on restore, no `WM_DPICHANGED`). The F16-F22 group is Win32 plumbing that WinUI 3 would replace - skip if that goes ahead.
- **Ideas, not scoped:** multi-sheet comparison, sheet-level notes, a Today dashboard tab, double-click `.fbd` file
  association, an installer, a dark theme (built then removed in 0.9.34-0.9.39).

## Known problems

- **Win32 repaint glitches (combo boxes drawn in pieces; entries list blank after opening a file or resizing) - PROBABLY FIXED 2026-12-02, one clean test session.** Found with the opt-in `/paintlog` diagnostic (v0.25.29): (1) the combo's text area is a CHILD edit control that the old workaround never repainted (fix in 0.25.28, `FixComboBoxFirstPaint` now reaches the children); (2) after opening a file the list was drawn at once and the tab control behind it then repainted the list's rectangle over it, with nothing asking the list to draw again (the early draw I added in 0.25.24 made it worse; fixed in 0.25.30 by only marking the list for repaint). Older history: four code fixes (0.9.42-0.9.46) and a clip-style experiment (0.10.10, reverted in 0.10.11) did not cure it; do NOT retry the window clip-style flags without a log. Keep watching over the next few days; `/paintlog` stays in (`FishBalanceManager.exe /paintlog` writes paintlog.txt in the data folder; nothing happens without the flag). WinUI never had it.
- (Removed v0.23.4: the MinGW and CMake builds. Only MSVC is built.)

## Decisions on record

- Versioning: the split and its fixes are 0.10.x; next feature 0.11.0; 1.0 = release-ready.
- Layering (`src/README.md`): forms -> services -> data -> core; nothing points back up. No Windows UI call in core/data/services.
- Every new `.cpp` goes into both build paths (`build_msvc.bat`, `tests/win32_integration/run_integration_tests.ps1`).
- Sequencing changed: the original plan did the multi-machine work (Bucket C) before the `main.cpp` split. In practice
  the split is being done first; Bucket C will be shaped by the split code rather than the other way round.
- Finalize Day: workflow, rules and design are in `BUSINESS_RULES.md` and `CHANGELOG.md` `[0.9.40]` (built; not detection-based).
- Outlier price flag: Tukey fences, IQR floor of 20% of the median, silent flag, live per species/day - see `CHANGELOG.md` `[0.9.19]`-`[0.9.23]`.

- 2026-11-04: both apps stay. The Win32 app is the main app and the common denominator (WinUI 3 cannot run on Windows 7 or Server 2008 R2, and needs Windows 10 1809+). Whether the Windows 7 box and/or the 2008 R2 DC will run the app, or Postgres, is undecided ("might / might not"): keep Win7-kernel compatibility cheap (no Windows 10-only API without a fallback, e.g. POSIX rename needs the retry fallback) but do not test on Win7 until Jack decides. Features needed by every machine go into Win32 first; WinUI is an optional front end on 10/11 machines.

## Explicitly decided against (for now)

- **GST toggle** — not needed; fresh fish is GST-free in Australia.
- **Automatic/SMTP email sending** — deliberately avoided; would require
  storing email credentials in the app, which is a bigger security surface
  than this tool should take on. The mailto-draft approach (open in your
  own email app, review, send yourself) was chosen instead.
- **Full keyboard shortcut set** (Ctrl+S, Ctrl+P, etc.) — considered
  early on and declined in favor of other priorities; could revisit later
  if wanted.

## Specs for features not yet built

(Carried over unchanged from the old "Next up" list, so the item numbers 5, 6, 8, 9, 10 and the cross-references between them
are the old numbers: item 3 = Finalize Day, item 7 = outlier warning, both built - see `ROADMAP_ARCHIVE.md` and `CHANGELOG.md`.)

5. **Price history/trend per species over time — fleshed out
   2026-09-04, core questions answered, business model corrected
   2026-09-05.** Originally just "a new tab showing how a species'
   price moved over time"; now specified:
   - **Corrected understanding of what this app actually models (see
     BUSINESS_RULES.md's new "Business model" section)**: this is a
     seafood *agency*, not a buy-and-resell wholesaler. Suppliers send
     fish on **consignment**; the agent prices and sells it on the day
     to achieve the best possible result, then accounts back to the
     supplier for what was achieved. `Price` is the market price
     *achieved* selling a supplier's consigned fish - there's no
     separate purchase cost and resale markup to reason about, just one
     price. An earlier draft of this spec incorrectly framed this as
     "cost-tracking to inform a markup decision" - wrong on two separate
     passes before being corrected here.
   - **Actual purpose**: market-rate benchmarking to inform *today's*
     pricing decision - "what have we achieved for this species
     recently, so I know what to aim for today" (Jack: "I just want the
     ability to look at past data to make a determination on what I can
     sell a product I have for" - now correctly understood as "what
     price to achieve when selling it," not "what markup to add to a
     cost"). Explicitly **not** a margin/markup calculator - there's no
     margin to calculate in a consignment model.
   - **Species-only vs. species+supplier drill-down: confirmed both.**
     Both views matter for a pricing decision - the overall trend
     for a species, and the ability to compare what different suppliers
     have been charging for it.
   - **Date range presets (7/30/90 days + custom): confirmed.**
   - **UI placement — decided differently for the two purposes
     (2026-09-05), per the new principle in ARCHITECTURE.md:**
     - **Purpose #2 (bounded occurrence history / rare-species
       lookback): confirmed NOT a tab.** Jack's own reasoning: this
       isn't part of the app's primary purpose (balancing today's sale -
       no lost product, no wrong price, no wrong supplier attribution),
       it's an occasional lookup, and shouldn't complicate the daily
       tab row. **A menu item opening a popup window instead** - the
       same pattern already used by Manage Names and Print Preview
       (`ManageWndProc`/`PreviewWndProc` in `main.cpp`, both disabling
       the main window while open). Working name: "Tools > Species
       Price Lookup" or similar - exact naming/menu location not yet
       decided.
     - **Purpose #1 (today vs. yesterday/last week/last month/last
       year, trend): placement still open.** Jack called this
       "worthwhile to see how we did today," which is closer to the
       app's core daily-review purpose than purpose #2 is - not
       automatically assuming this is secondary tooling too. Could
       reasonably be its own tab, or integrated into an existing one
       (Total Overview? By Species?), or also a menu item - needs a
       specific decision, not inferred from purpose #2's placement.
   - **Table vs. chart: confirmed both are the real target** (not chart
     as an optional stretch). Still sequenced as two increments rather
     than one big build: **v1 = table** (Date / Avg / Min / Max / Total
     Kgs, filterable by supplier), since it's lower-risk (this app has
     zero charting infrastructure today - a line chart is a genuinely
     new kind of UI element, the first non-ListView visual component in
     the app) and delivers real value on its own the moment the
     underlying data layer exists. **v2 = chart**, built on that same
     proven data layer once v1 is working and tested, not built from
     scratch alongside it.
   - **Raw entries vs. daily aggregate**: proposed default (Jack didn't
     give a firm answer) - show the daily aggregate (avg/min/max) as the
     primary trend view, since that's what answers "what's the range
     I've been paying", but make the underlying individual entries
     visible on drill-down (e.g. selecting a specific supplier+date)
     rather than only ever showing blended numbers - "I paid Ilford $8
     last Tuesday" is exactly the kind of concrete, recent fact useful
     for an actual pricing decision, and a pure aggregate would hide it.
     Worth Jack's explicit confirmation before building, since this is
     Claude's proposal, not something he directly specified.
   - **Two purposes, clarified 2026-09-05 then unified 2026-09-05 -
     genuinely the same underlying query, not two separate builds:**
     1. **Fixed-period comparison**: "how does Species X today
        compare to last week/month/year" - for species sold regularly
        enough that there's data at each of those fixed offsets.
     2. **Bounded occurrence history**: refined from an earlier, narrower
        framing ("what price did we achieve last time") to the real
        want - "3 months ago Species X got $32, 6 months ago it was
        $45" - the *full* history of occurrences within some practical
        search window, not just the single most recent one. Jack
        confirmed he won't know a useful starting point (that's the
        whole problem - not knowing when it was last sold), so the
        window needs a practical **upper limit** rather than a precise
        target date - Jack's proposal: search back through the current
        calendar year.
     - **Realization: #1 and #2 are the same query**, just called with
       different window widths. Both are "show occurrence history
       (grouped by date, with avg/min/max/kgs) for species X within
       date range D, optional supplier filter" - #1 uses narrow,
       specific windows (this week / equivalent week last month/year)
       because dense recent data is expected; #2 uses one wide window
       (see below) because the data is sparse and the exact dates are
       unknown. One data-fetch capability, not two.
     - **"Sale" terminology - now correctly resolved** (an earlier
       version of this note had it backwards): "what price did we
       **achieve**" is exactly the language of a consignment agency -
       the price achieved *selling* a supplier's fish on their behalf,
       not a purchase negotiation (there is no purchase in this
       business model at all - see BUSINESS_RULES.md's "Business model"
       section).
     - **Search window: confirmed.** Rolling window (not calendar year),
       defaulting to 12 months back from today, with a user-adjustable
       control to make it longer or shorter (not hardcoded to 12).
     - **Proposed unified UI**: the same date-range control already
       spec'd for purpose #1 (presets + custom) does double duty for
       both purposes - selecting a species with a narrow range serves
       #1 (period comparison), a wide range (defaulting wide, e.g. last
       12 months, when the user doesn't know how far back to look)
       serves #2 (full occurrence history), and the result is always
       "every occurrence found within the selected range, most-recent-
       first" - no separate mode to pick.
     - A hard technical ceiling on the search window (something far
       larger than any realistic business need, e.g. a few years) is
       still worth keeping regardless of the UX default, purely to bound
       worst-case query cost - much more relevant under flat files
       (bounds how many day-files could ever need scanning) than under
       SQLite (cost scales with matching rows, not calendar span).
     - **Architecture argument, sharpened further**: under flat files,
       even a *bounded* year-long backward search for a rare species
       means opening and parsing up to ~365 day-files to find the 2-3
       that actually contain it. Under SQLite, the exact same query
       regardless of window width:
       `SELECT date, AVG(price), MIN(price), MAX(price), SUM(kgs) FROM
       entries WHERE species = ? AND date >= ? GROUP BY date ORDER BY
       date DESC` - fast and indexed, cost scales with how often the
       species was actually sold, not how many days were searched.
     - **Still open**: exact-day vs. rolling-window comparison
       specifically for purpose #1's fixed offsets (today vs. exactly
       7/30/365 days ago, vs. equivalent-week averages) - see the
       earlier note on this, still unresolved.
     - Shares the same underlying data-fetch capability as the trend
       table above - not a separate data layer to build for either
       purpose.
   - **Missing/corrupted day-file within a range**: show what's
     available, note which dates failed, matching how `ParseFbdContent`
     already reports `skippedLines` rather than failing everything or
     silently dropping gaps.
   - **This is the single feature in the roadmap where the flat-file-vs-
     SQLite choice isn't stylistic - it's the concrete difference
     between hand-rolling a multi-file aggregation engine in C++ (open
     every day-file in range, parse each with `ParseFbdContent`, filter
     and aggregate by hand) versus one indexed SQL query
     (`SELECT date, AVG(price), MIN(price), MAX(price), SUM(kgs) FROM
     entries WHERE species = ? AND date BETWEEN ? AND ? GROUP BY date`).
     Worth deciding the architecture question above before starting this
     feature, not after.
   - **Prerequisite if staying on flat files**: the day-rollover feature
     above needs to exist first, to establish a predictable convention
     for which files constitute "history" to search.
   - **Not shared with item 7 below** (outlier warning) - corrected
     2026-09-04: that feature only needs *today's* already-in-memory
     data (`g_entries`), not cross-day history, so it's fully
     independent of this item and the architecture decision above - see
     item 7's own spec.

6. **Highlight cheapest supplier per species** — surfaced on the
   Breakdown or By Species tab.
8. **Print/PDF for Overview & By Species tabs** — currently Print Preview
   and printing only cover the Breakdown tab.
9. **Filter/search on the summary tabs** — currently only the raw Entries
   list has a filter box.
10. **Encrypt `.fbd`/`emails.txt`/`settings.txt` — v2 only, explicitly
    staying as plaintext for v1 (Jack: "for v1 we can keep it as is").**
    Full design finalized 2026-09-05 in NETWORK_ARCHITECTURE.md: a
    shared business-level key (not per-machine DPAPI, which was
    considered and ruled out once multi-machine access became a
    confirmed requirement - see that doc for why), cached locally per
    machine via DPAPI so daily use needs no password typing, with
    distribution and access gated by an AD security group, and a
    physical break-glass recovery copy of the shared password. Also
    covers the future SQLite reporting layer, one scheme for both. Now
    part of **Bucket C** (see "Definition of done" below), not a
    standalone item - sequenced with the multi-machine work since a
    coherent answer needs to cover both together.

## Bucket C: multi-machine, encryption, shared hosting (designed 2026-09-05, not built)

**2026-12-01:** `POSTGRES_INTEGRATION_PROPOSAL.md` revision 3d (adds section 13, Sales History requirements: line classification with a nullable stored type and a compatibility rule, names and mixed lots resolved at query time, calculation populations, first-live-load manifest, one shared query/calculation boundary; frozen architecture unchanged; builds on 3c, supersedes 3b/3a/3: confirmed one-authoritative-day Finalize rule, verified Unfinalize/re-Finalize behaviour, original-file archive, four-class permission tests, Stage 0 prepared and not run; revision 3b was: same-date multi-PC consolidation, Finalize date vs entry dates, single active writer, explicit grants, Stage 0 inventory proposal; earlier revision 3 summary: targeted corrections after Jack's review; uses the new one-decimal kgs rule, `numeric(9,1)`): topology reconciled with the multi-PC plan, incremental ingest vs full reconciliation, repaired permission-test matrix, one-row environment identity, database-as-record ingest state (no local pending file), trading-day vs entry-date semantics, numeric evidence, ODBC deployment notes, decision register and staged plan. DESIGN ONLY - no stage approved; nothing created on the server and no database code written.

**Price Guide questions (Jack, 2026-12-01) and audit findings - NOT yet in the PostgreSQL proposal (advice only, awaiting Jack):** the Price Guide must answer: highest price for species X this year; species X this year versus last year; kg of species X sold this week / month / year; when species X was last sold and at what price; a graph of species X's prices over the year. Audit against the code and docs found: (1) **species/supplier identity** - corrected after checking the entry code: a typed name is resolved against the master list when the box is left (exact, case/spacing/punctuation "snapped" to the list's spelling, or an alias replaced by the name it was merged into; a near match asks; a new name is added), so production data entered with the master list active is mostly already canonical. What remains: names saved before they were in the list, a typo accepted as new, and later Manage Names merge/rename, which rewrites only the open sheet and never finalized history. So the ingest still stores the raw text plus a key computed by the app's own `GroupKey` (so case/spacing variants always group), and the app expands aliases from `names.txt` at query time for later merges (names.txt stays out of Git); (2) **every one of those questions keys on the ENTRY date**, so dateless rows, mistyped dates and Finalize-versus-entry mismatches (proposal 6.1) decide the accuracy of the answers - the policies are now first-order, not later; (3) **history depth - ANSWERED (Jack, 2026-12-01): data begins only when the app is used in production; no import of older data.** Year-on-year comparisons have no data until a year has accumulated, and the Price Guide must say so plainly. Production starts when Jack installs it (his answer). Some sheets in `history\` today are testing and some are legitimate; **Jack will pick the legitimate ones by hand** (list of file dates from the Stage 0 scan), moving test sheets out of `history\` before the first live ingest; the first live ingest should list the days it is about to load and wait for Jack's confirmation. Test sheets must never reach `fbm_live`; (4) a weighted average price (`sum(kgs*price)/sum(kgs)`) is needed alongside the existing simple mean (BUSINESS_RULES: added as an extra figure, never a replacement); (5) **price 0 - ANSWERED: it usually means fish distributed at $0 or handled on behalf of a supplier, not a market price.** Rows with price 0 are stored as they are, left out of every price statistic (highest, lowest, average, graph) and counted separately from kg sold at a price; a **handling-fee row** (booked under the business's own supplier name at a nominal price, species written inconsistently - Jack: "it varies") would also pollute price and kg figures, so a supplier-level exclusion list **does not work** (Jack, 2026-12-01: the same supplier name, used as a holder for products the business buys and sells, carries genuine sales AND handling fees). The marking must be **per row**; the method is under discussion (**APPROVED by Jack 2026-12-01 and BUILT in v0.25.16 (not yet tested by Jack) (Jack: the Finalize review checks the holder supplier "Inlet Co" by default, and the list of holder suppliers is a SETTING so any supplier can be added; the right-click must work on several selected rows at once):** a per-entry line type - Sale (default) / Handling fee / Distributed ($0) - stored in the `.fbd` as an optional extra field so old files still load, nothing added to the already-full Add Entry form; price 0 sets Distributed ($0) automatically; **mixed or combined lines (Jack, 2026-12-01, after reading real sheets): some names are not one species - a "mix" or a name ending in "x" (a mixed lot priced on its main species), or two species sold together at one price (e.g. two abbreviated species names on one line). These recur constantly, so a Finalize review is not wanted (Jack: reviewing names at Finalize is annoying) and a one-off-name assumption is wrong; instead a per-NAME flag in Manage Names, "mixed or combined lot - leave out of price figures", set once per name and kept in names.txt (private, never Git). Flagged names still count in supplier kg and gross sales (under their own name) but are left out of every species' average, highest, lowest and graph; unflagged names are treated as ordinary species (short or rare species such as shellfish are real species, not one-offs); Manage Names may SUGGEST candidates (names ending in x, containing mix, & or and) but never flags automatically; an "x" lot NEVER counts toward its main species' price (decided by Jack, 2026-12-01: the one price covers several species of very different value) but always counts in supplier dollar totals and kg; a slash inside one name (e.g. an abbreviation like l/j for a single species) is only shorthand - a single abbreviated species is an alias, and two species written together (e.g. skate and that abbreviated species) is a combined lot**; a right-click "Mark as handling fee" on one or several selected rows; and a **review at Finalize of every entry from the user-listed "holder" supplier(s) (e.g. the one used for bought-in stock and handling fees) that has not been marked, listing them all so the exceptions can be ticked as fee or distributed at $0 or the whole list confirmed as sales**, plus a second check of any unusual-price-flagged rows from other suppliers; it is an app change of its own and should land before production starts so all production data carries it; the Notes-text convention is dropped); flagged prices (`priceFlagged`) are stored and shown as flagged; (6) the open, unfinalized sheet is never in PostgreSQL, so "last sold" and "this week" must say "up to the last finalized day" or merge the open sheet in the app; (7) **year and week - ANSWERED: user-chosen ranges, not fixed definitions** (today back to a year ago, calendar year, financial year; today back 7 days, Monday to Saturday): the Price Guide takes a from/to date with presets, nothing is hard-wired. **Supplier questions added by Jack, 2026-12-01:** how much has supplier A sent of species B; how much money has supplier A made this year; which suppliers have sent species B. Notes: (8) the data holds what was SOLD, not what arrived (stock tracking is E1b, not built), so results are labelled "kg sold", never "kg sent"; (9) "money made" is gross sales achieved for that supplier before the agent's commission and handling fees (the fee rows sit under the business's own name with no link to the supplier, so a net-of-fees figure cannot be produced from the data); (10) suppliers need the same raw-name-plus-`GroupKey` treatment as species; (11) placement - **settled below: one tab, not a popup.** Details and options were given to Jack in chat; the proposal is unchanged until he decides.

**Sales History tab - layout agreed in a mock-up, 2026-12-01 (design only, nothing built; the mock-up is a private claude.ai canvas, generic names only):** tab 5 is renamed from "Price Guide" to **Sales History** (Jack's preference; it also holds supplier figures, which are not prices). One tab, no extra tabs. Controls: a **Species** filter (one or all), a **Supplier** filter (all, one, or up to four), a **Show separately** choice (one total / each supplier / each species), a date range with presets (7 days, 30 days, 365 days, calendar year, financial year, previous year, custom) and an optional **Compare with** (another period). Screens: (a) one species across all suppliers; (b) one supplier across all species (kg sold, gross sales, per-species table); (c) two to four suppliers compared on one species (one line each on the graph, side-by-side table of kg, simple and weighted average, highest, lowest, last sold); (d) **today versus history on the existing By Species tab**: extra columns for today's weighted average $/kg against the last 7, 30 and 365 days with a percentage difference, plus a per-supplier panel for the selected species; today comes from the open sheet in memory (finalized or not) and is never compared with itself. Rules: figures leave out price-0 rows and rows marked "not a market sale" (method undecided) and say how many rows were left out; results are labelled "kg sold" and "gross sales" (before commission and handling fees); a freshness line states the last finalized day included; a period without enough history reads "not enough data yet"; if PostgreSQL cannot be reached the history columns read "history unavailable" and the sheet works as normal; names match by letters-and-digits plus master-list aliases; double-click a row opens the existing drill-down of the entries behind it. The graph is drawn by the app (Win32 and WinUI each) from daily totals - the largest piece, after the tables.

**Decisions on record, 2026-11-04 (price tracker / database):** the price tracker is the reason for the database. It is a **tab of its own ("5. Price Guide")**, not a flyout
or a strip on Data Entry (a mockup that removed Data Entry controls was rejected; nothing may be removed from Data Entry). The database will be a **networked PostgreSQL**
database from the start, NOT the per-machine SQLite replica in the old design (Jack is already migrating another project from SQLite to PostgreSQL and found it painful). This
replaces item 6 of Bucket C. Rules carried over: the `.fbd` files stay the only source of truth; the database is derived and disposable (a Rebuild command re-reads every
finalized day); entry, saving and Finalize Day must NEVER depend on the database being reachable (a failed ingest is queued and retried, never blocks Finalize); the
single writer does the ingest, as one transaction per date (delete + insert), so it is repeatable. Open: where Postgres runs (it needs a Linux or similar box, not the
2008 R2 DC), how Win32 talks to it (libpq with its DLLs beside the exe, or ODBC), how credentials are stored on each machine, and backups.

**Decisions on record, 2026-11-02 (multi-machine):** Jack will go multi-machine "sooner rather than later". All clients run Windows 11 and
authenticate against one domain controller, a Windows Server 2008 R2 box that stays as the DC (it is end-of-life, so it should NOT hold the
data). Data goes on a separate, patched storage box (NAS, or a small Linux machine running Samba) joined to the domain; a Hyper-V Linux VM on the
2008 R2 host was considered and advised against (the unpatched host stays exposed). Sequence: file locking with read-only fallback first, then
the read-only UI, encryption, hosting in parallel, SQLite price history last. First task, DONE on Jack's PC (local NTFS, 8/8 passed, 2026-11-02): a throwaway test (`lockspike`, v2) of the writer lock (a separate `<file>.lock` held open
with FILE_SHARE_READ) alongside the atomic save (temp file + rename) while readers poll. Results: a second writer is refused and the lock names its holder; readers
never see a torn file; a killed writer's lock is released at once. FINDING: a plain rename over the file fails ("access denied") if ANY reader has it open at that moment,
even one that shares delete. Two fixes both work: retry the rename every 20 ms for up to ~2 s (4 retries in 40 saves, worst wait 16 ms with 3 readers polling every 5 ms),
and the Windows 10+ POSIX-semantics rename (replaces an open file). Plan for the app: try POSIX rename, fall back to retry. STILL TO TEST: the same selftest over a real
network share (Windows-to-Windows SMB first, then the chosen NAS/Samba box), the POSIX rename over SMB, and how long a dead writer's lock lasts after a network drop. Open: the storage box choice, whether
encryption is in the first multi-machine release, and the failure mode when the DC is down (new SMB sessions need it; local autosave must keep working).

Full design, reasoning, and explicitly-rejected alternatives in
**NETWORK_ARCHITECTURE.md** — this section is just the build sequence.
Proposed internal order, with dependencies noted:

1. **DONE — Finalize Day** — this was item 3 in the old "Next up" list, built in
   v0.9.40. Flagged here again because Bucket C's SQLite ingestion (item 6
   below) and the single-writer chain's trustworthiness depend on the
   `history\<date>.fbd` convention it established.
2. **Hosting infrastructure** — stand up the chosen option (NAS,
   self-built Linux/Samba box, or cloud-hosted SMB), join it to AD,
   configure share permissions gated by a security group, set up
   VPN/Tailscale if remote access is wanted. This is systems
   administration, not C++ development - can happen in parallel with
   Bucket A's remaining app-side work rather than waiting for it.
3. **Encryption layer** — shared key, DPAPI local caching, the one-time
   per-machine setup flow. Reasonable to build and test against a local
   file first, before the network layer exists.
4. **File locking + automatic read-only fallback** — the core
   multi-machine mechanic once a real network location exists to test
   against.
5. **Read-only UI mode** — status bar indicator, disabled controls, live
   polling refresh. Depends directly on (4) existing first.
6. **Derived networked PostgreSQL price database (replaces the old SQLite per-machine replica idea; decided 2026-11-04)** —
   depends on (1) for the finalization trigger and (4) for a trustworthy
   single-writer chain (see NETWORK_ARCHITECTURE.md for why the locking
   design is what makes the ingested data reliable, not just the live
   view).

- v0.21.0 (2026-11-18): Gmail draft option built (Gmail API, Internal OAuth, drafts.create only). Written, not yet run live by Jack.
- v0.23.2 (2026-11-20): WinUI Undo Delete, About, Recent Files, window position, Export to CSV (`ExportToCsv` now takes the entries). Tested OK by Jack.
- v0.23.1 (2026-11-20) WinUI Print dialog (own dialog, direct printing via `PrintBreakdownJobDirect`), debug line removed. Tested OK by Jack.
- v0.23.1 (2026-11-18) + WinUI step 14: Tools > Settings in WinUI (same keys as Win32), written not compiled.
- v0.23.0 (2026-11-18): emails use the sheet date (fix); Settings > Display & printing: list text size, email date format, print defaults (printer / A4-A3 / orientation).
- v0.22.0 (2026-11-18): Tools > Settings modal window (email method + wording, backups, price-flag sensitivity, data folder). Replaced the Tools > Email method items.
- v0.20.0 (2026-11-18): Tools > Email method (mailto / .eml). Gmail draft option greyed out pending the Gmail API test (Cloud project + Internal OAuth client created; test script with Jack).
- v0.19.0 (2026-11-17): shared Filter box on Overview / Breakdown / By Species (filtered totals). Written, not yet run by Jack.
- v0.18.6 (2026-11-16): manifest embedded in exe (copied exe keeps themed buttons/combos).
- v0.18.5 (2026-11-16): portable/deletable Win32 test copy via portable.txt marker. Supplier-email `.eml` approach still waiting on main-PC test.
