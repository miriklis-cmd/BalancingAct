# Stage 5 plan - connecting the apps to the database (written 2026-12-18, v0.28.6)

**Status: a plan for Jack to approve. Nothing in this file has been built, installed or changed.** Each step below needs its own "go".
Background and the reasons behind the design are in POSTGRES_INTEGRATION_PROPOSAL.md (sections 4, 5, 6, 7); this file is the practical plan.

## Where we are

- The Linux Dell has `fbm_test` (with your three real days loaded and cross-checked) and an empty `fbm_live`.
- PostgreSQL there listens on the Linux Dell itself only, so a PC can reach it only through an SSH tunnel.
- The Win32 app is 32-bit, the WinUI app is 64-bit. Neither app talks to the database yet. Finalise and everything else work without it and must keep doing so.

## What the apps will and will not do

- The apps **read** the database (the Price Guide tab, later). Everything else works exactly as today, with or without the database.
- If the database, the tunnel or the library is missing, the app starts normally; only the Price Guide says "not available" (with the reason in plain words). Finalise never waits for the database and never fails because of it.
- Nothing about the database is stored in the repo. The connection details (which database, which user, the password) live in a private file on each PC, next to `settings.txt`, and are covered by the same "never commit" rule.

## Decisions (all agreed by Jack 2026-12-18)

**Route A confirmed ("do A", 2026-12-18 evening): the apps read the database through the tunnel.** Routes B (a rows file prepared by the Dell) and C (the apps read the day files directly) were weighed and not chosen; they remain possible later. Reason given: the database then holds the data, so a move to SQL-only is possible later (the tables hold every entry line; balances, names, notes and settings would need further tables).

**Facts from Jack (2026-12-18):** the apps are used both at home and at work; the Linux Dell is at work, so from home the database is reached over Tailscale. PostgreSQL on the Linux Dell will later also serve BinTracker (not yet), and the other AI assistant used on that project needs to be told what has been set up. Consequence: a direct connection (opening PostgreSQL to the network) would have to cover Tailscale as well and would expose a database that other software will share, so the tunnel stays. Step 5d must prove the tunnel works from a home PC over Tailscale (the firewall rules were only inspected for the work network).
**Home test, 2026-12-18 evening (Jack, on the Lenovo at home, over Tailscale):** the Linux Dell was listed as online; an SSH login over Tailscale worked, so the firewall already admits SSH that way; a local-forward tunnel to the database port opened and the local port answered. (A listening local port proves the tunnel was set up, not that PostgreSQL answered; that is proved by the connection button in step 5c.)
**Step 5g** is a folder watcher (systemd path unit on the history folder, waiting about 20-30 seconds after the last change) plus a slow safety-net check (at start-up and about hourly); the loader skips anything already stored, so extra runs change nothing.


| # | Decision | My recommendation | Why |
|---|---|---|---|
| D1 | **Who loads days into the database** | **AGREED, with a timer:** the Linux Dell loads days itself on a timer, so nobody has to remember. The PCs only read. (Step 5g.) | The apps then never hold a password that can write. No ingest code is added to the apps. It already works. The cost: a day appears in the Price Guide when the Dell next runs, not the instant you finalise. |
| D2 | **A read-only login for the PCs** | **AGREED:** no PC can change the database. Yes: create `fbm_read_test` and `fbm_read_live` (SELECT only, on the two history tables). | The PCs then hold a password that can only look. Needs a small second migration and a few commands on the Linux Dell, like Stage 2. |
| D3 | **The database library** | **AGREED.** The app loads `libpq.dll` at run time from its own folder (no build change, no new dependency in the repo, the app still builds and runs without it). 64-bit DLL set for WinUI first; the 32-bit set for the Win32 app afterwards. | Keeps `/W4 /WX` builds and `run_tests.bat` exactly as they are. A missing DLL just means "Price Guide not available". |
| D4 | **How the PC reaches the database: the tunnel (AGREED)** | A locked-down Linux account on the Dell used only for tunnelling, one key per PC, able to forward to the database port and do nothing else. For your own development tests, keep using the existing pgAdmin tunnel. | Your own admin key must not be what an app uses. Adds one Linux account and one file of public keys; nothing else on the Dell changes. |
| D5 | **Where the PC keeps the password** | Encrypted with Windows' own per-user protection (AGREED). Location AGREED: `%LOCALAPPDATA%\BalancingAct\` (per Windows user, outside `C:\BalancingAct\data`, so it is not deleted or swept up with the trading data), not `settings.txt`. | Not readable by other Windows users or by a copy of the file on another PC. |

## Steps (each is separate, each verified, each can be stopped)

