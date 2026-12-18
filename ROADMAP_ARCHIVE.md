# Roadmap archive (frozen at v0.10.17 - 2026-10-17)

**This is history, not the plan.** Everything below is the old ROADMAP.md exactly as it stood at v0.10.17, kept so no
design notes, test results or reasoning are lost. The current plan is in `ROADMAP.md`. Where an item below says
"awaiting test" or is unticked, ROADMAP.md / Testing.md say what is actually still open. Two boxes were ticked during
the v0.10.18 audit: *Restore from Backup opens to the backups folder* (confirmed v0.10.16, 2026-10-16) and *Clean build
check* (MSVC `/W4 /WX` builds clean on every version since 0.9.48; the MinGW and CMake builds have not been run by Jack).

This file is the single source of truth for "what's built, what's being
tested, and what's next." Check here first if you've lost track of where
things stand — that's exactly what this file is for.

## Status: v0.10.17 (split stage 7c done: Open and Recent Files share OpenNamedFile; awaiting Windows build/tests/manual check; v0.10.16 = FIX (verified): Restore from Backup always opens in the backups folder - modern IFileOpenDialog + SetFolder; awaiting Windows build/manual check; v0.10.15 = FIX: Restore from Backup no longer fails silently when the file picker cannot open - shows the error code, retries without the pre-filled folder; v0.10.14 = split stage 7b: autosave/rolling-backup disk write moved to src/data/Backups.*, warn-once and backup-due decisions are tested core functions; awaiting Windows build/tests/manual check; v0.10.13 = FIX: Finalize Day now marks the open saved file as finalized, not just history\<date>.fbd; v0.10.12 = split stage 7a: .fbd file text built by pure tested core code, BuildFbdText; awaiting Windows build/tests/manual check; v0.10.11 reverts the failed v0.10.10 combo experiment [WS_CLIPCHILDREN/WS_CLIPSIBLINGS made the combos vanish]; zips are CRLF; awaiting Windows build/manual check; v0.10.9 = split stage 6b, verified and pushed: layout, tab switching and control helpers moved to src/forms/MainWindowLayout.*, push_update.ps1 now derives version/message; awaiting Windows build/tests/manual check; 6a [v0.10.8] verified and pushed; v0.10.7 popup clamp verified and pushed; split stages 1-5 [v0.10.0-0.10.6] built/tested/pushed; Phase 3a complete and verified through v0.9.66, v0.9.67 docs only) — earlier: v0.9.62 — Phase 2 verified on Windows (v0.9.57/58); v0.9.59-61 Data Entry mockup rework, v0.9.62 sheet-wide unusual-price check (awaiting Windows build/tests). Phase 3a in progress: F8 done (v0.9.64); F6+F24 done (v0.9.65); F23 done (v0.9.66); docs F25-F29 done (v0.9.67); main.cpp split in progress (versions 0.10.x; next feature after split is 0.11.0; 1.0 = release). Stages: 1 layout+plumbing (v0.10.0), 2 shared state, 3 data/, 4 services/ (print, export, email), 5 popups, 6a-6b main window lists/layout (6c-6d Win32 WM_CREATE/WndProc skipped - WinUI 3 replaces them), 7 entry operations into service+form parts (7a file text builder v0.10.12; 7b autosave/backup, 7c file operations [v0.10.17 done], 7d finalize, 7e entry operations to follow), then F25-F29 docs; WinUI 3 discussion planned alongside the main.cpp split. Known: intermittent first-paint glitch on Supplier/Species combos (v0.10.10 clip-style experiment failed and was reverted in v0.10.11; needs a diagnostic build, not more guesses). Possible later feature: price-history comparison from finalized days.

Phase 2 (authorized after Jack confirmed Phase 1's `run_tests.bat` +
`build_msvc.bat` both passed on his Windows machine, and Reconciliation was
manually checked). Addresses the remaining open findings from the external
audit/findings register: F10/F11 (print/preview resource safety), F12 (CSV
formula-injection leading-whitespace gap), F13 (email/mailto injection),
F14 (calendar validation), F15 (no numeric upper bound on Kgs/Price, no
overflow detection). F6 (atomic writer) was re-verified and confirmed
already disproven/fixed - correctly NOT re-touched. See CHANGELOG.md's
`[0.9.53]` entry for full technical detail per item.

