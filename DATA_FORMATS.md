# Data Formats

There's no database — everything is small, human-readable text files next
to the exe. This documents the in-memory schema and every file format.

## In-memory schema: `Entry`

The single record type the whole app is built around (defined in
`main.cpp`):

| Field      | Type          | Notes                                              |
|------------|---------------|-----------------------------------------------------|
| `supplier` | `std::wstring`| Free text; cannot contain `\|`                      |
| `product`  | `std::wstring`| The species; cannot contain `\|`                    |
| `kgs`      | `double`      | Displayed to 1 decimal place everywhere, and since v0.25.15 must BE a whole number of tenths (a file row with more decimals is rejected). Always the evaluated total, even when Kgs was typed as a sum |
| `kgsExpr`  | `std::wstring`| v0.11.0: the Kgs text as typed when it was a sum such as `24+24+24`; empty for a plain number. Only used to show the sum again when the entry is edited - totals and reports never read it |
| `book`     | `std::wstring`| v0.12.0: optional book label such as `Cash1` / `Book2` (1-30 chars, no `\|`); empty = not in a book. Never affects any total |
| `bookType` | `wchar_t`     | v0.12.0: `D` (Debtor book), `C` (Cash book) or none                                  |
| `price`    | `double`      | Price per kg; displayed to 2 decimal places        |
| `date`     | `std::wstring`| ISO `YYYY-MM-DD`; empty if not set (older files)   |
| `notes`    | `std::wstring`| Optional free text; cannot contain `\|`             |
| `priceFlagged` | `bool`    | Set when the price was flagged as a same-day outlier at commit time and saved anyway (ROADMAP.md item 7); cleared automatically next time the entry is committed with a price that no longer looks unusual |

`Total()` is computed on demand (`kgs * price`), never stored.

`g_entries: std::vector<Entry>` is the single in-memory source of truth
for the current sheet.

## `.fbd` — the main save file format

Plain UTF-8 text. Example (a named file - see the `SOURCE_FILE=` bullet
below for why that line is absent here and only ever appears in
`autosave.fbd`):

```
DEBTOR=16853.15+340
CASH=250.7+1826+2552+286
FINALIZED=2026-08-05
DRAFT_SUPPLIER=Jbrown
DRAFT_SPECIES=Garfish
DRAFT_KGS=13.8
DRAFT_PRICE=17
DRAFT_NOTES=
DRAFT_DATE=2026-08-05
BEGIN
Jbrown|Garfish|13.8000|17.0000|2026-08-05|
Jbrown|Rock Flat|5.5000|12.0000|2026-08-05|Extra fresh
END
```

- `DEBTOR=` / `CASH=` — the raw text typed into those fields on the Data
  Entry tab. Stored as-is (including any `+`/`-`-separated sum
  expression), re-parsed on load. **Phase 1 / F5 (2026-09-30)**: parsing
  is now strict (`ParseSumExprStrict` in `FishBalanceCore.h`) - a leading
  sign is allowed only on the first term, an operator can't immediately
  follow another operator, a trailing operator is rejected, and every
  term must be a plain digits-and-at-most-one-decimal-point number
  (rejects typos like `12x`, `nan`/`inf`, and scientific notation like
  `1e10`). An expression that fails this is treated as unusable rather
  than silently dropping the bad term and computing a total from
  whatever was left - see BUSINESS_RULES.md.
