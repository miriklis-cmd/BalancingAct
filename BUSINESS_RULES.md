# Business Rules

Domain decisions that have been explicitly made during development. These
aren't obvious from the code alone, and some contradict what might seem
like a "more correct" default — they're recorded here so they don't get
accidentally reversed in future work.

## Business model — read this before reasoning about `Price`

**This is a seafood agency, not a buy-and-resell wholesaler.** Suppliers
send fish on **consignment** — the agent doesn't purchase it upfront.
Instead, the agent's job is to price and sell each supplier's fish on
the day to achieve the best possible result, then account back to the
supplier for what was achieved (less the agent's commission/fee).

This matters for how `Price` (and everything derived from it) should be
understood:
- **`Price` is the market price *achieved* when selling a supplier's
  consigned fish that day** — not a purchase cost paid to the supplier,
  and not a resale markup on top of one. There is only one price in this
  business model, not two (no "cost" vs. "sell price" distinction to
  reason about).
- **`Supplier`** is who consigned the fish (owns it, gets paid based on
  what it achieves), not a vendor being paid a purchase price.
- **Debtor/Cash reconciliation** (Book Reconciliation panel) is checking
  that money collected from *buyers* for everything sold on suppliers'
  behalf reconciles against the entered sales — not checking payments
  made *to* suppliers.
- **Reconciliation fails closed (Phase 1 / F5, 2026-09-30).** Debtor/Cash
  parsing (`ParseSumExprStrict`) now rejects the whole figure outright if
  any part of it can't be understood as a number/sum, rather than
  silently dropping the bad part and computing a Book Total from whatever
  was left. A typo in either field now shows "cannot check - invalid
  entry" instead of a plausible-looking balanced or unbalanced total, and
  Finalize Day is blocked the same way it already was for an unbalanced
  total. See `AuditFindings_2026-09-30.md` (finding F5) for the reasoning
  and `DATA_FORMATS.md` for the exact grammar.
- Any future price-related feature (price history, outlier warnings,
  cheapest-supplier highlighting) should be framed as **market-rate
  benchmarking to inform today's pricing decision** ("what have we
  achieved for this species recently, so I know what to aim for today"),
  not as cost-tracking or margin/markup calculation — this distinction
  was gotten wrong twice during the Price History roadmap discussion
  (2026-09-05) before being corrected here.

## Units and formatting

- **Weight (Kg) is always displayed to 1 decimal place**, everywhere in
  the app (entries list, all report tabs, print output, CSV export,
  emails). This is a stated business convention — the operator doesn't
  weigh to finer precision than 0.1kg.
- **Finalize is one complete authoritative day (Jack, 2026-12-01).** All-or-nothing; one PC finalizes a given trading day; the date chosen at Finalize is the trading day; a correction is Un-finalize, edit, Re-finalize of the whole day, never a partial or merged finalize. Un-finalize does not touch `history\<date>.fbd`; a re-finalize replaces it after one Yes/No question.
- **Sales History rules (Jack, 2026-12-01; the screen is not built yet).** Price 0 means product supplied to Jack and distributed to customers: never in price figures (average, highest, lowest, graph). Handling fees are not sales. A name that is a mixed or combined lot (for example a name ending in "x", "mix", or two species sold together at one price) never counts toward any single species' price, but always counts in a supplier's dollars and kg. Data starts when the app goes into production; test sheets are chosen out by hand. Detail: ROADMAP.md and POSTGRES_INTEGRATION_PROPOSAL.md section 13.
- **Line type (v0.25.16, Sales History only).** An entry is a Sale, a Handling fee (charged to a supplier, usually under a holder supplier such as Inlet Co) or Distributed ($0: product supplied to Jack and passed to customers for nothing). It never changes any total, balance or report: the books and the Debtor/Cash checks still count every row. Price 0 is Distributed automatically; the others are set by right-click or at Finalize.
- **Weight (Kg) is also RECORDED to one decimal place (Jack, 2026-12-01, v0.25.15).** Entry refuses a Kgs total
  with more than one decimal place, and a `.fbd` file with such a row is rejected whole and reported (line number),
  like any other invalid value. The rule applies to the evaluated total, so `24.5+24.5` and `8*30` are fine.
- **Money is always displayed to 2 decimal places** (cents), everywhere,
  with no exceptions. This includes the CSV export, where money is written
  as a plain number without a `$` prefix (so Excel can sum it directly) —
  don't confuse this with the Kg convention above; they're formatted by
  two genuinely different functions (`FormatKg` vs `FormatNum`/
  `FormatMoney`) and must stay that way.

## Tax

- **No GST handling.** Fresh (unprocessed) fish is GST-free under
  Australian tax law, so there is no GST-inclusive/exclusive toggle and
  none is planned. If this app is ever adapted for processed/value-added
  seafood products, this assumption would need revisiting.

## Data integrity

- **Supplier names, Species names, and Notes cannot contain the `|`
  character.** The save file format is pipe-delimited with no escaping,
  so an unescaped `|` in free text would corrupt the row on save/reload.
  This is enforced at entry time (rejected with an explanation) rather
  than silently stripped or escaped.
- **Old save files remain loadable.** The `.fbd` format has grown from 4
  fields per entry (`Supplier|Species|Kgs|Price`) to 6
  (`Supplier|Species|Kgs|Price|Date|Notes`). The loader accepts both field
  counts; missing Date/Notes on older files are simply left blank. Any
  future format change should preserve this backward-compatibility
  pattern rather than requiring a one-way migration.
- **Loading is transactional, not partial (Phase 1 / F3+F2, 2026-09-30).**
  If any row in a `.fbd` file can't be parsed (e.g. an old file corrupted
  before the `|` restriction existed), or the document's structure is
  ambiguous (a second `BEGIN`, a duplicate/unmatched `END`, or a
  duplicate `DEBTOR=`/`CASH=` line), the **whole file** is rejected - it
  is never partially loaded with some rows silently missing. This
  replaced an earlier "skip the bad row(s) and warn with a count"
  behavior, which could leave a sheet quietly missing data that then fed
  into reconciliation and reports. See `AuditFindings_2026-09-30.md`
  (findings F3/F2) and `DATA_FORMATS.md`.
