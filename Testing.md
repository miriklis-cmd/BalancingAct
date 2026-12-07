# Testing

How to use this file: the **Regression pass** is the quick check after any build. **Still to check** lists the things only a
person on a real machine can confirm and nobody has yet. **Reference checklist** is the by-area list to spot-check after a
targeted change. The older per-version checklists (v0.9 to v0.24.3) were removed on 2026-11-25: every feature in them has
been through the Regression pass and daily use, or is covered by the automated tests, or was replaced by a later version.

Automated tests: `run_tests.bat` (project root) runs 364 portable test cases (`tests/`, doctest) plus the Windows
integration suite (`tests/win32_integration/`: real file I/O, injected save failures, headless startup). Run it after any
change. Neither suite can see what is on screen, so the manual checks below remain.

Claude has no Windows or MSVC, so every change to `main.cpp` or the WinUI project is "should work" until Jack has built and
run it. Record results here with a name and date.

## Regression pass (W = Win32 app, U = WinUI app)

All confirmed by Jack on both apps, 2026-11-20 / 2026-11-23.

- [x] W+U: Build and `run_tests.bat` pass. App starts, last session comes back from autosave.
- [x] W+U: Add 5 entries (including a Kgs sum such as `10+5`), edit one, delete one, Undo Delete it. Totals stay right.
- [x] W+U: Type Debtor and Cash figures: the Balanced screen shows correctly; a wrong sum turns it into a clear mismatch.
- [x] W+U: Save As, New, Open the file again: identical sheet. Recent Files lists it.
- [x] W+U: Close without saving, reopen: the sheet comes back and counts as unsaved.
- [x] W+U: Total Overview, Breakdown (double-click a row for the drill-down) and By Species agree with each other.
- [x] W+U: Print Preview, then print to Microsoft Print to PDF: the PDF matches the preview.
- [x] W+U: Export to CSV opens in Excel with all sections.
- [x] W+U: Email one supplier: a correct draft opens (mailto, .eml or Gmail, per Settings).
- [x] W+U: Finalize Day locks the sheet; Un-finalize unlocks it.
- [x] W+U: Manage Names: rename a supplier, Undo, then merge two spellings; entries update.
- [x] W+U: Both apps open at once: the second one says so and does not corrupt the autosave.
- [x] W: Restore from Backup loads a chosen backup. U: same (v0.23.4, confirmed 2026-11-25).

## 0.25.0 checks (B3 filter boxes, B4 start-up setting)

Jack, 2026-11-29: v0.25.1 built and tested, "working" (typing in the Filter boxes no longer jumps the caret). Also OK on WinUI: filter + Breakdown double-click, Print Preview unfiltered, File > New clears filters, start-up setting. Win32 double-click with a filter FAILED on 0.25.1 (wrong entries); fixed in 0.25.2 and confirmed working by Jack 2026-11-29. All 0.25.x checks below ticked (Jack, 2026-11-29; the Win32 start-up setting does not exist, WinUI only).

- [x] U: Add entries for 2 suppliers. On Total Overview type part of one supplier name in Filter: the list and the GRAND TOTAL (filtered) narrow; the Books table and the header cards do NOT change. Click Breakdown and By Species: the same text is already in their Filter boxes and they are narrowed too. Clear it: everything returns.
- [x] U: With a filter on, double-click a Breakdown row: the drill-down lists exactly that row's entries. Print Preview / Email All Suppliers still include everyone.
- [x] W: Same double-click test with a filter on in the Win32 app (this was the bug that is fixed).
- [x] U: File > New clears the filter boxes.
- [x] U: Settings > Data and about > "When the app starts" shows 3 choices, middle one selected on a fresh install.
- [x] U: "Ask if earlier day": the sheet has entries dated yesterday (or change the PC date), close and reopen: a Yes/No question appears. Yes = sheet back. No = blank sheet, and File > Restore from Backup lists a `previous-sheet` file that opens the old sheet.
- [x] U: "Always carry on": same close and reopen, no question, sheet back. "Always start blank": blank sheet every time, old sheet in Restore from Backup.
- [x] U: Entries dated today: "Ask" does not ask.

## UI automation tests (new 0.25.3, first run is Jack's)

- [x] U: start the WinUI app, then in `tests\ui_automation` run `dotnet test`. 4 tests pass (3 typing tests, 1 clearing test). **Jack, 2026-11-29: 4/4 pass on v0.25.6** (first working run; the app is brought to the front by the tests themselves). See `tests\ui_automation\README.md`.