- `SOURCE_FILE=` — added **Phase 1 / F1 (2026-09-30, narrowed on later
  review)**. The full path of whichever named file was open when this
  save was written (blank if no named file was open - an unsaved sheet).
  **Written into `autosave.fbd` only** - never into a named file's own
  save, a `history\` record, or a `backups\` snapshot, since none of
  those are ever read back for this marker (only `autosave.fbd`'s own
  copy is consulted, and only at startup). The first version of this fix
  wrote it into every `.fbd` save; that was narrowed once it was pointed
  out that an absolute path (including the Windows username in it) was
  then being embedded, for no functional benefit, into every file that
  routinely leaves the original machine - emailed to an accountant,
  backed up to cloud storage, copied to another computer. Used only at
  startup: before silently re-associating a recovered `autosave.fbd`
  with `settings.txt`'s `LASTFILE`, the app checks that this line
  actually agrees with `LASTFILE` - see `settings.txt`'s section below
  for why. Not present in any file written before this version, or in
  any named/history/backup file ever; absence is treated as "unknown
  identity", not as "no named file", and handled accordingly.
- `FINALIZED=` — added v0.9.40 (Finalize Day, ROADMAP.md item 3). Present
  only once a day has been locked in via the Finalize Day button; holds
  the ISO date it was finalized as. Absent on an ordinary, still-editable
  working file. Validated as a real ISO date on load exactly like
  `DRAFT_DATE=` — an invalid/hand-edited value is silently dropped rather
  than treated as a valid lock. Loading a file with this line disables the
  entry form, Add/Edit/Delete/Duplicate, and Debtor/Cash (see
  BUSINESS_RULES.md) until Un-finalize Day clears it again.
- `DRAFT_SUPPLIER=` / `DRAFT_SPECIES=` / `DRAFT_KGS=` / `DRAFT_PRICE=` /
  `DRAFT_NOTES=` / `DRAFT_DATE=` — whatever's currently typed into the
  "Add Entry" form (Supplier/Species/Kgs/Price/Notes/Date), *before*
  clicking Add Entry. Written on every save (autosave included) so an
  in-progress row survives a crash or power loss, not just a graceful
  close — added in v0.9.14. All optional; a file with none of these
  lines (any file saved before v0.9.14, or a save with a genuinely empty
  form) loads with an empty draft, restoring nothing into the form.
  `DRAFT_DATE=` is validated as a real ISO date on load — an invalid
  value is silently dropped rather than passed through.
- `BEGIN` / `END` — bracket the entry rows. **Phase 1 / F3+F4 (2026-09-30,
  extended twice on later review)**: loading is now strict about document
  structure - a second `BEGIN`, a duplicate or unmatched `END`, or a
  duplicate `DEBTOR=`/`CASH=` line all reject the whole document rather
  than letting the last one seen silently win. **A legitimate `.fbd`
  document now ALWAYS has exactly one `BEGIN` and one matching `END`,
  with no exception** (v0.9.50) - a `DEBTOR=`/`CASH=`-only document with
  neither marker present, which older versions of this app accepted, is
  now rejected. This isn't a historical-compatibility break: every save
  path (`BuildFbdText()` in `FishBalanceCore.h`, v0.10.12; formerly inline in `BuildFbdSaveContent()`) has always written both markers
  unconditionally, even for a completely blank sheet, so no file this
  app itself ever produced is affected. The only supported empty sheet is
  `DEBTOR=` / `CASH=` / `BEGIN` / `END`. A non-empty line that isn't a
  recognized `KEY=` marker, isn't `BEGIN`/`END`, and sits outside the data
  section (before the first `BEGIN`, after `END`, or in a file with no
  `BEGIN` at all) also rejects the whole document - "entry before
  `BEGIN`", "entry after `END`", and other unrecognized stray content
  used to simply be ignored until v0.9.49 closed that gap; a genuinely
  blank line in that position is still harmless.
- Each entry row is pipe-delimited:
  `Supplier|Species|Kgs|Price|Date|Notes|Flagged` and, **only when Kgs was typed as a sum** (v0.11.0), an 8th field `|KgsExpr` (a sum, and from v0.12.4 also a product such as `8*30`)
  (e.g. `A|Mussels|72.0000|4.4000|2026-10-15||0|24+24+24`). Plain-number rows stay 7 fields, so a file with no sums is
  still readable by older builds; an older build rejects a row that has the 8th field.
  **v0.12.0 books:** a row in a book has 10 fields: `...|Flagged|KgsExpr|Book|D` (the KgsExpr field is empty when Kgs was a plain number,
  e.g. `A|Mussels|72.0000|4.4000|2026-10-15||0||Book1|D`). Rows not in a book are unchanged (7 or 8 fields). 9 fields is still rejected.
  A book name that is not usable (empty, over 30 characters, contains `|`) is dropped on load and the row stays unassigned - the file still loads.
  **v0.25.16 line type:** a row that has been classified for Sales History carries an **11th field** with one letter: `S` sale, `F` handling fee, `D` distributed ($0). It is always preceded by the 8th-10th fields (empty when there is no sum or book), e.g. `Inlet Co|Mussels|40.0000|0.8000|2026-12-01||0||||F`. A row that is not classified keeps its old 7, 8 or 10 fields, so files that were never classified are byte-for-byte as before. An unknown letter is ignored (the row stays unclassified) rather than refusing the file. 9 or 12 fields is still rejected. **Older builds (v0.25.15 and before) reject a row with 11 fields**, so a file saved by v0.25.16 with any classified row will not open in them. The line type never changes a total.
  `DEBTOR=` / `CASH=` values may contain `;` between books (v0.12.2); it is treated as `+` in the total. Parentheses around each book's amount are accepted too (v0.12.3).
  The header may also contain `DRAFT_BOOK=<name>|<D or C>` (the book new entries go into); a malformed one is ignored.
  - Kgs/Price are written with 4 decimal places of precision internally
    (display rounding to 1dp/2dp happens only when rendering, never on
    the stored value).
  - `Flagged` is `1` if `priceFlagged` is true, `0` otherwise - added
    v0.9.19 (ROADMAP.md item 7).
  - `KgsExpr` is trusted only if it parses as a sum (same rules as Debtor/Cash), is at most 200 characters, and still adds up
    to the stored Kgs (within 0.0005). Otherwise it is silently dropped and the entry keeps its numeric Kgs - a bad expression
    is never a reason to refuse a file.
  - **Backward compatibility**: rows with only 4 fields (no Date/Notes/
    Flagged) are accepted — this is the pre-v0.9.0 format. Rows with 6
    fields (Date/Notes but no Flagged) are accepted — this is the
    pre-v0.9.19 format. Both default the missing field(s) to empty/false.
  - **Phase 1 / F2 (2026-09-30)**: a row that doesn't parse into exactly
    4, 6, 7, or 8 fields, has an invalid/negative Kgs or Price, or has an
    empty Supplier or Species, now rejects the **whole document** -
    loading is transactional, not partial. Before this change such a row
    was silently skipped (with a warning showing a count) while every
    other row still loaded; that meant a single corrupted line could
    cause a sheet to quietly load with data missing. See
    BUSINESS_RULES.md and `AuditFindings_2026-09-30.md` (F3/F2).

`autosave.fbd` (in the data folder, `C:\BalancingAct\data`) uses this same format and is
continuously overwritten on every data change. Named files created via
File > Save As use the identical format with a user-chosen filename.

## `history\` — Finalize Day snapshots

Added v0.9.40 (ROADMAP.md item 3). A folder in the data folder (`C:\BalancingAct\data`; beside the exe before v0.14.0), created on
first use, holding one permanent `.fbd` file per finalized business day,
named by that day's ISO date: `history\2026-09-20.fbd`. Same `.fbd` format
as above (including the `FINALIZED=` line), written once at the moment of
finalizing and not touched again unless the day is re-finalized (with a
confirm-overwrite prompt). Separate from the rolling, throttled/pruned
`backups\` folder (ROADMAP.md item 4) that already exists in the same data folder
for crash/mistake recovery — `history\` files are deliberate, permanent
records of a locked-in day, never pruned. **Phase 1 / F9 (2026-09-30)**:
this permanent history write is the one that actually locks the day in,
and it's checked; a separate, second save that keeps the *named* working
file's own `FINALIZED=` marker in sync with it (named files never carry
`SOURCE_FILE=` - see that bullet above) can fail independently (disk
full, file locked, permissions) without undoing the finalize - see
BUSINESS_RULES.md for how that's now reported.

## `settings.txt` — window/session state

Plain UTF-8, `KEY=value` per line:

```
X=120
Y=80
W=1400
H=900
MAX=0
LASTFILE=C:\Users\jack\Documents\august-week1.fbd
DIRTY=0
EMAILMODE=mailto
```

- `X`/`Y`/`W`/`H` — window position and size (physical pixels).
- `MAX` — `1` if the window was maximized, `0` otherwise.
- `autosave.lock` (v0.18.0, same folder) - empty file held open exclusively by the app that owns autosave.fbd; deleted when it exits.
- `GMAILACCOUNT` — (v0.21.0) optional Google account address used as the sign-in hint and for the "open Gmail Drafts" link. Written back only when set.
- `EMAILMODE` — (v0.20.0) how Email All Suppliers opens drafts: `mailto` (default; also used when missing or unknown), `eml` (Outlook draft with an HTML table), `gmail` (v0.21.0: drafts created in Gmail via the API). Set from Tools > Settings > Email in either app (both read and write it).
- `EMAILSUBJECT`, `EMAILINTRO`, `EMAILSIGNOFF` - (v0.22.0) email wording; written only when customised. Subject may contain `{supplier}` and `{date}`. Single line, max 150 chars; missing/blank = standard wording. (v0.24.0) `EMAILSIGNATURE` - optional multi-line signature (up to 8 lines) printed under the sign-off; stored on one line with `\n` for a line break and `\\` for a backslash; blank/missing = none.
- `BACKUPMINUTES` (1-60, default 3), `BACKUPKEEP` (10-500, default 50) - (v0.22.0) backup throttle and number of snapshots kept.
- `OUTLIERSENS` - (v0.22.0) price-flag sensitivity: 0 relaxed, 1 normal (default), 2 strict.
- `DATESTYLE` - (v0.23.0) date format in emails: 0 long "18 November 2026" (default), 1 "18 Nov 2026", 2 "18/11/2026".
- `LISTDATESTYLE` - (v0.25.21) date format in the entries list, same codes; default 2 "18/11/2026". Missing = default. Older versions ignore it.
- `TEXTSIZE` - (v0.23.0) list text size in percent: 100 (default), 125, 150. Read at start-up.
- `STARTUPMODE` - (v0.25.0) what the WinUI app does with the sheet recovered at start-up: 0 carry on, 1 (default) carry on but ask first if the newest entry date is before today, 2 start blank (old sheet copied to `backups\backup_..._previous-sheet.fbd` first). Win32 ignores it.
- `PRINTER` - (v0.23.0) printer name the Print dialog/preview start from; absent = the Windows default printer.
- `PRINTORIENT` (0 printer default, 1 portrait, 2 landscape), `PRINTPAPER` (0 printer default, 1 A4, 2 A3) - (v0.23.0).
- `HOLDERSUPPLIERS` (v0.25.16): suppliers whose priced entries are reviewed at Finalize for handling fees, separated by `;` (e.g. `Inlet Co`). A missing key means none (the built-in default has been empty since v0.27.7; before that it was one particular supplier name); the key is always written on a Settings save, empty meaning none. Type the holder supplier into Settings > Suppliers to review at Finalise on each PC.
- `CENTRALDIR` (v0.25.45): the central folder on the Linux Dell, for example `\\<LAN ADDRESS>\fbm`; blank or missing = no central copy. Finalize copies the finalized day to `<CENTRALDIR>\history\<date>.fbd`.
- `central_sent.txt` (v0.25.45, in the data folder, not a setting): one `YYYY-MM-DD|fingerprint` line per day this PC has copied to the central folder (a 16 digit hex FNV-1a 64 bit fingerprint of the file). A different record for the same day is only ever replaced when the central file matches this fingerprint.
- `shared_sync.txt` (v0.25.49, in the data folder, not a setting): one `names.txt|fingerprint` and one `mixedlots.txt|fingerprint` line (16 digit hex FNV-1a 64 bit): the fingerprint of the shared file under `<CENTRALDIR>\shared\` as this PC last saw it. It decides whether the other PC, this PC, or both changed a list since the last sync.
- `WUIX`, `WUIY`, `WUIW`, `WUIH` (the WinUI window's normal, un-maximised rectangle in screen pixels) and `WUIMAX` (1 if it was maximised) - written by the WinUI edition on close (v0.23.2). The Win32 app has its own position keys and ignores these. Missing, or a position no longer on any screen: WinUI starts maximised.
- `DIRTY` — (v0.17.3) `1` if the app was closed with unsaved changes, `0` otherwise. Written on a clean exit only. At startup `1` makes the recovered sheet count as unsaved, so File > New / Open ask before discarding it.
- `LASTFILE` — path of the last-open named file. Only ever written on a
  clean exit (`SaveSettings`, called from `WM_DESTROY`), so after a crash
  or a forced close it still holds whatever it was at the *previous*
  clean exit, while `autosave.fbd` has gone on being rewritten by every
  edit since. **Phase 1 / F1 (2026-09-30)**: because of that gap, this
  value is no longer trusted on its own at startup - the recovered
  `autosave.fbd`'s own `SOURCE_FILE=` line must agree with it before the
  app re-associates the recovered content with this file. When they
  disagree (or the autosave predates `SOURCE_FILE=` entirely), the
  recovered content is still loaded but treated as unsaved - the title
  bar shows "(unsaved)" and a message explains that Save As is needed to
  keep it, rather than the app silently linking mismatched recovered
  content to this path and risking an overwrite on the next save.

## `recent.txt` — Recent Files list

Plain UTF-8, one file path per line, most-recent-first, capped at 8
entries (`kMaxRecentFiles`).

## `names.txt` — master Supplier / Species lists (v0.13.0)

Plain UTF-8, one record per line, `|` separated (names can never contain `|`). Lives in `C:\BalancingAct\data\` (v0.13.1; same folder as `emails.txt`), written atomically; created the first time it is
needed, from the names on the open sheet. A line this app could not have written is skipped, not fatal. Tags:

```
S|Port Fish Co.|2026-11-06|a@b.com supplier, date added (may be empty), email (optional 4th field, v0.15.0)
P|Barramundi|2026-11-06           species, date added
AS|Port Fish|Port Fish Co.        alias: this old supplier spelling means that supplier
AP|Barra|Barramundi               alias for a species
```

An alias whose target is not in the list is dropped on load. Aliases are created by merge/rename in Manage Names and removed if that spelling is
added to the list again on purpose. Since v0.15.0 a supplier's email address is the optional 4th field of its `S` line (an empty date is written `S|name||email`; a bad address is dropped but the name still loads). **Since v0.27.0 the 4th field holds up to 5 addresses**, written separated by `; ` (commas, semicolons or spaces are accepted when typed), at most 400 characters, and it may start with `!` meaning "don't email this supplier" (a bare `!` = flagged, no address saved). The loader tidies the list, drops an invalid list but keeps the `!`; older files with one address load unchanged, but an older build treats a list or a `!` as an invalid address, drops it, and would lose it on its next save - so every PC must run v0.27.0 or later before sharing a `names.txt` that uses them. An older `emails.txt` is read ONCE on first run, its addresses are merged in (an address already in `names.txt` wins), and the file is renamed `emails.txt.migrated`.

## `mixedlots.txt` - mixed lot species names (v0.25.37)

Plain UTF-8, one record per line, `|` separated, in the same data folder as `names.txt`. Written atomically; created the first time a mixed lot is saved.

```
M|rock x|2026-12-07    mixed lot name, date flagged (may be empty)
```

Names here are kept OUT of `names.txt` (so they never fill the Species suggestions); the only exception is "Mixed", which may be in both. Names are matched by the same letters-and-digits key as names.txt. A line this app could not have written is skipped. The file is private and stays out of Git, like `names.txt`.

## Where the small text files live (v0.13.2)

`emails.txt`, `names.txt`, `mixedlots.txt`, `settings.txt`, `recent.txt`, `shared_sync.txt`, `central_sent.txt`, `autosave.fbd`, `backups\` and `history\` are all in `C:\BalancingAct\data\` (created on first use; falls back to the exe folder if it cannot
be created). Since v0.14.0 autosave/backups/history are there too: on the first run any that still sit beside the exe are MOVED across (never overwriting a file already there).

## `emails.txt` — supplier email addresses (RETIRED in v0.15.0: now in names.txt; format kept for the one-time migration)

Plain UTF-8, pipe-delimited, one supplier per line:

```
Jbrown|jbrown@example.com
Wgreen|wgreen.fish@example.com
```

Managed via Tools > Manage Supplier / Species Names (select a single
supplier to see/edit its email). A supplier with no line in this file has
no saved address — "Email All Suppliers" still creates a draft for them,
just with a blank "To" field.

**Phase 1 / F4 completeness follow-up (v0.9.50)**: a line whose Supplier
name or email address exceeds `kMaxSupplierSpeciesLength` (255 characters
— the same bound applied to the Supplier field everywhere else) is
skipped on load, the same way a line with no `|` or an empty field already
was — `emails.txt` has never had `.fbd`'s whole-file-reject semantics, so
one bad line is dropped rather than failing the entire load. The Manage
Names dialog's own Supplier-name and email-address fields
(`g_hManageTarget`/`g_hManageEmailEdit`) now also enforce this limit via
`EM_LIMITTEXT`, so the UI can't produce a value this load-time guard would
then have to drop.

**Phase 2 / F13 completeness follow-up (2026-10-02)**: a loaded address is
now also validated with `LooksLikeEmail` (see "Email address validation
and mailto construction" below) - previously only the length bound above
was applied at load time, so a hand-edited or otherwise-tampered
`emails.txt` could carry an address the UI would never have accepted at
entry time. A line whose email fails that check is skipped, the same way
a too-long line already was.

## Email address validation and mailto construction (Phase 2 / F13, 2026-10-02)

**Several addresses (v0.27.0).** The stored email field is a list (see `names.txt`). `ParseEmailField` splits it on commas, semicolons and
whitespace, validates EACH piece with `LooksLikeEmail`, rejects more than 5, and ignores a leading `!`; the helpers `FormatEmailField`,
`JoinEmailAddresses`, `HasEmailAddress`, `DontEmailSupplier` and `EmailColumnText` live beside it. `BuildMailtoUri` puts the first address
in the path and the rest in `cc=`; `BuildSupplierEml` writes a `To:` header and an optional `Cc:` header. Each address is encoded separately,
so no address can inject another recipient or header. Everything below describes the single-address rules that apply to every piece.

`LooksLikeEmail` (`FishBalanceCore.h`) accepts exactly one shape - a
single mailbox `local-part@domain` - and is applied both when an address
is entered (Manage Names) and when `emails.txt` is loaded (see above), so
neither path can produce something the other would have rejected. It is
deliberately **not** a full RFC 5321/5322 validator (quoted local parts,
comments, IP-literal domains are all rejected rather than partially
supported). Rejected outright, anywhere in the string: whitespace, CR,
LF, NUL, any other C0 control character, and the characters `? & # % , ;
" ' < > \ / ( ) [ ] :` - these are exactly the characters that could let
a stored value escape its place in a `mailto:` URI or inject extra
recipients/headers if concatenated into one. Also rejected: more than one
`@`; a local part or domain starting/ending with `.` or containing `..`;
a domain with no `.`.