- **Every `.fbd` document always has exactly one `BEGIN` and one matching
  `END` (Phase 1 / F4, completed v0.9.50).** A `DEBTOR=`/`CASH=`-only
  document with neither marker, which older versions accepted, is now
  rejected the same as any other structurally-ambiguous file - no file
  this app has ever saved lacked both markers, so this closes a real gap
  rather than breaking a genuine historical format. The only valid empty
  sheet is `DEBTOR=` / `CASH=` / `BEGIN` / `END`.
- **Loading shows a specific reason, not one generic message (Phase 1 /
  F4, completed v0.9.50).** File > Open, Recent Files, Restore from
  Backup, and startup autosave recovery each now show why a file was
  rejected - file not found, locked/access denied, too large, not valid
  UTF-8, or the specific structural/content problem with a line number
  where applicable - rather than one fixed "could not open" sentence for
  every case. See `DATA_FORMATS.md`.
- **Record, line, and field lengths are bounded (Phase 1 / F4, completed
  v0.9.50).** Generous, documented limits (entry records, decoded line
  length, Supplier/Species/Notes/Debtor/Cash/draft fields/`SOURCE_FILE=`)
  are enforced identically on loaded files and on interactive entry, so a
  value the UI would reject can never arrive via a hand-edited file, and
  vice versa. Over-limit input is rejected with a specific message, never
  silently truncated. See `DATA_FORMATS.md` for the exact limits.
- **A memory-allocation failure while loading shows a clear error rather
  than crashing or loading a partial document (Phase 1 / F4, completed
  v0.9.50).** Reading, decoding, and parsing a `.fbd` file all guard
  against `std::bad_alloc`/`std::length_error` at their allocation
  boundaries; on failure, the in-memory document, the source file, and
  the autosave are all left exactly as they were. See
  `SecurityHardeningRegister.md` item 16.