| Step | What | Who runs it | Proof it worked | Changes anywhere? |
|---|---|---|---|---|
| **5a** | Migration `0002` and a script that creates `fbm_read_test` / `fbm_read_live` and checks them | I write; you run on the Linux Dell, test first | verify output shows SELECT yes, everything else no, and can connect only to its own database | Linux Dell database only (new users) |
| **5b** | Library loader (`src/data/PgClient.*`) that finds `libpq.dll` beside the exe and fails politely if absent; unit tests using a stand-in library, no database needed | I write and test here | unit tests pass; app behaviour unchanged | Repo only; not yet used by any screen |
| **5c** | A "Test database connection" button in Settings (WinUI first): shows server version, the environment marker and how many days are stored | I write; you try it on the Lenovo through the existing pgAdmin tunnel, as the read-only test user | the button shows `fbm_test`, `test`, 3 days | An exe and the DLL files on the Lenovo; the private connection file |
| **5d** | The locked-down tunnel account and one key for the Lenovo, with the F1-F10 tests from proposal 4.3 (including that it can do nothing except forward) | I write the commands; you run them on the Linux Dell and the Lenovo | all ten tests give the expected result | One Linux account and its key file on the Dell |
| **5e** | The app starts and stops the tunnel itself for each refresh (and kills it if the app crashes) | I write; you test on the Lenovo | the button works with no pgAdmin tunnel running; nothing left running afterwards | App only |
| **5g** | The timer on the Linux Dell: loads new and changed days automatically (runs as the share's account, which holds the one write password in a file only it can read; logs every run; the Price Guide will show "last updated"). Own plan and approval before it is written. Can be done early, since it needs no PC change. | I write; you install on the Linux Dell, test first | a day finalised after the timer is installed appears in `fbm_test` without you doing anything | A timer and a protected password file on the Dell |
| **5h** | A "Load now" button: the app drops an empty request file into the shared folder; the watcher (5g) sees it and loads at once. Where the share is reachable. The button can show "last loaded" from the database. | I write after 5g | pressing it loads a changed test day within seconds | App only |
| **5f** | The same for the Win32 app (needs the 32-bit library) | later, after WinUI is proven | the same button works in the Win32 app | Win32 exe, 32-bit DLL files |

Then Stage 8 (the Price Guide tab itself) and the first load of `fbm_live`, each with its own plan and "go".

## About the Win32 app (you said you want it to read the database too)

Yes, step 5f. The official PostgreSQL download is 64-bit only, so the 32-bit library has to be built from the PostgreSQL source
(the usual tool for this is `vcpkg`, which Visual Studio can install). The other way is to build the Win32 app as 64-bit; I
would not do that without being able to compile it myself, because the `/W4 /WX` build may flag size-conversion warnings I
can't see from here. Whichever route, nothing in steps 5a to 5e depends on it.

## Where the DLL files come from (to settle at step 5c, nothing downloaded yet)

For the 64-bit library the choice is the PostgreSQL project's own Windows binaries (the zip from EnterpriseDB linked from
postgresql.org), taking `libpq.dll` and the DLLs it needs. I checked the alternative of lifting DLLs out of Python packages:
the 64-bit package has renamed DLLs and no way to know its libpq version, and the 32-bit package has no separate DLL at all, so I
am not proposing that. Whatever DLLs we use are ours to keep patched (libpq had a security fix in PostgreSQL 18.1), so the
version and where it came from get written in ARCHITECTURE.md when chosen.

## Safety rules for all of this

- No password, key, address or machine name goes into the repo, a doc or a zip. Placeholders only.
- No step changes `pg_hba.conf`, `listen_addresses`, the firewall or Tailscale on the Linux Dell.
- No step touches `fbm_live` until you say so.
- If anything fails, the answer is "database not available", never a failed Finalise.

## What I need from you now

D4 and D5 (location) are the open questions. Say "go" for step 5a (the read-only users) when you want it written.

## What the Price Guide (Stage 8) is meant to answer (Jack, 2026-12-18; all money figures are GROSS sales, clearly labelled)

- When did we last sell species X? When did we last have supplier X? What did they send us?
- Price guide for species X (all suppliers, or one supplier) over: last month, last 5 years, last financial year (1 July - 30 June), last calendar year.
- Kilos sold for any period (by species, supplier, week, month); year-on-year comparison (works only once a full year of data exists; no Excel import).
- Total dollars sold for species X this year; total dollars for supplier X.
- Projection of next month's prices from this month so far (or from the same time last year, when that exists): shown as an estimate with its method and the number of days it rests on, and refused when there are too few days.
- Ideas offered: best price by supplier for a species; "is this price normal" at Finalise; busiest days; top species and suppliers and their share; suppliers who have gone quiet; new suppliers; delivery frequency; fees and distributed product per supplier.
- Rules that apply: price 0 (distributed) and fees are never in price figures; mixed lots never count toward a single species' price but do count in a supplier's dollars and kilos (BUSINESS_RULES.md).