`BuildMailtoUri` (`FishBalanceCore.h`) builds the actual `mailto:` URI
used by `EmailSupplier` (`main.cpp`). The recipient's local part and
domain are percent-encoded independently via `UrlEncodeForMailto` (the
`@` separating them is left literal, per RFC 6068), and the subject/body
are each percent-encoded independently too - so content in any one of
the three can never inject another `&subject=`, `&cc=`/`&bcc=`, or extra
recipient into the final URI. An empty address is a deliberately
supported case (produces a recipient-less `mailto:?subject=...&body=...`
URI, for a supplier with no address on file); a non-empty address that
fails `LooksLikeEmail` is refused outright (`MailtoBuildResult.ok ==
false`, with a user-facing error) rather than attempting to encode
around whatever made it invalid.

## Excel and CSV export (`File > Export to Excel...`)

**Excel workbook (.xlsx, v0.26.4; the first choice in the Save dialog).** One sheet per report: Entries, Overview by Supplier, By Species,
Breakdown. Written by `src/core/XlsxWriter.h` (a stored zip plus hand-written OOXML) and laid out by `src/core/ReportSheets.h`. Kgs, price
and total cells are real numbers; text cells are inline strings and NEVER formulas, so a note starting with `=` shows as text. The header row
is bold and frozen; supplier total rows in the Breakdown are bold with a blue-grey shading; sheet names are sanitised. Not a persistence
format (nothing reads it back). A file name with no extension saves as .xlsx; a name ending `.csv` (or the CSV file type) writes the CSV below.