- **A recovered autosave isn't blindly re-linked to a named file (Phase 1
  / F1, 2026-09-30).** `settings.txt`'s remembered last-opened file is
  only ever written on a clean exit, so after a crash it can be stale
  relative to what `autosave.fbd` actually contains. The app now checks
  the recovered autosave's own recorded identity (`SOURCE_FILE=`) before
  re-associating it with that named file; on a mismatch (or an old
  autosave with no identity recorded at all) the recovered data still
  loads, but as unsaved work requiring Save As, rather than risking a
  silent overwrite of the wrong file on the next save. See
  `DATA_FORMATS.md` for the full mechanism.
- **File reads are bounded and checked (Phase 1 / F4, 2026-09-30, completed
  v0.9.50).** Every whole-file read (`.fbd`, `settings.txt`, `recent.txt`,
  `emails.txt`) rejects files over 100MB and checks every I/O call's
  result rather than assuming success, distinguishing the specific reason
  (not found, locked/access denied, too large, short read, I/O error);
  decoding as UTF-8 rejects invalid byte sequences instead of silently
  substituting replacement characters. See `DATA_FORMATS.md`.

## Entry limits and validation

- **Maximum weight per entry: 10,000 kg (Phase 2 / F15, 2026-10-02).**
  Confirmed directly with Jack rather than invented (no maximum was
  documented anywhere before this): "a very large single truckload",
  meant as a generous backstop, not a figure expected to be hit in real
  use. Enforced identically at interactive entry (Add Entry) and when
  loading a `.fbd` file - a value either path would reject can never be
  smuggled in via the other. See `kMaxWeightKg` in `DATA_FORMATS.md`.
- **Maximum price per entry: $250/kg (Phase 2 / F15, 2026-10-02).**
  Also confirmed directly with Jack: "I don't think I've seen anything
  above $120, but let's make it $250" - built-in headroom above anything
  actually observed. Same enforcement (entry + file load) as the weight
  limit above. See `kMaxPriceDollars` in `DATA_FORMATS.md`.
- **Maximum Debtor total / Cash total: $1,000,000 each (v0.9.57, 2026-10-14).**
  Confirmed with Jack: a real day's total was $135,000 and he chose
  $1,000,000 ("maybe 1,000,000?"). Applies to the evaluated total of each
  box (Debtor, Cash) separately, positive or negative, not to each term -
  so "5000000-4999000" (nets to 1,000) is accepted. Over the limit shows
  "Difference: cannot check - <Debtor|Cash> total is over the maximum
  allowed ($1,000,000.00)" and is never treated as balanced. See
  `kMaxDebtorCashTotalDollars` in `FishBalanceCore.h`.
- **Dates are validated against the real calendar (Phase 2 / F14,
  2026-10-02).** Previously only range-checked (year >= 1900, month
  1-12, day 1-31) independently of each other, which let an
  impossible date like 31 February through. Now checks real month
  lengths and leap years (`IsValidCalendarDate`/`DaysInMonth`/
  `IsLeapYear` in `FishBalanceCore.h`) - "2026-02-31" and "2026-04-31"
  are rejected, while "2024-02-29" (a leap year) is accepted.
- **Kgs/Price multiplication and running-total accumulation are checked
  for overflow (Phase 2 / F15, 2026-10-02).** With both values bounded
  by the ceilings above, a real overflow isn't reachable in practice -
  this is defense-in-depth so a total that somehow couldn't be computed
  reliably is reported as "cannot check" (same fail-closed treatment as
  an invalid Debtor/Cash entry) rather than ever displaying an
  inf/-inf/NaN figure as if it were real money. Applied to the
  Entered Total both on-screen (Reconciliation tab) and on the printed
  report.

## Kgs can be typed as a sum (v0.11.0)

- The Kgs box takes the same `+`/`-` expressions as Debtor and Cash (e.g. `24+24+24` for three crates). The entry stores the
  total as `kgs`; everything (the Kgs column, totals, reports, CSV) uses the total, never the text.
- The text as typed is kept with the entry (`kgsExpr`, saved as an optional 8th `.fbd` field - see DATA_FORMATS.md) so editing
  or duplicating the entry shows `24+24+24` again instead of just `72.0`. The list always shows the total.
- A plain number keeps no expression. An empty Kgs box is invalid (it does not mean 0).

## Kgs can be a product (v0.12.4)