One input was needed from Jack mid-phase (per his own instruction: "if no
authoritative business maximum exists, stop and ask me before inventing
one") - neither `BUSINESS_RULES.md` nor `DATA_FORMATS.md` documented a
maximum weight or price anywhere. Jack confirmed: **10,000 kg** maximum
weight per entry, **$250/kg** maximum price per entry. Both are now
enforced identically at interactive entry and file loading.

**Verification status:** structurally checked only (balanced braces/
parens/brackets, careful reading against the current source) — no
compiler is available in this environment. This is a substantially larger
change than v0.9.52 (new RAII wrappers, a rewritten print/preview resource
model, new validators, ~15 new/changed test cases across 5 files) and
genuinely needs a real Windows build + the full test suite before it can
be called verified. Awaiting Jack's `run_tests.bat` and `build_msvc.bat`
results, plus the manual Windows checklist in this version's completion
report (print-preview appearance, real printer/PDF output, a CSV opened in
a spreadsheet app, one valid email-client launch).

Phase 3 has NOT been proposed or started, per Jack's explicit instruction
to stop after delivering Phase 2.

## Status: v0.9.52 — real typing-limit gap fixed on Notes/Debtor/Cash

v0.9.51's own control-limit test surfaced a genuine pre-existing app bug
(flagged there as a deliberately out-of-scope observation, since that
release's authorization was test-automation only): `hEditNotes`,
`hEditDebtor`, and `hEditCash` were created without `ES_AUTOHSCROLL`, so a
single-line edit control refuses further typed characters once the text no
longer fits its own visible width - separate from, and far short of,
`EM_LIMITTEXT`'s 4,096-character cap. At these fields' real on-screen
widths (~340px/~260px), typing could silently stop at ~35-48 characters.
Jack confirmed he wanted this fixed. `ES_AUTOHSCROLL` added to all three;
Kgs/Price and the Manage Names fields were deliberately left untouched (no
evidence of the same practical problem there). See CHANGELOG.md's
`[0.9.52]` entry for full detail.

**Verification status:** structurally checked only (balanced braces/
parens/brackets, careful reading) — no compiler is available in this
environment. A three-line, additive style-flag change; awaiting Jack's
confirmation that Notes/Debtor/Cash now scroll correctly while typing on
his real Windows build.

## Status: v0.9.51 — remaining Phase 1 manual tests automated; Phase 2 NOT started

Jack confirmed Reconciliation invalid-input handling and Finalize blocking
had been manually checked and worked, then asked for the remaining Phase 1
manual test areas to be automated (so he isn't performing them repeatedly
by hand), explicitly requiring current application behavior to be
preserved, Phase 2 to NOT begin, and a Windows integration-test target to
be added alongside the existing portable tests. See CHANGELOG.md's
`[0.9.51]` entry for the full technical detail.

**What's now automated (was manual):**
1. **Autosave identity/recovery** — `DecideAutosaveRecovery()`
   (`FishBalanceCore.h`), a pure function reproducing `wWinMain`'s startup
   decision exactly; tested against matched identity, mismatch, missing
   named file, changed file, legacy autosave (no marker), a rejected/
   corrupt autosave, and stale settings — plus an explicit invariant that
   an ordinary Save can't target an unrelated file.
2. **Finalize Day persistence failures** — `CoordinateFinalizeDay()`
   behind an injectable `FinalizePersistencePorts` interface; every
   success/failure combination of history-write and named-file-sync is
   tested, including the specific invariant that a partial failure is
   never reported as complete success.
3. **File loading** — `tests/win32_integration/test_io_integration.cpp`,
   real temporary files: missing file, a genuine 100MB+1-byte oversized
   file, invalid UTF-8, missing/duplicate/misordered `BEGIN`/`END`
   markers, malformed rows, a non-numeric field, 100,001 records (over the
   documented cap), an over-length line, and stray content outside the
   data section.
4. **Save and Save As failure** — `tests/win32_integration/
   test_save_fault_injection.cpp`, deterministic injected open/write/
   flush/replace failures against `WriteFileAtomicUtf8()`; every case
   proves the real destination file is left byte-for-byte untouched and no
   `.tmp` file survives. `CoordinateSaveAs()` (portable) proves a failed
   Save As restores the previous file association.
5. **Input limits** — a Windows control test (`main.cpp`'s own
   `#ifdef FBM_BUILDING_TESTS` block) creates real `EDIT`/`COMBOBOX`
   controls in a hidden host window and types past each limit via
   `WM_CHAR`, verifying `EM_LIMITTEXT`/`CB_LIMITTEXT` actually stop excess
   input at exactly the configured limit — Supplier, Species, Kgs, Price,
   Notes, Debtor, Cash, and the Manage Names rename/merge and email
   fields.
6. **End-to-end headless smoke test** — creates the real main window
   hidden (`SW_HIDE`) against an isolated temp app-data directory
   (`SetExeDirOverrideForTests`), then adds/edits/deletes an entry,
   reconciles it, saves, reloads, and finalizes through callable
   application commands only (`CommitEntryForm`, `LoadEntryIntoForm`,
   `DeleteEntryAt`, `RecalcTotals`, `SaveToFile`, `LoadFromFile`,
   `ExecuteFinalizeDay`) — no message loop, no simulated mouse/keyboard UI
   automation, and never touching this machine's real autosave/settings/
   backups/history/named files.

**Still manual, by deliberate choice** (per Jack's own list — none of
these are automatable without either a real display/printer or a human
judgment call): visual layout and clipping; real printer/PDF appearance;
actual external email-client launch; mixed-DPI monitor behavior; human
judgment of message wording and workflow feel.

**Test totals (static count — see CHANGELOG.md `[0.9.51]` for the
per-suite breakdown):** portable suite 159 test cases (135 existing +
24 new in `tests/test_recovery_and_finalize.cpp`); Windows integration
suite 28 test cases (13 file-loading + 7 Save/Save As fault-injection +
8 inside `main.cpp`'s own `FBM_BUILDING_TESTS` block). Actual doctest-
reported assertion counts will differ from a static grep wherever a test
loops (same static-vs-runtime distinction noted for v0.9.50's 411-vs-414
discrepancy) — pending Jack's real Windows build/run for the authoritative
numbers.

**Refactoring done only to create testable boundaries** (no behavior
change beyond two cosmetic message-wording tweaks — see CHANGELOG.md):
`GetExeDir()` gained a test-only override; `DeleteEntryAt()`,
`ExecuteFinalizeDay()`, and `CreateFishBalanceMainWindow()` were extracted
out of `DeleteSelectedEntry()`, `FinalizeWndProc`, and `wWinMain`
respectively; `DoFileSaveAs()` and `LoadFromFile()` now call the new
pure/boundary functions instead of duplicating their logic inline. No UI
automation dependency was introduced anywhere — every new test drives
either a pure function, an injectable port, or a real Win32 control/window
directly.

**NOT started, per explicit instruction:** Phase 2 of the audit remediation
and the unrelated Phase 2 `main.cpp` decomposition further down this file.
This release is test-automation infrastructure only.

**Verification status:** confirmed on a real Windows build/run of
`run_tests.bat` (2026-10-02) after two rounds of test-only fixes (see
CHANGELOG.md's `[0.9.51]` revision notes — a missing `NOMINMAX` guard and
an MSVC hex-escape bug in the two standalone integration test files; then
missing `ES_AUTOHSCROLL`/`CBS_AUTOHSCROLL` on the control-limit test's own
throwaway controls). No application code changed in either fix.

**Side observation, deliberately NOT acted on (out of scope for this
release):** fixing the control-limit test surfaced that `main.cpp`'s real
Supplier/Species/Kgs/Price/Notes/Debtor/Cash `EDIT`/`COMBOBOX` controls are
also created without `ES_AUTOHSCROLL`/`CBS_AUTOHSCROLL` — per MSDN, a
single-line edit/combo without this style rejects further typed characters
once the text no longer fits the control's own visible pixel width, a
behavior distinct from the `EM_LIMITTEXT`/`CB_LIMITTEXT` caps those fields
also carry. In practice this likely never matters for Supplier/Species/Kgs/
Price (short values, wide-enough fields) but could mean a user physically
cannot type a very long Notes/Debtor/Cash value all the way up to its
documented 4,096-character limit by typing alone (pasting, and loading from
a file, are unaffected - only character-by-character typing is). This is a
pre-existing characteristic of the real app's controls, not something this
test-automation release was authorized to change ("preserve current
application behaviour") - flagged here for a future, separate decision.

## Status: v0.9.50 — external audit (OpenAI Codex) Phase 1 now actually
## COMPLETE, including F4's full structural/bounds/diagnostics/allocation
## requirements

Jack authorized Phase 1 of the external audit remediation
(`AuditFindings_2026-09-30.md`) in priority order F5 → F9 → F1 → F3+F2 →
F4, explicitly promoting F9 into Phase 1 and deferring F6 (the atomic
writer, confirmed already fixed, not a defect). v0.9.49 closed F4's
checked-reads/whole-file-limit/strict-UTF-8 portion, but a review of the
authorization text found F4 also required a hard "exactly one BEGIN and
one END" structural rule, bounded record/line/field validation,
structured read/parse diagnostics, and allocation-failure handling - none
of which had actually been implemented yet. v0.9.50 (this corrective
build) closes those remaining, originally-authorized F4/structural
requirements; nothing in this Phase was ever out of scope - see
CHANGELOG.md's `[0.9.50]` and `[0.9.49]` entries for exactly what changed
and why, and `SecurityHardeningRegister.md` item 16 for the full technical
detail on this build:

1. **F5 - reconciliation fails closed.** `ParseSumExpr()` replaced with
   `ParseSumExprStrict()` (`FishBalanceCore.h`) - a malformed Debtor/Cash
   expression (`12x`, `nan`, `100++20`, a dangling `100+`, scientific
   notation) now invalidates the whole figure instead of silently
   dropping the bad term and computing a total from what's left.
   `RecalcTotals()`, the print/PDF report builder, and `DoFinalizeDay()`
   all updated to show/block on "invalid entry" as a state distinct from
   "unbalanced." See BUSINESS_RULES.md and `tests/test_parsing.cpp`.
2. **F9 - Finalize Day's named-file sync is checked and reported
   honestly.** The permanent `history\<date>.fbd` write (the one that
   actually locks the day in) was already checked; the second save that
   keeps the *named* working file's own markers in sync had its result
   silently discarded. Now checked - on failure, the day is still
   finalized, but the user is told the open file needs a manual re-save,
   instead of seeing an unqualified "Finalized" success message. See
   BUSINESS_RULES.md.
3. **F1 - autosave/named-file identity separation.** `autosave.fbd`
   carries a `SOURCE_FILE=` marker recording which named file (if any)
   was open when it was written - autosave only (v0.9.49 narrowed this
   from every `.fbd` save, since named/history/backup files never had
   this marker read back and it was needlessly embedding an absolute
   path/username into files that routinely leave the machine). Startup
   only re-associates a recovered `autosave.fbd` with `settings.txt`'s
   `LASTFILE` when that marker actually agrees with it - otherwise the
   recovered data still loads, but as unsaved work requiring Save As, so
   a stale `LASTFILE` (only ever updated on a clean exit) can't cause a
   later Save to silently overwrite the wrong named file. See
   DATA_FORMATS.md and `tests/test_fbd_loader.cpp`.
4. **F3+F2 - transactional, structurally-strict `.fbd` loading.**
   `ParseFbdContent()` now rejects the whole document (rather than
   skipping and warning) for any unparseable row, and rejects a second
   `BEGIN`, a duplicate/unmatched `END`, a duplicate `DEBTOR=`/`CASH=`
   line, or (v0.9.49) any unrecognized non-empty content outside the
   data section (before `BEGIN`, after `END`, or in a file with no
   `BEGIN` at all) as structurally ambiguous. Every legitimate historical
   row format (4/6/7-field) is still accepted. See DATA_FORMATS.md and
   `tests/test_fbd_loader.cpp`.
5. **F4 - bounded, checked file reading, PLUS (v0.9.50) the structural,
   bounds, diagnostics and allocation-handling requirements the same
   authorization also covered.**
   - *Checked reads (v0.9.48/v0.9.49)*: `ReadAllLines` and
     `LoadFromFile`'s duplicated, unchecked `fseek`/`ftell`/`fread`
     sequence is one shared `ReadAllBytes()` helper that checks every I/O
     call's result and rejects a file over 100MB. `Utf8ToW()` decodes with
     `MB_ERR_INVALID_CHARS` and reports invalid UTF-8 instead of silently
     substituting replacement characters.
   - *Exactly one BEGIN/END, always (v0.9.50)*: a `DEBTOR=`/`CASH=`-only
     document with no `BEGIN`/`END` at all - previously still accepted -
     is now rejected like any other structurally-incomplete file. No file
     this app's own save path has ever written lacked both markers.
   - *Bounded record/line/field validation (v0.9.50)*: documented limits
     (100,000 entry records, 65,536-char lines, 255-char Supplier/Species,
     4,096-char Notes/Debtor/Cash expressions, 256-char draft Kgs/Price,
     32,767-char `SOURCE_FILE=`) enforced identically on loaded files and
     on interactive entry (`EM_LIMITTEXT`/`CB_LIMITTEXT`), plus on the
     Supplier field shared with `emails.txt`.
   - *Structured read/parse diagnostics (v0.9.50)*: `ReadBytesError`
     (`main.cpp`) and `FbdErrorCode` (`FishBalanceCore.h`) between them
     distinguish every failure category F4 named; `LoadFromFile()`
     surfaces a specific reason at all four load call sites (File > Open,
     Recent Files, Restore from Backup, startup autosave recovery) instead
     of one generic message.
   - *Allocation-failure handling (v0.9.50)*: `std::bad_alloc`/
     `std::length_error` caught deliberately (never a broad `catch
     (...)`) around byte-buffer allocation, UTF-8 conversion, and
     line-splitting/parsing/entry-vector growth - see
     SecurityHardeningRegister.md item 16 for what's automated vs.
     verified by review only (deterministic allocation-failure testing
     isn't practical; the new bounds above are what actually keeps a
     hostile input from reaching one).
   See DATA_FORMATS.md and `tests/test_fbd_loader.cpp`.

Also done as part of this pass: the warning-gate tightening across all
four build paths (`CMakeLists.txt`, `build_msvc.bat`, `build_mingw.bat`,
`tests/run_tests.ps1`) - `/W4 /WX` for MSVC, `-Wall -Wextra -Wpedantic
-Werror` for MinGW/GCC, applied to both the app and test targets
(finding F29); and correcting the stale "no automated test suite" claims
in Testing.md/README.md/ARCHITECTURE.md (findings F25-F28).

**Verified on Windows (MSVC, 2026-09-30):** `run_tests.bat` reports
135/135 test cases, 414/414 assertions passing; `build_msvc.bat` builds
`FishBalanceManager.exe` clean. This is the first version in the Phase 1
corrective sequence Jack has actually compiled and run, rather than only
structurally checked (no compiler is available in this environment - see
ARCHITECTURE.md - so every change up to this point was verified by
careful reading plus a structural balance check only). F6 (atomic
writer's fixed temp-filename question) stays deferred, not Phase
1 work, per Jack's explicit instruction - v0.9.50 does not touch it.
Phase 2+ of the audit (further findings F10 onward) and the unrelated
Phase 2 `main.cpp` decomposition further down this file are both
explicitly NOT started - stopped here per Jack's instruction to stop
after this corrective Phase 1 build.

## Status: v0.9.47 — combo-box first-paint bug CLOSED

Confirmed fixed by Jack 2026-09-30: "combo box now there on load." Closes
a bug tracked since `[0.9.3]`, through four earlier fix attempts
(`[0.9.11]`/`[0.9.12]`/`[0.9.42]`/`[0.9.44]`) that each seemed reasonable
at the time but didn't actually address the real mechanism. What finally
worked was evidence over theory: a v0.9.46 message-logging subclass showed
that a hover produces only `WM_MOUSEMOVE` -> `WM_PAINT` -> `WM_ERASEBKGND`
on the control (no `WM_NCPAINT`/`WM_NCCALCSIZE` at all), directly
disproving v0.9.44's non-client-recalculation theory - whose own forced
repaint cycles were shown, in that same log, to run and still not fix it.
`FixComboBoxFirstPaint()` now sends a synthetic `WM_MOUSEMOVE` to each
combo box on startup, reproducing that exact interaction. The logging
subclass was fully removed once it had done its job (confirmed via grep
and the structural balance check). Full trace in CHANGELOG.md's `[0.9.47]`
entry.

## Status: v0.9.45 — combo-box first-paint: no code change, diagnosing via Spy++

v0.9.44's `SWP_FRAMECHANGED` fix did not close the bug (Jack: still broken
on F5). Rather than guess a fifth time, or ship a temporary logging
subclass Jack was (fairly) worried might get left in by accident, v0.9.45
makes no code change at all - `main.cpp` is structurally identical to
v0.9.44. Diagnosis is happening directly via Spy++ (ships with Visual
Studio) instead: find the Supplier combo box's window, log its messages
from launch through a hover-fix, and see what message the hover produces
that startup never does. See CHANGELOG.md's `[0.9.45]` entry.

## Status: v0.9.44 — combo-box first-paint: real diagnosis, SWP_FRAMECHANGED tried

v0.9.40-0.9.42's other three fixes (Cash label, Finalize/new-sheet lock,
label alignment) are now smoke-tested and confirmed working by Jack. The
combo-box first-paint bug is not yet closed, but for the first time has
concrete, reproducible evidence behind it instead of "doesn't always
happen": fails on every launch (F5 or plain .exe double-click), fixed by
a tab switch or a mouse hover, NOT fixed by resizing/moving the window.
See CHANGELOG.md's `[0.9.44]` entry for the reasoning and the new
`SWP_FRAMECHANGED` fix attempt - still needs Jack's confirmation.

## Status: v0.9.42 — label alignment + another combo-box first-paint escalation

Two more issues from the same live-testing pass: the Supplier/Species/
Kgs/Price labels' vertical alignment was fixed properly (SS_CENTERIMAGE
against real font metrics, replacing a guessed fixed-pixel offset that
never quite held for the two combo boxes), and the long-lived Supplier/
Species combo-box first-paint race (see item history in CHANGELOG.md's
`[0.9.3]`/`[0.9.11]`/`[0.9.12]`/`[0.9.42]` entries) got another round of
escalation - two more delayed retries plus a visibility-toggle before
redrawing. Not provably root-caused even now; if Jack still sees it after
this, the next step really does need a live debugger/Spy++ trace, which
isn't available in this environment.

## Status: v0.9.41 — two real bugs fixed from v0.9.40's first live check

Jack's first look at v0.9.40 running found two real bugs (not hypothetical
- see CHANGELOG.md's `[0.9.41]` entry for full detail): the Cash label's
box was too narrow and silently word-wrapped/clipped ("labels/text boxes
are misaligned - one is higher than the other"), and choosing "Start a new
entry sheet now?" after finalizing left the new sheet still locked (the
button still read "Un-finalize Day," entry controls still disabled) since
`g_finalizedDate` wasn't actually cleared for it. Both fixed.

## Status: v0.9.40 — Finalize Day built (ROADMAP.md item 3)

Item 3 below ("Day-rollover with dated filenames") is superseded by a more
concrete design worked out directly with Jack, now built: **Finalize Day**.
His actual workflow (Monday+Tuesday often balanced together as one
Tuesday-dated day; Saturday sales often balanced on Monday with Saturday's
date; occasional "special week" exceptions) ruled out any automatic
date-mismatch detection, so instead of a launch/midnight prompt, staff
explicitly finalize a day once it's genuinely balanced - see CHANGELOG.md's
`[0.9.40]` entry for the full design and this section's rewritten item 3
below for the roadmap-level description. This is also the finalization
trigger Bucket C's SQLite ingestion plan (item 2 below) was always waiting
on a concrete mechanism for.

## Status: v0.9.39 — Dark Mode removed, back to the v0.9.33 baseline

v0.9.34 through v0.9.38 built and repeatedly patched a Dark Mode feature
that never matched what Jack actually wanted, and he asked to scrap it
entirely and revert to before it started - see CHANGELOG.md's `[0.9.39]`
entry for the full account. This environment had no saved snapshot of
v0.9.33 to restore from directly, so Jack sent back his own copy of that
build and it was restored verbatim (only `version.h` bumped forward to
0.9.39). Everything below this point, up through the v0.9.33 status
description that follows, describes that same pre-Dark-Mode baseline.
Item 11 further down has a closing note on where Dark Mode's own history
now stands; a "v2" of it may return later once Jack has a clearer mockup
of what he wants.

## Status: v0.9.33 — awaiting test feedback

v0.9.0 (Date/Notes/Duplicate Last Entry) is confirmed working — see below.
v0.9.1–v0.9.16 were never separately confirmed as final before being
superseded (v0.9.9, v0.9.17, and v0.9.19 all failed to compile — fixed
in v0.9.10, v0.9.18, and v0.9.20 respectively). v0.9.18 was confirmed
working in full. v0.9.20 fixed v0.9.19's build; v0.9.21 fixed that
version's warning-dialog wording; v0.9.22 closed the "first entry never
gets re-checked" gap; v0.9.23 fixed the IQR-floor bug and removed the
interactive Add Entry dialog. v0.9.24 fixed a real data-loss bug found
via Jack's own testing - File > Open and the Recent Files menu
had no unsaved-changes check at all, silently discarding in-progress
edits. v0.9.25 tightened the rolling backup interval from 10 to 3
minutes, prompted by that same incident. v0.9.26 made that tighter
interval not wasteful - a snapshot is now skipped entirely if nothing's
actually changed since the last one. v0.9.27 adds the source file's
name to each backup's own filename, so switching between files no
longer leaves you guessing which snapshot is which. v0.9.28 closes the
last real exposure window from the v0.9.24 incident - File > Open,
Recent Files, and Restore from Backup now each take an unconditional
backup snapshot the instant you confirm the discard prompt, not just on
the next 3-minute tick or the next explicit Save. v0.9.29 fixes a real
bug Jack found smoke-testing v0.9.28: the "roughly every 3 minutes"
rolling backup was never actually driven by a real timer - it only ran
inside the focus-loss autosave path, so a screen left idle after one
edit (no further tabbing/clicking) never got backed up no matter how
long you waited. A genuine recurring `WM_TIMER` now drives it instead.
v0.9.30 makes the discard-confirmation prompt real "unsaved changes"
tracking instead of "is there any data at all" - Jack: "should be kinda
dirty flagged? If something changes, dialog comes up. Once saved, then
no dialog until something changes again." That's now exactly how it
behaves. v0.9.31 fixes a second, previously-unnoticed bug behind Jack's
original "every 3 minute save not working" report: `WriteBackupSnapshot`
discarded the write's success/failure result outright, so a failing
rolling backup (unwritable `backups\` folder, disk full, antivirus lock)
was completely silent - no warning, and its own tracking state was
updated as if it had succeeded anyway, suppressing any near-term retry.
Found by going back through the code at Jack's explicit request after he
corrected his original account (it was v0.9.28, with ~5 active Add Entry
commits, not a fully idle screen) - the v0.9.29 timer fix alone didn't
fully explain that. Now checked and warned once, same pattern as the
existing autosave-failure warning. v0.9.32 fixes one more real gap in
the same feature, found by Jack while running the v0.9.28 checklist
directly: File > New never got a backup snapshot before discarding,
unlike Open/Recent Files/Restore from Backup - now fixed the same way.
v0.9.33 fixes a smaller UX bug Jack found in the same test pass: Restore
from Backup wasn't opening to the backups folder - a documented Windows
quirk (GetOpenFileNameW only honors lpstrInitialDir on the very first
dialog call ever; after that it reuses whichever folder was last
navigated to in any prior call, here Desktop from an earlier File >
Open), now worked around by pre-filling the dialog's file buffer with
the target folder, which does reliably override it (see CHANGELOG.md for
full detail on every fix).

### New in v0.9.19 through v0.9.23 — outlier feature, mostly confirmed
(run the doctest suite first if you haven't since v0.9.23 —
`FishBalanceCore.h` changed then, not again in v0.9.24 or v0.9.25)

- [x] **Outlier flag sets silently, no dialog at Add Entry** — confirmed
      working (2026-09-24).
- [x] **Fixing the flagged entry clears its own flag** — confirmed
      working (2026-09-24).
- [x] **Right-click "Clear flag" on a flagged row** — confirmed working
      (2026-09-24).
- [x] **Double-click a still-flagged row** shows the review dialog
      correctly — confirmed working (2026-09-24).
- [x] **Fewer than 4 same-day entries for a species** — confirmed
      nothing gets flagged (2026-09-24).
- [x] **Old `.fbd` files (pre-v0.9.19) still load correctly** —
      confirmed (2026-09-24) - loading an older file worked fine; this
      test is also what surfaced the v0.9.24 data-loss bug below, which
      was a separate, pre-existing issue in File > Open, not something
      wrong with old-file loading itself.
- [x] **The original bug report** (first-entry retroactive flagging) —
      confirmed working (2026-09-24).
- [x] **Deleting an entry re-checks its siblings** — confirmed working
      (2026-09-25).
- [x] **Undo Delete does the same** in reverse — confirmed working
      (2026-09-25).
- [x] **The floor fix** ($10 baseline / $12 not flagged / $50 still
      flagged) — confirmed working (2026-09-24).

### New in v0.9.42 — needs its own first check

- [ ] **Supplier/Species/Kgs/Price labels line up vertically** with their
      boxes, consistently — check at whatever DPI/display scaling this
      machine normally runs at, since that's exactly what the old
      fixed-offset bug was sensitive to.
- [ ] **Supplier/Species combo boxes paint their border/dropdown-arrow
      immediately** on a normal app startup — try several fresh launches
      in a row, since the original report was intermittent ("doesn't
      always happen"), not every-time. If it's still ever missing, that's
      genuinely useful to know - the next fix would need a live debugger,
      not another blind retry.

### New in v0.9.41 — needs its own first check

- [ ] **Cash label reads on one line**, not wrapped/clipped, and lines up
      vertically with the Debtor label beside it.
- [ ] **Finalize, then "Start a new entry sheet now?" → Yes**: the
      resulting blank sheet is fully unlocked — entry controls enabled,
      button reads "Finalize Day" (not "Un-finalize Day"), title bar/status
      bar show "(unsaved)", not the just-finalized filename.
- [ ] The just-finalized file itself is untouched by the above — reopening
      it (File > Open, or Recent Files) still shows it locked with all its
      entries intact.

### New in v0.9.40 — needs its own first check
(run `tests/run_tests.ps1` first — `FishBalanceCore.h`/`test_fbd_loader.cpp`
changed for the new `FINALIZED=` field)

- [ ] **Finalize is blocked while out of balance.** With Debtor+Cash not
      matching the entered total, click Finalize Day — should warn and do
      nothing, no date prompt shown.
- [ ] **Finalize succeeds once balanced.** Fix the difference to zero,
      click Finalize Day, confirm the date prompt defaults sensibly, and
      confirm it writes `history\<date>.fbd` next to the exe.
- [ ] **Locking actually disables entry.** After finalizing, the entry
      form, Add/Edit/Delete/Duplicate buttons, and Debtor/Cash fields
      should all be visibly disabled; the button itself relabels to
      Un-finalize Day and stays clickable.
- [ ] **Status bar shows the finalized state.** Should read something like
      "FINALIZED (2026-09-20) - File: ..." while locked.
- [ ] **"Start a new entry sheet now?" prompt appears after finalizing**,
      and choosing Yes clears the list/Debtor/Cash for the next day
      without touching the file that was just finalized or its lock.
- [ ] **Un-finalize Day asks for confirmation only** (no reason field),
      and re-enables everything on Yes.
- [ ] **Re-opening a finalized file** (via File > Open on the
      `history\<date>.fbd` file, or the working file that was finalized)
      restores the locked state correctly on load.
- [ ] **Old ad-hoc-named files still open fine** and are treated as an
      ordinary (non-finalized) file, since they have no `FINALIZED=` line.
- [ ] **Overwrite prompt** if finalizing again onto a date that already has
      a `history\<date>.fbd` file.

### New in v0.9.33 — needs its own first check

- [x] **Restore from Backup opens to the backups folder.** (confirmed 2026-10-16, v0.10.16, after switching to IFileOpenDialog) Use File >
      Open first (navigate anywhere else, e.g. Desktop, then cancel out
      or open something), then use File > Restore from Backup - the
      dialog should open directly into `backups\`, not wherever Open was
      last pointed.

### New in v0.9.32 — needs its own first check

- [x] **File > New now takes a backup snapshot before discarding.** —
      confirmed working (2026-09-25).
- [x] **Clicking No still takes no backup and changes nothing** —
      confirmed working (2026-09-25).

### New in v0.9.31 — needs its own first check

- [x] **Backups actually appear during normal active data entry.** —
      confirmed working (2026-09-25); the originally-reported "every 3
      minute save not working" is resolved.
- [ ] **Simulate a failure and confirm the warning appears.** Hardest to
      test directly without deliberately breaking something (e.g.
      temporarily making the `backups\` folder read-only, or renaming it
      away so `CreateDirectoryW` can't recreate it somewhere it's not
      allowed to) - if you can force a failure, confirm a "Backup
      Snapshot Failed" warning dialog appears once, doesn't repeat on
      every subsequent attempt, and autosave.fbd/your named file both
      keep working normally regardless. Not critical to test exhaustively
      - the important part is that backups quietly work in the normal
      case above.
- [x] **No change to normal, successful backup behavior** — confirmed
      working (2026-09-25).

### New in v0.9.29 — needs its own first check

- [x] **Idle backups actually happen now.** — confirmed working
      (2026-09-25); the case that was broken through v0.9.17-28 (see
      CHANGELOG.md's `[0.9.29]` entry) is fixed.
- [x] **No spam on a genuinely idle, unchanged screen.** — confirmed
      working (2026-09-25).
- [x] **Normal active data entry still feels the same** — confirmed
      working (2026-09-25).

### New in v0.9.30 — needs its own first check

- [x] **No prompt right after a Save.** — confirmed working (2026-09-25).
- [x] **Prompt comes back after the next real edit.** — confirmed working
      (2026-09-25).
- [x] **Debtor/Cash edits count as a real change.** — confirmed working
      (2026-09-25).
- [x] **A rename/merge via Manage Names counts as a real change too** —
      confirmed working (2026-09-25).
- [x] **File > New, and a fresh File > Open/Recent Files/Restore from
      Backup, all start clean** — confirmed working (2026-09-25).
- [x] **Restoring a backup, then switching away without saving it, still
      doesn't prompt** — confirmed as the wanted behavior (2026-09-25);
      Jack's happy with it as deliberately implemented (see CHANGELOG.md's
      `[0.9.30]` entry), no tightening needed. (Separately, while testing
      this, Jack found Restore from Backup's file dialog wasn't opening to
      the `backups\` folder - a real but unrelated bug, fixed in v0.9.33,
      see that entry above.)

### New in v0.9.28 — needs its own first check

- [x] **Switching files now takes a backup snapshot first.** — confirmed
      working (2026-09-25). This is the direct fix for the exposure
      window the v0.9.24 incident left open - Jack: "Umm I dunno if we
      should for switching files? Seeming as I lost work when we did,
      perhaps we should?"
- [x] **Clicking No on the discard prompt still takes no backup and
      changes nothing** — confirmed working (2026-09-25).
- [x] ~~No spurious snapshot on File > New~~ - **superseded by v0.9.32**:
      this was based on the wrong assumption that New has nothing to
      preserve. Jack found the gap directly while testing this very item
      - File > New now DOES take a snapshot before discarding, same as
      the other three paths. See the v0.9.32 checklist above instead.

### New in v0.9.24/v0.9.25/v0.9.26/v0.9.27 — needs its own first check
(no `FishBalanceCore.h` change in any of these, no doctest re-run needed)

- [x] **File > Open warns before discarding unsaved data.** — confirmed
      working (2026-09-25).
- [x] **Recent Files does the same** — confirmed working (2026-09-25).
- [x] **File > New and Restore from Backup still prompt correctly** —
      confirmed working (2026-09-25).
- [x] **No prompt when there's nothing to lose** — confirmed working
      (2026-09-25).
- [x] ~~Backups appear roughly every 3 minutes when actually editing~~ —
      superseded by the v0.9.29 checklist above, confirmed there.
- [x] **No new backup file when nothing's changed** — confirmed working
      (2026-09-25).
- [x] **Backup filenames now show the source file.** — confirmed working
      (2026-09-25).
- [x] **Pruning still works correctly with the new filename format** —
      eyeballed and confirmed sane (2026-09-25).

### Confirmed
- [x] **Rolling timestamped backups.** `backups\` folder appears next to
      the .exe with `backup_YYYYMMDD_HHMMSS.fbd` files, both from normal
      use and immediately after File > Save / Save As — confirmed
      working (2026-09-22).
- [x] **File > Restore from Backup...** Loads a chosen backup correctly,
      title bar shows "(unsaved)" afterwards, File > Save As required to
      keep it — confirmed working (2026-09-22).
- [x] **Backup pruning** — not practically testable end-to-end in one
      sitting (would need 50+ snapshots, i.e. many hours), so verified
      by a careful re-read of `PruneOldBackups` instead
      (2026-09-22): the `<=`/`>` threshold check, the fixed-width
      zero-padded timestamp making a plain lexicographic sort also a
      correct chronological one, and the delete loop targeting exactly
      the oldest excess entries were all confirmed correct. One benign,
      non-blocking edge case noted: a manually-added file matching
      `backup_*.fbd` but not the timestamp format would sort as
      "newest" (letters sort after digits) and never get pruned - not a
      concern for how this folder is actually used, since only
      `WriteBackupSnapshot` ever writes to it.
- [x] Focus after Add/Update Entry lands on Supplier
- [x] Status bar shows version + filename correctly
- [x] Print Preview opens normally, looks correct
- [ ] ~~Combo box first-paint fix — confirmed working~~ **reopened
      v0.9.41**: Jack found it still happening intermittently ("doesn't
      always happen, but see screenshot") after this had been marked
      confirmed - see the `[0.9.42]` checklist below for the latest
      escalation and its own retest item.
- [x] Atomic/checked saves — confirmed working
- [x] Email merge conflict prompt — confirmed working correctly (the
      specific case tested turned out to be a genuine conflict from a
      pre-existing orphaned email entry, not a bug — see the `[0.9.13]`
      changelog entry and "Open questions" below)
- [x] Debtor/Cash autosave — confirmed working (v0.9.13's real fix)
- [x] Focus-loss autosave trigger (v0.9.15) — confirmed working by Jack
      (testing this is exactly what surfaced the v0.9.16 subtraction bug
      below, which required the save/reload round-trip to have already
      worked correctly)
- [x] **Debtor/Cash subtraction (v0.9.16).** `123+11-21` correctly
      computes 113, not 134 — confirmed working by Jack. This was a
      real, silent bug found via his own testing, not a hypothetical.

### Still needs testing (carried over, not yet confirmed)

- [ ] **In-progress "Add Entry" draft survives a crash/power loss** -
      still the v0.9.14 test (type something without clicking Add Entry,
      force-close via Task Manager, reopen), now exercising the
      focus-loss trigger instead of per-keystroke - so click/Tab away
      from the field before force-closing, to confirm the save actually
      fired.
- [ ] **Supplier email survives a rename/merge** on a *clean* rename (no
      pre-existing orphaned entries involved) — the conflict-prompt path
      is now confirmed working, but the plain "no conflict" path hasn't
      been separately confirmed yet.

### Open questions — Jack is thinking about these, no action taken yet
- **Orphaned email entries** — renames made *before* the v0.9.9
  email-migration fix existed can leave `emails.txt` entries for names
  that no longer exist anywhere in current data (confirmed via the
  uploaded `emails.txt`: a bare "Jevans" entry with no matching
  supplier). These are currently invisible in the Manage Names UI (it
  only lists names with current entries) and can only be found by
  opening `emails.txt` directly, or by hitting a merge-conflict prompt
  like the one that surfaced this. Options on the table: (a) leave as-is,
  hand-edit `emails.txt` to clean up when it happens; (b) extend Manage
  Names to also list orphaned email-only entries so they're visible and
  deletable through the UI. No decision yet.

### v0.9.7 — confirmed

- [x] **Species clears after Add/Update Entry, Supplier doesn't** —
      **CONFIRMED**; the focus-target follow-up is fixed in v0.9.8 above.
- [x] **"Duplicate Supplier & Species" button** — **CONFIRMED** working
      as intended.
- [x] **Manage Names "Apply" button grays out correctly** — **CONFIRMED**
      working.

### Automated — run `tests/run_tests.ps1` (or the `FishBalanceTests` /
`FishBalanceCoreTests` CMake+CTest target)

As of v0.9.4, these are covered by the automated suite and don't need
manual re-verification every time:
- [x] `tests/run_tests.ps1` builds and reports **75 test cases / 215
      assertions, all passed** — confirmed twice on a real Windows/MSVC
      toolchain (Developer PowerShell for VS): first with the `C5285`
      warning present, then again after the v0.9.5 fix, which came back
      **completely clean — zero warnings, zero errors.**
- [x] *(covered by `test_fbd_loader.cpp`)* — valid `.fbd` files load
      correctly, backward compatibility with the old 4-field format,
      garbage/non-`.fbd` files are rejected, truncated files (`BEGIN`
      with no `END`) are rejected, NaN/Inf/negative Kgs/Price rows are
      skipped and counted rather than silently zeroed, empty
      Supplier/Species rows are rejected, whitespace is trimmed on load
- [x] *(covered by `test_aggregation.cpp`)* — the Total Overview/By
      Species math itself (`ComputeGroupedTotals`, `ComputeSpeciesStats`,
      `BuildBreakdownData`) produces correct totals; this is the exact
      computation behind the v0.9.1 column-mismatch bug
- [x] *(covered by `test_csv_export.cpp` / `test_email.cpp`)* — CSV field
      escaping and the formula-injection guard, `mailto:` URI
      percent-encoding, email address sanity-checking, the email body's
      "too long, use a shortened summary" fallback

### Manual — still needs a human looking at the real app

These genuinely can't be automated without a lot of extra scaffolding
this project doesn't have (or want) yet — see the "why not automated"
reason on each:
- [x] **Total Overview tab visually shows three columns** (Supplier / Kgs
      / Total ($)) with correct dollar figures on screen — **CONFIRMED**
      working
- [x] **Delete a row, then File > New (or Open a different file, or
      Recent Files): Edit > Undo Delete is grayed out** — **CONFIRMED**
      working
- [x] **Rename/merge via Manage Names, then check Undo Delete is grayed
      out** if that rename changed anything — **CONFIRMED** working (the
      first attempt was a false alarm - tested on an empty sheet with no
      data to actually rename, and a mix-up about which "grayed out" was
      meant; re-tested properly and it's correct)
- [x] **Startup with a normal, intact `autosave.fbd` loads it exactly as
      before** — **CONFIRMED** working
- [x] **General feel of the app** — one real bug found and fixed this
      round: the Manage Names hint text was visibly cut off (see
      CHANGELOG.md's `[0.9.6]` entry). The open question about
      Supplier/Species not clearing after Add Entry is **resolved**:
      Supplier stays populated (supports fast batch entry for one
      supplier), Species clears; the "Duplicate Last Entry" and
      "Duplicate Supplier & Species" buttons cover the rest — confirmed
      correct by Jack (2026-09-24).
- [x] **Clean build check** (MSVC only - see note at top of this file): rebuilding (CMake, MinGW, or MSVC) produces
      zero warnings and zero errors — **still not confirmed for the main
      app specifically.** The 2026-09-24 build log only shows
      `FishBalanceTests.exe`'s 8 steps (all `tests\*.cpp.obj` + linking)
      - `FishBalanceManager.exe`/`main.cpp.obj` don't appear at all,
      most likely because it was already up to date from an earlier
      build and Ninja skipped it as nothing-to-do. To actually confirm
      this, use **Build > Rebuild All** (not "Build All") from Visual
      Studio's CMake menu, which forces every target to recompile
      regardless of whether it looks up to date - or just check that
      the resulting log includes `main.cpp.obj` and
      `FishBalanceManager.exe`'s link step this time.
- [x] **Combo box first-paint check** (see CHANGELOG.md's `[0.9.3]`
      entry) — **CONFIRMED** working

## Status: v0.9.0 — confirmed working

The current build adds Date field, Notes field, and Duplicate Last Entry
(see CHANGELOG.md for details). **Confirmed working** — all test checklist
items passed:
- [x] Date picker opens/works, defaults to today, sticks after adding an entry
- [x] Notes field saves and shows up in the list and after a save/reload
- [x] An old `.fbd` file (saved before this version) still opens correctly
- [x] Duplicate Last Entry fills the form correctly, focus lands on Kgs
- [x] Sorting by the Date column behaves sensibly
- [x] CSV export includes Date and Notes

## Done (stable, shipped)

- Data entry: Supplier/Species autocomplete, Tab/Enter batch entry,
  Date + Notes fields, Duplicate Last Entry
- Edit existing entries in place; delete with confirmation + single-level
  undo
- Save/Open/autosave (`.fbd` format), Recent Files, window/session
  persistence
- Four report views: Data Entry (raw list, sortable/filterable), Total
  Overview (per-supplier), Breakdown (Supplier > Species > Price), By
  Species (with Avg/Highest/Lowest price)
- Print Preview + Print + PDF export (via "Microsoft Print to PDF")
- CSV export (everything, one file)
- Email All Suppliers (mailto drafts, one-at-a-time flow, works with or
  without a saved address)
- Manage Supplier/Species Names (merge/rename typos, set email addresses)
- Custom app icon, DPI-aware layout, security/data-integrity hardening

## Next up (in order)

**0. Automated testing infrastructure** — currently zero automated tests
exist; everything is verified by manual build+run per Testing.md.
- [x] **`FishBalanceCore.h` extraction — done.** Pulled the pure logic
      (data model, `.fbd` parsing/validation, date/number parsing, money/kg
      formatting, report aggregation, CSV/email string-building) out of
      `main.cpp` into a new header with zero Win32/`windows.h` dependency.
      No visible behavior change (see CHANGELOG.md's Unreleased entry) —
      `main.cpp` now includes this header and calls into it instead of
      keeping its own copies; a few functions that need a Win32 type at
      the boundary (`SYSTEMTIME`, `GetLocalTime`) kept a thin wrapper with
      their original signature, so no other call site had to change.
      Verified by compiling and running a temporary smoke test directly
      (plus a clean AddressSanitizer/UBSan pass) before wiring it in.
- [x] **doctest suite — done (v0.9.4).** 75 test cases / 215 assertions
      across 6 files in `tests/`, using doctest (single-header, vendored
      in). `tests/run_tests.ps1` for quick everyday use, plus a
      `FishBalanceTests` CMake target wired into CTest. Compiled and run
      directly with g++ on Linux before delivery (clean under
      `-Wall -Wextra`, clean under AddressSanitizer+UBSan) — not yet
      confirmed on the actual MSVC/Windows toolchain, see the checklist
      above. Covers: unit tests for every function in `FishBalanceCore.h`,
      integration tests for full `.fbd` round-trips, a regression test for
      each confirmed v0.9.1 bug, and several characterization tests
      pinning down already-known permissive behaviors on purpose (see
      CHANGELOG.md's `[0.9.4]` entry for the full breakdown and for one
      real test-writing mistake this caught and fixed before shipping).
      Win32-only concerns (Print Preview rendering, actual printing, DPI
      switching, window restoration, dialog appearance, the v0.9.3 combo
      box paint issue) stay on the manual checklist above — no automated
      substitute planned for those.

All Tier 2 findings from the v0.9.1 external audit are now closed out
(see CHANGELOG.md's v0.9.1/v0.9.8/v0.9.9 entries and
SecurityHardeningRegister.md for full detail) - what's left is one
performance item plus the feature backlog:

1. **`RefreshAll()`/autosave performance at scale — fixed in v0.9.15.**
   Was confirmed urgent, not theoretical, once the real target volume
   (500-1000 entries/day, primarily hand-typed) was confirmed. v0.9.13/
   v0.9.14 (fixing the Debtor/Cash and draft-field autosave gaps) had
   made every keystroke in Supplier/Species/Kgs/Price/Notes/Date/
   Debtor/Cash trigger a full, synchronous atomic rewrite of the entire
   day's file - cheap on a small test file, a real, felt cost as a
   day's file grows toward real volume. Fixed by switching those six
   fields from a per-keystroke trigger to a per-focus-loss trigger
   (`EN_KILLFOCUS`/`CBN_KILLFOCUS`) - the dominant cost was disk I/O
   frequency, not string-building, so this directly targets it without
   a timer (the earlier debounced-timer attempt for Debtor/Cash was
   already tried and found unreliable - see CHANGELOG.md's `[0.9.15]`
   entry for the full three-iteration history and the accepted
   trade-off).
2. **Flat-file + SQLite hybrid architecture — decided 2026-09-05, full
   deployment design in NETWORK_ARCHITECTURE.md.** Not a straight
   either/or: day-files remain the sole source of truth for the primary
   function (zero risk to the one thing that has to be bulletproof, see
   BUSINESS_RULES.md), SQLite is a separate, disposable, derived
   reporting layer built by ingesting each day-file at finalization -
   the *only* integration point between the two, so SQLite can never
   block, slow down, or corrupt live editing. Ruled out: MongoDB/other
   server-based NoSQL (wrong deployment model and data-shape fit),
   LevelDB/RocksDB (key-value only, no query language, defeats the
   purpose). Now part of **Bucket C** (see "Definition of done" below) -
   sequenced after Bucket A's single-machine "done" state, not
   concurrent with it. Item 1 (autosave performance) is unblocked by
   this and should still happen first regardless.
3. **DONE — Finalize Day, replacing the earlier "day-rollover" idea.**
   Built in v0.9.40. The original framing (raised 2026-09-04: on
   launch/midnight, detect a date mismatch between today and the open
   file and prompt) was abandoned once Jack described his team's actual
   workflow directly: Monday and Tuesday are often balanced together as
   one Tuesday-dated day (Monday isn't an "official" market day but does
   see sales); Saturday sales are often balanced on Monday, with
   Saturday's own date; on "special" weeks (Easter, Christmas) Monday can
   be an official sale balanced separately from Tuesday. Any automatic
   "today's date doesn't match this file" detection would be wrong more
   often than right against that pattern, so this doesn't try to detect
   anything - staff finalize a day explicitly, whenever they've actually
   finished balancing it, regardless of what today's calendar date is.
   - A **Finalize Day** button on Tab 1, blocked outright (no override)
     unless Debtor+Cash exactly balances against the entered total.
   - Confirming prompts for the date being finalized (defaults to today,
     or to the current file's own name if it already looks like an ISO
     date) and writes a permanent snapshot to a new `history\<date>.fbd`
     file - the single, predictable, enumerable history-folder convention
     item 2's SQLite ingestion (below) and item 5's Price History both
     needed, satisfying the same prerequisite the old day-rollover
     framing was meant to establish. Old ad-hoc-named files (e.g. Jack's
     actual `21112.fbd`) get force-converted into a dated file on first
     use, prompting for the date if it can't be inferred.
   - Once finalized, every control that could change the numbers is
     disabled ("grey everything out" - chosen over Jack's own first idea
     of intercepting each add/delete attempt, for much lower
     implementation risk and because it reuses the same disable-everything
     pattern already planned for Bucket C's multi-machine read-only mode,
     item 5 below) until **Un-finalize Day** (a confirmation dialog, no
     reason needed) reopens it.
   - After finalizing, the app asks first ("Start a new entry sheet
     now?") rather than auto-clearing - see CHANGELOG.md's `[0.9.40]`
     entry for full detail.
4. **DONE — Timestamped backups.** Built in v0.9.17 (compile-fixed in
   v0.9.18), confirmed working 2026-09-22 (see "Confirmed" above). A
   `backups\` folder next to the .exe holds rolling
   `backup_YYYYMMDD_HHMMSS_<sourcefile>.fbd` snapshots (the source-file
   label added in v0.9.27, below), taken at most once every 3
   minutes (tightened from 10 in v0.9.25, after a real data-loss
   incident where no backup yet existed for the lost work) off the
   autosave path plus once on every explicit File > Save/Save As,
   capped at the 50 most recent - a deliberate choice made with Jack
   NOT to raise alongside the interval tightening, so the rolling
   coverage window is now ~2.5 hours rather than a full business day
   (more frequent recent coverage, traded against less total history).
   **v0.9.26**: a timer-triggered snapshot is skipped entirely if the
   content hasn't actually changed since the last one - the tighter
   3-minute interval alone would otherwise have written a duplicate
   file every 3 minutes even while just browsing/sorting with no real
   edits. **v0.9.27**: each backup's filename now includes which source
   file was open at the time (e.g. `..._21112.fbd`, or `..._unsaved.fbd`
   with no named file open) - Jack: working across multiple files in a
   session left no way to tell which snapshot belonged to which file.
   The label goes AFTER the timestamp specifically so `PruneOldBackups`'
   sort-by-name-equals-sort-by-time logic keeps working correctly. File
   > Restore from Backup... browses and loads one (doesn't
   auto-adopt it as the current named file - explicit Save As required
   to keep it). **v0.9.28**: File > Open, Recent Files, and Restore from
   Backup now each take an unconditional snapshot the moment the discard
   prompt is confirmed, before the switch overwrites anything in
   memory - directly closing the exposure window the v0.9.24 incident
   left open (a rolling-timer or explicit-Save snapshot might not exist
   yet for in-progress work at the moment of a switch). Jack: "Umm I
   dunno if we should for switching files? Seeming as I lost work when
   we did, perhaps we should?" See CHANGELOG.md's `[0.9.17]`/`[0.9.25]`/
   `[0.9.26]`/`[0.9.27]`/`[0.9.28]` entries for full detail.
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
     1. **Fixed-period comparison**: "how does Blue Grenadier today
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
7. **DONE — Outlier price warning.** Built in v0.9.19 (compile-fixed in
   v0.9.20 — a missing C++17 standard setting in `CMakeLists.txt`,
   unrelated to the feature logic itself; wording corrected in
   v0.9.21 — the original message claimed to show "other entries
   range," but the numbers shown were actually Tukey's fences, which
   deliberately sit outside that real range; two real fixes in v0.9.23
   from Jack's own live testing — see below), awaiting test
   confirmation (see checklist above). Final design, decided across
   several conversations after investigating (and rejecting most of) an
   external AI suggestion for the surrounding UI work:
   - **Range method**: Tukey's fences (IQR-based, `Q1 - 1.5*IQR` to
     `Q3 + 1.5*IQR`) - chosen over plain min/max after discussing real
     daily volume (100-500 entries/day, ~250 species on file, ~50 used
     daily, some species as few as 5 sales/day and some 100) - IQR
     degrades sensibly at both ends of that range where min/max
     wouldn't. Minimum baseline: 4 other same-day entries for that
     species before the check runs at all.
   - **IQR floor, added v0.9.23 - a real bug, not a tuning tweak**:
     found via live testing - five identical $10 entries then a
     genuinely normal $12 sixth entry triggered the warning, because a
     zero-spread baseline gives IQR=0, collapsing the fence to exactly
     the baseline price with zero tolerance for ANY deviation. Fixed by
     flooring the IQR used in the fence at 20% of the baseline's own
     median price (chosen with Jack against his exact numbers - $10
     baseline, fence becomes $7-$13, $12 passes, a genuine $50 typo
     still doesn't). Only ever widens the fence for low-variance data;
     doesn't change anything for a baseline that already has real
     spread.
   - **Scope**: all suppliers pooled per species per date, not
     same-supplier-only - confirmed given the business is a consignment
     agency achieving one market price per species per day, not a
     per-supplier price (see BUSINESS_RULES.md).
   - **Known, accepted gap — narrowed in v0.9.22, not fully closed**:
     originally, a typo on the very FIRST entry of a species that day had
     no baseline to be checked against, and stayed silently wrong even
     once later entries gave it a real baseline - nothing ever went back
     and re-asked "does this old entry still look right?" **v0.9.22
     fixes exactly that part**: every commit, delete, or undo-delete now
     silently re-checks the WHOLE species/date group, not just the one
     entry that changed - confirmed against Jack's own real numbers
     (bonito at $1111/$11/$11/$11/$111 - the $1111 entry gets correctly
     flagged once the group reaches 5). What's still NOT closed: this is
     still same-day-only, by design - a species with a bad first entry
     and never more than 3 OTHER entries that day still can't be
     checked at all (below the minimum baseline), regardless of
     ordering. Properly closing that needs cross-day history - item 5's
     territory (and realistically Bucket C's). Jack raised this
     explicitly as a possible future use for historical data, not
     committed to yet.
   - **The flag is "live" at the group level, not just per-entry**
     (v0.9.22): `ReevaluateOutlierFlagsForSpeciesOnDate` re-runs the
     leave-one-out check for every entry in a species/date group after
     anything that changes that group's prices - not just the entry
     being committed. This means a flag is a live reflection of the
     CURRENT data, not a permanent decision: an entry manually cleared
     (right-click "Clear flag", or "No" in `ReviewOrEditEntry`) can be
     silently re-flagged later if a subsequent change to a SIBLING
     entry's price makes it look unusual again. Deliberate, not an
     oversight - discussed directly with Jack, who wants exactly this
     ("that first outlier will allow every entry to be wrong").
   - **UI: no interactive dialog at Add Entry, as of v0.9.23** - the
     original design showed a Yes/No `MessageBox` at commit time (a
     custom-captioned dialog like "Force Save Anyway" was considered
     and rejected in favor of matching every other dialog in the app).
     Removed at Jack's explicit request after live use: a modal
     interrupting every flagged entry broke his keyboard-driven
     data-entry flow at real volume. `CommitEntryForm` now silently
     sets the flag and commits - never blocks. The double-click/Edit
     Selected review dialog (`ReviewOrEditEntry`) is unchanged and is
     now the ONLY interactive dialog left in this feature; it remains
     the deliberate "I'm looking at this row" review path. Flagged
     rows get a warning-glyph marker in the Price cell plus the whole
     row tinted (both, after comparing mockups - marker-only was
     considered and rejected in favor of the fuller visual).
   - **`priceFlagged` persists** as a 7th `.fbd` field, backward
     compatible with older files. See CHANGELOG.md's `[0.9.19]` entry
     for the full technical detail.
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
11. **Dark/light theming — scoped 2026-09-06, built in v0.9.34-v0.9.38,
    removed entirely in v0.9.39.** Built as a manual-only Light/Dark
    toggle, then patched five times (native chrome, tab strip, menu bar,
    status bar) trying to match what Jack wanted - each fix missed
    something else, and the tab strip fix in particular was documented as
    working when it never actually was. Jack asked to scrap it and revert
    to the v0.9.33 baseline rather than keep patching - see CHANGELOG.md's
    `[0.9.39]` entry. Everything below this point is the original,
    pre-build scoping writeup, kept as-is for whenever a "v2" is picked up
    from a clearer mockup of what's actually wanted. Raised via
    an external AI (Gemini) suggestion for modernizing the UI; that
    suggestion was investigated against the real codebase before being
    accepted and turned out not to be usable verbatim - two of its four
    snippets would produce a duplicate-case-label **compile error** as
    given (this app already has a `WM_NOTIFY` handler with
    `NM_CUSTOMDRAW` bold-Totals logic, and a `WM_CTLCOLORSTATIC` handler
    doing the green/red Debtor/Cash balance coloring - the suggestion
    assumed neither existed), and its manifest change would have
    silently reintroduced the exact embedded-vs-external-manifest
    conflict `ARCHITECTURE.md` already documents fixing once (the
    deleted `app.rc`). **This item is Claude's own write-up of the real
    scope, using Gemini's four phases only as a naming/direction guide**
    - Jack's explicit instruction was "gemini's is a guide, not
    verbatim," and the code, when built, will be written against this
    app's actual layout/font/custom-draw machinery, not pasted from the
    suggestion.
    - **User-facing behavior**: a Light/Dark theme, switchable three
      ways - manually (a menu setting, persisted in `settings.txt` like
      window position already is), automatically following Windows'
      own light/dark setting, or automatically by time of day. Exact
      default and whether all three coexist (e.g. "Auto" meaning
      "follow Windows" specifically, with time-of-day as a separate
      option) - open question, needs Jack's decision before building.
    - **Belongs as a menu item, not a tab** — per `ARCHITECTURE.md`'s
      tab-vs-menu principle, this doesn't answer "did today balance,"
      so it's a Tools or a new View menu entry, following the same
      popup-window-free pattern as a simple preference toggle.
    - **What already exists and doesn't need rebuilding**:
      - ComCtl32 v6 (needed for any modern control rendering) is already
        requested via the external `app.manifest` - Gemini's linker
        `/manifestdependency` pragma is redundant *and* actively
        dangerous (see above) and must not be added.
      - A font system already exists (`g_normalFont`/`g_boldFont`, built
        once from `NONCLIENTMETRICS` at startup, applied via
        `WM_SETFONT`, cleaned up on shutdown) - **do not add a second,
        parallel font system** the way Gemini's `ApplyShellTheme` does
        (which also leaks a `CreateFontW` handle every time it'd be
        called). **Font choice is an explicit open discussion for when
        this is picked up, not decided here** - keep the current
        system-metrics font (`NONCLIENTMETRICS`, respects whatever the
        user's actually configured in Windows, zero extra risk) vs. a
        fixed choice like Segoe UI Variable (more deliberately "modern"
        look, but ignores the user's own Windows font/scaling settings,
        and needs its own availability fallback on older Windows
        versions where it isn't installed) - **Claude's starting lean is
        toward keeping the current `NONCLIENTMETRICS` approach**, but
        this should be a real pros/cons conversation before building,
        not defaulted to silently.
      - `NM_CUSTOMDRAW` on the report ListViews already exists (bolds
        "Total" rows) - theming extends this handler, it doesn't add a
        second one.
    - **What's genuinely new**:
      - `ThemeMode { Light, Dark }` + a theme-colors struct (background,
        card/panel, primary/secondary text, border, zebra-row color),
        similar in shape to Gemini's `AppTheme` but as static data, not
        a redesign of how controls are created.
      - `AppSettings` gains a theme-mode field, persisted/restored the
        same way window position already is.
      - Windows' own light/dark setting can be read from the registry
        (`HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\
        Personalize\AppsUseLightTheme`) - **v1 should just check this
        once at startup**, not live-track it; reacting live to the user
        flipping Windows' setting mid-session (via
        `WM_SETTINGCHANGE`/`"ImmersiveColorSet"`) is a reasonable v2
        stretch, not a v1 requirement.
      - Title bar/frame dark mode via `DwmSetWindowAttribute` with
        `DWMWA_USE_IMMERSIVE_DARK_MODE` (value `20` on current Windows
        10/11 - define it locally rather than relying on a specific SDK
        header version) - **requires linking `dwmapi.lib`
        (`-ldwmapi` for MinGW)**, which none of the three build paths
        (`CMakeLists.txt`, `build_msvc.bat`, `build_mingw.bat`) do today
        - a real, if small, build-script change needed alongside the
        code.
      - `WM_CTLCOLORSTATIC`/`WM_CTLCOLOREDIT` extended (not replaced) in
        all three `WndProc`s (main window, Manage Names, Print Preview)
        to theme labels/edit fields while preserving the existing
        green/red diff-balance coloring logic, now theme-aware instead
        of hardcoded `RGB()` values.
      - `NM_CUSTOMDRAW` extended (not replaced) on all four report
        ListViews, plus Manage Names' list, for theme-aware text/row
        background colors and optional zebra striping, layered on top
        of (not instead of) the existing bold-Totals logic.
      - Any painted panel/"card" background must use `S()`-scaled
        coordinates recomputed inside the existing `LayoutAll()`/each
        popup's `WM_SIZE` handler, never fixed pixel literals the way
        Gemini's `RECT cardRect = {16, 50, 800, 180}` example was - this
        app's controls are repositioned dynamically on every resize, so
        a fixed-position painted decoration would drift out from under
        them exactly the way the v0.8.0 DPI bug happened.
      - **Known Windows limitation worth deciding on up front**: native
        ListView headers, scrollbars, and combo dropdown lists don't
        reliably support dark mode through documented APIs alone - real
        dark-mode chrome (the way Explorer/Notepad do it) uses
        undocumented calls (`SetWindowTheme` with
        `"DarkMode_Explorer"`/`"ItemsView"`, `uxtheme.dll`'s unexported
        `SetPreferredAppMode`). Decide before starting whether v1 ships
        with light-styled headers/scrollbars on an otherwise dark body
        (documented APIs only, lower risk) or takes on the undocumented-
        API route for full native chrome theming (higher risk, harder
        to verify without a compiler).
    - **Sequencing recommendation, not yet confirmed with Jack**: this
      is single-machine UI/UX work, so it's **Bucket A scope**, not
      gated on Bucket C. But it's also the most visually invasive,
      hardest-to-verify-without-a-compiler change proposed for this app
      so far - touches all three `WndProc`s, the layout code, and every
      ListView's custom draw. Recommend building it **after** items 6-9
      (smaller, already-spec'd, lower-risk wins) rather than folding it
      into the same batch of changes, and building it in its own small,
      individually-buildable increments the same way Bucket B plans to
      (e.g.: manual toggle + basic background/text colors first and
      confirmed working, *then* Windows-setting/time-of-day auto-
      detection, *then* ListView zebra striping, *then* DWM title-bar
      theming) rather than one large change.

## Definition of "done" for this app (decided 2026-09-01, sequencing
extended 2026-09-05)

Three finish lines now, not two - **sequenced A, then C, then B**:

- **(A) Stable and complete for single-machine daily use** — every item
  in "Next up" above is fixed/built, the app is audit-clean, `main.cpp`
  stays large but working. **← this is the active goal right now.** This
  is deliberately what "usable" means in the near term: staff can start
  using the app on a single machine (or with informal, manually-
  coordinated sharing) without waiting for the much larger effort below.
- **(C) Multi-machine, encrypted, shared access** — see "Bucket C" right
  below. Full design already worked out in NETWORK_ARCHITECTURE.md,
  covering multiple staff/machines working the same day's data,
  encryption at rest, and where it's all hosted. **Not active yet** —
  sequenced immediately after (A), ahead of (B), because it's a real,
  concretely wanted business capability (multiple staff, multiple
  machines), not an internal code-quality concern - decided 2026-09-05
  specifically so getting the current app usable isn't blocked by this
  larger undertaking.
- **(B) Architecturally clean too** — (A) plus the full `main.cpp`
  decomposition. **Still last**, now for an added reason beyond the
  original one (a refactor deserves a settled codebase and the test
  safety net to refactor against): a chunk of (C)'s work - real network
  I/O, file locking, a new read-only UI mode - is exactly the kind of
  code that benefits from the cleaner persistence-layer separation (B)
  would provide. Doing (C) first, then (B), means the decomposition can
  be shaped around what (C) actually needed, rather than guessing ahead
  of time.

## Bucket C: multi-machine, encryption, and shared hosting (designed
2026-09-05, not yet built)

Full design, reasoning, and explicitly-rejected alternatives in
**NETWORK_ARCHITECTURE.md** — this section is just the build sequence.
Proposed internal order, with dependencies noted:

1. **DONE — Finalize Day** — this is item 3 in "Next up" above, built in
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
6. **SQLite hybrid ingestion + local read-only replica caching** —
   depends on (1) for the finalization trigger and (4) for a trustworthy
   single-writer chain (see NETWORK_ARCHITECTURE.md for why the locking
   design is what makes the ingested data reliable, not just the live
   view).

## Phase 2 (after Bucket A AND Bucket C — main.cpp architecture decomposition)

**Not active yet — sequenced deliberately after BOTH (A) and (C) above, per
"Definition of done"'s "sequenced A, then C, then B" (B is this phase), not a
maybe-someday backlog item.** This isn't just "eventually" — Bucket C's own
network I/O, file locking, and read-only UI mode are exactly the kind of work
the "Definition of done" section says should shape this decomposition, so it
deliberately waits for Bucket C to be built first rather than guessing ahead
of it. `main.cpp` has grown large and mixes several genuinely
separate responsibilities (domain model, file persistence, report
aggregation, CSV/email generation, printing, and four separate window
procedures) in one file. An external audit's diagnosis of this was that
the coupling between UI refresh, document state, and autosave is the
*root cause* of several of the data-loss bugs already found and fixed
(see SecurityHardeningRegister.md #7–#9) — so a decomposition isn't just
a tidiness exercise, it's expected to make this whole class of bug
structurally harder to reintroduce. `main.cpp` sitting at ~3,950 lines
as of v0.9.43 (up from ~2,700 when this section was first written) with
several distinct responsibilities tangled together is the concrete reason
this is on the plan, not a hypothetical.

Sequenced to start once:
- **Bucket C (multi-machine, encryption, shared hosting) is built**, not just
  Bucket A — see "Definition of done" above for why this is last, not second.
- The automated test suite above exists and covers the current behavior
  (characterization tests), so a refactor can be verified against a real
  safety net instead of manual re-testing alone.
- The remaining audit items above are fixed, so bug-fixing and
  large-scale file reorganization don't happen in the same changes
  (mixing the two makes it much harder to prove a fix actually fixed
  something, and easier to scatter or lose a fix mid-move).

When we do get here, decompose by ownership/responsibility rather than by
line count, and keep `main.cpp` itself as thin composition/bootstrap code
once done. Do this as a series of small, individually buildable/testable
extractions — not a single big-bang rewrite — so each step can be
verified before the next one starts, and each step gets its own version
bump/zip/test cycle like any other change, not one giant unreviewable diff.

**Concrete proposed split, from a structural inventory done during the
v0.9.43 audit** (approximate current line ranges - these will drift as
the file keeps changing before this phase actually starts, so treat the
ranges as "roughly where to look," not exact):

| Proposed file | Responsibility | Current main.cpp content | ~Lines |
|---|---|---|---|
| `Persistence.h/.cpp` | `.fbd` save/load, `settings.txt`/`recent.txt`/`emails.txt`, autosave, rolling backups, Finalize Day's `history\` snapshot write | `BuildFbdSaveContent`/`SaveToFile`/`LoadFromFile`, `AutosaveNow`, `WriteBackupSnapshot`/`PruneOldBackups`/`MaybeBackupOnTimer`, `DoFileNew`/`DoFileOpen`/`DoRestoreFromBackup`/`DoFileSaveAs`/`DoFileSave`, `ApplyFinalizedLockState`/`DoUnfinalizeDay`/`DoFinalizeDay` | ~680 |
| `Reporting.h/.cpp` | Deriving all 4 tabs' report data from `g_entries` | `RefreshEntriesList`, `RecalcTotals`, `PopulateGroupedTotalsList`, `RefreshOverviewList`, `RefreshBySpeciesList`, `RefreshBreakdownList`, `RefreshAll` | ~280 |
| `Printing.h/.cpp` | DIB rendering shared by Print Preview and real printing | `RenderReportPages`, `FreeRenderedPages`, `PrintBreakdownReport` | ~265 |
| `Export.h/.cpp` | CSV export, Email Suppliers | `ExportToCsv`/`DoExportCsv`, `TodayDateString`/`EmailSupplier`/`DoEmailSuppliers` | ~240 |
| `ManageNamesWindow.h/.cpp` | The Manage Names popup | `ManageWndProc`, `OpenManageNamesWindow`, and its helpers | ~370 |
| `PrintPreviewWindow.h/.cpp` | The Print Preview popup | `PreviewWndProc`, `OpenPrintPreview` | ~195 |
| `FinalizeWindow.h/.cpp` | The Finalize Day date-prompt popup | `FinalizeWndProc`, `OpenFinalizeDatePrompt` | ~160 |
| `main.cpp` (thinned) | Entry-form UI actions, main window `WndProc`/layout/control creation, `wWinMain`, shared Win32 utility helpers (`WToUtf8`, `GetExeDir`, `MakeControl`, etc.) | `CommitEntryForm`+undo/edit helpers, `LayoutAll`/`ShowTab`/`FixComboBoxFirstPaint`, the main `WndProc`, `wWinMain` | ~1,700 |
| `FishBalanceCore.h` (unchanged) | Already-extracted, already-tested domain model/parsing/aggregation | *(no change - stays as-is)* | ~800 |

Two things this same audit found that are worth fixing **as part of this
phase**, not before it (since fixing them properly means moving code, and
per the sequencing above, restructuring and bug-fixing shouldn't mix
outside this phase): `RecalcTotals()` and `RenderReportPages()`
independently compute the same book-balance arithmetic rather than
sharing one function, and `ExportToCsv()` hand-rolls its own per-supplier/
per-species aggregation instead of calling the already-tested
`ComputeGroupedTotals()`/`ComputeSpeciesStats()` in FishBalanceCore.h that
the on-screen tabs already use. Both are real duplicated-logic risks (the
CSV export and the screen could silently diverge), and both become
natural, obvious fixes once `Reporting.h`/`Export.h` above force the
question of "which copy is the real one" during the actual move.

Finalize Day doesn't cleanly become "one file" the way Manage Names or
Print Preview do - its lock-state toggling is document state
(`Persistence.h` territory), its date-prompt is a popup window
(`FinalizeWindow.h`), and it's invoked from the main window's `WM_COMMAND`
handler. That's fine - not every feature needs to fit in one box, and
forcing it to would be decomposing by feature instead of by the
responsibility-based split this phase is actually going for.

## Explicitly decided against (for now)

- **GST toggle** — not needed; fresh fish is GST-free in Australia.
- **Automatic/SMTP email sending** — deliberately avoided; would require
  storing email credentials in the app, which is a bigger security surface
  than this tool should take on. The mailto-draft approach (open in your
  own email app, review, send yourself) was chosen instead.
- **Full keyboard shortcut set** (Ctrl+S, Ctrl+P, etc.) — considered
  early on and declined in favor of other priorities; could revisit later
  if wanted.

## Ideas not yet scoped / prioritized

Raised at various points but not committed to the roadmap above:
- Multi-sheet comparison (e.g. this week vs last week side-by-side)
- Notes/remarks at the sheet level (vs. per-entry, which already exists)
- A "Today" dashboard summary tab
- File association so double-clicking a `.fbd` file opens the app
- An installer (e.g. Inno Setup) if this is ever shared beyond one machine

---

## Status notes moved from ROADMAP.md (2026-11-25)

These were the "Where we are" entries for v0.10 to v0.23.2, kept here as history. The design note about reference data was kept in ROADMAP.md.

## Where we are (v0.23.4, 2026-11-23)

**v0.23.4 written, NOT yet run by Jack:** WinUI Restore from Backup (Phase B1); MinGW / CMake builds removed (A7); Gmail audience checked (D4). Phase A is closed: the Win32 and WinUI regression passes were both confirmed by Jack (2026-11-23). Checks: Testing.md "v0.23.4 checks". Next: Phase B2 onwards.

**v0.23.3 (Phase A housekeeping) tested OK by Jack, pushed.**


**v0.23.2 tested OK by Jack 2026-11-20 and pushed: WinUI catch-up batch - Edit > Undo Delete, Help > About, File > Recent Files, remembered window position, File > Export to CSV.** Checks: Testing.md "v0.23.2 checks". WinUI still lacks: Restore from Backup, crash-recovery named file, exit exception check (the rest of the list below is done once these are confirmed).

**v0.23.1 shared by Win32 and WinUI; WinUI lives in the same repo under `winui/` and builds/deploys from there.** Tested OK by Jack (2026-11-20): WinUI's own Print dialog (printer list with the saved printer pre-selected, copies, paper, orientation; prints straight to the chosen printer, "Microsoft Print to PDF" works), Win32 classic Print dialog unchanged, `run_tests.bat`. Also confirmed by Jack: Gmail drafts, `.eml`, WinUI Settings. WinUI list text size and Settings layout were reworked (tables only change size); `[print]` debug line removed. Checks: Testing.md "WinUI Print dialog". WinUI still lacks: see Phase B below. Other open items: cheapest-supplier highlight, Print/PDF for Overview and By Species, price history, start-up behaviour setting, dark theme (WinUI only, later).

Earlier (v0.18.0, 2026-11-12):

**v0.18.0 + WinUI step 13 (tested OK by Jack 2026-11-12: WinUI autosave/recovery, both-ways recovery between the apps, two-apps notice; crash recovery not tested): autosave, recovery and rolling backups for WinUI in the SAME shared folder as Win32 (`C:\BalancingAct\data\autosave.fbd`, `backups\`), with an ownership lock so two open apps cannot overwrite each other (first app to start owns autosave; a second starts blank and says so).** Tested OK by Jack: v0.16.x/v0.17.0-v0.17.3 (same-name grouping in reports, letters-only + alias-first auto-complete, recovered sheets count as unsaved, WinUI steps 11-12d). Still open: WinUI CSV export, WinUI settings/recent files, Excel Import menu, shared repository (Postgres), installer. Checks: Testing.md "v0.18.0 checks".

**v0.16.0 tested OK by Jack (2026-11-09; price-flagged row's Clear flag not re-checked), v0.15.0 (emails in names.txt) tested OK; v0.16.1 (recovered autosave counts as unsaved) written, not yet seen:** right-click Move to book for selected rows; first-entry "No Book Yet" prompt (Debtor / Cash / none / Cancel). Checks: Testing.md "v0.16.0 checks". WinUI port of both is next (Win32 first, per Jack).

Earlier (v0.15.0):

**v0.15.0 written (strict build + 311 tests pass), NOT yet run by Jack:** supplier emails moved into `names.txt` (`S|name|date|email`); old `emails.txt` migrates once (renamed `.migrated`). WinUI gets the same plus exit-crash guards. Checks: Testing.md. Next: Jack's book questions (fix wrong/missing book on entered rows; first-entry "no book" prompt).

Earlier (v0.14.4):

**v0.14.0 written (strict build + 307 tests pass), NOT yet run by Jack:** Manage Names shows an "Also known as" column and has Add alias / Remove alias (with Undo); the entry form's status bar says when a typed name is an alias; autosave.fbd, backups\ and history\ moved into `C:\BalancingAct\data` (existing files moved across on first run). Checks: Testing.md.

Earlier status:

**v0.13.0 written, strict MinGW build and 303 unit tests pass, NOT yet seen or run by Jack** (master Supplier/Species name lists in `names.txt`; Add Entry
snaps case/spacing, corrects remembered aliases, asks "did you mean...?" for near matches, adds genuinely new names silently; Manage Names rewritten with
tick boxes, duplicates strip, merge confirmation, undo). Checklist: Testing.md "v0.13.0 checks". Decisions (Jack, 2026-11-06): ticks for merging; new names
are added silently; keep the duplicates strip. Open: where `names.txt` / `emails.txt` live once several machines share data (today: beside the exe, so each
machine has its own copy) - decide with the networking work. WinUI Manage Names was rebuilt on this in WinUI step 9 (2026-11-09; written, not compiled or seen): names.txt, tick boxes, duplicates strip, merge with the "same thing spelled differently" box, aliases, Undo; Add Entry also snaps/aliases silently, asks about near matches and records new names.

(Earlier status, v0.12.10, 2026-11-05:)

The app is complete and in use for single-machine daily work: data entry, four report tabs, Finalize Day, autosave,
rolling backups, restore, print/PDF (Breakdown tab), CSV export, supplier emails, outlier-price flagging, Books (v0.12.0: mark where each Debtor/Cash book starts, check per-book totals; v0.12.5: only `;` separates books in the Debtor/Cash boxes, with a hover tooltip; v0.12.6: double-click a Breakdown row to list the entries behind it), 287 portable
and 25 Windows integration tests.

**Current project: splitting `main.cpp` (was ~5,000 lines, now ~2,860) into `src/core`, `src/data`, `src/services`,
`src/forms`.** Behaviour should not change; each stage is its own version, built and tested by Jack before the next.

| Stage | What | Version | State |
|---|---|---|---|
| 1-5 | layout, shared state, data/, services/ (print, export, email), popups | 0.10.0-0.10.7 | done, verified |
| 6a / 6b | main window lists; layout, tab switching, control helpers | 0.10.8 / 0.10.9 | done, verified |
| 6c / 6d | WM_CREATE / WndProc / wWinMain | - | skipped on purpose: WinUI 3 would replace them |
| 7a | `.fbd` file text built by tested core code (`BuildFbdText`) | 0.10.12 | done, verified |
| 7b | autosave / rolling-backup disk write to `src/data/Backups.*` | 0.10.14 | done, verified |
| 7c | Open and Recent Files share `OpenNamedFile` (rest of file operations reviewed: nothing else worth moving) | 0.10.17 | done, verified |
| 7d | Finalize / Un-finalize persistence | - | reviewed, nothing left to move: the coordination is already the tested core `CoordinateFinalizeDay` (0.9.51); what remains in `ExecuteFinalizeDay` is glue that must touch the lock state, title and lists |
| 7e | entry commit / duplicate / delete / undo validation separated from controls | - | dropped for now: the validation rules are already pure core functions (`ValidateWeightKg`, `ValidatePriceDollars`, parsing); the rest reads and writes controls directly, so separating it is the front-end rewrite WinUI 3 would do anyway |

Fixes found along the way: Finalize Day now marks the open saved file as finalized (0.10.13); Restore from Backup no
longer fails silently (0.10.15) and always opens in `backups\` (0.10.16); `*.fbd` is git-ignored (0.10.17).

---

## Moved from ROADMAP.md on 2026-12-17 (v0.27.8 roadmap rewrite)

Everything below is the old `ROADMAP.md`, moved here unchanged when the roadmap was rewritten as a short current plan.
Statements such as "not yet built or tested by Jack" are as written on the day. For current status read `ROADMAP.md`
and `Testing.md`; for what each version did read `CHANGELOG.md`.

### Old "Where we are" notes, v0.25.x to v0.27.x (per-version status log)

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


### Old "Plan agreed with Jack, 2026-12-09" (still current; a copy is in ROADMAP.md with status added)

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


### Old "Next, in order (full audit 2026-11-20, v0.23.2)": Phases A-E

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


### Old "Not built yet" and "Known problems"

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


### Old "Specs for features not yet built" (price history items 5, 6, 8, 9, 10) and "Bucket C" (multi-machine, encryption, shared hosting)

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