**CSV (the older single-file export).** Not a persistence format (nothing reads it back in) — a one-way export for
opening in Excel. UTF-8 with a BOM (so Excel reads accented characters
correctly), one file containing four sections back to back: Entries,
Overview by Supplier, By Species, and Breakdown. Money is written as a
plain number (no `$`) so Excel can sum it directly; see BUSINESS_RULES.md.

**Sanitization policy (Phase 2 / F12, 2026-10-02)**, applied by `CsvField`
(`FishBalanceCore.h`) to every field, consistently, since every column in
every section goes through the same `csvRow`/`CsvField` chokepoint:

1. **Control characters.** NUL and CR are stripped unconditionally; every
   other C0 control character except TAB and LF is stripped too - none of
   these have a legitimate display meaning in a spreadsheet cell, and an
   unstripped CR in particular is how a field could masquerade as extra
   CSV records to a parser that splits raw lines on CR/LF instead of
   respecting RFC4180 quoting. LF is preserved (it's how a genuine
   multi-line Notes entry is represented) and still forces the field to
   be quoted, as before.
2. **Formula-injection guard.** If the field's first character that is
   NOT a plain space or tab is `=`, `+`, `-`, or `@` - the four characters
   Excel/LibreOffice/Google Sheets treat as a formula start - the field
   gets a single leading tab character, which makes the cell's literal
   first character something other than a formula trigger. Previously
   only the field's very first character was checked, so a leading space
   (`" =1+1"`) bypassed the guard entirely; fixed in this phase. Only
   those four characters are covered - a different spreadsheet
   application with a wider or different formula-trigger set is not.