- Kgs also takes `*`: `8*30` = 8 bins of 30 kg. Mixed with sums and brackets: `(8*30)+16`. Multiplication happens before +/-. The total is stored; the
  text as typed is kept (`kgsExpr`) and shown again when editing. Debtor/Cash stay +/- only.

## Books (v0.12.0)

- A book is one paper Debtor or Cash book. Each entry can be labelled with the book it was copied from (`Cash1`, `Book1`, `Book2`...);
  the label marks where a book **starts** (the first row with that name) and which rows belong to it. It changes no total.
- New entries go into the "current book" shown on Data Entry; Start Book... changes it (next Debtor book, next Cash book, an earlier
  book, or none). Editing a row never moves it to another book.
- **Debtor/Cash boxes (v0.12.5): `;` is the only separator between books.** Everything between semicolons is one book's amount and may
  be a sum: `2436.5+56+1900` is ONE book (4392.50); `15470.2+22.4-133;26076.2+110` is TWO. `+` and `-` are always plain arithmetic.
  Brackets may be used to group (`(15470.2+22.4-133);(26076.2+110)`); a `;` inside brackets does not split. An empty piece
  (`100;`, `;100`, `1;;2`) is an error. `;` counts as `+` in the box total, so reconciliation and Finalize Day are not affected.
  (v0.12.2-v0.12.4 also split on `+` when there was no `;`; that was dropped because it was too confusing - Jack, 2026-10-25.)
  The boxes show a hover tooltip stating this rule.
- Per-book check (Total Overview): the n-th Debtor book is compared with the n-th amount typed in the Debtor box, the n-th Cash book
  with the n-th Cash amount (amounts separated by `;`). No matching amount typed yet -> shown as "-".
- Selecting rows in the Data Entry grid shows their count, kgs and total in the status bar (any rows, books or not).

## Unusual-price flag (v0.9.62)

