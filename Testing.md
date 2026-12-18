# Testing

How to use this file: the **Regression pass** is the quick check after any build. **Still to check** lists the things only a
person on a real machine can confirm and nobody has yet. **Reference checklist** is the by-area list to spot-check after a
targeted change. The older per-version checklists (v0.9 to v0.24.3) were removed on 2026-11-25: every feature in them has
been through the Regression pass and daily use, or is covered by the automated tests, or was replaced by a later version.

**Standing rule (Jack, 2026-12-18): he runs `run_tests.bat` after every zip. Assume it passes unless he says it did not - do not list it as a check.**

Automated tests: `run_tests.bat` (project root) runs 456 portable test cases (`tests/`, doctest) plus the 47-case Windows
integration suite (`tests/win32_integration/`: real file I/O, injected save failures, headless startup). Run it after any
change. Neither suite can see what is on screen, so the manual checks below remain.

Claude has no Windows or MSVC, so every change to `main.cpp` or the WinUI project is "should work" until Jack has built and
run it. Record results here with a name and date.

**Where to start (2026-12-17).** Do the newest first, then the older unticked ones, in this order: (1) `run_tests.bat` (unit and integration);
(2) "0.27.7 checks" (holder supplier in Settings on each PC); (3) "0.27.0 checks" (several email addresses, Don't email);
(4) "0.26.5", "0.26.3" and "0.26.2 checks" (printout, Size box, fee and $0 lines); (5) the older unticked sections 0.25.15-0.25.17 and
0.25.19-0.25.59, which Jack may have exercised in daily use but never ticked; (6) "Still to check" below. Tick each box with the date
when done (`- [x] ... (Jack, date)`); `ROADMAP.md` is updated from the ticks. Passed so far (ticked): the Regression pass, 0.25.12-0.25.14,
0.25.60, 0.26.0, 0.26.1, 0.26.2, 0.26.3, 0.26.4, 0.26.5, a real printer.

## 0.28.3 checks (Stage 2 on the Linux Dell; D = run on the Linux Dell)

Copy `tools/stage2_dell.sh` to the Linux Dell (same way as the Stage 0 script) and run each mode as `bash stage2_dell.sh <mode>`. Each asks once for the `<ADMIN LOGIN>` password.

- [x] 1. **D** `check`: shows 0 fbm_ roles and 0 fbm_ databases.
- [x] 2. **D** `create`: prints "Created". If it prints STOP or an error, do not retry; paste the output.
- [x] 3. **D** `passwords`: asks twice for each of the 4 users. Use four different strong passwords and keep them in your password manager.
- [x] 4. **D** `verify`: section 1 shows 4 users, all able to log in, none super/createdb/createrole, limits 1,1,2,2. Section 2 shows both databases owned by their owner user, UTF8. Section 3 shows each app and owner user able to connect to its own database only, and `<ADMIN LOGIN>` unable to connect to either. Section 4 shows 0. Section 5 shows only postgres, template0 and template1.
- [ ] 5. **D** `create` again (not run; the script refusal was proven in the workspace): refuses with STOP and changes nothing.
6. (Optional, only if you want to prove it) `undo`, type YES, then `check` shows 0 again, then `create` and `passwords` again.

Result 2026-12-18 (Jack): checks 1-4 passed on PostgreSQL 18.7: 4 users, 2 databases (UTF8, en_AU.UTF-8), each app/owner user can connect only to its own database, temporary right gone (0), other databases untouched.

## 0.28.27 note

Checks 1 and 2 below PASSED on the real Linux Dell (2026-12-19, work). Check 3 first reported a false PROBLEMS FOUND for sudo because of a script bug (fixed in 0.28.27: copy the new `stage5d_dell.sh` over the old one and rerun `verify`). The account itself was confirmed: nologin, no usable password, own group only, modes good, no other way in.

Update 0.28.28: check 3 on the real Linux Dell then showed four Linux Mint helper commands that EVERY user gets (set by the system). The account has no sudo rights of its own. `verify` now tells that apart (0.28.28); copy the newest `stage5d_dell.sh` over and rerun `verify`.

## 0.28.26 checks (Step 5d: the tunnel-only account; D = run on the Linux Dell, P = run on the Lenovo in a NORMAL PowerShell)

Nothing in the apps changed in 0.28.25 or 0.28.26 (no rebuild needed). Scripts: `tools/stage5d_dell.sh` and `tools/stage5d_pc.ps1`. Copy `stage5d_dell.sh` to the Linux Dell the same way as the earlier scripts (MobaXterm). `<server address>` = the Linux Dell's **Tailscale address** (the same address works at home and at work, and it is the one the app will use later). `<lenovo tailscale>` = the Lenovo's own Tailscale address: run `tailscale ip -4` on the Lenovo. All of F1 to F10 were rehearsed here on a scratch OpenSSH server; these checks are the proof on the REAL machine.

Setup:
- [ ] 1. **D** `bash stage5d_dell.sh check` (read only, asks your sudo password): ends `RESULT: READY - nothing global needs changing.` If it says BLOCKED or UNKNOWN, paste it to Claude and do nothing else.
- [ ] 2. **D** `bash stage5d_dell.sh create`, type YES: shows the account line ending `/usr/sbin/nologin`, `groups: fbm-tunnel`, and `Nothing else changed: other users, groups, open SSH connections and PostgreSQL are as before.`
- [ ] 3. **D** `bash stage5d_dell.sh verify` (read only): ends `RESULT: VERIFIED - the account and its keys are locked down as intended, and no other way in was found.` Paste me the whole output either way.
- [ ] 4. **P** `powershell -ExecutionPolicy Bypass -File .\tools\stage5d_pc.ps1 -Label lenovo`: prints one public line starting `ssh-ed25519` and a fingerprint. (The private key stays in `%LOCALAPPDATA%\BalancingAct\tunnel_key`; never paste that.)
- [ ] 5. **D** `bash stage5d_dell.sh addkey lenovo`: paste the public line; for "Allowed networks" type ONLY the Lenovo's Tailscale address followed by /32 (for example `<lenovo tailscale>/32`); type YES. Ends `Added. 'lenovo' can now open a tunnel...`
- [ ] 6. **D** `bash stage5d_dell.sh list` then `bash stage5d_dell.sh verify` again: the list shows `fbm-lenovo`, a fingerprint, `permitopen="127.0.0.1:5432"` and the one /32 address; verify says VERIFIED and "restrict + port-forwarding + only 127.0.0.1:5432 (has a network limit)".

Tests (in PowerShell set `$key = "$env:LOCALAPPDATA\BalancingAct\tunnel_key"` first):
- [ ] 7. **P** F1, a key that is not installed is refused: `ssh-keygen -q -t ed25519 -f "$env:TEMP\fbm_throwaway"` (press Enter twice for no passphrase), then `ssh -o IdentitiesOnly=yes -i "$env:TEMP\fbm_throwaway" fbm-tunnel@<server address> true`. Expect `Permission denied (publickey)`.
- [ ] 8. **P** F2, no shell: `ssh -i $key fbm-tunnel@<server address>`. Expect `This account is currently not available.` and it closes at once.
- [ ] 9. **P** F3, no commands: `ssh -i $key fbm-tunnel@<server address> whoami`. Expect the same message, and NO user name printed.
- [ ] 10. **P** F4, the allowed tunnel works: `ssh -N -i $key -L 15433:127.0.0.1:5432 fbm-tunnel@<server address>` (window stays open, nothing printed), then in the app press Test database connection. Expect "Connected to the test database (read-only)". Close the tunnel window (Ctrl+C).
- [ ] 11. **P** F5, another port is refused: `ssh -N -i $key -L 15450:127.0.0.1:22 fbm-tunnel@<server address>`; in a SECOND PowerShell run `curl.exe -s --max-time 5 http://127.0.0.1:15450`. Expect the first window to print `administratively prohibited` and curl to get nothing. Ctrl+C the tunnel.
- [ ] 12. **P** F6, another machine is refused: same as 11 but `-L 15451:1.1.1.1:80` and `curl.exe -s --max-time 5 http://127.0.0.1:15451`. Expect `administratively prohibited`. Ctrl+C.
- [ ] 13. **P** F7, no file copy: `scp -i $key "$env:windir\win.ini" fbm-tunnel@<server address>:/tmp/x`. Expect a failure message (not a successful copy).
- [ ] 14. **P** F8, from HOME over Tailscale: repeat check 10. Expect it to connect. (Do this when you are at home. If you did checks 7 to 13 at home already, this is already covered: tell me.)
- [ ] 15. **P** F9, at WORK: repeat check 10 using the same Tailscale address. Expect it to connect. (Do this when you are at work. The shop-network address is deliberately NOT allowed, so only Tailscale works.)
- [ ] 16. **D+P** The network limit really works: `bash stage5d_dell.sh setfrom lenovo` and type `10.1.2.3/32`, YES. Then `ssh -i $key fbm-tunnel@<server address> true` must say `Permission denied (publickey)`. Then `setfrom lenovo` again with the Lenovo's real address `<lenovo tailscale>/32`, YES, and the same ssh command says `This account is currently not available.` (the key is accepted again, but there is still no shell).
- [ ] 17. **D+P** F10, revoking works and nothing else is disturbed: `bash stage5d_dell.sh addkey throwaway` with the public line from `Get-Content "$env:TEMP\fbm_throwaway.pub"` and networks `<lenovo tailscale>/32`; then `ssh -i "$env:TEMP\fbm_throwaway" fbm-tunnel@<server address> true` says `not currently available` (accepted, no shell). Then `bash stage5d_dell.sh removekey throwaway` and the same ssh command says `Permission denied (publickey)`. Finally `list` shows only `fbm-lenovo`, your own login still works, and the app's Test button still connects through the Lenovo's tunnel.

After the tests, tell me which passed. Then the next step is 5e (the app opens the tunnel itself).

## 0.28.22 checks (the password per database, plain-words result, no doubled error line; U = WinUI app) - ALL 7 PASSED 2026-12-18 23:34 (Jack, at home on the Lenovo over Tailscale)

Build 0.28.22, check `libpq.dll` is still in the `AppX` folder, open the tunnel.

- [x] 1. **W** and **U** both build; `run_tests.bat` passes.
- [x] 2. **U** Press Test database connection with the right password. The server line is just "Server: PostgreSQL 18.7" and the last load reads like "Last load: 18 Dec 2026, 1:07 pm."
- [x] 3. **U** Your saved password still works with the box blank (the old single saved password is now treated as the Test database's).
- [x] 4. **U** Type a few letters in the password box, choose Live database: the box clears, and the grey hint is empty (no Live password saved). Choose Test again: your typed letters come back, and nothing was lost.
- [x] 5. **U** On Test with the box blank the hint says "(saved - leave blank to keep it)"; on Live it does not.
- [x] 6. **U** With a wrong password the error shows its technical line ONCE (it used to be printed twice).
- [x] 7. **U** Press OK, reopen Settings, then open `%LOCALAPPDATA%\BalancingAct\database.txt` in Notepad: the password line now starts `password.test=` (not just `password=`). Do not paste it.

## 0.28.13 checks (Step 5c: Test database connection; U = WinUI app; D = Linux Dell; the Win32 app is unchanged)

**Where it was tested:** all of 5c (checks 1 to 13) and the 0.28.22 follow-up were done by Jack at HOME on the Lenovo, with the tunnel going over Tailscale to the Linux Dell at work. So the home route is proven for the read-only connection; the at-work route differs only in the address typed in the tunnel command.

Needs the test database from steps 4 and 5a (`fbm_test` loaded, `fbm_read_test` created with its password). Do these in order.

- [x] 1. **W** and **U** `build_msvc.bat` and the WinUI build (x64) both build with no errors or warnings. **W half PASSED 2026-12-18 22:51 (Jack, on 0.28.14: Win32 built, `run_tests.bat` 526 unit cases and 47 integration tests passed, including the 4 Windows-only cases for the password protection and `libpq.dll` loading). U half PASSED 2026-12-18 (Jack: the WinUI app built after the 0.28.15 fix for the `small` macro clash that broke 0.28.14).** (`run_tests.bat` is assumed to pass; it now has 12 more cases and 3 Windows-only ones.)
- [x] 2. **U** (PASSED 2026-12-18, Jack) Tools > Settings > Data & about, scroll down: a block "Price-history database (read-only)" with Test database / Live database (Test selected), a Port box showing 15433, a password box, and a button "Test database connection". Nothing is cut off at the right or bottom.
- [x] 3. **U** (PASSED 2026-12-18, Jack) Press the button with the password box empty: "Not connected. Type the database password first." The app stays usable.
- [x] 4. **U** (PASSED 2026-12-18, Jack, before the library was installed) Type any password and press the button (no DLL yet): "Not connected. libpq.dll was not found next to the app, so the database is not available."
- [x] 5. **U** (PASSED 2026-12-18 23:00, Jack: needed `powershell -ExecutionPolicy Bypass -File`; script bug fixed in 0.28.18; found a 64-bit libpq.dll 18.6 in pgAdmin 4's runtime folder and copied 10 files into both the AppX folder and its parent) Close the app. In a normal PowerShell (not the Visual Studio one), from the project folder: `powershell -ExecutionPolicy Bypass -File .\tools\install_libpq.ps1 -AppFolder "<folder>"` (Windows blocks unsigned scripts, so the Bypass part is needed; it applies to that one run only). The app runs from the `AppX` folder under its build output (`winui\x64\Debug\FishBalanceWinUI\AppX`), so run it for that folder, and for its parent folder too. (To find that folder while the app is running: `Get-Process | Where-Object { $_.Path -like '*FishBalanceWinUI*' } | Select-Object Path`.) It lists 64-bit libpq files and asks for YES. If it finds nothing it says how to get the official PostgreSQL Windows zip; then re-run with `-From <that pgsql\bin folder>`. Paste me the file list and the "libpq.dll version" line it prints.
- [ ] 6. **D/U** Open the SSH tunnel to the Linux Dell in a normal PowerShell and leave that window open: `ssh -N -L 15433:127.0.0.1:5432 <your Linux login>@<the Linux Dell's address>` (the same login and address you use for MobaXterm; 5432 is PostgreSQL's usual port; at home use the Tailscale address).
- [x] 7. **U** (PASSED 2026-12-18 23:14 (Jack, on 0.28.20): "Connected to the test database (read-only)", PostgreSQL 18.7, 3 finalised days stored 2026-12-16 to 2026-12-18, last load 2026-12-18 13:07 +11. Jack pressed it about 10 times in a row with no crash, so the repeat-press crash fix is confirmed. Earlier note: first try on 0.28.19 CRASHED in krb5_64.dll on the SECOND press; fixed in 0.28.20: library kept loaded, gssencmode=disable, hostaddr; Jack to retry, and press the button several times in a row) Start the app, Settings > Data & about, Test selected, type the `fbm_read_test` password, press the button: "Connected to the test database (read-only)." then the server line, "3 finalised days are stored (2026-12-16 to 2026-12-18)." (or more if later days were loaded) and a "Last load" time.
- [x] 8. **U** (PASSED 2026-12-18 23:19, Jack: "password rejected" sentence shown; the message printed the same technical line twice, fixed in 0.28.22) Type a wrong password: "Not connected. The database password was rejected..." and the button works again straight after.
- [x] 9. **U** (PASSED 2026-12-18 23:19, Jack: "Cannot reach the database. Is the tunnel to the Linux Dell running?", Connection refused) Close the tunnel window (Ctrl+C) and press the button: "Not connected. Cannot reach the database. Is the tunnel to the Linux Dell running?" It answers within about 5 seconds and the window never freezes (try moving it while it waits).
- [x] 10. **U** (PASSED 2026-12-18 23:19, Jack: a plain "Not connected" sentence, no crash. It said "password rejected for fbm_read_live": that is how PostgreSQL answers for a user that does not exist, so it is expected. Jack noted the password box did not clear when switching Test to Live: fixed in 0.28.22, one saved password per database) Choose Live database and test (tunnel open again): a plain "Not connected..." sentence (the live database and its user do not exist yet). No crash.
- [x] 11. **U** (PASSED 2026-12-18 23:19, Jack: "working") Set it back to Test, type the password, press OK. Reopen Settings: the password box shows "(saved - leave blank to keep it)". With the box blank, the test still connects.
- [x] 12. **U** (PASSED 2026-12-18 23:19, Jack: "working") Press Cancel after typing a different password: reopen Settings; nothing changed.
- [x] 13. **U** (PASSED 2026-12-18 23:19, Jack: "working"; the file was `%LOCALAPPDATA%\BalancingAct\database.txt` itself, so the packaged app is not redirected) Look at `%LOCALAPPDATA%\BalancingAct\database.txt` in Notepad: lines `format=1`, `env=test`, `port=15433` and a long `password=` line of letters and digits (not your password). Look in your data folder: `settings.txt` has no database lines and there is no `database.txt` there. (Do not paste the password line anywhere.)

## 0.28.12 checks (privacy tidy-up)

1. **W** Tools > Settings, Data page: the example under the central folder box now reads `\\server-name\fbm` (it used to show a real address).
2. **U** Tools > Settings, Data page: the label reads "Folder (for example `\\server-name\fbm`); leave blank to switch the central copy off".
3. **D** The next time you run `stage5a_dell.sh` or `stage2_dell.sh` (and `stage0_dell.sh`), it first asks "Admin login name (the PostgreSQL administrator):". Type the same admin login you have been using, then the password as before. `fbm_migrate.sh` and `fbm_ingest.sh` are unchanged.

## 0.28.8 checks (Step 5a: the read-only user; D = run on the Linux Dell; test database only)

The `db` folder must be the new one (it now holds migration 0002) and both scripts must sit in the same folder as before. Copy `db`, `tools/fbm_migrate.sh` and `tools/stage5a_dell.sh` to the Linux Dell. Do these in order, one at a time.

- [x] 1. **D** `bash stage5a_dell.sh test check`: shows an empty table for the user, then `database fbm_test exists: true`, owner and app user true.
- [x] 2. **D** `bash stage5a_dell.sh test create` (asks for the `<ADMIN LOGIN>` password): prints `Created fbm_read_test.` On any error: paste it, do not retry.
- [x] 3. **D** `bash stage5a_dell.sh test passwords`: type a NEW password twice (different from every other fbm_ password); keep it in your password manager.
- [x] 4. **D** `bash fbm_migrate.sh test apply` (asks for the `fbm_owner_test` password): `applying 0002_read_role.sql` then `Done`.
- [x] 5. **D** `bash fbm_migrate.sh test verify`: section 5 `unexpected 0`; section 6 shows SELECT allowed on entry, environment, ingest_log and sheet and NOT on schema_migrations, with every `ok` = t; section 7 shows fbm USAGE yes / CREATE no, public no/no, and `can_connect` true for `fbm_test` only; section 8 `unexpected_read 0`.
- [x] 6. **D** (real login test) `psql -h 127.0.0.1 -U fbm_read_test -d fbm_test -c "select count(*) from fbm.entry"` returns 306; then `psql -h 127.0.0.1 -U fbm_read_test -d fbm_test -c "delete from fbm.entry"` must be refused with "permission denied".
- [x] 7. Home test (done 2026-12-18 evening, from the Lenovo over Tailscale): SSH login and a local-forward tunnel both work. (A listening local port proves the tunnel was set up, not that PostgreSQL answered; step 5c proves that.)

Result 2026-12-18 (Jack): checks 1-5 passed on PostgreSQL 18.7. The first `passwords` attempt failed on a mistyped `<ADMIN LOGIN>` password (the script wrongly said "Done."; fixed in 0.28.10) and the second attempt worked. `verify`: app user section 5 `unexpected 0`; read-only user can SELECT entry, environment, ingest_log and sheet but not schema_migrations, USAGE but not CREATE on `fbm`, nothing on `public`, can connect to `fbm_test` only, `unexpected_read 0`. Check 6 (real login) passed: `fbm_read_test` counted 306 entries and a delete was refused with "permission denied for table entry".

## 0.28.5 checks (Stage 6 on `fbm_test`: load your real days; D = run on the Linux Dell)

Copy `tools/fbm_ingest.sh` and the program `fbm_loader` (sent separately) into the same folder on the Linux Dell, then `chmod +x fbm_loader`. The data goes only into `fbm_test`. Your `.fbd` files are only read.

- [x] 1. **D** `bash fbm_ingest.sh test /srv/fbm/history report`: lists 3 files (16, 17 and 18 December) as NEW with 53, 151 and 102 lines, and `Summary: 3 to add, 0 to replace, 0 unchanged, 0 skipped.` Note any "without an entry date" or "entry date different from the day" counts and paste them. It asks for the `fbm_app_test` password and for sudo.
- [x] 2. **D** `bash fbm_ingest.sh test /srv/fbm/history load`: prints `Loaded.`
- [x] 3. **D** `bash fbm_ingest.sh test /srv/fbm/history check`: 3 days stored, with the same line counts as check 1, and 3 `insert` rows in the log.
- [ ] 4. **D** `report` again: all 3 "already stored, unchanged" and `0 to add`.
- [ ] 5. **D** `load` again: `Nothing to load.`
- [x] 6. The `replaced` folder is not read: the report never mentions the older copies.

Result 2026-12-18 (Jack): checks 1, 2, 3 and 6 passed on the real days. 3 days loaded (53, 151, 102 lines), no rows without an entry date, no rows with an entry date different from the day, 3 insert rows in the log. Figures cross-checked against the Stage 0 scan: line counts, lowest and highest weight and price per day all match. Checks 4 and 5 not run yet.

## 0.28.4 checks (Stage 3: create the tables in `fbm_test`; D = run on the Linux Dell)

Copy the `db` folder and `tools/fbm_migrate.sh` to the Linux Dell (for example `scp -r db tools/fbm_migrate.sh <login>@<LAN ADDRESS>:~/` from the unzipped folder; keep `db` and the script in the same folder). Then in MobaXterm, one at a time. Each asks for the **`fbm_owner_test`** password. Only `test` is used here, never `live`.

- [x] 1. **D** `bash fbm_migrate.sh test status`: shows `waiting 0001_price_history.sql` and `1 waiting.`
- [x] 2. **D** `bash fbm_migrate.sh test apply`: prints `applying ...` then `Done`. On any error it prints STOPPED and keeps nothing: paste it, do not retry.
- [x] 3. **D** `bash fbm_migrate.sh test verify`: section 1 shows `fbm_test | test`; section 2 lists five tables owned by `fbm_owner_test` (entry, environment, ingest_log, schema_migrations, sheet); section 5 shows `unexpected 0`.
- [ ] 4. **D** `bash fbm_migrate.sh test apply` again: prints `Nothing to apply.`
- [ ] 5. **D** `bash fbm_migrate.sh test status` shows `applied` and `0 waiting.`

Result 2026-12-18 (Jack): checks 1-3 passed on PostgreSQL 18.7. Five tables owned by `fbm_owner_test`; all 35 privilege results as expected (`unexpected 0`); app user has USAGE but not CREATE on `fbm`, neither on `public`. Checks 4-5 not run (proven in the workspace).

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
- [x] Supplier / Species boxes: several fresh launches in a row - note whether the grey strip glitch (ROADMAP "Known problems") still happens in the Win32 app. STILL HAPPENS 2026-11-26 (v0.24.7): Species box drawn in pieces plus a stuck, faded Debtor tooltip over the list. Not fixed; WinUI does not have it. Left open. Jack rates this a REAL PROBLEM (Win32). UPDATE 2026-12-02: v0.25.28 (repaint reaches the combo's child edit) and v0.25.30 (list no longer painted over by the tab) - one clean session in the /paintlog run, boxes and list drawn properly. Watch over the next few days before calling it fixed. (Jack, 2026-12-18: "seems to be ok")
- [x] Supplier / Species boxes (both apps): typing part of a name completes it, Tab accepts, typing on carries on; typing the start of an alias completes to the alias and is corrected to the real name when you leave the box. (Jack, 2026-11-26)

Crash and failure cases (hard kill with `taskkill /F /IM <exe name>` or Task Manager > Details > End process; do NOT use Exit or the Processes tab):
- [x] Open named file A, close normally. Open file B, kill the app. Relaunch: "Recovered Unsaved Work", B's data, title shows "(unsaved)", NOT linked to A. Save prompts Save As. (Logic is unit-tested; the screen and wording are not.) (Jack, 2026-11-26, Win32. Must be a HARD kill: `taskkill /F /IM FishBalanceManager.exe`; Task Manager "End task" on the Processes tab closes the app politely and proves nothing.)
- [x] WinUI: same crash recovery. Comes back with "(unsaved changes)" and a status bar message, no popup (by design). (Jack, 2026-11-26)
- [x] A half-typed Add Entry row survives a hard kill and reopens in the form (type supplier, species, kgs, price; wait 2 seconds; kill). Win32 works (Jack, 2026-11-27). WinUI works as of v0.24.13 (Jack, 2026-11-27); v0.24.10 to v0.24.12 fixed the saving and the display in steps.
- [x] Finalize Day while the open named file is read-only: the history file is still written and you get a warning that the open file could not be re-saved. Works in both apps (Win32 and WinUI: Jack, 2026-11-28; both use the same core finalize logic).
- [x] Win32: Backup snapshot failure shows a "Backup Snapshot Failed" warning (Jack, 2026-11-28). Method that works: close the app, rename `backups` to `backups_keep`, create an empty FILE named `backups`, start the app. (Read-only on a folder in Explorer does nothing.)
- [x] Price-flagged row: right-click Clear flag works in both apps (Jack, 2026-11-27).

Gmail failure paths (the normal path is in daily use):
- [ ] Cancel the browser sign-in: the app reports it, no crash, window usable. (Jack, 2026-12-18: not going to test this one)
- [x] Unplug the network, Email All Suppliers: a clear "couldn't reach Google" message and the saved sign-in is kept. (Jack, 2026-12-18: liked it - the message suggests the other email ways when not online)
- [ ] Do the first sign-in once on the laptop too (each PC signs in once).

Printing and copies:
- [x] A real physical printer: page not garbled, species names do not run into the Price column. WinUI Print dialog: Copies = 2 gives two copies. (Jack, 2026-12-17: a real printer works.)

Portable and copied exe:
- [x] Portable copy: exe in a new folder with an empty `portable.txt`: title shows [PORTABLE TEST COPY], a `data` folder appears, `C:\BalancingAct\data` untouched, runs alongside the real app, deleting the folder leaves nothing behind. (Jack, 2026-11-28, on the other machine.)
- [ ] Copy ONLY the exe (no manifest file) to a new folder and run it: buttons and tabs themed, boxes draw correctly. (Jack, 2026-12-18: says it did not work last time, thinks that was BEFORE the manifest was embedded (0.18.6); needs one fresh retry)

WinUI Settings:
- [x] Backups: 1 minute and 10 snapshots; add entries over a few minutes: new `backup_*.fbd` about every minute, only 10 kept. (Jack, 2026-12-18: "sure it's fine" - accepted without a specific test)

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
- [x] (Jack, tested many times, 2026-12-18) W: Add Entry with Kgs `13.85`: refused with "Kgs can have only one decimal place (to the nearest 0.1 kg)", nothing added.
- [x] (Jack, tested many times, 2026-12-18) W: Kgs `13.8` is accepted; `24.5+24.5` accepted; `8*30` accepted; `0.25*3` (= 0.75) refused; `0.1+0.2` accepted (shows 0.3).
- [ ] W: Edit an existing entry and change Kgs to `5.55`: refused; to `5.5`: accepted.
- [x] (not needed - Jack, 2026-12-18) W: A file you edit by hand in Notepad so one row says `5.5500` instead of `5.5000`: File > Open refuses it and names the line; your current sheet is untouched. Put it back to `5.5000` and it opens.
- [x] (Jack, tested many times, 2026-12-18) U: the same three entry checks (13.85 refused, 13.8 accepted, 24.5+24.5 accepted) in WinUI.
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

## 0.25.36 checks (WinUI: Manage Names moved to its own file)

- [ ] U: the WinUI project builds (Forms\ManageNamesDialog.cpp is a None item, #included at the end of MainWindow.xaml.cpp).
- [ ] U: Tools > Manage Supplier / Species Names opens; Supplier / Species switch; click a name; rename, merge (tick boxes), add and remove an alias, save an email, Undo: all behave exactly as before.

## 0.25.37 checks (mixed lots, Win32 only - test in the Win32 app; the WinUI edition does not know about them yet)

- [ ] W: Tools > Manage Names > Species: add the alias "x" for "Mixed" yourself (Mixed has to be in the list; use Add to list if it is not). Typing x in Species on Data Entry becomes Mixed with no question.
- [ ] W: type a brand-new species name: the question appears (Yes = add to list, No = save as a mixed lot, Cancel = back). Cancel leaves the form as it was. Yes: the name is in the Species drop-down afterwards. No: the entry is added, the name is NOT in the drop-down and not in names.txt, and the status note says "saved as a mixed lot".
- [ ] W: type the same mixed lot name again (also in different capitals): no question, accepted quietly, spelling corrected.
- [ ] W: Manage Names > Species: the mixed lot shows "mixed lot" in the last column (also when no entry on the sheet uses it). Select a normal species and press Make mixed lot: it leaves the list (status line says so, and how many aliases went with it). Make normal species puts it back in the list.
- [ ] W: names ending in x, or containing mix, & or "and", show "mixed lot?" as a suggestion only; nothing is flagged until you press the button.
- [ ] W: rename a mixed lot (rock x to blk flt x): the entries change and the new name is also a mixed lot, not in names.txt. Rename or merge a mixed lot into a normal species such as Black Flathead: it becomes ordinary. Undo restores the entries, names and flags.
- [ ] W: By Species shows each mixed lot as its own row with its own Avg / Weighted / Highest / Lowest; Total Overview, Breakdown and the books are exactly the same as before.
- [ ] W: close and reopen the app: mixed lots are remembered (`mixedlots.txt` in the data folder); names.txt has no mixed lot names (except Mixed if you added it).

## 0.25.39 checks (no unusual-price marks on mixed lots, Win32)

- [ ] W: with Mixed flagged (Make mixed lot), enter several Mixed rows at very different prices (say 8.00 and 1.00): none gets the unusual-price mark. An ordinary species with one price far from the rest still does.
- [ ] W: open an older sheet whose Mix / Mixed rows carried the mark: once Mixed (and Mix, if merged or flagged) is flagged, the marks disappear after the next change on screen.
- [ ] W: pressing Make normal species brings the check back for that name.

## 0.25.40 checks (Win32)

- [ ] W: type a new species name ending in x that starts like an alias (for example your "mlt" alias plus "flat x"): the first and only question is the new-species one (Yes = add to list, No = save as a mixed lot), not "did you mean ...?".
- [ ] W: a misspelt ordinary species (no x, no mix) still gets the "did you mean ...?" question.

## 0.25.41 checks (Win32 Settings window)

- [ ] W: Tools > Settings: on every tab (Email, Backups and flags, Display and printing, Data and about) the labels and the radio buttons have no grey bar behind them - the background matches the page. Open it several times, also straight after starting the app.
- [ ] W: switching tabs, then OK and Cancel, still work; nothing turns black or leaves a patch; the radio button choices still show and change.
- [ ] W: at larger text sizes and 125% / 150% scaling the same.

## 0.25.42 checks (Win32 autocomplete)

- [ ] W: with the alias "x" for Mixed, type just x in Species: it stays "x" (no Xmas Crabs suggestion); Tab / Add turns it into Mixed.
- [ ] W: type x then m: it now completes to Xmas Crabs as before.
- [ ] W: an ordinary prefix (for example "gum") still completes to its name; "mix" still completes to Mixed.
- [ ] W: type "cala" (it completes to Calamari), then a space, then x: you get "cala x" - the space and x stay.
- [ ] Run run_tests.bat: the Windows integration smoke test (add, edit, delete, reconcile, save, reload, finalize) passes again.

## 0.25.43 checks (WinUI mixed lots)

- [ ] WinUI builds with no errors (new file Forms\MixedLots.cpp is a "None" item; MainWindow.xaml.cpp includes it at the end).
- [ ] WinUI: Tools > Manage Names > Species: "Mixed" shows "mixed lot, in list"; the Lot type row shows "A mixed lot: kept out of the Species suggestions." and a Make normal species button. Suppliers: no Lot type row.
- [ ] WinUI: Add Entry with a brand-new species (for example "test fish"): the "New Species?" question appears. Add to species list = it joins the list and the suggestions. Mixed lot = entry saved, name NOT in the Species drop-down, and names.txt does not contain it (mixedlots.txt does).
- [ ] WinUI: type a new name ending in x (for example "rock x"): the question comes first with no "did you mean" before it. Cancel adds nothing.
- [ ] WinUI: type that mixed lot again: accepted with no question.
- [ ] WinUI: a mixed lot row never shows the price warning mark, even with very different prices.
- [ ] WinUI: Manage Names, rename a mixed lot ("rock x" to "blk flt x"): entries change, it is still a mixed lot, names.txt unchanged. Undo puts it back.
- [ ] WinUI: Make mixed lot on an ordinary species takes it out of the Species list; Make normal species puts it back.
- [ ] Open the same day in the Win32 app: the same names are mixed lots (shared mixedlots.txt).

## 0.25.44 checks (Finalize warns about entry dates)

Run `run_tests.bat` first: expect 402 tests passing in the unit section.

- [ ] W+U: a sheet whose entries are all dated the same day, Finalize with that same date: NO extra warning, Finalize works as before.
- [ ] W+U: a sheet dated Monday, Finalize and pick the previous Saturday: a warning says how many entries are not dated Saturday, lists the date they carry (Monday), says balances and totals are not affected, and names Edit > Change Date of All Entries. Win32: Yes/No with No selected; WinUI: Cancel selected.
- [ ] W+U: choose No / Cancel: nothing is finalized and nothing changes. Then Edit > Change Date of All Entries (Date box on Saturday) and Finalize again: no warning.
- [ ] W+U: choose Yes / "Finalize anyway": the day finalizes exactly as before (the later "already exists" and "Handling fees?" questions still appear when they apply).
- [ ] W+U: a sheet with entries on three or more different other dates: the list shows the three commonest and "entries on N other date(s)".
- [ ] W: the dates in the warning follow Settings (day/month format) like the rest of the app.

## 0.25.45 checks (Finalize copies to the central folder)

Use a TEST sheet for all of these (never a real trading day), and a plain local folder first (create `C:\Temp\central` in Explorer). W = Win32 app, U = WinUI app.

Run `run_tests.bat` first: expect 409 tests passing in the unit section, and the Windows integration section passing (it now includes six "central copy" tests).

- [ ] W+U: Settings has a new "Central folder on the Linux Dell" box (Win32: the "Data folder & about" tab; WinUI: the Backups page). It is blank by default. Type `C:\Temp\central`, OK, reopen Settings: it is remembered. Close and reopen the app: still remembered.
- [ ] W+U: with the box BLANK, Finalize a test day: works exactly as before and says nothing about a central folder.
- [ ] W+U: with the box set to `C:\Temp\central`, Finalize a test day: the "Day Finalized" message also says "Also copied to the central folder." and `C:\Temp\central\history\<date>.fbd` now exists.
- [ ] W+U: Un-finalize that day, change nothing, Finalize again: the message says the central folder "already has this exact record".
- [ ] W+U: Un-finalize, change one entry, Finalize again: the message says the central copy was updated (replaced), and the file in the central folder now has your change.
- [ ] W+U: open the central file in Notepad, add a letter, save. Un-finalize the day on the app, change an entry, Finalize: the message says NOT copied because the central folder holds a DIFFERENT record; the file in the central folder still has your Notepad letter; the day is still finalized on this PC.
- [ ] W+U: set the box to a folder that does not exist (for example `C:\Temp\nowhere`), Finalize a test day: the message says NOT copied yet (could not be reached) and the day is still saved and finalized here. The message icon is a warning.
- [ ] W+U: File > Copy Finalized Days to Central Folder with the box blank: tells you to set the folder in Settings first.
- [ ] W+U: set the box to `C:\Temp\central` and delete one test day's file from `C:\Temp\central\history`, then File > Copy Finalized Days...: says that day was copied and the rest were already there. Run it again: nothing new is copied.
- [ ] W+U: File > Copy Finalized Days... with the box set to the missing folder: says it could not be reached and nothing was copied.
- [ ] U: after Finalizing, a day that was written next to the saved file (the WinUI app puts history beside the file) also arrives in the central folder.
- [ ] W+U, the real share: set the box to `\\<LAN ADDRESS>\fbm` (Lenovo on the home network), Finalize a test day: "Also copied to the central folder." and the file shows in Explorer at `\\<LAN ADDRESS>\fbm\history`. Then DELETE that test file from the share (test days must not stay in the live history).
- [ ] W+U, the real share: with the Linux Dell switched off (or the Lenovo off the home network), Finalize a test day: it pauses for a few seconds at most, the day is saved here, and the message says NOT copied yet. Switch the Linux Dell back on and run File > Copy Finalized Days...: that day arrives. Delete the test file from the share again.

## 0.25.46 checks (Enter = OK, the Settings colour, the replaced-record safety net)

Run `run_tests.bat` first: expect 409 tests passing in the unit section and the Windows integration section passing (the central-copy tests now also check the safety net). Version in the status bar: 0.25.46.

- [ ] W: after a correction replaces a central record (check 5 above), `history\replaced\<date>_<time>.fbd` appears in the central folder holding the OLD record, and the message says so. Finalizing yet another correction adds a second file there.
- [ ] W: Finalize Day window: press Enter with the date shown: it finalizes (same as clicking OK). Tab moves between the date, OK and Cancel.
- [ ] W: Settings window: press Enter in a one-line box (for example Subject): it saves and closes (same as OK). In the Signature box, Enter makes a new line and does NOT close the window.
- [ ] W: open and close Settings about ten times, including straight after starting the app and after a Finalize: the labels and the margin around the tabs are never blue.

## 0.25.47 checks (Esc cancels Settings and Finalize Day)

Status bar shows 0.25.47.

- [ ] W: open Settings, change something (for example the Subject), press Esc: the window closes and the change is NOT saved (reopen Settings to see the old text).
- [ ] W: open Finalize Day, press Esc: the window closes and nothing is finalized.
- [ ] W: in Finalize Day, open the date drop-down calendar and press Esc: only the calendar closes; the window stays. A second Esc closes the window.
- [ ] W: in Settings, open the Printer drop-down (Display and printing tab) and press Esc: only the list closes; a second Esc closes Settings.

## 0.25.48 checks (Australian spelling)

Status bar shows 0.25.48. Older checks in this file still say "Finalize"; on screen it now says "Finalise".

- [ ] W+U: the button on the Data Entry tab reads **Finalise Day**; once a day is finalised the Win32 button reads **Un-finalise Day** (WinUI shows its locked bar).
- [ ] W+U: Finalise a test day: the message says "Finalised as ...". Win32 message box title: "Day Finalised".
- [ ] W: Finalise the same date twice: the question is titled "Already Finalised". The status bar on a locked day says "FINALISED (date) - File: ...".
- [ ] W+U: the File menu item reads "Copy Finalised Days to Central Folder". The Settings note under the central folder box says "finalised days".
- [ ] W+U: with entries dated differently, Finalise shows the Entry Dates warning ending "Finalise anyway?" (Win32) / button "Finalise anyway" (WinUI).
- [ ] W+U: open an OLD finalised file (made before this version): it opens, still locked, same totals. Nothing in the file format changed.
- [ ] W: the Handling fees list's OK button reads "Finalise".

## 0.25.49 checks (shared name lists)

Run `run_tests.bat` first: expect 414 unit tests passing and the Windows integration section passing (seven new "shared name lists" tests). Status bar shows 0.25.49.

All of these work on ONE PC with a test central folder (`C:\Temp\central`, set in Settings) and Notepad playing "the other PC". W = Win32, U = WinUI. Do the whole list in one app, then checks 1, 4 and 5 in the other.

- [ ] W+U: File > Sync Name Lists with Central Folder: says the lists were sent to the central folder. `C:\Temp\central\shared\names.txt` and `mixedlots.txt` now exist. Run it again: says they are already the same.
- [ ] W+U: clear the central folder box in Settings, File > Sync Name Lists...: tells you to set the central folder first. Put it back.
- [ ] W+U: set the box to a folder that does not exist: the menu item says the central folder could not be reached and the lists on this PC are unchanged. Typing entries, adding a new supplier and saving all still work at normal speed. Put the box back.
- [ ] W+U: add a new supplier (Manage Names, or type a new name in an entry and accept it). Open `C:\Temp\central\shared\names.txt` in Notepad: the supplier is in it.
- [ ] W+U, "the other PC changed it": in Notepad, add the line `S|Test Supplier From Other PC|2026-12-14` to `C:\Temp\central\shared\names.txt` and save. In the app open Manage Names: that supplier is in the Supplier list, and it is also in the Supplier box on Data Entry. Delete it again in Manage Names: it disappears from the shared file too.
- [ ] W+U, "both changed": close the app. Add the line `S|Local Only Supplier|2026-12-14` to `C:\BalancingAct\data\names.txt` AND the line `S|Shared Only Supplier|2026-12-14` to `C:\Temp\central\shared\names.txt`, save both, start the app. A message says the lists were changed on both PCs and have been combined. Both suppliers are in the list, and the two names.txt files are now identical. Then delete both test suppliers in Manage Names.
- [ ] W+U, "a PC with no lists" (like the HP on its first run): close the app, rename `C:\BalancingAct\data\names.txt` to `names.txt.aside`, start the app: the Supplier and Species lists fill from the shared copy. Close the app, delete the new `names.txt` and rename `names.txt.aside` back.
- [ ] W+U, mixed lots: make a new mixed lot (type a new species such as `test rock x` and choose Mixed lot, or Manage Names > Make mixed lot). `C:\Temp\central\shared\mixedlots.txt` now has it. Remove it again.
- [ ] W+U, the real share: set the Lenovo's central folder to `\\TAILSCALE IP\fbm`, File > Sync Name Lists...: `\\TAILSCALE IP\fbm\shared` now has `names.txt` and `mixedlots.txt`. Then switch Tailscale off (or the Linux Dell): the menu item says it could not be reached (automatic syncs at start-up are silent by design). Start-up was too slow with Tailscale off in 0.25.49; see the 0.25.50 checks.

## 0.25.50 to 0.25.59 checks (start-up speed away from the share, sync pause)

Run `run_tests.bat` first: 414 unit tests passing and the Windows integration section passing (one new test about giving up on a network path). Status bar shows 0.25.52 (0.25.53: see the two extra checks below).

- [ ] W+U: central folder `\\TAILSCALE IP\fbm`, Tailscale OFF: close and start the app. It opens within about 3-4 seconds (0.25.50 took about 10). Typing entries and saving are at normal speed.
- [ ] W+U: same, File > Sync Name Lists with Central Folder: says the central folder could not be reached, within about 4 seconds.
- [ ] W+U: with Tailscale off, finalise a day: the Day Finalised message appears within about 4 seconds and says the central folder could not be reached; the day is still finalised on this PC.
- [ ] W+U: Tailscale ON again, File > Sync Name Lists...: sent / already the same. `\\TAILSCALE IP\fbm\shared` has `names.txt` and `mixedlots.txt`.
- [ ] W+U, the pause follows the folder: with the central folder set to a missing folder (as above, so a sync fails), open Settings, change it to `C:\Temp\central`, OK, then add a new supplier: it appears in `C:\Temp\central\shared\names.txt` straight away (no 5 minute wait). Put the folder back, delete the test supplier.
- [ ] U (0.25.53): Settings > Data & about now has "Central folder on the Linux Dell" under the data folder (and it is no longer on Backups & flags). Type a folder, OK, reopen Settings: it is remembered. The Win32 app shows the same value.
- [ ] U (0.25.53): open File, Edit, Tools and Help: the drop-down menus are white (light theme), not grey. If they are still grey, say so: it is then not coming from our resources.
- [ ] U (0.25.54): Print Preview is clearly bigger than before: with the window maximised the page fills most of the screen height and is easy to read. Next / Previous still work, Print... still opens the print dialog, Close closes it. Try it with the window small as well: nothing is cut off, the buttons are reachable (the dialog scrolls if it must).
- [ ] W+U (0.25.55): switching folders must not replace this PC's lists. Note what suppliers you have. In Settings change the central folder to `C:\Temp\central` (which has an older, different list) and press OK, then use File > Sync Name Lists: you get "combined" (or "sent"), never "updated from the central folder", and every supplier you had is still in Manage Names. Switch back to `\\TAILSCALE IP\fbm` and sync: also fine, nothing missing.
- [ ] W+U (0.25.56): Print Preview of the Breakdown Report: text is clearly bigger and easy to read. Look at the longest names (for example "King George Whiting Total", "Crayfish (Cooked) Total", a long supplier name): nothing runs into the next column or over a grid line. The prices, kgs and totals columns line up and the biggest total ($ with thousands) fits on the page. Check the last page and GRAND TOTAL too.
- [ ] W+U (0.25.56): the report's Book Total line reads like `Book Total (Debtor + Cash): $1,200.00 + $1,100.00 = $2,300.00`. With only a Debtor amount it shows `$1,200.00 + $0.00 = $1,200.00`. With a book written as several amounts (`1000+250-40;500`) the debtor part is that evaluated total. Type something unreadable into Debtor (for example `12abc`): the line shows `--`.
- [ ] W+U (0.25.56): print or save to PDF once (Microsoft Print to PDF): same layout as the preview, the text is bigger than before, page count is sensible.
- [ ] U (0.25.57): Print Preview dialog is much wider and taller than the old 550 px: with the window maximised the page fills most of the window height and is easy to read; Next / Previous / Print... / Close work. Make the window small and open it again: nothing is cut off. The other dialogs (Settings, Finalise Day, Manage Names prompts) look the same as before.
- [ ] U (0.25.58): Print Preview heading is small (one line, about the size of a menu label) and the page starts close under it and is bigger than before. Nothing is cut off with the window maximised or small.
- [ ] W (0.25.59): open Manage Supplier / Species Names and press Esc straight away: it closes. Open it again, click Species / Suppliers, a name, Rename, Merge ticked, Remove from list, Undo (the buttons, one at a time) and press Esc after each: it closes every time. Open the "Also known as" drop-down and press Esc: the list closes first, the window stays; Esc again closes the window. Typing in the Name or Email box and pressing Esc still closes it.

## 0.25.60 checks (Saved time, PC name, newer-copy warning)

Passed (Jack, in chat, 2026-12-17). Win32 and WinUI; both warning boxes seen, Newer Copy first, then Discard.

Run `run_tests.bat` first: 418 unit tests passing and the Windows integration section passing (five new "open check" tests). Do the earlier unticked 0.25.50 to 0.25.59 checks in the same sitting.

- [x] W+U: the title bar reads `Fish Balance Manager - <file>  -  <this PC's name>` (for example `... - OFFICE-PC1`). With no file it reads `(unsaved)  -  <PC name>`.
- [x] W+U: save a file, then look at the status bar: `File: <name>  (saved <date> <time>)`, the time being now. Save again a minute later: the time moves on. Open a different file: its own saved time is shown. A brand-new unsaved sheet shows no saved time.
- [x] W+U: a file in the OneDrive handover folder (a local path) shows the saved time too.
- [x] W+U: no warning in the ordinary cases: open yesterday's file while working on today (different day) - no warning. Open a file you just saved - no warning. Open the file that is already open - no warning.
- [x] W+U, the newer copy: (1) enter a few rows for a day and Save As `handover.fbd` somewhere. (2) Add one more row (so this PC's sheet is newer than `handover.fbd`) and wait for autosave (a minute) or press Save As to a different name. (3) Open `handover.fbd` again: the app asks "This PC has a newer copy of <day>" with this PC's saved time and the file's saved time. Answer No: nothing changes. Open it again, answer Yes: it opens.
- [x] W+U, the finalised record: finalise a test day, then open an older, unfinalised copy of the same day you saved earlier: the warning says the finalised record on this PC is newer. (Move that test day out of history afterwards.)
- [x] W+U: Recent Files uses the same check (open the same file from File > Recent Files).

## 0.26.0 checks (Find box in Manage Names)

Passed (Jack, in chat, 2026-12-17). Find box, Merge with Find, clearing on tab switch and the Manage Names buttons all worked; WinUI Esc works.

Run `run_tests.bat` first: 426 unit tests passing. The 0.25.60 checks above are still open - do them in the same sitting.

- [x] W+U: open Tools > Manage Supplier / Species Names: the cursor is already in the Find box. Choose Species and type `gum`: the list jumps to "Gummy Shark" (or the first species starting with it) and scrolls it into view, the Name box below shows it, and the note says how many matches.
- [x] W+U: type something that is only part of a name in the middle (for example `whit` when you have King George Whiting and Sand Whiting): it selects the first one that STARTS with it if there is one, otherwise the first that contains it. Press Enter: it moves to the next match; at the last match Enter wraps to the first. The note shows "N matches (Enter = next)".
- [x] W+U: type an alias (an "also known as" spelling): it finds the name that has that alias. Type nonsense: the note says "No match" and the selection does not move.
- [x] W+U: Merge still works with Find: tick one name, type to find a second name far down the list, tick it, press "Merge ticked...": both are in the merge (the first tick was not lost while finding).
- [x] W+U: switch between Suppliers and Species: the Find box is cleared. Rename / Remove from list / Make mixed lot still work on the name Find selected.
- [x] W: with text in the Find box press Esc: the text clears and the window stays open; Esc again closes the window. Enter in the Find box goes to the next match (no beep, the window does not close).
- [x] U: Enter in the Find box goes to the next match and does NOT close the dialog.

## 0.26.1 checks (WinUI Print Preview as a full-window panel)

Passed (Jack, in chat, 2026-12-17): accepted ("I'll take it"). The page size was then made adjustable in 0.26.3.

- [x] U: File > Print Preview (or the Print Preview button): a panel covers the whole window, with "Print Preview - Breakdown Report" at top left, Previous / Page 1 of N / Next in the middle, and Print... / Close at top right. The page is much wider than before and prices are easy to read.
- [x] U: scroll with the mouse wheel / scroll bar: the page scrolls up and down. Next moves to page 2 and starts at its top; Previous goes back.
- [x] U: make the window narrower and wider, then reopen: the page follows the width and nothing is cut off at the sides.
- [x] U: Esc closes the preview and the sheet underneath is as it was. Close does the same.
- [x] U: Print... closes the preview and opens the Windows Print dialog (choose Microsoft Print to PDF): the PDF matches the preview.
- [x] U: click Print Preview twice quickly: only one panel opens.
- [x] U: a report with more than the page cap (if you can make one) shows the red warning line under the bar.

## 0.26.2 checks (fee and distributed lines skip the unusual-price warning)

Passed (Jack, in chat, 2026-12-17; check 5 passed after the holder name was in Settings). Run `run_tests.bat` first: 432 unit tests passing.

- [x] W+U: open the sheet where Mussels showed a Handling fee ($0.80) and a Distributed ($0.00) line with the warning marker: after opening, those two rows have no warning marker or red tint.
- [x] W+U: enter a Mussels sale line, then a $0.80 line and right-click > Mark as handling fee: its warning marker (if it had one) goes at once, and the other Mussels lines are not newly flagged.
- [x] W+U: enter a $0 line for a species: it becomes Distributed and is never flagged.
- [x] W+U: enter a clearly mistyped sale price (ten times the others, for a species with at least 4 other entries): it is still flagged.
- [x] W+U: Finalise Day with a handling-fee review ticking a holder line as a fee: afterwards that line is not flagged.

## 0.26.3 checks (Print Preview Size box, WinUI)

All five passed (Jack, in chat, 2026-12-17).

- [x] U: Print Preview has a "Size" box at the top right, next to Print... and Close, showing 100%.
- [x] U: choose 50% and 75%: the page gets smaller and you see more of it. Choose 150% and 200%: the page gets bigger, the prices are easy to read, and you can scroll sideways as well as up and down.
- [x] U: change the size, then press Next / Previous: the size stays and the new page starts at its top.
- [x] U: change the size, then make the window wider or narrower: the page keeps the chosen percentage of the window width.
- [x] U: close and reopen Print Preview: it starts at 100% again. Print... and Esc / Close still work.

## 0.26.4 checks (Excel export, printout styling)

Passed (Jack, in chat, 2026-12-17). Excel export all worked. Item 9 (the printout band) was seen working, then deliberately removed in 0.26.5 at Jack's request; the Excel blue shading stays.

Run `run_tests.bat` first: 440 unit tests passing.

- [x] W+U: File > Export to Excel... (the menu item was "Export to CSV..."): the file type box offers Excel Workbook (*.xlsx) first and CSV File (*.csv) second. Save as `test.xlsx`.
- [x] W+U: open `test.xlsx` in Excel: four sheets along the bottom - Entries, Overview by Supplier, By Species, Breakdown - and nothing is all on one sheet. No "repair" or "corrupt" message.
- [x] W+U: Entries has every line (Date, Supplier, Species, Kgs, Price, Total, Notes). Click a Kgs or Total cell: it is a number (the status bar shows a SUM when you select a column), not text.
- [x] W+U: Overview by Supplier and By Species totals match the screens. Breakdown: each supplier's SUPPLIER TOTAL row is bold and shaded, species total rows are plain, GRAND TOTAL at the bottom matches the app.
- [x] W+U: the header row of each sheet is bold and stays in view when you scroll down.
- [x] W+U: put a note starting with `=` (for example `=1+1`) on an entry and export: it shows as text in Excel, not 2.
- [x] W+U: export again with the CSV File type (or a name ending .csv): the old single CSV file is still written and opens in Excel.
- [x] W+U: type a file name with no extension and pick Excel: it saves as .xlsx. Replace an existing file: you are asked first.
- [x] W+U: Print Preview of the Breakdown report: a supplier's Total row has a light blue-grey band, bold text and a thick dark line underneath; species totals are NOT bold; the supplier's name in the left column is bold. Suppliers are clearly separated.
- [x] W+U: the PDF (Microsoft Print to PDF) and a real print look the same as the preview, and the GRAND TOTAL line at the end still looks right (no stray lines or gaps). Check a supplier whose rows run across a page break.

## 0.26.5 checks (printout lines, Win32 About)

All four passed (Jack, in chat, 2026-12-17).

- [x] W+U: Print Preview of the Breakdown report: a supplier's Total row is bold with a thin black line under it and NO coloured band; species totals are plain (not bold); the supplier's name in the left column is bold; the line between suppliers is thin, not heavy.
- [x] W+U: the PDF / a real print looks the same, including the GRAND TOTAL line at the end and a supplier that runs across a page break.
- [x] W: Help > About: short, grouped under headings, easy to read, fits on screen without a long scroll; the version is in the title bar.
- [x] W+U: Export to Excel still has the blue-grey shading on the supplier total rows (only the printout lost its band).

## 0.27.0 checks (several email addresses, don't-email)

Run `run_tests.bat` first: 480 unit tests passing. Use Gmail drafts (what the staff use) for most of these; nothing is sent, drafts are only created.

- [x] W+U: Manage Names > Suppliers, pick a test supplier, type two addresses and click Save Email: it saves and the Email column shows them with a ";". Reopen the window (or the other app): still there. (Jack, 2026-12-17: saves and persists, confirmed across both apps.)
- [x] W (0.27.13): Manage Names > Suppliers and Species: every column (Name, Entries, Email, Also known as, the note column) fits without sideways scrolling; resize the window and they follow. A two-address supplier's list is mostly readable in the column and fully readable in the box below. (Jack, 2026-12-18)
- [x] W+U (0.27.12 warning): type an address with a mistyped ending such as `anc@anc.ocm` and Save Email: a question names it, suggests ".com" and asks "Save it anyway?" (default No). No keeps the box as typed and saves nothing; Yes saves it. A normal address (`.com`, `.com.au`, `.net`) saves with no question. Several addresses: only the odd ones are listed. (Jack, 2026-12-18: asks, No keeps the box, Yes saves, normal endings no question, several addresses list only odd ones)
- [x] W+U (0.27.11 display fix): with a supplier that has two or more addresses, the whole list can be read: the Email box is wider and wraps (Enter still saves), and the Email column is wide enough for two addresses. U: hover the Email column to see the whole list. Save, reopen: nothing changed or lost, and a one-address supplier still looks normal. (Jack, 2026-12-18: shows most of it; WinUI hover tooltip works; Win32 tooltip asked for - built in 0.27.17, see below)
- [x] (Jack 2026-12-17: junk and junk-plus-good were refused and not saved. NOT covered: a well-formed address with a mistyped ending such as `anc@anc.ocm` is accepted - the check only looks at shape. 6th-address refusal passed 2026-12-18.) W+U: type junk (`abc` or `jo@abc.com, abc`): a message names the bad address and nothing is saved. A 6th address is refused.
- [x] W+U: Email Suppliers > Create emails (Gmail): the draft for that supplier has the first address in To and the second in Cc. (Jack, 2026-12-17)
- [ ] W+U: with the mail-app link or Outlook (.eml) mode: same To / Cc.
- [x] W+U: a supplier with one address, and a supplier with no address (blank To), still work exactly as before. (Jack, 2026-12-18)
- [x] W+U: tick "Don't email" beside the Email box for a test supplier: it saves at once (status line says so), the Email column shows `not emailed  (addresses...)`, and the addresses are still in the box. Untick: back to normal. (Jack, 2026-12-18)
- [x] W+U: tick "Don't email" on a supplier with NO address: the column shows `not emailed`; untick it: `no email saved`. (Jack, 2026-12-18)
- [x] W+U: Email Suppliers notes screen: the "Don't email this supplier today" tick is ALREADY ticked for the supplier you marked in Manage Names, and the list shows `(not emailing)` beside it; suppliers with no address show `(no address)`. (Jack, 2026-12-18)
- [x] W+U: untick the usually-skipped supplier on the notes screen and Create emails: it gets a draft. Tick a usually-emailed supplier and Create emails: no draft for it. The confirmation message lists who is "Not emailing (left out)". (Jack, 2026-12-18)
- [x] W+U: after that run, open the notes screen again: the ticks start from the Manage Names settings again (today's changes were not remembered), and Manage Names is unchanged. (Jack, 2026-12-18)
- [x] W+U: "Skip - no notes" still leaves out the ticked suppliers. (Jack, 2026-12-18)
- [x] W+U: tick every supplier: a message says none are being emailed and nothing is created. Cancel on the notes screen creates nothing. (Jack, 2026-12-18)
- [x] (Jack, 2026-12-18) W+U: rename a supplier that has two addresses / the tick, and merge it into another: the addresses and tick follow as a single address did. Undo puts them back.

## 0.28.0 (Stage 4, first part)

Nothing to try by hand: `src/core/SalesRows.h` is not used by either app yet. `run_tests.bat` now has 480 unit cases (23 new, in `tests/test_sales_rows.cpp`).

## 0.27.17 checks (Win32 hover tooltip)

- [ ] W: Manage Names > Suppliers: rest the pointer on an Email cell whose address list is cut off: a tooltip shows the whole list (wrapping). Move to another cut-off cell: the tooltip changes. A cell that fits shows no tooltip. The same for "Also known as". Leaving the list hides it.

## 0.27.14 checks (WinUI menu access keys: Alt, then a letter)

All four passed (Jack, 2026-12-18).

- [x] U: press and release Alt: small key tips appear on File, Edit, Tools and Help. Press F: the File menu opens with key tips on its items (New N, Open O, Save S, Save As A, Restore from Backup B, Copy Finalised Days D, Sync Name Lists L, Recent Files R, Export to Excel E, Print Preview V, Print Breakdown P, Exit X).
- [x] U: Alt, E opens Edit (Undo Delete U, Change Date D); Alt, T opens Tools (Manage Names M, Settings S); Alt, H opens Help (About A).
- [x] U: Alt, F, S saves; Alt, T, M opens Manage Names; Alt, T, S opens Settings. Esc backs out. Ctrl+S, Ctrl+O, Ctrl+P and the other shortcuts still work.
- [x] U: Alt, E, U is greyed out (nothing happens) when there is nothing to undo.

## Key older checks (condensed from 0.25.15 to 0.25.59; added 2026-12-18)

If these pass, tick the old sections above on trust. Use COPIES or TEST sheets and a test central folder (`C:\Temp\central`), never a real trading day.

- [x] K1 W+U (0.25.15): Kgs `13.85` is refused; `13.8`, `24.5+24.5` and `8*30` are accepted; `0.25*3` refused. (Jack: tested many times in daily use, 2026-12-18)
- [x] K2 W (0.25.15): NOT NEEDED - Jack: nobody hand-edits these files, treat as irrelevant (2026-12-18).
- [x] K3 W+U (0.25.16): price `0` shows Distributed; edit it to `5` and the Type goes blank. (Jack, 2026-12-18)
- [x] K4 W+U (0.25.16): select three priced rows, right-click, mark as handling fee, then as sale. No total changes. A $0 row selected with them stays Distributed. (partly seen: Jack marked a $0.80 line as handling fee by right-click on 2026-12-17 and it behaved; three-row selection and "no total changes" not reported) (Jack: three rows to fee then sale works, 2026-12-18)
- [x] K5 W+U (0.25.16): Save, close and reopen: Types are kept. Open the same file in the other app: same Types. (Jack, 2026-12-18)
- [x] K6 W (0.25.17): Finalise with holder rows: the "Handling fees?" list appears with the matching-kg row pre-ticked. Cancel, Esc and the close button leave nothing finalised. Enter finalises. (partly seen: the Finalise list appeared and worked on 2026-12-17/18; Cancel, Esc and Enter not reported) (Jack, 2026-12-18)
- [x] K7 W+U (0.25.33): Edit > Change Date of All Entries: the question names the date and count (default No); totals are unchanged; a finalised day refuses. (Jack, 2026-12-18)
- [x] K8 W+U (0.25.44): Finalise with a date different from the entries' dates: the warning appears; No changes nothing; after Change Date there is no warning. (Jack, 2026-12-18)
- [x] K9 W+U (0.25.45): with the central folder set to `C:\Temp\central`: Finalise copies the day; Finalise again unchanged says "already has this exact record"; changed says replaced; a hand-edited central file says NOT copied (different record). (2026-12-18: found in CHANGELOG 0.25.46 - "changes found while testing 0.25.45": the replaced-record safety net and the reworded "different record" message came from Jack running the central copy for real)
- [x] K10 W+U (0.25.45): central folder set to a folder that does not exist: the day still saves here, the message says NOT copied yet, no freeze. (2026-12-18: indirect evidence only - CHANGELOG 0.25.50 and 0.25.51 fixed slow start-up and slow Finalise with the central folder unreachable (Tailscale off), which Jack hit in real use; the 3-second result was not separately recorded) Jack confirmed it works, 2026-12-18.
- [x] K11 W+U (0.25.45): File > Copy Finalised Days to Central Folder: copies only the missing days; blank box tells you to set the folder. (2026-12-18: searched Testing.md, CHANGELOG, ROADMAP, ROADMAP_ARCHIVE, project docs and memory: no record that File > Copy Finalised Days was ever run, so NOT ticked) Jack: used it on 2026-12-17 and it worked (told in chat 2026-12-18; no earlier record).
- [x] K12 W+U (0.25.49): shared name lists, using Notepad on `<central>\shared\names.txt` as the other PC: a name added there appears after Sync Name Lists; a name you add here reaches the file. (2026-12-18: partly evidenced - CHANGELOG 0.25.55: after switching the central folder in Settings the app said the lists were updated from the central folder, so shared names were in real use; the other-PC-changed and both-changed cases are not individually recorded)
- [x] K13 W+U (0.25.50-0.25.59): with Tailscale off and the real share unreachable, the app opens in about 3 seconds and still works. (Jack: known to work, 2026-12-18)
- [x] K14 W+U (0.25.37/0.25.43/0.25.39): flag a species name as a mixed lot in Manage Names: it shows as mixed, and mixed lots get no unusual-price marks. (Jack, 2026-12-18)
- [x] K15 W+U (0.25.46/0.25.47): in Settings and Finalise Day, Enter = OK and Esc cancels. (Jack, 2026-12-18)
- [x] K16 U (B2): kill the app (`taskkill /F /IM FishBalanceWinUI.exe`), restart, accept recovery: the named file and rows come back. (already passed: Jack 2026-11-26/27, see the B2 and "Still to check" lines)
- [x] K17 W+U (0.25.42): typing in the Supplier and Species boxes suggests and completes names as before. (already passed: "Supplier / Species boxes (both apps)" line under Still to check)
- [x] K18 W+U: the Excel (0.26.4) and printed breakdown still match the screen totals for one real-looking test day. (covered: 0.26.4 Excel export, the printout checks and a real printer all passed)

## 0.27.7 checks (holder supplier default is now empty)

- [ ] W+U, EVERY PC (Lenovo done 2026-12-17; the HP is still to do - it has no app yet) (Lenovo, and the HP before it goes live): Tools > Settings > Suppliers to review at Finalise contains your holder supplier's name (type it if the box is empty, then OK). Without it, Finalise lists no handling-fee review rows.
- [x] W+U: Finalise a test day that has a row from that supplier: the "Handling fees?" list still appears. (Jack, Lenovo, 2026-12-17)
- [x] (Jack, 2026-12-18: green on 0.27.13) W+U: run_tests.bat passes (unit 456; the Windows integration suite passes again after the 0.27.7 test fix).