3. **RFC4180 quoting/escaping** (comma, double-quote, embedded LF),
   applied last, unchanged from before this phase.

Sanitization never alters valid business text beyond the above - normal
Supplier/Species/Notes text with no control characters or leading
formula-trigger character passes through byte-for-byte.

## File reading limits (Phase 1 / F4, 2026-09-30, completed v0.9.50)

Every whole-file read in the app (`.fbd` files, `settings.txt`,
`recent.txt`, `emails.txt`) goes through one shared, bounded, checked
reader (`ReadAllBytes` in `main.cpp`): it rejects a file larger than
100MB outright, and checks every `fseek`/`fread` call's result instead of
assuming success. Decoding those bytes as UTF-8 (`Utf8ToW`) also now
rejects a file that isn't valid UTF-8, rather than silently substituting
replacement characters for invalid bytes. Either failure is treated the
same as a missing file by every caller.

`ReadAllBytes` returns a specific `ReadBytesError` (`main.cpp`) rather
than a bare success/fail bool - file not found, could not open (locked/
access denied), seek failure, size-query failure, too large, allocation
failure, short read, or a generic read/I/O failure are all distinguished.
`LoadFromFile()` combines this with `.fbd` content-level diagnostics (see
`FbdErrorCode` just below) into one specific, human-readable reason shown
to the user at every one of its four call sites: File > Open, Recent
Files, Restore from Backup, and startup autosave recovery. A `.fbd` load
failure never touches live document state, the source file, or the
autosave - the same transactional guarantee this format has always had
for content-level rejections.