- **One sheet is one balance session** (Jack, 2026-10-14) - that is what
  Finalize Day closes. A sheet can hold more than one entry date (Monday and
  Tuesday balanced as one day; Saturday's entries balanced on the Monday with
  Saturday's date).
- The unusual-price check therefore compares each price against every OTHER
  entry for the same species on the current sheet - any date, any supplier -
  not just entries with an identical date. It needs at least 4 other prices,
  uses Tukey's fence with a 20% floor on the spread, only ever MARKS an entry
  (never blocks it), and re-checks after every add/edit/delete/undo. It does
  not look at previous days' sheets (a possible later feature).

## Mixed-date warning (v0.9.63)

- A sheet is normally one day's entries. Adding an entry whose date is not
  already on a non-empty sheet asks first (Yes = add it and stop asking for
  this session; No = don't add). Re-arms on File > New, opening a file, and
  after Finalize Day. Never blocks outright - it is a confirmation, not a rule.

## Price statistics (By Species tab)

- **Average/Highest/Lowest price** on the By Species tab are computed over
  the individual price values entered per transaction (a simple mean, min,
  and max of the recorded `Entry.price` values for that species) — **not**
  a quantity-weighted average (i.e. not `total $ / total kg`). This
  matches a "what prices have we seen for this species" mental model
  rather than a "what did we effectively pay per kg overall" one. If a
  weighted average is ever wanted, it should be added as an additional
  column, not a replacement — both are legitimate but different metrics.
- **By Species rules (Jack, 2026-12-02, v0.25.21).** Avg, Weighted Avg
  (price weighted by kg), Highest and Lowest use real sale prices only: a
  price-0 (Distributed) row and a Handling fee row are left out. **Kgs**
  counts sale and distributed rows but not Handling fee rows (a fee is a
  charge on kilos already in the sale). **Total ($)** still counts every
  row so it agrees with the books. A fee row only stops counting once it
  is marked as a Handling fee (right-click, or at Finalize). Total Overview
  and the Debtor/Cash checks are unchanged and still count every row.
- These per-species price stats intentionally do **not** appear on the
  Total Overview tab (grouped by supplier) — average/highest/lowest price
  across a supplier's mixed species wouldn't be a meaningful figure.

## Email

- **The app never sends email by itself.** It prepares a draft for each supplier and a person reviews and sends it.
  Three ways, chosen in Settings > Email: a `mailto:` draft in the default mail program (plain text); an Outlook draft
  with a price table (`.eml`, needs classic Outlook); or a Gmail draft saved in the Gmail Drafts folder (the app can
  only create drafts - its Google permission is "create drafts", nothing more). Gmail drafts are the mode in daily use.
  No email passwords are stored in the app.
- **Suppliers without a saved email address are still included**, with the "To" field left blank rather than being
  skipped - the user can fill it in before sending. The supplier's name is added to the Subject line in that case only.
  A blank address NEVER means "don't email" (several suppliers have no address while the app is being tested and until the
  addresses are collected; they still get a draft).
- **Several addresses per supplier (v0.27.0).** A supplier can have up to 5 addresses, typed separated by commas or semicolons.
  The first is the To address and any others are Cc, in all three email modes. Each address is checked on its own.
- **"Don't email" (v0.27.0, Jack's rule).** Some suppliers are not emailed. It is set in two places: a permanent tick beside the
  Email box in Manage Names (it works even when the supplier has no address yet), and a per-run tick "Don't email this supplier
  today" on the Email Notes screen, which starts from the permanent setting and applies to that run only (so a usually-emailed
  supplier can be skipped today, or a usually-skipped one emailed today). Nothing from the per-run tick is remembered. "Skip - no
  notes" keeps the ticks. The confirmation lists who was left out; if nobody is left, nothing is created and a message says so.
  The permanent flag is stored with the supplier's address, so it follows rename, merge, undo and the shared names list.
- **`mailto:` and `.eml` emails open one at a time**, with a confirmation dialog between each, because mail clients do
  not reliably handle rapid successive requests (see ARCHITECTURE.md). Gmail drafts are all created in one go.
- **Suppliers with no sales on the sheet get no email.** No sales, no email.
- **Wording is the user's:** subject, opening line, sign-off and a separate multi-line signature are set in Settings
  (blank = the standard wording). The signature goes under the sign-off and is last in every email. It is plain text.
- **Notes for each supplier (v0.24.0).** Before the emails are made, a dialog is shown EVERY time (with a Skip button)
  where the user may type free text for each supplier under three headings: NOT SOLD (product the supplier sent that
  has not been sold yet), UP (arrived over what the manifest said) and DOWN (short of the manifest). The user types it
  exactly as the supplier should read it (bins x weight, or kg); the app does not work it out. The dialog always starts
  blank, nothing is remembered between runs, a heading appears in the email only when its box has text, and notes sit
  under the price table, above the signature. If notes have been typed, Skip asks before throwing them away.
- **Suppliers are emailed ONCE per sheet (Jack's rule, 2026-11-23).** Suppliers react badly to a second email because
  it looks as if the prices have changed. The sheet must balance fully (product sold and money) BEFORE any email is
  made. The app does not forbid a second set (a person may have a real reason) but warns first, with No as the default.
  The warning is remembered only while the app is open and resets when another sheet is opened or started.
- **Stock tracking (what arrived vs what sold vs what is unsold) is not built.** It is flagged for a v2 discussion
  (ROADMAP E1b); today the NOT SOLD / UP / DOWN notes are typed by hand.

## File persistence philosophy

- The app **autosaves continuously** to `autosave.fbd` next to the exe —
  every data change is saved immediately, with no explicit "Save" step
  required to avoid losing work.
- **Named files** (via File > Save As / Open) are a separate, deliberate
  action for keeping permanent records (e.g. one file per week/month). The
  title bar always shows which named file, if any, is currently
  associated with the open data, so it's clear whether "Save" will write
  to a real file or just prompt for one.

## Finalize Day (ROADMAP.md item 3, added v0.9.40)

- **A day is a business decision, not a calendar date.** Jack's team
  doesn't necessarily balance one calendar day per file: Monday and
  Tuesday are often balanced together as one Tuesday-dated day (Monday
  isn't an "official" market day but does see sales), Saturday sales are
  often balanced on Monday with Saturday's own date, and on "special"
  weeks (Easter, Christmas) Monday can be an official sale balanced
  separately from Tuesday. The app deliberately does **not** try to
  detect a mismatch between today's date and the open file's date — that
  would be wrong more often than right against this real workflow.
  Instead, staff explicitly click **Finalize Day** once they've actually
  finished balancing, and choose the date it represents at that point.
- **Finalize is blocked outright — no override — unless Debtor+Cash
  exactly balances** against the entered total (the same balance check
  already shown on Tab 1's Book Reconciliation panel). There is no way to
  lock in a day that doesn't balance.
- **Locking disables every control that could change the numbers**
  (entry form, Add/Edit/Delete/Duplicate, Debtor, Cash) rather than
  intercepting each attempted change — chosen directly with Jack over his
  own initial idea (ask to un-finalize or discard on every attempted
  add/delete) for much lower implementation risk, and because it reuses
  the same "grey everything out" pattern already planned for Bucket C's
  multi-machine read-only mode.
- **Un-finalizing needs only a confirmation dialog**, no reason text —
  it's a normal, expected correction workflow (a mistake noticed after
  the fact), not something that needs justifying.
- **A finalized day is written to `history\<date>.fbd`** — a permanent
  record, separate from the rolling, pruned `backups\` safety-net
  snapshots (see DATA_FORMATS.md). This is also the single, predictable,
  enumerable convention the PostgreSQL ingestion plan
  (POSTGRES_INTEGRATION_PROPOSAL.md; NETWORK_ARCHITECTURE.md) and the future Price History feature both
  need for "which files count as history."
- **The history write is what actually locks the day in; syncing the
  working file is a checked, honestly-reported second step (Phase 1 / F9,
  2026-09-30).** After the permanent `history\<date>.fbd` record is
  written and checked, the app also re-saves the currently-open named
  file (if any) so its own `FINALIZED=` marker matches (named files never
  carry `SOURCE_FILE=` - see DATA_FORMATS.md).
  That second save's result is now checked: if it fails (disk full, file
  locked, permissions), the day is still finalized (the permanent record
  is safe), but the user is told plainly that the open file didn't
  re-save and needs a manual Save before closing, rather than being shown
  an unqualified "Finalized" success message while the open file quietly
  fell out of sync. See `AuditFindings_2026-09-30.md` (finding F9).

- **Name matching ignores capitals, spaces and punctuation (Jack's design, v0.13.x).** Supplier / Species names and aliases are compared on letters and digits only, so `S/Mlt`, `s mlt` and `Smlt` are the same spelling. An alias therefore cannot coexist with another alias or name that differs only in those ways: adding `Smlt` when `S/Mlt` exists replaces it (Manage Names says so in the status line); an alias that matches a real name that way is refused. Two aliases for one name must differ in at least one letter or digit. **Reports follow the same rule (v0.17.0):** `lyons` and `Lyons` are one supplier in the Overview, Breakdown, By Species, drill-down, print, emails and CSV, shown under the master-list spelling (else the most common one); the stored entries keep their original spelling.

- **Books can be corrected after the fact, and the first entry asks for one (v0.16.0).** A row's book is only a label (it never changes a total), so moving rows between books, or out of any book, is allowed on an open sheet and is blocked on a finalized day like every other edit. The first new entry on an empty sheet with no current book asks which book it is in; Cancel adds nothing.

## Mixed lots (v0.25.37, Jack 2026-12-07)

- A mixed lot is a species name that is really several species sold at one price ("Mixed", "rock x", "rock gar pike"). It is flagged once, by name, and kept in its own file (`mixedlots.txt`), never in `names.txt`, so it does not appear in the Species suggestions. "Mixed" itself may also be in `names.txt`; the letter x alone is an ordinary alias for it (`20kg x $1` is 20 kg Mixed at $1).
- A flagged name is accepted at entry without a question. A species name that is new to both files asks once: add to the species list, or save as a mixed lot.
- Only Jack decides what is a mixed lot: Manage Names suggests names (last word "x", containing "mix", "&" or the word "and") but never flags by itself.
- Each mixed lot keeps its own row and its own figures on By Species. Total Overview, Breakdown and the books never read the flag (they are checked against the fishermen's manifests). The flag is for the suggestions list and, later, to keep mixed lots out of a real species' prices in Sales History.
- Renaming a mixed lot keeps the flag on the new name; merging into an ordinary species makes it ordinary.