## D6 split checks (v0.25.7, Settings dialog moved to its own file)

All 4 confirmed working by Jack, 2026-11-29.

- [x] U: Build WinUI (a build error here means the move broke something: send me the first error). Tools > Settings opens with 4 tabs (Email, Backups & flags, Display & printing, Data & about).
- [x] U: Change the list text size to Large, press OK: the tables grow at once. Set it back to Normal.
- [x] U: Change something on each tab (for example the email subject, backup minutes, date format, "When the app starts"), OK, reopen Settings: every change is still there. Cancel discards changes.
- [x] U: Run the UI tests again (`dotnet test` in `tests\ui_automation`): 4 pass.

## D6 step 2 checks (v0.25.9, autosave / recovery code moved to its own file)

Jack, 2026-11-29: build OK, hard-kill recovery, half-typed row, named file, and start-up question all working. `dotnet test` 4/4 pass (Jack, 2026-11-29).

- [x] U: Build WinUI (a build error means the move broke something: send me the first error).
- [x] U: Add 2 entries, wait 3 seconds, hard-kill the app (`taskkill /F /IM FishBalanceWinUI.exe`), start it again: the sheet comes back and the status bar says it recovered from autosave.
- [x] U: Type half a row (Supplier, Species, Kgs, Price but do NOT press Add), wait 3 seconds, hard-kill, start again: all four boxes are filled in again.
- [x] U: Save As a named file, add an entry, close normally, start again: the named file is open with the entry (no "not linked" note).
- [x] U: Settings > "When the app starts" > ask if earlier day, with a sheet dated yesterday: the question appears at start-up (this code moved).
- [x] U: Run `dotnet test` in `tests\ui_automation`: 4 pass.

## 0.25.10 checks (recovery decisions moved into tested functions; behaviour must be identical)

All 4 confirmed working by Jack, 2026-11-30.

- [x] U: Build WinUI. Run `dotnet test` in `tests\ui_automation`: 4 pass.
- [x] U: Add 2 entries and type half a row (Supplier, Species, Kgs, Price, no Add), wait 3 seconds, hard-kill (`taskkill /F /IM FishBalanceWinUI.exe`), start again: entries back, all four half-row boxes filled, Supplier and Species VISIBLE without clicking in them.
- [x] U: Do the same with a Supplier name that is NOT in your names list (a brand new one): it still shows after restart.
- [x] U: File > Open a saved sheet: status bar says "Opened - N entries"; open a finalized one: it says FINALIZED and the date.

## 0.25.11 checks (summary tabs moved to their own file; behaviour must be identical)

All 5 confirmed working by Jack, 2026-12-01.

- [x] U: Build WinUI. Run `dotnet test` in `tests\ui_automation`: 4 pass.
- [x] U: Open a sheet with several suppliers. Total Overview, Breakdown and By Species all show their lists and totals as before.
- [x] U: Type part of a supplier name in any Filter box: all three reports narrow, the other two boxes fill in, the total says "GRAND TOTAL (filtered)". Clear it: everything returns.
- [x] U: With a filter on, double-click a few Breakdown rows (not only the first): each window shows exactly that row's entries and the total matches.
- [x] U: Add an entry while a filter is on: the reports update (the new entry shows if it matches the filter).

## 0.25.12 / 0.25.13 checks (Win32 Breakdown cell borders; Esc clears a Filter box; 0.25.13 fixes the 0.25.12 build error)

- [x] W: Build Win32. Breakdown tab: the list now has vertical and horizontal cell borders like the other four lists, AND the supplier name with the line under it is still there. (If you do not like the borders, say so and I remove them.) (Jack OK, 2026-12-01)
- [x] W: Breakdown borders at Large / Extra large text size and after scrolling: lines stay lined up with the columns and rows. (Jack OK, 2026-12-01)
- [x] W: Click in the Filter box on any tab, type something, press Esc: the box empties and the list returns to everything. The other tabs' filter boxes empty too. (Jack OK, 2026-12-01)
- [x] W: Esc with the cursor NOT in a Filter box does nothing (no beep, nothing closes). (Jack OK, 2026-12-01)
- [ ] U: Build WinUI. Same Esc test in all four WinUI Filter boxes (Data Entry list, Total Overview, Breakdown, By Species): Esc clears it.
- [ ] U: Run `dotnet test` in `tests\ui_automation`: 4 pass.

## B2 check (WinUI crash recovery keeps the named file)