A `std::bad_alloc`/`std::length_error` at the byte-buffer allocation,
UTF-8 decoding, line-splitting, or parsing/entry-vector-growth stage is
caught deliberately (never a broad `catch (...)`) and reported as a plain
"not enough memory" message instead of crashing or continuing with a
partial document - see `SecurityHardeningRegister.md` item 16 for exactly
which boundaries this covers and how it was verified.

## Bounded record/line/field validation (Phase 1 / F4, v0.9.50)

Generous, documented limits - far above any realistic business usage -
exist purely to stop a pathological or corrupted file from causing an
unbounded allocation or a multi-million-row report/print/CSV pass. All
are defined in `FishBalanceCore.h` and enforced identically on loaded
`.fbd` content and on interactive entry (the matching Win32 control gets
an `EM_LIMITTEXT`/`CB_LIMITTEXT` call in `main.cpp`, so a value the UI
would reject can never be smuggled in via a hand-edited file, and vice
versa):

| Field | Limit |
|---|---|
| Whole file size | 100 MiB (`kMaxReadableFileBytes`, unchanged from F4's original fix) |
| Entry records | 100,000 (`kMaxEntryRecords`) |
| Decoded line length | 65,536 characters (`kMaxLineLength`) |
| Supplier / Species (rows and drafts) | 255 characters each (`kMaxSupplierSpeciesLength`) |
| Notes (rows and drafts) | 4,096 characters (`kMaxNotesLength`) |
| `DEBTOR=` / `CASH=` expression | 4,096 characters each (`kMaxDebtorCashExprLength`) |
| Draft Kgs / Price text | 256 characters each (`kMaxDraftKgsPriceTextLength`) |
| `SOURCE_FILE=` | 32,767 characters (`kMaxSourceFileLength`) |
| Weight (Kgs) per entry | 10,000 kg (`kMaxWeightKg`, Phase 2 / F15, 2026-10-02) |
| Price per entry | $250/kg (`kMaxPriceDollars`, Phase 2 / F15, 2026-10-02) |

Over-limit input is rejected with a specific `FieldTooLong`/`LineTooLong`/
`RecordLimitExceeded`/`InvalidNumericField` diagnostic (see `FbdErrorCode`
below) - it is never silently truncated or clamped. The Supplier-name
field is also bounded in `emails.txt` (see that section below), the one
companion file that shares a field type with `.fbd` content. The last two
rows (Phase 2) were confirmed directly with Jack rather than invented -
see BUSINESS_RULES.md's "Entry limits and validation" section for the
exact reasoning and figures.

## Print / Print Preview resource bounds (Phase 2 / F10-F11, 2026-10-02)

The Breakdown report's rendering (`RenderReportPages` in `main.cpp`) is
bounded the same way as file loading above - generous, documented limits
that exist to catch pathological input, not to constrain normal use:

| Bound | Limit |
|---|---|
| Page count | 200 pages (`kReportMaxPages`) |
| Page width/height | 100 - 20,000 px (`kReportMinPagePx` / `kReportMaxPagePx`) |
| DPI (horizontal/vertical) | 36 - 2,400 (`kReportMinDpi` / `kReportMaxDpi`) |
| Single rendered page | 64 MiB (`kReportMaxSinglePageBytes`) |
| Print Preview's total in-memory page budget | 512 MiB (`kReportMaxPreviewTotalBytes`) |

Real printing (`PrintBreakdownReport`) renders and prints one page at a
time - at most one full-resolution page bitmap exists in memory for the
whole job, regardless of page count, so only the flat page-count cap
applies to it. Print Preview still renders every page up front (so Next/
Previous can page through instantly), but only at a bounded,
screen-appropriate resolution (capped well below real printer DPI) and
within the total preview memory budget above - the effective page-count
cap for Preview is derived from the REAL per-page byte size at the
resolution actually being rendered, not a worst-case assumption, so an
ordinary report is never wrongly refused. Hitting either cap truncates
cleanly (remaining content is dropped, not drawn past the page) and shows
the user a warning rather than failing silently.

## Structured parse diagnostics (`FbdErrorCode`, v0.9.50)

`ParseFbdContent()`'s result (`FbdLoadResult` in `FishBalanceCore.h`) now
carries a specific `FbdErrorCode`, a 1-based `errorLine` (0 when not
applicable), and a short `errorMessage` whenever `ok` is false, instead of
just a bare `false`. Distinguishes: not a recognized Fish Balance file,
missing `BEGIN`, missing `END`, a duplicate/misordered marker, duplicate
singleton metadata (`DEBTOR=`/`CASH=` seen twice), unexpected content
outside the data section, a line or field over its length limit, the
entry-record limit exceeded, a malformed entry row (wrong field count), an
invalid numeric field, and an empty required field. The message never
echoes a full field's content verbatim, so a long or unusual Supplier/
Notes/Debtor value can't end up rendered straight into a dialog box.

## Portable mode (v0.18.5)
A zero-byte `portable.txt` beside the exe switches the data folder to `<exe folder>\data` (created on start). Same file set as `C:\BalancingAct\data`. Without the marker nothing changes.