- [ ] U: Open a named `.fbd` file in WinUI (File > Open or Recent Files) and add an entry. Kill the app: `taskkill /F /IM FishBalanceWinUI.exe`. Start it again and accept recovery. The title shows the same file name, and File > Save writes to that file without asking for Save As. Reopen the file to confirm the new entry is in it. (If this passes, ROADMAP B2 is marked done.)
- [ ] U: Same again, but start from a new unsaved sheet (File > New, add an entry, kill the app). After recovery, Save asks for Save As (an unsaved sheet must never overwrite a named file).

## Still to check (only Jack can do these)

Tick each when done and add the date. Delete any you decide you do not care about.

Email (needs the other machine):
- [ ] mailto and .eml: the notes and the signature show in the draft.
- [ ] In each mode (mailto / .eml / Gmail) is the signature DOUBLED because your mail program adds its own? Tell Claude which.

Display:
- [x] v0.24.4: Win32 Settings > Email: the Signature box shows about 5 lines, the grey note under it reads in full, and OK / Cancel are fully visible, at your usual display scaling. (Jack, 2026-11-26)
- [x] Settings > Display and printing, both apps: text size Large / Extra large (applies at next start; lists bigger, columns readable), email date style, printer / paper / orientation start the Print dialog and Preview as chosen. (Jack, 2026-11-26, after the Win32 fix in v0.24.7)
- [ ] Supplier / Species boxes: several fresh launches in a row - note whether the grey strip glitch (ROADMAP "Known problems") still happens in the Win32 app. STILL HAPPENS 2026-11-26 (v0.24.7): Species box drawn in pieces plus a stuck, faded Debtor tooltip over the list. Not fixed; WinUI does not have it. Left open. Jack rates this a REAL PROBLEM (Win32). UPDATE 2026-12-02: v0.25.28 (repaint reaches the combo's child edit) and v0.25.30 (list no longer painted over by the tab) - one clean session in the /paintlog run, boxes and list drawn properly. Watch over the next few days before calling it fixed.
- [x] Supplier / Species boxes (both apps): typing part of a name completes it, Tab accepts, typing on carries on; typing the start of an alias completes to the alias and is corrected to the real name when you leave the box. (Jack, 2026-11-26)

Crash and failure cases (hard kill with `taskkill /F /IM <exe name>` or Task Manager > Details > End process; do NOT use Exit or the Processes tab):
- [x] Open named file A, close normally. Open file B, kill the app. Relaunch: "Recovered Unsaved Work", B's data, title shows "(unsaved)", NOT linked to A. Save prompts Save As. (Logic is unit-tested; the screen and wording are not.) (Jack, 2026-11-26, Win32. Must be a HARD kill: `taskkill /F /IM FishBalanceManager.exe`; Task Manager "End task" on the Processes tab closes the app politely and proves nothing.)
- [x] WinUI: same crash recovery. Comes back with "(unsaved changes)" and a status bar message, no popup (by design). (Jack, 2026-11-26)
- [x] A half-typed Add Entry row survives a hard kill and reopens in the form (type supplier, species, kgs, price; wait 2 seconds; kill). Win32 works (Jack, 2026-11-27). WinUI works as of v0.24.13 (Jack, 2026-11-27); v0.24.10 to v0.24.12 fixed the saving and the display in steps.
- [x] Finalize Day while the open named file is read-only: the history file is still written and you get a warning that the open file could not be re-saved. Works in both apps (Win32 and WinUI: Jack, 2026-11-28; both use the same core finalize logic).
- [x] Win32: Backup snapshot failure shows a "Backup Snapshot Failed" warning (Jack, 2026-11-28). Method that works: close the app, rename `backups` to `backups_keep`, create an empty FILE named `backups`, start the app. (Read-only on a folder in Explorer does nothing.)
- [x] Price-flagged row: right-click Clear flag works in both apps (Jack, 2026-11-27).

Gmail failure paths (the normal path is in daily use):
- [ ] Cancel the browser sign-in: the app reports it, no crash, window usable.
- [ ] Unplug the network, Email All Suppliers: a clear "couldn't reach Google" message and the saved sign-in is kept.
- [ ] Do the first sign-in once on the laptop too (each PC signs in once).

Printing and copies:
- [ ] A real physical printer: page not garbled, species names do not run into the Price column. WinUI Print dialog: Copies = 2 gives two copies.

Portable and copied exe:
- [x] Portable copy: exe in a new folder with an empty `portable.txt`: title shows [PORTABLE TEST COPY], a `data` folder appears, `C:\BalancingAct\data` untouched, runs alongside the real app, deleting the folder leaves nothing behind. (Jack, 2026-11-28, on the other machine.)
- [ ] Copy ONLY the exe (no manifest file) to a new folder and run it: buttons and tabs themed, boxes draw correctly.

WinUI Settings:
- [ ] Backups: 1 minute and 10 snapshots; add entries over a few minutes: new `backup_*.fbd` about every minute, only 10 kept.

## Reference checklist (spot-check after a targeted change)

Everything in this section passed in the Regression pass and in daily use. Use it to decide what to look at after a change.

### Build
- Build succeeds with no warnings (`/W4 /WX`; a warning fails the build). The Win32 app (`build_msvc.bat`) and the WinUI solution both build.
- `run_tests.bat` passes (portable and integration suites).

### Data Entry
- Tab order Supplier, Species, Kgs, Price, Notes; Enter adds the row and returns focus to Supplier.
- Date defaults to today; Notes optional; Duplicate Last Entry pre-fills and selects Kgs.
- `|` in Supplier / Species / Notes is refused with a message.
- Kgs accepts sums and products (`24+24+24`, `8*30`, `(8*30)+16`); Edit shows the text again; list shows the total.
- Debtor / Cash: `1000+oops+250`, `100++20`, a trailing `+` are all "cannot check - invalid entry" and Finalize refuses; `-50+100` is valid; fixing it returns to normal. (Unit-tested.)
- Unusual prices are flagged silently (yellow marker); a bad first price is flagged once enough others exist; deleting or Undo re-checks. (Unit-tested.)
- Books: Start Book, Book column, move selected rows to a book, per-book check on Total Overview; first entry on a new sheet asks for a book.

### Editing and filters
- Double-click edits; flagged rows ask first; Delete confirms; Edit > Undo Delete; column sorting (Date sorts by date); Filter box narrows live. WinUI Overview / Breakdown / By Species have a shared Filter box (v0.25.0, see "0.25.0 checks" below).

### Save / Load / Files
- New / Open / Save / Save As, title shows file name or "(unsaved)"; Recent Files; window position restored.
- Autosave survives a restart; backups appear in `C:\BalancingAct\data\backups` about every `BACKUPMINUTES`; Restore from Backup opens there and always needs Save As afterwards.
- A hand-edited `.fbd` with a second `BEGIN`, a second `DEBTOR=`, a bad row or a negative Kgs is rejected as a whole. Old 4- and 6-field files still load. (Unit-tested.)

### Finalize Day
- Blocked while out of balance; asks for a date; writes `history\<date>.fbd`; locks entry and Debtor/Cash; Un-finalize asks yes/no; reopening a finalized file is still locked; re-finalizing a date warns before overwrite; Yes to "start a new sheet" gives an unlocked blank sheet.

### Reports, CSV, printing
- Total Overview, Breakdown (drill-down on every row type; click a header to sort), By Species (average / highest / lowest price, not weighted) agree. Names differing only in case, spaces or punctuation are one supplier.
- CSV has Entries, Overview, By Species, Breakdown and opens in Excel.
- Print Preview matches the PDF; page count is about 3 for a day of ~140 entries; the supplier name shows once on its first row.
- After any change touching By Species, check it specifically (see ARCHITECTURE.md `ListView_SetItemText` gotcha).

### Email
- Notes dialog opens every time with only suppliers that had sales; NOT SOLD / UP / DOWN per supplier; Skip asks first if notes were typed; Cancel makes nothing; blank headings are left out.
- Second set on the same sheet asks first (default No); opening another file resets it.
- Gmail: drafts in Gmail with a table, notes under it, signature last; mailto and `.eml` open one at a time with a confirmation.
- A supplier with no saved address still gets a draft (To blank, name in Subject).

### Manage Names
- Select, tick, merge (radio to choose the kept name), rename, aliases, Undo, remove unused names; a supplier's email survives a rename; Esc closes.

### Both apps and settings
- A setting changed in one app shows in the other (same `settings.txt`).
- WinUI: Undo Delete, Help > About, Recent Files, remembered window position, CSV export, Restore from Backup, own Print dialog.
- No clipped labels at 125% and 150% display scaling; resizing keeps the layout sensible.

## 0.25.14 checks (Breakdown printout cell borders)

- [x] W: Print Preview (File > Print Preview): the Breakdown report has light grey vertical lines between the 5 columns and a line under every row, the heading row and the GRAND TOTAL row. Text sits inside the cells, nothing is cut by a line. (Jack OK, Win32, 2026-12-01)
- [x] W: Print to PDF (Microsoft Print to PDF) and read the PDF: same borders, lines meet at the corners, black heading line and GRAND TOTAL line still show. (Jack OK, Win32, 2026-12-01)
- [x] W: A report longer than one page: borders continue on page 2+, with the column heading and borders at the top of each page. (Jack OK, Win32, 2026-12-01)
- [x] W: A real printer, if you can: the grey lines are visible but not heavy. If too faint, tell me and I will darken them. (Jack OK, Win32, 2026-12-01)
- [ ] N: WinUI Print (and Copies=2): same borders as Win32.

## 0.25.15 checks (Kgs is one decimal place; run the scan FIRST)

- [ ] W+U: BEFORE installing, run `powershell -ExecutionPolicy Bypass -File tools\check_kgs_decimals.ps1` (read-only). Expect "Rows with more than one decimal place: 0". If it lists anything, send me the output (it shows file names, line numbers and the Kgs value only) and do not install yet.
- [ ] W: Add Entry with Kgs `13.85`: refused with "Kgs can have only one decimal place (to the nearest 0.1 kg)", nothing added.
- [ ] W: Kgs `13.8` is accepted; `24.5+24.5` accepted; `8*30` accepted; `0.25*3` (= 0.75) refused; `0.1+0.2` accepted (shows 0.3).
- [ ] W: Edit an existing entry and change Kgs to `5.55`: refused; to `5.5`: accepted.
- [ ] W: A file you edit by hand in Notepad so one row says `5.5500` instead of `5.5000`: File > Open refuses it and names the line; your current sheet is untouched. Put it back to `5.5000` and it opens.
- [ ] U: the same three entry checks (13.85 refused, 13.8 accepted, 24.5+24.5 accepted) in WinUI.
- [ ] U: crash-recovery still works with a normal sheet (kill the app with `taskkill /F /IM FishBalanceWinUI.exe`, restart, accept recovery).

## 0.25.16 checks (line type: Sale / Handling fee / Distributed - for Sales History; no total may change)

Build both apps and run `run_tests.bat` first: expect 386 tests, all passing. **Use a COPY of a real sheet for these checks.** A file saved by this version with a classified row cannot be opened by v0.25.15 or older.

- [ ] W+U: open an existing sheet. Everything looks and totals exactly as before; the new **Type** column is blank on old rows.
- [ ] W+U: Add Entry with price `0`: its Type shows **Distributed ($0)**. Edit it to price `5`: Type goes blank. Edit it back to `0`: Distributed again.
- [ ] W+U: select three priced rows (Ctrl-click), right-click one of them: the menu offers "Mark 3 selected rows as handling fee" and "... as sale". Choose handling fee: all three show **Handling fee**; the Total Overview, Breakdown, By Species and Reconciliation numbers do not change at all.
- [ ] W+U: "Mark as sale" on those rows: they show **Sale**. Select a $0 row together with a priced row and mark them: only the priced row changes, and the status line says one row at $0 was left as Distributed.
- [ ] W+U: on a finalized day the entries are locked: right-click does not offer the marking items.
- [ ] U: Tools > Settings > Backups & flags shows "Suppliers to review at Finalize" containing `Inlet Co`. Change it to `Inlet Co; Another Name`, OK, reopen Settings: kept. Put it back to `Inlet Co`.
- [ ] W: the same box exists on Settings > Backups and flags and keeps its value.
- [ ] U: build a test day: Supplier A "Mussels" 40 kg @ $0; Inlet Co "Mussels" 40 kg @ $0.80; Inlet Co "Flathead" 12 kg @ $10.50; Supplier B "X" 10 kg @ $5. Press Finalize Day, choose a date, Finalize: a "Handling fees?" list appears with the two Inlet Co rows; **the 40 kg row is already ticked**, the 12 kg row is not. Finalize. Type column afterwards: Mussels Inlet Co = Handling fee, Flathead = Sale, Supplier B = Sale, Supplier A $0 = Distributed.
- [ ] U: same again but press Cancel in the "Handling fees?" list: nothing is finalized and the Type column is unchanged.
- [ ] U: a day with no Inlet Co rows: no extra list, Finalize works as before.
- [ ] U: empty the setting (Settings box blank), Finalize a day with an Inlet Co row: no review list; the Inlet Co row stays with a blank Type, everything else is stamped. Put `Inlet Co` back.
- [ ] U: Un-finalize that day, add one more Inlet Co row, Finalize again: only the NEW Inlet Co row is listed; the earlier ones keep their types.
- [ ] W: (superseded - Win32 now has the tick list, see "0.25.17 checks" below.)
- [ ] W+U: save the sheet, close and reopen it: the Type column is the same. Open the same file in the other app: the same Types.
- [ ] W+U: open a finalized `history\<date>.fbd` copy in Notepad: classified rows have an extra last field `S`, `F` or `D` (for example `...|0||||F`); a file that was never classified looks exactly as before.
- [ ] U: crash-recovery with classified rows still works (kill the app with `taskkill /F /IM FishBalanceWinUI.exe`, restart, accept recovery): the Types are still there.

## 0.25.17 checks (Win32 Finalize Day now has the same "Handling fees?" tick list as WinUI)

Use a COPY of a sheet. Build the same test day as in the 0.25.16 checks: Supplier A Mussels 40 kg @ $0; Inlet Co Mussels 40 kg @ $0.80; Inlet Co Flathead 12 kg @ $10.50; Supplier B X 10 kg @ $5.

- [ ] W: build_msvc.bat compiles with no warnings (a new file, `HandlingFeeReviewWindow.cpp`, was added). `run_tests.bat` still passes (386).
- [ ] W: Finalize Day, choose a date, OK: a "Handling fees?" window opens over the Finalize popup listing the two Inlet Co rows (Supplier, Species, Kgs, Price). **The 40 kg row has its tick box ticked**, the 12 kg row does not. The main window behind cannot be clicked.
- [ ] W: click Finalize in that window: the day finalizes; the Type column shows Handling fee (40 kg Inlet Co), Sale (Flathead, Supplier B), Distributed ($0) (Supplier A).
- [ ] W: repeat, but untick the 40 kg row and tick the Flathead row: after Finalize the types are the other way round.
- [ ] W: repeat, press Cancel (and separately, the window's close button, and Esc): you are back at the Finalize popup, nothing is finalized, the Type column is unchanged, and the main window is still disabled until you cancel the Finalize popup itself (it must be usable again after that).
- [ ] W: with the review window open, press Enter: it acts as Finalize. Tab moves between the list and the buttons; Space ticks and unticks the highlighted row.
- [ ] W: a day with no Inlet Co rows: no extra window, Finalize works as before. Empty the Settings box ("Suppliers to review at Finalize"), Finalize a day with an Inlet Co row: no window; the Inlet Co row's Type stays blank. Put `Inlet Co` back.
- [ ] W: right-click the 40 kg Inlet Co row > Mark as handling fee BEFORE Finalize: the tick list now shows only the other Inlet Co row.
- [ ] W: at 125% or 150% Windows scaling the window, list and buttons are not cut off.
- [ ] W: the "already finalized, overwrite?" question (finalize the same date twice) still comes first; answering No stops before the tick list.

## 0.25.19 checks (the Book box moved beside Start Book)

- [ ] W+U: the Book box (showing e.g. "Book3 (Debtor)") is now on the toolbar row right after "Start Book...", before the Filter. The Date row has Date, Notes and the two Duplicate buttons only.
- [ ] W+U: Start Book... > a new Cash book: the box updates at once; the next entry goes into that book.
- [ ] W: shrink the window to about its smallest width: the Filter box gets narrower first, nothing overlaps, the Book box is still readable. Maximise: everything lines up.
- [ ] W at 125% / 150% scaling: nothing is cut off or overlapping on that row.
- [ ] U: the Book box lines up with the buttons in height; a very long book name is cut off rather than pushing the Filter box.

## 0.25.20 checks (dates follow Settings; list column widths)

Run `run_tests.bat` first: expect 387 passing.

- [ ] W+U: Settings > Display and printing now says "Date format (lists and emails)". With the default (long) style the entries list Date column reads like `28 November 2026` in BOTH apps (it used to be `2026-11-28` in Win32 and `28/11/2026` in WinUI).
- [ ] W+U: choose `01/12/2026` style, OK: the Date column changes straight away (no restart) to `28/11/2026`. Choose the middle style: `28 Nov 2026`. Emails still use the same style as before.
- [ ] U: with a finalized day open, the red/blue "This day was finalized on ..." line uses the chosen style, and changes when you change the setting.
- [ ] W: the Date column is wide enough for `28 November 2026` (no "..."). Resize the window: the Type column (last) grows and shrinks, with no empty strip to the right of it and no horizontal scroll bar appearing.
- [ ] U: Species names such as `School Prawns Cooked` and `King George Whiting` are no longer cut off at a normal window width; the header cells line up with the rows.
- [ ] W+U: typing a filter such as a supplier name still works. (A filter typed as a displayed date such as `November` is not expected to match in Win32 - tell me if you use that.)

## 0.25.21 checks (By Species rules; separate date formats)

Run `run_tests.bat` first: expect 390 passing. Use a COPY of a sheet.

- [ ] W+U: a species with a sale row, a $0 distributed row and a row marked Handling fee: By Species **Kgs** = sale + distributed (fee row's kg left out); **Total ($)** still includes the fee dollars; Avg, Weighted Avg, Highest and Lowest all come from the sale row only.
- [ ] W+U: Weighted Avg column is there (between Avg Price and Highest Price). With two sale rows at different prices and kilos it sits closer to the price of the bigger row; Avg is the plain mean.
- [ ] W+U: a species that only has $0 rows shows its kgs and $0.00 in every price column.
- [ ] W+U: GRAND TOTAL Kgs now equals the By Species rows added up (and is lower than Total Overview's kgs by the fee rows' kgs - expected).
- [ ] W+U: File > Export CSV: the "By Species" block has a "Weighted Avg Price" column and the same numbers as the screen.
- [ ] W+U: Settings > Display and printing has "Date format in emails" AND "Date format in the entries list". Change only the list one: the list changes straight away, an email draft keeps its own style. Change only the email one: the list does not change.
- [ ] W: the Settings Display page still fits (Printer/Paper/Orientation and the note under them are fully visible).
- [ ] U: By Species headers line up with the rows (7 columns).

## 0.25.22 checks (printout lines)

- [x] W+U: Print Preview (and a real print): the grey cell lines are visibly a little darker than before but still lighter than the black header and GRAND TOTAL lines. (Jack's real 4-page PDF, 2026-12-02: looks right - checked by Claude on the PDF; page-break case seen.)
- [x] W+U: between a supplier's "Total" row and the next supplier there is NO extra horizontal line any more - just the small gap; the vertical column lines still run through the gap. Check across a page break too (the supplier name repeats on its first row on the new page). (Jack's real 4-page PDF, 2026-12-02: looks right - checked by Claude on the PDF; page-break case seen.)

## 0.25.23 checks (printout total rows)

- [x] W+U: Print Preview: on every "<supplier> Total" row and the GRAND TOTAL row there is no vertical line between the Supplier and Species columns, so "Yardley Sea Farms Total" is not cut by a line. The other column lines on those rows, and all lines on normal rows, are unchanged. (Jack's real 4-page PDF, 2026-12-02: looks right - checked by Claude on the PDF; page-break case seen.)

## 0.25.24 checks (Win32 blank list after opening a file)

- [x] W: File > Open a sheet (and start the app with a sheet already loaded) several times in a row: the entries list shows its full header and all rows straight away, with no need to switch tab. Also try maximise / restore and Duplicate / Delete / Edit and resizing. Tell me if it ever goes blank again and what you did just before. (Superseded by 0.25.30; Jack OK 2026-12-02.)

## 0.25.25 checks

- [x] W: RESIZE test for the blank list: with a sheet open on Data Entry, drag the window edges smaller and bigger several times, maximise and restore. The list (header and every row) should stay fully drawn. If it breaks, note exactly what you did (drag direction, speed, tab). (Jack OK 2026-12-02 - list stayed drawn on resize; later builds confirmed it again.)
- [x] W+U: Print Preview: the gap above GRAND TOTAL has no short stray vertical line any more. (Jack's real 4-page PDF, 2026-12-02: looks right - checked by Claude on the PDF; page-break case seen.)

## 0.25.26 checks

- [x] W: resize test again (drag edges smaller/bigger, maximise, restore): Supplier and Species boxes stay drawn properly (no grey strip / pieces), list stays drawn. Also check dragging the edge does not feel slow or flickery. Tell me if either box still breaks and exactly what you did. (Superseded by 0.25.28: this one did not fix the combos.)

## 0.25.27 checks

- [x] W+U: Print Preview: between the last supplier's Total row and GRAND TOTAL there is ONE line (black), directly under the Total row, then a blank band, then GRAND TOTAL. No light grey line near it. Also try a sheet where GRAND TOTAL falls on a new page. (Jack's real 4-page PDF, 2026-12-02: looks right - checked by Claude on the PDF; page-break case seen.)

## 0.25.28 checks

- [x] W: resize test again (drag edges, maximise, restore) and several fresh launches: Supplier and Species boxes' white text areas stay drawn, with no blank grey gap. If it still breaks, a short screen recording again would help (which box, when). (Jack OK 2026-12-02 in the /paintlog run - boxes drew properly; one clean session so far, keep an eye on it.)

## 0.25.29 - paint log (diagnostic, Win32 only)

- [x] W: close the app. In PowerShell, in the folder with the exe: `.\FishBalanceManager.exe /paintlog`. (The log is only written when you start it this way; a normal start writes nothing.) (Done 2026-12-02.)
- [x] W: reproduce: File > Open a different file so the list goes blank; then drag the window edge a few times until a combo box breaks. Then close the app. (Done 2026-12-02.)
- [x] W: send me `paintlog.txt` from your data folder (c:\BalancingAct\data\paintlog.txt). It holds only window message names, rectangles and timings - no entries, names or amounts. (Done 2026-12-02; the log found the cause.)

## 0.25.30 checks

- [x] W: File > Open different files, one after another (at least 6 times, including large and small ones, and with and without a tab switch in between): the entries list shows its full header and every row each time. Also File > New, and opening the same file twice. (Jack OK 2026-12-02: looked right in the /paintlog run - two file opens plus resizes; keep an eye on it over the next few days.)
- [x] W: if it ever fails, run it again with `.\FishBalanceManager.exe /paintlog` and send me paintlog.txt - it shows exactly what painted over what. (Not needed so far.)

## 0.25.31 / 0.25.32 checks (Win32 label bars; 0.25.31 did not take effect, 0.25.32 is the fix attempt)

- [ ] W: Data Entry tab: the labels Supplier / Species / Kgs / Price / kg / Date / Notes / Book: / Filter: have NO grey bar behind them - the background is the same as the page around them. The grey read-only Book box is still grey.
- [ ] W: Reconciliation area: "Book Total", "Entered Total", the green/red status and Difference text have no grey bars; colours still green when balanced, red when not.
- [ ] W: other tabs (Total Overview, Breakdown, By Species): their filter labels and totals also look clean.
- [ ] W: check at text size Large and Extra large, and after resizing the window, and after opening a file: no label turns black/white or leaves a patch. If it does, tell me which and send a screenshot.

## 0.25.33 checks (Edit > Change Date of All Entries)

- [ ] W: with a sheet of entries dated one day, set the Date box to another day, Edit > Change Date of All Entries...: the question names the date and the count, default button is No; Yes changes every row (Date column) and says how many.
- [ ] W: Total Overview, Breakdown, By Species, the Debtor/Cash checks and the totals are exactly the same before and after.
- [ ] W: do it again with the original date in the Date box: rows go back. If every row is already on that date it says so and changes nothing.
- [ ] W: on a finalized day it refuses; on an empty sheet it says there are no entries. Cancel/No changes nothing.
- [ ] W: Save, close, reopen: the new date is kept (and the next autosave keeps it).
- [ ] U: the same in the WinUI app: Edit > Change Date of All Entries... opens a dialog with a date picker starting at the Date box; Cancel is the default button; the status bar reports the count; the list and totals refresh.

## 0.25.34 checks (Win32 layout)

- [ ] W: drag the window narrower: it stops at a minimum width; at that width nothing overlaps on Data Entry (Book box, Filter label and box all whole) and on Total Overview / Breakdown / By Species the Filter box is whole.
- [ ] W: Data Entry button row: the four buttons are the same width; Book: and Filter: labels and their boxes line up with the button text, not lower.
- [ ] W: Debtor / Cash labels sit level with their boxes; Total Overview labels and Filter on one line.
- [ ] W: at larger Windows scaling (125% / 150%) and text sizes Large / Extra large: same, and nothing clipped. Maximise and restore: layout follows.
- [ ] W: an older saved window smaller than the minimum opens at the minimum size.

## 0.25.35 checks (Win32 placeholders)

- [ ] W: Data Entry: Supplier, Species, Kgs, Price / kg and Notes show their name faintly inside the empty box; typing replaces it; clearing the box brings it back (also after Add Entry and after Clear / Cancel Edit).
- [ ] W: hovering each box shows a tooltip with its name (the two combo boxes too, over the text part).
- [ ] W: "Date" label sits left of the date box, level with it; no gap or leftover blank rows above the boxes; the list is taller (about two more rows).
- [ ] W: Edit Selected Row fills the boxes and Add / Update / Duplicate buttons still work; Tab key order is the same as before.
- [ ] W: the Reconciliation caption sits clear of the Debtor box at 100%, 125% and 150% scaling and with larger text sizes.
- [ ] W: the first-open label bars (0.25.32) are still gone; combo boxes still draw correctly after open and resize.
