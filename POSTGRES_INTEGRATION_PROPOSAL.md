# PostgreSQL integration proposal - Fish Balance Manager (BalancingAct)

**Revision 3d, 2026-12-01** (narrow additions for the Sales History requirements, section 13, after the reviewer's reply to
the supplementary note; revision 3c was targeted corrections after the review of revision 3b and Jack's confirmation of the
Finalize business rule; revisions 1, 2, 3, 3a, 3b and 3c were the same day). **The frozen architecture is unchanged.** **Design documentation only. No implementation, server change or inventory is authorised by this file.**

- Nothing has been created, installed, connected to, run or changed: no database, role, schema, Linux account, SSH key,
  firewall rule, scheduled task, client library, synchronisation, ingestion code or inventory command.
- Every statement about how PostgreSQL 18, sshd or Tailscale *behaves* is **reasoned from documentation, not tested**.
  "Verified" means something Jack has confirmed or something checked in this repository.
- Classification: **[Established]** (decided, or true of the repo/server as reported), **[Approved in principle]**
  (design approved, execution not), **[Recommended]**, **[Needs approval]**, **[Open]** (a business decision or missing
  fact; nothing is invented).
- No passwords, keys or real data appear here. IP addresses are current configuration values, not architecture.

## Settled decisions (frozen; not reopened without contradictory evidence)

- `.fbd` files remain authoritative; PostgreSQL holds **derived, rebuildable** data; Finalize continues without PostgreSQL.
- **One complete authoritative finalized file per trading day.** Finalize is all-or-nothing; corrections follow
  **Unfinalize -> Edit -> Re-finalize**; **no partial finalization and no automatic merging.**
- Multiple PCs may have local history, but **one PC finalizes a given trading day.**
- Future central storage is preferred but **not yet selected**; a failed central-storage connection never prevents local Finalize.
- `fbm_test` and `fbm_live` stay separate; four-role Model A is accepted in principle.
- Kilograms `NUMERIC(9,1)`; prices provisionally `NUMERIC(12,4)`.
- The Price Guide time axis uses **entry dates**; historical missing entry dates are **not silently fabricated**.
- The finalized file's trading-day identity (the operator-selected Finalize date) and the individual entry dates stay
  conceptually distinct even though they are expected to match in normal operation.
- **One active ingestion writer initially**; no local `pg_ingest.txt`.
- No new PostgreSQL extensions or global configuration changes; the existing `<ADMIN LOGIN>`, Tailscale and pgAdmin
  administration arrangements stay unchanged; no BinTracker resources are created or modified.

Still undecided (not settled): ODBC versus libpq; the restricted SSH identity (unapproved); backup destination and
schedule (direction: a second PC or NAS share); the central storage location; the initial ingest PC.

## What changed since revision 3b (summary)

| # | Change | Where |
|---|---|---|
| 1 | **Partial Finalize is no longer an open question.** The confirmed single-authority rule is recorded as established, with its consequences; the collision protection is retained | 4.1b |
| 2 | **Verified current Unfinalize / re-Finalize behaviour**, read from the source: no prior version is kept, the history file is replaced atomically, Unfinalize leaves the old file in place, a corrected day is identified only by its file name | 4.1c |
| 3 | **Original files are preserved:** identical, equivalent-but-different and conflicting originals are distinguished; a matching price fingerprint may skip ingestion but never discards an original; one `originals\` archive and an append-only `manifest.csv` replace the earlier `conflicts\` and `superseded\` folders | 4.1b |
| 4 | **Permission tests reclassified into four classes;** T16 (which contacts the live endpoint) is no longer called a `fbm_test`-only test; no mutating test touches live data | 3.5 |
| 5 | **Single-writer wording corrected:** a connection limit is resource protection, not exclusion; the arrangement is the designated process plus credential custody; unexpected conflicting revisions are detected and reported; no last-writer-wins; multiple active writers unsupported | 6.7 |
| 6 | **Setup and restore commands classified by readiness and location** (Windows through the tunnel versus on the Dell); `pg_restore` has explicit host, port and user; placeholder SQL is marked as not an executable migration | 7, 8 |
| 7 | **Stage 0 prepared** as small, independently verifiable steps (machine, shell, what is collected, elevation, whether it can modify anything, what is retained, how sensitive data is excluded); a read-only scan script is provided, **not run** | 12; `tools\stage0_scan_fbd.ps1` |
| 8 | Remaining-decision register updated | 10 |
| 9 | **Revision 3d:** Sales History requirements added as section 13 (line classification, names and mixed lots, calculation populations, first-live-load manifest, one shared query/calculation boundary, smaller checks). Nothing in sections 1-12 is reopened. | 13 |

> **Notice to the reviewer - the kilogram rule changed after revision 2.** On 2026-12-01 Jack ruled that **kgs is recorded
> to ONE decimal place** and the application now enforces it (v0.25.15; entry refuses more, and the `.fbd` loader rejects
> the whole file naming the line). Kgs is therefore `NUMERIC(9,1)`, not `NUMERIC(12,4)`; price stays `NUMERIC(12,4)`
> (6.6). The `.fbd` format is unchanged.

## Decisions received from Jack (2026-12-01)

| Topic | Jack's answer | Effect |
|---|---|---|
| Finalize rule (confirmed) | **One complete authoritative finalized day; one PC finalizes a given trading day; no partial Finalize; corrections are Unfinalize, edit, Re-finalize the whole day** | **Established**, not a design question (4.1b); collisions are still detected and reported |
| PCs and `history\` | Several PCs may hold local history; today each PC has its **own** `history\`; **central location preferred**, not selected | No PC holds a complete archive; full reconciliation (6.3) is unavailable until files are consolidated; same-date duplicates remain possible by mistake or late arrival (4.1b) |
| Central unreachable at Finalize | **Save locally, copy to central later** | Finalize always succeeds locally; the later copy must never overwrite (4.1b) |
| Price Guide date axis | **Entry date.** Saturday's sales processed on Monday are entered **and finalized as Saturday**; Monday's sales belong to Tuesday's sale and carry Tuesday's date; every row should have a date | Finalize date = operator-selected trading day (not when Finalize ran); entry dates are separate; see 6.1 |
| Dateless historical rows | **No substitution of the Finalize date**; missing dates stay missing; policy not approved | open; 6.1 options; Stage 0 counts them |
| Entry date versus Finalize date mismatch | needs investigation: reject, warn or permit as an exception, separating legitimate exceptions from accidents | open; 6.1 |
| Forwarding-only SSH key | **Not yet** | unapproved possibility (4.3) |
| Backup destination | direction: **a second PC or NAS share** | host, schedule, credentials still need approval |
| Stage 0 | **Done 2026-12-18 (see the two "Stage 0 results" sections)** | Stage 0 is prepared in section 12 |
| ODBC versus libpq | **Not decided** | both open; ODBC provisional lean |

## Decisions received from Jack (2026-12-18)

| Topic | Jack's answer | Effect |
|---|---|---|
| Stage 0 inventory | **Approved** (read-only; steps A on the central folder, C and B) | run with `tools/stage0_dell.sh` (Linux Dell) and `tools/stage0_pc.ps1` (each PC), plus `tools/stage0_scan_fbd.ps1` pointed at the central share |
| Where the loader runs | **Wherever makes most sense; the Linux Dell is fine as long as it is not memory intensive** | the loader will be a small command-line program (built with g++ against libpq on the Dell), reading the files in `/srv/fbm/history` and writing a few hundred rows a day; decision 18c: initial ingest machine = the Linux Dell |
| Client library | **libpq** | decision 21 closed; ODBC dropped |
| Rows with no entry date (17a) | no test files will be loaded, so there should be none | policy stays "preserve as missing, count and disclose" (6.1); the first-load manifest (13.5) shows any that appear |
| Entry date differs from the Finalise date (17b) | **allowed, with a warning on entry and at Finalise** | already built (Finalise warning, 0.25.44); ingest permits and reports |
| Backups | not set up; **"don't worry for now"** | decision 23 stays open; no live data should be relied on until a restore drill is done (stage 7) |
| Production | **Jack has used the app for real since 2026-12-16 (three days by 2026-12-18). Anything saved on the central server is correct.** | the central history folder is the first-load source (13.5): real days, not test days |

## Stage 0 results (2026-12-18) - the Linux Dell (B1-B9), read-only

Run by Jack with `tools/stage0_dell.sh`; nothing was changed. Device names, addresses and account names from the output are not recorded here.

| Item | Result |
|---|---|
| PostgreSQL | 18.7 (Ubuntu build from the PostgreSQL project's repository), one cluster `main`, port 5432, online, not in recovery |
| Listening | `localhost` only; `max_connections` 100; passwords stored with scram-sha-256; SSL on |
| Databases | only `postgres`, `template0`, `template1`. **No `fbm_*` database or role exists; no BinTracker database exists on this cluster** |
| Roles | `<ADMIN LOGIN>` (login, **can create databases and roles, not a superuser**) and `postgres`; no other login roles; no custom memberships |
| `pg_hba.conf` | local = peer; `127.0.0.1` and `::1` = scram-sha-256 only; no network rules. A Windows PC therefore reaches the database only through an SSH tunnel |
| `pg_hba_file_rules` view | refused for `<ADMIN LOGIN>` (needs more rights); the file itself was read with sudo instead |
| `public` schema | default (owner `pg_database_owner`, usage for everyone); no default privileges set |
| Firewall (ufw) | active, default deny incoming; allows 22/tcp and 445/tcp from the home LAN only |
| SSH | key login only (passwords off); local port forwarding allowed (so the existing tunnel works); Tailscale SSH is off |
| Machine | 4 CPUs, 3.7 GiB memory (about 1.2 GiB free, swap lightly used), 100 GB free disk, `en_AU.UTF-8` present |
| Central folder | **not readable by the login used (the share folder is closed to other users)**; the script now uses sudo for that part |

What this settles: stage 2 (roles and databases) can be done as `<ADMIN LOGIN>`, with each step verified (3.4); nothing has to be undone first; the loader has enough memory
and disk; a loader on the Linux Dell must run as, or with the group of, the share's account to read `/srv/fbm/history` (the share's permissions are not loosened for it).

## Stage 0 results (2026-12-18) - the Lenovo and the central folder

| Item | Result |
|---|---|
| Central history folder | 3 live day files (16, 17 and 18 December; 53, 151 and 102 rows). Every row has a date; each file's finalised date matches its name; weights all 1 decimal (largest 1007.4); prices at most 2 decimals (largest 102); no negatives; a zero price on the 17th (distributed lines) |
| `history\replaced` | 5 older versions of the 16th and 17th, from re-finalising. **The loader reads only the files directly in `history`, never `replaced`** |
| Windows | 64-bit Windows 11 class build; Windows OpenSSH client present in a normal PowerShell (the Visual Studio PowerShell has a different PATH and does not find it: use a normal PowerShell for the tunnel) |
| Win32 app | **32-bit (x86)** |
| WinUI app | 64-bit (x64) |
| libpq | not installed on the PC; it will be shipped beside the apps. PostgreSQL's own Windows download is 64-bit only, so a 32-bit Win32 app needs a 32-bit libpq built (for example with vcpkg) or the Win32 app moved to 64-bit |
| Tunnel | not running (expected) |

**Decision (Jack, 2026-12-18):** the Win32 app should eventually read the database too. How (32-bit libpq via vcpkg, or a 64-bit Win32 build) is a Stage 5 decision;
Stages 2 to 4 do not depend on it. Stage 0 is complete.

## Stage 2 and Stage 4 status (2026-12-18)

- **Stage 2 done** on the Linux Dell (`tools/stage2_dell.sh`): `fbm_test` and `fbm_live` with the four users, verified as designed (3.4 confirmed on PostgreSQL 18.7: the temporary `SET` grant allowed `CREATE DATABASE ... OWNER`, then was revoked).
- **Migration 0001** (`db/migrations/0001_price_history.sql`) follows 6.4 and 6.5 with one addition: `fbm.entry.line_type_stored` (13.2). Supplier/species key columns (13.3 `key_version`) are **not** stored yet; keys are computed at query time, and a later migration can add them without losing anything because the database is rebuildable.
- **Consolidation copy-in is not needed:** Jack confirmed the central `history` folder is correct and complete, so the loader reads only the files directly in `history` and never `history\replaced`.
- **Runner** `tools/fbm_migrate.sh`: owner login, environment check, checksum check, one transaction per migration.

## 1. Current facts (as reported by Jack, 2026-12-01; not independently verified by me)


| Item | Current value | Class |
|---|---|---|
| Server | Dell Vostro 3750 laptop, Linux Mint 22.3 (Ubuntu 24.04 base), PostgreSQL 18.7, cluster `18/main`, port 5432, listens on localhost only, SCRAM-SHA-256 for localhost and for password encryption, data checksums on | Established |
| Roles that exist | `postgres` (no password set) and `<ADMIN LOGIN>` (LOGIN, CREATEDB, CREATEROLE, not superuser; password is Jack's, never requested or written down; **not to be modified or repurposed**) | Established |
| Fish Balance / BinTracker databases or roles | none exist | Established |
| Tailscale | installed on the Dell and on Jack's Windows Lenovo (their Tailscale addresses are deliberately not written in this public repository); Tailscale SSH connectivity verified; Windows OpenSSH key authentication works over it | Established |
| LAN | Dell at `<LAN ADDRESS>`; UFW active, default deny; SSH from `<LAN SUBNET>`; no router port forwarding; PostgreSQL not exposed on Tailscale or LAN | Established |
| Existing admin path | pgAdmin 4 on the Lenovo through a Windows OpenSSH local tunnel `127.0.0.1:15432` -> Dell `127.0.0.1:5432` (`ADMIN USER@TAILSCALE IP`), "Dell PostgreSQL" shortcut, tunnel closes when pgAdmin closes (tested by Jack). **Working; not to be replaced or modified.** It is an *interactive administration* path, not an approved runtime architecture for Fish Balance | Established |
| Hardware limits | about 3.7 GiB RAM, one mechanical HDD, shared with BinTracker's future needs | Established |
| Win7 | the Windows 7 machine is assumed NOT to need PostgreSQL in the first implementation (section 9) | Established (planning assumption) |

Things **not** established and therefore verified by the read-only inventory in section 12: which `pg_hba.conf` rules
actually apply, whether PUBLIC privileges on `postgres`/`template1` are at defaults, whether `en_AU.UTF-8` exists,
whether Tailscale SSH (tailscaled-handled) or plain `sshd` is serving connections arriving over Tailscale, and which
UFW rule allows them.
## 2. Revised architecture (A)

- **Source of truth:** the `.fbd` files, above all `history\YYYY-MM-DD.fbd` (one per finalized trading day).
  **[Established]**
- **PostgreSQL:** a derived, rebuildable price-history database, used by a future "5. Price Guide" tab. **[Approved in
  principle]** It holds nothing that is not in a `.fbd` file. If that ever changes (for example shared supplier/species
  reference data), this design must be reviewed again before it is done.
- **Daily work does not depend on it:** Finalize writes the history file exactly as today; the database step comes
  after and can fail, be slow, or never run without affecting Finalize (section 6). **[Established]**
- **Environments:** two databases, `fbm_test` and `fbm_live`, **[Approved in principle]** with fully separate roles
  and credentials (section 3). A third, disposable `fbm_scratch_<date>` database exists only during a restore drill
  (section 7).
- **Isolation from BinTracker and everything else:** own databases, own roles, own schema `fbm`, own migrations; no
  shared tables, credentials, settings, tunnels or requirements (section 10). **[Approved in principle]**
- **Smallest connectivity:** only the PC that ingests and shows the Price Guide connects to PostgreSQL (section 4).
- **Not proposed:** extensions, any change to `postgresql.conf`, `pg_hba.conf`, UFW, Tailscale or sshd, a server
  process, an API, an ORM, connection pooling, tuning. **[Approved in principle]**

## 3. Roles, ownership and privileges (B)

### 3.1 Role model

Roles are cluster-wide, so every role is prefixed `fbm_` and checked for availability first.

**Recommended model A - four roles, no memberships:**

| Role | Login | What it is |
|---|---|---|
| `fbm_owner_test` | yes, `CONNECTION LIMIT 1` | owns `fbm_test`, its schema and every object in it; **is** the migration identity for `fbm_test`; used only by the migration runner, run interactively by Jack |
| `fbm_owner_live` | yes, `CONNECTION LIMIT 1` | same for `fbm_live` |
| `fbm_app_test` | yes, `CONNECTION LIMIT 2` | normal runtime use of `fbm_test` (data only) |
| `fbm_app_live` | yes, `CONNECTION LIMIT 2` | normal runtime use of `fbm_live` (data only) |

All four: `NOSUPERUSER NOCREATEDB NOCREATEROLE NOREPLICATION NOBYPASSRLS`, no membership in any other role.

**Why one role per environment is both owner and migration identity (and why that fixes the inconsistency Jack
found):**

1. *Which role runs migrations:* `fbm_owner_<env>`, by logging in as it. 2. *Which role is current when objects are
created:* the same role, so there is no `SET ROLE` and nothing to forget. 3. *Who owns the objects:* that role
(schema, tables, sequences, functions). 4-5. *Privileges:* **no default privileges are used.** Each migration grants,
by name, exactly what the app role needs on the tables it creates (3.2), and the verification matrix (3.5) lists any
object whose privileges differ from the matrix. 6. *`SET ROLE` is not
required.* 7. *Runtime roles cannot become owner:* they have no membership in the owner role, no CREATE anywhere in
the database, and the verification queries prove it. 8. *Test and live work independently:* separate owner roles,
separate databases, separate passwords, nothing shared.

**Why not the earlier model (`fbm_owner` NOLOGIN + `fbm_migrate` as a member):** with PostgreSQL's role rules, a
member does not automatically create objects *owned by* the group role, so the earlier design depended on `SET ROLE`
being run correctly every time. Worse, a
single shared `fbm_owner` that owns both databases would let a session connected to `fbm_test` act as owner of
`fbm_live` (an owner can `DROP DATABASE`/`ALTER DATABASE` it from any connection). Per-environment owners remove
that class of problem. **[Recommended]**

**Model B (alternative, six roles):** add NOLOGIN `fbm_dbowner_<env>` plus a login `fbm_migrate_<env>` granted
`WITH INHERIT FALSE, SET TRUE`, and run every migration under `SET ROLE`. Its only extra benefit is that no login role
can ever *be* the owner, at the price of two more roles and the `SET ROLE` discipline above. I do not recommend it
for a workload this small, but it is a legitimate choice. **[Needs approval: A or B]**

**Do two migration roles (test/live) make sense?** Yes, because test automation may be destructive: the migration
and runtime credentials for `fbm_test` can never reach `fbm_live`. In model A the "two migration roles" are the two
owner roles. A single migration role would need CONNECT to both databases and would break the isolation Jack asked for.

### 3.2 Access matrix

Database level (what we control):

| Role | `fbm_test` | `fbm_live` |
|---|---|---|
| `fbm_owner_test` | owner; migrations; nothing else | **no CONNECT** |
| `fbm_app_test` | CONNECT only | **no CONNECT** |
| `fbm_owner_live` | **no CONNECT** | owner; migrations; nothing else |
| `fbm_app_live` | **no CONNECT** | CONNECT only |
| `<ADMIN LOGIN>` | no CONNECT unless it deliberately grants itself access; may create, alter and drop the roles it created (it holds ADMIN OPTION on them, PostgreSQL 16+ behaviour, to verify) | same |
| `PUBLIC` | everything revoked, including CONNECT and TEMP | same |

Object level inside each Fish Balance database (`<env>` = `test` or `live`). **There are no default privileges:** the
owner creates every object, and the migration that creates a table states that table's runtime grants explicitly, so a
table nobody granted is simply unusable by the app (it fails loudly) instead of silently over-privileged.

| Object | Owner role `fbm_owner_<env>` | Runtime role `fbm_app_<env>` | Why the runtime role needs it |
|---|---|---|---|
| database | owner | `CONNECT` | open a session |
| schema `fbm` | owner | `USAGE` | name objects |
| schema `public` | owner (revoked from PUBLIC) | nothing | not used |
| `fbm.sheet` | all | `SELECT, INSERT, DELETE` (**no UPDATE**) | read; insert a day; replace a day = delete + insert |
| `fbm.entry` | all | `SELECT, INSERT, DELETE` (**no UPDATE**) | same |
| `fbm.ingest_log` | all | `SELECT, INSERT` (append-only; no UPDATE, no DELETE) | the ingest process appends one audit row per insert, replace or approved deletion, in the same transaction; this is the only component and identity authorised to write the audit |
| `fbm.environment` | all | `SELECT` | the connect-time identity check |
| `fbm.schema_migrations` | all | `SELECT` | check the schema version is what the app expects |
| sequences | the identity sequence of `ingest_log.id` | none granted: an `INSERT` into a table with a `GENERATED ... AS IDENTITY` column needs no separate sequence privilege (**to verify**, tested by T18) | - |
| functions, types, extensions | none are created | none | - |
| future tables | created in a migration run as the owner | whatever that same migration grants, explicitly | - |

The runtime role can therefore not change the environment identity, the migration history, database or schema
ownership, any schema definition (it has no `CREATE` on the database or schema, no `TRUNCATE`, `REFERENCES` or
`TRIGGER`), nor any object outside its own database. It requires no superuser, `CREATEDB` or `CREATEROLE`. Replacing a
day needs `DELETE` and `INSERT` but never `UPDATE`, so `UPDATE` is not granted anywhere.

### 3.3 What isolation we do and do not claim (shared-cluster limits)

A new database gives `PUBLIC` `CONNECT` and `TEMP` by default, and the standard `postgres` and `template1` databases
keep those grants. We will **not** revoke anything on shared or system databases (shared-server decision).
Therefore, truthfully:

- **We claim:** `fbm_app_test` cannot connect to `fbm_live`, and `fbm_app_live` cannot connect to `fbm_test`; neither
  can modify data in the other environment; no `fbm_` runtime role can create objects, schemas or extensions in
  either Fish Balance database, change ownership, or reach the owner role; BinTracker's future databases and roles
  are not touched by anything Fish Balance does.
- **We do not claim:** that `fbm_` roles cannot connect to *other* databases (`postgres`, `template1`, or a future
  BinTracker database if it leaves PUBLIC CONNECT in place). They could connect, read catalogs (role and database
  names are visible cluster-wide), use TEMP, and read anything granted to PUBLIC. They could not read another
  application's tables unless that application granted them to PUBLIC.
- **Recorded for the shared-server owner, not proposed by us:** revoking PUBLIC CONNECT on a future BinTracker
  database is BinTracker's own decision; revoking it on `postgres`/`template1` could break admin tools and is a
  separate shared-server approval.

### 3.4 Role creation, ownership hand-over (to verify on PostgreSQL 18.7)

- `<ADMIN LOGIN>` (CREATEROLE) creates the four roles. In PostgreSQL 16+ the creator receives ADMIN OPTION on the
  roles it created but not automatically the right to `SET ROLE` to them.
- `CREATE DATABASE ... OWNER fbm_owner_<env>` needs the creator to be able to act as that role. Plan: grant
  `<ADMIN LOGIN>` temporary `SET` (not `INHERIT`) on the owner role, create the database, then revoke that membership.
  If PostgreSQL 18.7 behaves differently, stage 2 stops and the exact error is reviewed; nothing is forced. **to verify**
- After creation, `<ADMIN LOGIN>` has no CONNECT to the Fish Balance databases, so schema setup is done by logging in
  as `fbm_owner_<env>` (interactive password prompt) through the existing admin tunnel; no superuser and no `sudo -u
  postgres` is needed. **to verify**

### 3.5 Verification matrix (proposed, not run)

`has_table_privilege(role, table, 'SELECT,INSERT')` is an **any-of** test, so every privilege is tested **one call per
privilege**. The privilege-inquiry functions accept any role by name, so most checks need only a read-only session as the
owner role or `<ADMIN LOGIN>` (no login as the runtime role, no operation attempted). They report the effective
privilege (grants, ownership, membership and `PUBLIC`), not `pg_hba.conf`, row-level security or what a superuser can do.

Classes (what each kind of test does to the server):

| Class | Meaning | Allowed against |
|---|---|---|
| **I** | read-only catalogue and privilege inspection (`has_*_privilege`, `pg_roles`, `pg_auth_members`, ...); no object touched | `fbm_test` and `fbm_live` |
| **N** | negative authentication / connection test: an attempt to *connect* as a runtime or owner role to a database it must not reach. It **contacts the endpoint of the other database, including `fbm_live`**, performs no table operation, and leaves a FATAL line in the server log | the connection attempt may target either database; it needs no data access and changes nothing |
| **W** | negative permission test with an attempted *write* or DDL (expected to be refused), on a disposable probe object | **`fbm_test` only** |
| **M** | modifies disposable data (expected to succeed), on a probe table | **`fbm_test` only** |

**No mutating verification operation targets live business data**, and no test changes cluster-wide `PUBLIC` privileges
to make an isolation test pass (the `PUBLIC` limits are documented in 3.3, not altered).

| # | Class | Where | Check (one privilege per call) | Expected |
|---|---|---|---|---|
| T1 | I | test, live | `has_database_privilege(<app role>,<own db>,'CONNECT')` | true |
| T2 | I | test, live | CONNECT of each app and owner role on the *other* environment's database | false (four checks) |
| T3 | I | test, live | for each app role in its own database: `'CREATE'`, `'TEMP'` | false, false |
| T4 | I | test, live | for each app role: `has_schema_privilege(role,'fbm','USAGE')` true, `'CREATE'` false; schema `public`: `'USAGE'` false, `'CREATE'` false | as stated |
| T5 | I | test, live | for each app role, **separate calls**: on `fbm.sheet` and `fbm.entry`: `SELECT`, `INSERT`, `DELETE` true, `UPDATE` false; on `fbm.ingest_log`: `SELECT`, `INSERT` true, `UPDATE`, `DELETE` false | as stated |
| T6 | I | test, live | for each app role and every `fbm` table: `TRUNCATE`, `REFERENCES`, `TRIGGER` | false |
| T7 | I | test, live | for each app role on `fbm.environment` and `fbm.schema_migrations`: `SELECT` true; `INSERT`, `UPDATE`, `DELETE`, `TRUNCATE` false | as stated |
| T8 | I | test, live | for every sequence in `fbm`: `has_sequence_privilege(app role, seq, 'USAGE'/'SELECT'/'UPDATE')` | false (none granted) |
| T9 | I | test, live | `select rolname, rolsuper, rolcreatedb, rolcreaterole, rolreplication, rolbypassrls, rolcanlogin, rolconnlimit from pg_roles where rolname like 'fbm\_%'` | all false except `rolcanlogin`; limits 1 (owner) / 2 (app) |
| T10 | I | test, live | `pg_has_role(app, owner, 'MEMBER')`, `'USAGE'`, `'SET'` for both pairs and the cross-environment pairs; `select * from pg_auth_members where roleid::regrole::text like 'fbm\_%' or member::regrole::text like 'fbm\_%'` | all false; no memberships (a leftover `<ADMIN LOGIN>` entry other than its creator ADMIN OPTION fails) |
| T11 | I | test, live | every object in schema `fbm`, the schema and the database are owned by the environment's owner role | all rows match |
| T12 | I | test, live | `select * from pg_default_acl` in this database | **no entries for schema `fbm`** (none are used) |
| T13 | I | test, live | no functions exist in `fbm`, or each has `EXECUTE` revoked from `PUBLIC` | none / revoked |
| T14 | I | test, live | `select count(*) filter (where env in ('test','live','scratch')), count(*) from fbm.environment` | exactly one row, valid, equal to the database's expected environment |
| T15 | I | test, live | `has_database_privilege(app role, d.datname, 'CONNECT')` for every database | **informational** (documents the PUBLIC limits in 3.3); no pass/fail |
| T16 | **N** | **contacts both endpoints** (not an `fbm_test`-only test) | attempt to connect as `fbm_app_test` to `fbm_live`, as `fbm_app_live` to `fbm_test`, and each owner role to the other environment's database; if a connection is ever accepted, send no query, disconnect and stop for review | refused (permission denied for database); FATAL lines in the server log; nothing read or written |
| T17 | **W** | **`fbm_test` only, probe** | the owner creates `fbm.zz_probe` with the same grants as a real table; as `fbm_app_test` attempt: `CREATE TABLE fbm.zz_x`, `CREATE TABLE public.zz_x`, `CREATE SCHEMA zz`, `CREATE EXTENSION pg_trgm`, `DROP TABLE fbm.zz_probe`, `ALTER TABLE fbm.zz_probe ADD COLUMN c int`, `TRUNCATE fbm.zz_probe`, `UPDATE fbm.zz_probe ...`, `SET ROLE fbm_owner_test` | each refused; the owner then drops the probe. **Limitations:** a refused statement changes nothing; wrapping an attempt in `BEGIN ... ROLLBACK` does not make it side-effect free (a rolled-back DDL still takes brief heavy locks, consumes object ids and leaves dead catalog rows) and would hide a prohibited statement that unexpectedly *succeeded*, so each attempt is run on its own and any success is a failure |
| T18 | **M** | **`fbm_test` only, probe** | as `fbm_app_test` on the probe: `INSERT`, `SELECT`, `DELETE` one row (and, on a probe copy of the `ingest_log` shape with an identity column, `INSERT` without any sequence grant) | each succeeds; the probe is dropped afterwards |
| T19 | **W** | **`fbm_test` only** | the owner attempts a second `INSERT INTO fbm.environment` and one with `env = 'bogus'`; the app role attempts `UPDATE` and `DELETE` on `fbm.environment` | each refused (primary key / check / privilege) |

On `fbm_live`, class I (T1-T15) is run against its contents, the T16 connection refusals (class N: they only attempt to connect) and a plain `SELECT` as `fbm_app_live`. The privilege functions prove the
same grants without touching a live table. The earlier acknowledgement stands: roles keep default `PUBLIC` connection
rights on unrelated databases, and nothing here asks for a cluster-wide change.

## 4. Connection strategy (C)

### 4.1 Topology: files, finalizing, ingesting, display, connectivity

**Established from this repository**

| Question | Answer | Source |
|---|---|---|
| Can different PCs finalize `.fbd` files? | **Any PC running the app can, but a given trading day is finalized on one PC** (Jack, 2026-12-01; established rule, 4.1b). **No multi-PC mode is built**: each PC runs its own app against its own data folder, and nothing in the application prevents a second PC finalizing the same date | NETWORK_ARCHITECTURE.md ("designed, not yet built"); ROADMAP Bucket C |
| Where are finalized files stored now? | `C:\BalancingAct\data\history\<Finalize date>.fbd` on **the PC that finalized**, one permanent file per finalized day; re-finalizing the same date on that PC overwrites it after a confirm prompt; falls back to the exe folder if the data folder cannot be created | DATA_FORMATS.md (`history\`) |
| How is shared storage expected to work? | A real SMB share (NAS or Samba box) holds the authoritative `.fbd`; fast local autosave stays on the writing PC and is pushed to the share; OS-level exclusive lock = one writer, many read-only readers; sync tools (OneDrive etc.) rejected. **Shared storage is not yet selected or implemented** | NETWORK_ARCHITECTURE.md |
| Is `history\` on the share in that plan? | **Not stated** - an unmade decision | gap |
| Is the file enumerable by an ingester? | Yes: `history\` is "the single, predictable, enumerable convention" for which files count as history | BUSINESS_RULES.md |
| Does a file say which PC wrote it, or when it was finalized? | **No.** A `.fbd` holds `DEBTOR=`, `CASH=`, `FINALIZED=<date>`, draft fields and rows; no PC name, no finalize timestamp, no revision counter | DATA_FORMATS.md |
| Hosting, lock behaviour over a network drop, share unavailable at session start, atomic rename over SMB | open risks | NETWORK_ARCHITECTURE.md |

**Five different things a computer can be:**

| Role | Today | Intended later | Needs PostgreSQL? |
|---|---|---|---|
| 1. Holder of authoritative `.fbd` files | each finalizing PC holds its own part | a central location (preferred, not selected) | no |
| 2. PC that finalizes a trading day | any PC running the app | any PC | **no** |
| 3. Ingest process | none | **one designated process at a time** (6.7) | **yes** |
| 4. PCs that display the Price Guide | none | whichever Jack wants | **yes** (read) |
| 5. PCs that need connectivity | none | = 3 and 4 only | - |

Finalizing PCs never need PostgreSQL, a driver or a credential. Finalize behaves exactly as today.

**What the ingester reads.** Only a **single, conflict-free source collection**: one folder in which each trading day
has at most one file (the file name is the Finalize date, so a folder cannot hold two). Initially that is one PC's
`history\`; later it is the central authoritative folder produced by the collision-safe consolidation in 4.1b. It never
reads several PCs' folders directly, so it never has to choose between two files for the same day.

**How it finds new or corrected days.** It lists that folder, parses each file with the strict loader, computes each
day's fingerprint (6.5) and compares with `select finalized_date, source_fingerprint, fingerprint_version from
fbm.sheet`. Absent or different -> ingest or replace (6.2). No notification or "last scan" state is needed: the database
comparison is the progress record. It runs after a successful Finalize on the ingest PC (best effort, never part of
Finalize's result), at application start and from a Tools menu item.

**Failure behaviour**

| Situation | What happens | Anything lost? |
|---|---|---|
| PostgreSQL or the Dell unreachable | Finalize unaffected; the ingest step reports "price database not reachable"; the Price Guide shows "unavailable" | No |
| Central storage unreachable at Finalize | Finalize saves locally; the copy to central happens later (4.1b); ingestion does not see that day until it is in the source collection | No |
| Source collection unreachable at ingest time | "source not reachable"; nothing ingested; **nothing deleted** | No |
| The ingest PC is switched off | the database lags; nothing is lost | No |
| Ingest resumes (same or another approved PC) | the comparison finds every absent or changed day, however long the gap | No days missed |
| Source collection only partly available | ingests what it sees, reports the rest as "not seen", keeps database-only days (6.2) | No |

**Does this restrict the application to one workstation?** The *initial* release permits one active ingest writer at a
time (6.7), because two writers could present two different revisions of the same day and a unique key cannot decide
which is right. That is an operational limit, not something built into the file design: finalizing, central storage and
Price Guide display are not limited to one PC, and moving the writer to another PC is an administrative step. Allowing
more than one simultaneous writer would be a separately reviewed enhancement with an explicit concurrency model.

**Simplest safe extension to several Price Guide PCs.** Another PC that only displays the Price Guide gets its own
forwarding-only key line (4.3), the ODBC driver and a private connection file. Once several PCs hold credentials, add one
read-only role (`fbm_read_live`) so a viewer PC does not hold write rights; not added now (no concrete need). If
`history\` later lives on shared storage, the ingest PC reads it from there; the database design does not change. A
server API stays unjustified (rejected in NETWORK_ARCHITECTURE.md).

**Recommended initial topology [Needs approval]:** finalizing PCs keep working as they do; **one** PC is the ingest and
Price Guide PC and the only holder of the runtime credential; its source collection is one conflict-free folder
(initially its own `history\`, later the central one). Everything else is unchanged.

**Open operational decisions (missing facts; none are guessed here):** which PC is the initial ingest PC; which
location becomes central, and whether `history\` will live there; the correction-approval and label questions in 4.1b; the Stage 0
facts in section 12.

### 4.1a Which components need PostgreSQL

| Component | Needs PostgreSQL? |
|---|---|
| Finalizing PCs, data entry, the offline `.fbd` workflow | No |
| Ingest process (one active writer) | Yes |
| Price Guide display | Yes, read-only |
| Administration, migrations, restore drills | Yes, interactive, by Jack, through the existing pgAdmin tunnel; never by the application |
| Unattended processes | None required (a scheduled backup pull, if ever approved, would be the first) |

### 4.1b Same trading day from several PCs: conflict protection and original-file preservation (design only, not implemented)

**Confirmed business rule (Jack, 2026-12-01) - established, not an open question.** Finalize is all-or-nothing; only
**one PC finalizes a given trading day**; partial finalization does not exist; the operator selects the Finalize date,
which is the actual trading day (not necessarily the calendar date Finalize is performed); once finalized the day is
complete; a later change is made by **Unfinalize, correct, Finalize the complete day again**. There is **one
authoritative finalized version of each trading day at any time.** Consequences adopted here:

1. One finalized trading day = one authoritative, complete source file.
2. Two different files for the same trading day are **never combined and never treated as separate partial days**.
3. A corrected finalized day replaces the previous authoritative version of the **entire** day.
4. Ingestion replaces that day's derived records in one transaction (6.2).
5. Re-ingesting an unchanged version changes nothing.
6. Re-ingesting a corrected version updates the derived data without creating a duplicate trading day (the day key is
   the Finalize date).
7. The operator-selected Finalize date is the trading-day identity; entry dates remain separate fields and give the
   Price Guide its date axis (6.1); entry dates are never silently changed, and the Finalize date is never substituted
   for historically missing entry dates.

**The single-authority rule does not mean collisions cannot happen.** Today each PC has its own `history\`, nothing
stops a second PC finalizing a date that another PC already finalized, a PC can finalize the wrong date, an operator
can re-finalize a date from a different sheet (verified in 4.1c: one overwrite confirm is all that stands in the way),
and files arrive late after an outage. Those cases break the business rule and must be **detected and shown to Jack**,
never resolved silently and never resolved by last-writer-wins.

**Three kinds of "same date", kept distinct** (a hash of the file bytes is the identity of an original; the price
fingerprint of 6.5 is only a comparison of the price-relevant content):

| Case | Test | Treatment |
|---|---|---|
| **Identical original** | same SHA-256 of the file bytes | the same business record; nothing new to keep; one manifest line notes the additional source |
| **Equivalent, different original** | different bytes, **same** price fingerprint (for example only the Notes text or `SOURCE_FILE`-type metadata differs) | **a distinct original business record: it is kept** (in `originals\`); the authoritative file is unchanged; database ingestion is skipped because the derived data would be identical. The fingerprint justifies skipping ingestion; it never justifies discarding the file |
| **Conflicting** | different bytes, **different** price fingerprint | a **conflict**: kept in `originals\`, reported, and **not** used until Jack decides which version is authoritative |

**Original-file archive and manifest (the whole mechanism; no database, no document-management system, no versioning
framework).** The consolidation step (application work, not started, central location not chosen) maintains, in the
central location:

```
authoritative\<date>.fbd            the one file per trading day that the ingester reads
originals\<date>__<label>__<sha8>.fbd   every byte-distinct original ever received; never deleted, never overwritten
manifest.csv                        append-only text, one line per event
```
`<label>` is a stable name for the PC or folder the file came from; `<sha8>` is the first eight hex digits of the
file's SHA-256. A `manifest.csv` line records: when received, trading date, label, original path, full SHA-256, price
fingerprint, the status (`authoritative`, `identical-copy`, `equivalent`, `conflict`, `superseded`) and a note (who
approved and why). Copies are made with create-new semantics (write a temporary name, rename without replace, verify
the hash) and the PC's own `history\` is **never touched**: files are copied, never moved.

| # | Question | Answer |
|---|---|---|
| 1 | How are duplicate trading-day identities detected? | by Finalize date. A file arriving for a date that already has an authoritative file is compared with it by SHA-256 and then by price fingerprint. The file's `FINALIZED=` must equal its file name, else it is reported and not copied |
| 2 | Identical, equivalent or conflicting? | the three-way table above |
| 3 | Does file identity need more than the date? | yes, outside the file: **(trading date, label, SHA-256)**, recorded in the manifest. Nothing is added to the `.fbd` (format unchanged), and the file does not say where it came from |
| 4 | How are distinct originals preserved? | every byte-distinct file is copied into `originals\` on first receipt and never removed, **whether or not it becomes authoritative and whether or not its price data matches** |
| 5 | How is a conflict presented? | one plain report per run: for each date, the sources, entry counts, total kgs, total dollars, whether fingerprints match, and the first differing rows. Reviewed by Jack |
| 6 | Who decides which version is authoritative? | **Jack, explicitly.** Neither the app, the consolidation step nor the ingester chooses. A first file for a date with no authoritative file becomes authoritative automatically (nothing to conflict with) and is logged |
| 7 | How is an approved correction represented without losing the original? | the corrected file (already in `originals\`) is copied over `authoritative\<date>.fbd`; the file it replaces is already in `originals\`, so nothing is lost; the manifest marks the old one `superseded` and the new one `authoritative` with who approved and why; the next ingest replaces the database day and logs a `replace` row naming both fingerprints |
| 8 | What does the ingester do while a conflict is unresolved? | it reads only `authoritative\`, so the database keeps whatever was last accepted (or has no row for a never-accepted date). The conflict is listed in every report until resolved |
| 9 | Delayed synchronisation after an outage? | the same rules apply whenever a file arrives; order of arrival never decides the outcome |
| 10 | How does a second PC avoid overwriting a file already central? | create-new copy semantics (above); atomicity of rename over SMB is not yet proven (open risk already in NETWORK_ARCHITECTURE.md) |

**Normal correction path versus collision.** A corrected day from the *same* PC that delivered it (Unfinalize ->
correct -> Finalize) arrives as a "conflicting" file from the same label. That is the expected correction, not a
breach of the rule, but it still waits for Jack's approval by default (**[Open]** whether a same-label correction may
be accepted automatically; default: no). The same date from a **different** label is a rule breach and is always
reported. **[Open]** who assigns labels. Nothing in this section changes Finalize, Unfinalize or the `.fbd` format.

### 4.1c Verified current behaviour: Unfinalize and re-Finalize (read from the source, v0.25.15; nothing changed)

Everything in the **Verified** column was read in `main.cpp` (`DoUnfinalizeDay`, `ExecuteFinalizeDay`,
`FinalizeWndProc`), `src/core/FishBalanceCore.h` (`CoordinateFinalizeDay`) and `src/data/FishBalanceWin32IO.h`
(`WriteFileAtomicUtf8`). No code was run and none was changed. The Windows file-system behaviour itself (atomic rename
semantics) is documented Windows behaviour, not something tested here.

| Question | Verified from the source |
|---|---|
| Does Unfinalize change or remove the `history\<date>.fbd` file? | **No.** `DoUnfinalizeDay` only clears the in-memory finalized date, unlocks the sheet, and re-saves the *currently open named file* (if there is one) without its `FINALIZED=` line. It never opens, rewrites or deletes anything in `history\`. So after Unfinalize the old finalized file **still exists** and still looks like the finalized day to anything that reads `history\` (including a future ingester) until the day is finalized again |
| Does re-Finalize overwrite the previous file? | **Yes.** `FinalizeWndProc` builds the path `history\<date>.fbd` from the operator-selected date. If that file exists it asks "A history record for <date> already exists ... Overwrite it with today's data?" (Yes/No); on Yes the new content replaces it. This applies whether or not Unfinalize was used first: the check is only "does that file name exist", so a **different sheet finalized under the same date replaces the earlier day** after one confirm |
| Is any previous version automatically preserved? | **No archive of superseded finalized files exists.** Two side effects are not an archive: (a) `WriteBackupSnapshot()` is called at **Unfinalize** (before unlocking) and at the start of **Finalize**, writing a timestamped `backups\backup_*.fbd` snapshot of the *current in-memory sheet*; the Unfinalize snapshot therefore usually contains the finalized day's content, the Finalize snapshot contains the *new* content, not the file about to be overwritten; (b) snapshots are pruned to a rolling cap (default 50, a setting), the failure to write one is a silent warning that never blocks Finalize, and snapshots are per PC and not named by trading day. So an earlier finalized version **may** survive for a while in `backups\` on that PC but is **not guaranteed** and is not kept deliberately |
| Temporary files or atomic replacement? | **Yes.** The history file is written by `WriteFileAtomicUtf8`: a temporary file `<path>.<processId>.tmp` in the same folder, every write, flush and close checked, then `MoveFileExW(..., MOVEFILE_REPLACE_EXISTING \| MOVEFILE_WRITE_THROUGH)` swaps it in. On any failure the temporary file is removed and the real destination is left as it was |
| Can a failed re-Finalize leave an incomplete or inconsistent file? | **The history file: not by this code path** - it is either the complete old file or the complete new file (subject to the file system honouring the atomic rename; a power loss at the worst moment is not tested here). **Inconsistency between files is possible:** the history record is written first and the open named file is re-saved second; if the second write fails, the day *is* finalized (history written) but the open named file does not carry `FINALIZED=`; the app tells the user and marks the sheet unsaved (`FinalizedNamedFileSyncFailed`). If the first write fails nothing is finalized (`HistoryWriteFailed`). A leftover `*.tmp` file after a crash is possible and harmless |
| How is a corrected day identified? | **Only by the file name = the Finalize date** (and the same date inside as `FINALIZED=`). There is no revision number, no finalize timestamp, no PC identifier and no "corrected" marker in the file. A corrected day is indistinguishable from an original except by comparing contents |
| Where does `history\` live? | `HistoryDir()` = shared data folder + `\history`, i.e. on the PC that finalized |

**What this means for the design.** The application keeps **one current file per trading day on each PC and no
version history**. The statement "the system preserves earlier finalized versions" is **not true today** and this
document does not rely on it. Preserving a superseded authoritative file is therefore a **proposed safeguard of the
future consolidation step (4.1b)**, not an existing feature. Changing Finalize or Unfinalize to keep prior versions is
not proposed here.

**Proposed Unfinalize caveat for the ingester.** Because an unfinalized day's old history file remains until
re-Finalize, an ingester that reads `history\` will keep the *old* version of that day in the database during the
correction and replace it only when the corrected file appears (fingerprint change). That is the correct outcome for
"database mirrors the authoritative file" but means the Price Guide shows the pre-correction day until the operator
re-finalizes. Stated, not changed.

### 4.2 Options evaluated

| Option | Solves | Cost / risk | Verdict |
|---|---|---|---|
| **A. Client library -> on-demand SSH local forward -> localhost PostgreSQL** (key restricted to forwarding) | the ingest-and-display PC (and any later PC) reaching the database without exposing PostgreSQL | needs the Windows OpenSSH client (available on Windows 10 1809 and later; stage 0 checks it is installed on the ingest-and-display PC); needs a restricted key; tunnel lifecycle in the app | **Recommended** (once approved) |
| B. Same as A but reusing Jack's existing admin key | nothing extra | gives an application an admin-capable login shell key; compromise = shell on the Dell | **Rejected** for runtime. Acceptable only for Jack's own interactive development tests through the existing pgAdmin tunnel (`127.0.0.1:15432`) as `fbm_app_test` against `fbm_test`. |
| C. PostgreSQL listening on the Tailscale address with TLS and `pg_hba` rules | removes the SSH hop | changes `listen_addresses`, `pg_hba.conf` and maybe UFW: shared-server configuration, and BinTracker would inherit the exposure | **Not proposed** |
| D. Small Fish Balance (or shared) API service | one place for credentials, many PCs | a new server process, deployment, authentication and monitoring, for one PC and a derived database | **Not justified.** Revisit only if several PCs genuinely need the Price Guide *and* cannot each hold a tunnel. Not added because BinTracker may use an API. |

### 4.3 Recommended design for option A (not approved; nothing created)

- **Account:** one Linux account, `fbm-tunnel` (name illustrative), no password (`passwd -l` / disabled), shell
  `/usr/sbin/nologin`, no sudo, not in any privileged group, used only for forwarding. **Needs approval.**
- **Authentication:** public key only. Each authorised PC has its **own** Ed25519 key; revoking a PC = deleting that
  one line from the account's `authorized_keys`. No shared key.
- **Restrictions in the key line itself, with no change to `sshd_config`:**
  `restrict,port-forwarding,permitopen="127.0.0.1:5432",command="/usr/sbin/nologin" ssh-ed25519 <key> <pc-and-date>`
  (`restrict` turns everything off, `port-forwarding` re-enables only forwarding, `permitopen` limits it to the
  database port on the Dell itself, the forced command means no session can ever run a program). **Expected from the
  sshd documentation, to verify** - see the test matrix below; I am not relying on `nologin` or `restrict` alone.
- **Session access prohibited:** yes (forced `nologin`, no TTY, no agent/X11 forwarding via `restrict`).
- **Interaction with Tailscale and UFW:** none changed. On the LAN the tunnel uses the existing SSH rule. Over
  Tailscale it works only if the existing Tailscale/UFW setup already admits SSH; stage 0 records exactly how
  (plain `sshd` versus Tailscale SSH). **Important to verify:** if Tailscale SSH (handled by tailscaled) answers
  connections arriving over the tailnet, then `authorized_keys` options may not be what applies there and a Tailscale
  ACL would be the control instead. The design is only approved for whichever path the inventory shows.
- **Client command (illustrative):**
  `ssh -N -T -L 127.0.0.1:15433:127.0.0.1:5432 -o ExitOnForwardFailure=yes -o BatchMode=yes -o
  StrictHostKeyChecking=yes -o ServerAliveInterval=15 -o ServerAliveCountMax=3 -i <private key> fbm-tunnel@<host>`.
  Local port 15433 so it can never collide with the pgAdmin tunnel on 15432.
- **Tunnel lifecycle:** started on demand for one ingest or one Price Guide refresh (not a permanent service); the
  app waits for the local port to accept connections (bounded, a few seconds), runs its statements, closes the
  connection, then ends the `ssh` process. The process is placed in a Windows job object with
  kill-on-close, so if the app crashes or is killed the tunnel dies with it; a stale tunnel is also killed at next
  start. `ExitOnForwardFailure` plus the keepalives make a dead link fail fast instead of hanging. Any failure =
  "database unavailable", never an error in Finalize.
- **Host key:** pinned (`StrictHostKeyChecking=yes` with a known-hosts entry created once by Jack).
- **Consequences for other applications on the Dell:** one extra Linux account and one file of public keys; no
  `sshd_config`, UFW, PostgreSQL or Tailscale change; BinTracker is unaffected and has no obligation to use SSH.
- **Test matrix for the day it is approved (proposed, not run), each from a PC with an authorised key:**
  F1 `-N -L` to `127.0.0.1:5432` works and psql connects. F2 `-L` to any other port (for example 22 or 5433) is
  refused. F3 `-L` to another host is refused. F4 `-R` and `-D` are refused. F5 an interactive login / any command is
  refused. F6 `scp`/`sftp` is refused. F7 a key that was removed from the file is refused. F8 an unauthorised key is
  refused. F9 `sshd -t` and `sshd -T -C user=fbm-tunnel,host=<h>,addr=<a>` show the effective settings (read-only).
  F10 the pgAdmin launcher still works afterwards.

### 4.4 Windows 7 (answer)

Not designed for. **[Deferred compatibility decision]** The Windows 7 machine is assumed not to need PostgreSQL in the
first implementation, and the offline `.fbd` workflow there is unchanged. No third-party SSH client will be
introduced for it. If it ever needs the Price Guide, the implications (no built-in OpenSSH client, an older client
library, TLS) get presented and decided separately before any architecture change.

## 5. Client library assessment: libpq versus ODBC (D)

**Status: nothing installed or added to the repo; this is a desk assessment. No library is approved.** Evidence:

- This repository: the Win32 app is built by `build_msvc.bat` with `cl` and links only system libraries
  (`user32 gdi32 comctl32 comdlg32 shell32 ole32 winspool`), no third-party code; the C++ standard is C++17. Its
  CPU architecture is **not fixed by the script**: it depends on which "Developer Command Prompt" is used (to be
  checked, stage 0). The WinUI project declares Win32 (x86), x64 and ARM64 platforms, target Windows 10 1809+.
- PostgreSQL project's Windows page (retrieved 2026-12-01): the EDB installer for PostgreSQL 18 is tested on 64-bit
  Windows only. I did not find an official 32-bit Windows build of PostgreSQL 18 client libraries; if the Win32 exe turns out
  to be 32-bit, a 32-bit libpq would probably have to be built from source (to verify).
- The official psqlODBC downloads (ftp.postgresql.org/pub/odbc, release 18.00.0001, 2026-03-23) include both x64 and
  x86 MSIs.
- PostgreSQL security release 18.1 fixed a libpq integer-wraparound defect (CVE-2025-12818, versions
  before 18.1 affected). Any libpq we ship is ours to keep patched.

| Criterion | libpq | ODBC (psqlODBC) |
|---|---|---|
| Win32 build (`cl`, no deps today) | needs headers and import library added to the build, DLLs shipped next to the exe | needs only `sql.h`/`odbc32.lib` from the Windows SDK we already use; **no new library in the repo** |
| WinUI 3 / MSIX | DLLs must be added to the package (more files in the package, OpenSSL among them) | calls the system ODBC manager; the driver is installed on the machine, not in the package. **to verify** that a packaged app sees a system-installed driver |
| 32-bit and 64-bit binaries | official PG 18 Windows binaries are 64-bit only; a 32-bit Win32 exe needs a self-built libpq | x86 and x64 MSIs both published; install the one matching the app |
| Required DLLs | libpq plus its dependencies (OpenSSL, intl/iconv and similar, VC runtime); exact list to be read with `dumpbin /dependents` on the actual build | `odbc32.dll` ships with Windows; the PostgreSQL driver comes from one MSI, installed once on each PC that needs it |
| Deployment / installer | bundle and patch DLLs ourselves (CVE example above) | one driver install on the one PC that ingests; updated by reinstalling the MSI |
| Credential handling | connection string / password in memory, no file needed; `PGPASSFILE` avoided | connection string in memory; no DSN stored; avoid storing the password in an ODBC DSN (registry) |
| Errors and reconnection | rich: `PQerrorMessage`, SQLSTATE via `PQresultErrorField` | SQLSTATE and message via `SQLGetDiagRec`; adequate for "connect failed / serialization failure / constraint violation" |
| Parameterised statements | yes | yes |
| Test without a database | the ingest boundary (rows + SQL text) is a pure function either way; only the thin connect/execute layer needs a server, tested against `fbm_test` | same |
| Abstraction / quirks | thinnest layer | extra layer (driver manager, driver); some settings to learn (for example fetch behaviour); irrelevant for a handful of INSERT/DELETE statements |

**Recommendation (provisional, not an approval request for code):** ODBC, because it adds no library to the build,
works for whatever architecture the app is built as, and moves patching to a one-machine driver install; libpq
remains the fallback if a spike shows a psqlODBC problem. **This changes my earlier lean toward libpq**, because the
new evidence (64-bit-only official binaries, unknown Win32 exe architecture, no repo dependency today) outweighs
libpq's thinner abstraction. Before approving either: (1) stage 0 records the exe/WinUI architectures and Windows
versions on the ingest-and-display PC; (2) a throw-away spike, **outside the repository and the application**, proves connect
+ transaction + parameter insert + error code against `fbm_test` through the tunnel, run only after the roles exist
and Jack approves installing the driver on that PC. **[Needs approval: client library; nothing installed yet]**


**ODBC deployment requirements (assessment, not installed anywhere; nothing is approved):**

- *Driver:* the official psqlODBC for PostgreSQL 18, from the PostgreSQL project's download area, installed once on each
  ingest/Price Guide PC from its MSI (a silent install is possible with `msiexec /i <file>.msi /qn`, to verify). It is a
  system-level install, which an unprivileged user cannot do: it needs administrator rights on that PC.
- *Architecture must match the application:* a 64-bit process needs the 64-bit driver and a 32-bit process the 32-bit
  driver (x86 and x64 MSIs both exist). Stage 0 records the machine type of the Win32 exe and of the WinUI exe on that
  PC with `dumpbin /headers`. The WinUI project declares x86, x64 and ARM64 platforms; an ARM64 build would need an ARM64
  driver, which was not seen in the psqlODBC downloads checked (to verify, only relevant if an ARM64 PC is ever used).
- *No stored data source:* use a DSN-less connection string built at run time (driver name, `127.0.0.1`, the forwarded
  port, database, role, password read from the private file), so no password sits in the registry. The exact driver name
  string depends on the installed version (to read from the PC after install).
- *Packaging:* the Win32 exe needs only `sql.h` and `odbc32.lib` from the Windows SDK. The packaged WinUI app calls the
  system ODBC manager, so the driver must be installed on the machine; whether a packaged (MSIX) app can see a
  system-registered driver is **to verify** before the choice is approved. Neither installer is changed by this proposal.
- *Failure handling:* connect failure, timeout and constraint or serialization errors are read through `SQLGetDiagRec`
  (SQLSTATE) and mapped to "price database unavailable"; Finalize never waits on this.
- *Testing without a database:* the pure "sheet -> rows" boundary and the SQL text are unit-tested with no driver; only the
  thin connect/execute layer needs a server, and it runs only against `fbm_test`.
- libpq remains the fallback with the findings in the table above; neither library is final until the Win32 and WinUI 3
  deployments are checked on the real PC.

## 6. Ingestion design (E)

Kept: one transaction per trading day (delete the day, insert it), safe to repeat; **one active writer** (6.7), so no
advisory locks and no multi-writer machinery; connection limits 2 (app) and 1 (owner) as resource protection only; Finalize never waits on or fails
because of PostgreSQL; a source file that the strict loader rejects (including a kgs value with more than one decimal
place) is skipped and reported, never altered or partly ingested.

### 6.1 Finalize date, entry dates, timestamps (from BUSINESS_RULES.md, DATA_FORMATS.md and the code)

**The Finalize date is the operator-selected trading day.** When staff click Finalize Day they choose the date the day
*represents* (Jack, 2026-12-01): Saturday's sales entered and finalized on a Monday are finalized **as Saturday**, and
their rows are dated Saturday; Monday's sales are part of Tuesday's sale and are finalized and dated as Tuesday. It is
**not** the moment Finalize was performed. The prompt's default is today's date (or the date in the open file's name),
so the operator has to change it; a forgotten change is a plausible source of accidental mismatches (below).

| Concept | What it is | Use in this design |
|---|---|---|
| **Finalize date** (`FINALIZED=`, file name) | operator-selected trading day of the file/session | **identity of the finalized file and of an ingested day** (`fbm.sheet` key); decides which previous version a changed file replaces; **not** the Price Guide axis |
| **Entry date** (`Entry.date`, per row) | the date the operator gave each entry; the date picker supplies one for every new entry; older files may hold none | **the Price Guide time axis**; stored per row as `entry_date`, kept **empty (NULL) when empty** |
| Time Finalize was performed | **not recorded anywhere in the file** | not available; `ingested_at` is when PostgreSQL received it, not when it was finalized |
| File modification time | not used by the application | **not used** for identity, change detection or ordering |
| Correction / re-finalization | re-finalizing a date overwrites the same file after a confirm prompt and **no earlier version is kept** (verified, 4.1c); the file does not record that it was corrected; un-finalizing leaves the history file untouched | seen only as a changed fingerprint; recorded by `ingest_log` and, across PCs, by the process in 4.1b |

**What ingestion does with both dates.** It stores the Finalize date as the day's key and every row's entry date as
data, **rewrites neither**, never substitutes one for the other, and **reports** every day in which any entry date differs
from the Finalize date (count of such rows and the dates involved), so mismatches are visible without being altered.

**Entry date differing from the Finalize date - needs investigation before a policy is chosen [Open].** The intended
practice is that they agree. Repository evidence points both ways: BUSINESS_RULES.md (v0.9.62-63) records that a sheet
"can hold more than one entry date" and that the app only *asks* before adding an entry whose date is not already on the
sheet (a confirmation, never a block), and nothing in Finalize compares entry dates with the chosen Finalize date. So a
mismatch may be (a) a **legitimate historical exception** (a sheet deliberately balanced as one day with more than one
date, as the older rule allowed), or (b) an **accidental date-entry error** (the Finalize default of "today" not changed;
a wrong date picked for an entry). They cannot be told apart from one file alone. Stage 0 therefore measures, per file,
how many rows differ and how (all rows differ by the same offset, which suggests a forgotten Finalize date; a few rows
differ, which suggests a mixed sheet or a single typo). Options, none chosen: **permit and report** (the default
behaviour above), **warn at Finalize** (an application change, not made here), or **reject at ingest**. Whichever is
chosen, existing `.fbd` data is not rewritten and the ordinary Finalize workflow is not blocked by this document.

**Rows with no entry date (older files) - unresolved; nothing is assumed.** They are **preserved as missing** (`NULL`),
never given the Finalize date, never reconstructed, never discarded, and their files are still ingested. The current-file
rule (every new entry has a date) is distinct from this historical limitation: the loader accepts an empty date, and
this document does not change that. Practical options and their consequences for Price Guide accuracy:

| Option | What the Price Guide does | Consequence |
|---|---|---|
| 1. Retain but omit from date-specific results | such rows are kept and counted in a review list, and left out of any query that needs a date | accurate but incomplete history for old files; the gap is visible |
| 2. Approved historical fallback | use the Finalize date for those rows only, **shown as derived** (never mixed silently with real entry dates) | more history, but wrong for Saturday-on-Monday style sheets, so a stated, approved approximation |
| 3. Operator repair | Jack supplies the real dates for the affected files, which are corrected and re-finalized as new source revisions through the normal correction path (Unfinalize, correct, Re-finalize the whole day; 4.1b) | most accurate; manual work proportional to how many files are affected |
| 4. Exclude whole files that contain any dateless row | the day is not in the Price Guide at all | simple, but discards usable rows in a partly dated file; not recommended |

**[Open]** Stage 0 counts the files and rows affected. The decision is Jack's and is not made here.

### 6.2 Operation A - incremental ingestion and repair (the routine operation)

Runs after Finalize (best effort), at start-up and from a Tools menu item.

1. List the single conflict-free source collection (4.1); parse each `*.fbd` with the strict loader; build each day's rows and fingerprint (6.5).
2. Read `fbm.sheet` (date, fingerprint, fingerprint version) from the connected database.
3. Day absent in the database -> insert it. Day present with a different fingerprint or fingerprint version -> replace
   it (delete and re-insert, one transaction). Day present with the same fingerprint -> nothing.
4. **Replaces a day only with the file now in the authoritative source collection**, which changes only through an
   approved action (4.1b), so an ingest never silently prefers one revision over another. **Never deletes anything the source does not show.** A day that is in the database but not in the source it can see
   is only **reported** ("database-only day"); it is kept, because the source may simply be incomplete or unreachable.
5. Reports discrepancies (database-only days, unreadable files, name/`FINALIZED=` mismatches, two source files for the
   same day) and continues with the rest; it works with only part of the archive available.
6. Writes one `fbm.ingest_log` row per insert or replace, in the same transaction.

### 6.3 Operation B - full authoritative reconciliation (explicit, rare, attended)

Used to make PostgreSQL an exact reconstruction of the `.fbd` archive, including removing days that no longer exist in
it. It never runs automatically.

1. **The authoritative source collection is named by the operator** (folder or folders), not inferred.
2. **Completeness gate.** The command stops if a named location is unreachable or empty, or if any file in it fails to
   parse (an unparseable day makes the collection incomplete: that day is "unavailable", not "removed"). Counts of files
   and days are shown and the operator confirms by typing the number of source days found.
3. **Compare** source days with database days and list five groups: *missing* (source only), *changed* (fingerprints
   differ), *duplicate/conflicting* (same finalized date in more than one source, or file name differing from
   `FINALIZED=`), *database-only*, *unreadable*.
4. Missing and changed days are applied exactly as in operation A.
5. **Database-only days are never deleted by default.** A separate, explicit step lists them and deletes them only if
   the operator types the exact count and the word DELETE; each deletion writes an `ingest_log` row (date, old
   fingerprint, entry count, note). If the gate in step 2 did not pass, the deletion step is unavailable.
6. **Unavailable versus intentionally removed:** a missing file cannot tell you which it is. The application never
   concludes a day was removed; only the operator, after a passed completeness gate, can say so, and the log keeps what
   was removed.
7. **Comparison without risk:** the same operation can be run against a fresh scratch database (everything is "missing"
   and gets inserted), then scratch and live are compared per day by fingerprint, read-only on live. This is also how a
   restored dump is verified (section 7).

No generic reconciliation framework: one command, one report, one confirmation, one log table.

### 6.4 One environment identity per database

```
CREATE TABLE fbm.environment (
    singleton     boolean     PRIMARY KEY DEFAULT true CHECK (singleton),   -- only one row can ever exist
    env           text        NOT NULL CHECK (env IN ('test','live','scratch')),
    restored_from text        CHECK (restored_from IN ('test','live')),     -- set only when a restore was deliberately re-labelled
    set_at        timestamptz NOT NULL DEFAULT now()
);
```
- *The schema enforces at most one row:* the `singleton` primary key with `CHECK (singleton)` permits one row and no
  more. It does **not** by itself guarantee that a row exists.
- *Recognised values only:* the `env` check.
- *Exactly one valid row is required by the software, and failure is closed:* provisioning (migration 0001, run by the
  owner role) inserts the one row (`test` in `fbm_test`, `live` in `fbm_live`). The application at start-up, the migration
  runner before every migration, and every administration command first read `fbm.environment` and require **exactly one
  row with a recognised value equal to the expected environment**; zero rows, more than one, an unrecognised value or a
  mismatch with the connection file all stop the operation with an error and change nothing.
- *Runtime cannot change it:* the app role holds only `SELECT` on `fbm.environment` and `fbm.schema_migrations`, by
  explicit grants (there are no default privileges to revoke from); tests T7 and T19 prove it. Only the owner role (and
  `<ADMIN LOGIN>`, in a scratch database it owns) can change it.
- *Every destructive command independently verifies the pair* (database name, marker), read from the live connection:
  `fbm_test` <-> `test`, `fbm_live` <-> `live`, `fbm_scratch_*` <-> `scratch`. Anything else (including a restored
  `live` marker inside a database whose name contains `scratch`) is treated as **live-class** and destructive commands
  refuse. The name alone never makes a database disposable.
- *Restore drill:* the restored database arrives with `env = 'live'`. The restore procedure (a) reads and displays it and
  stops unless it is exactly one row reading `live` or `test`, (b) then runs the single deliberate statement
  `UPDATE fbm.environment SET restored_from = env, env = 'scratch' WHERE env IN ('live','test')` and checks it changed
  exactly one row, (c) re-reads and checks the pair. Real disaster recovery into a **new `fbm_live`** keeps `live`
  because the name matches, and runs no relabelling.

### 6.5 What the database records, and how the ingester decides (the database is authoritative)

```
fbm.sheet      (finalized_date date PRIMARY KEY, source_name text NOT NULL,
                source_fingerprint text NOT NULL CHECK (length(source_fingerprint) = 64), fingerprint_version smallint NOT NULL,
                entry_count int NOT NULL CHECK (entry_count >= 0), app_version text, ingested_at timestamptz NOT NULL DEFAULT now())
fbm.entry      (finalized_date date NOT NULL REFERENCES fbm.sheet ON DELETE CASCADE, line_no int NOT NULL,
                supplier text NOT NULL, species text NOT NULL, kgs numeric(9,1) NOT NULL CHECK (kgs >= 0),
                price numeric(12,4) NOT NULL CHECK (price >= 0), entry_date date /* NULL = the file had no date; never filled in */,
                price_flagged boolean NOT NULL,
                PRIMARY KEY (finalized_date, line_no))
fbm.ingest_log (id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY, at timestamptz NOT NULL DEFAULT now(),
                action text NOT NULL CHECK (action IN ('insert','replace','delete')), finalized_date date NOT NULL,
                old_fingerprint text, new_fingerprint text, old_entry_count int, new_entry_count int,
                source_label text, ingest_host text, note text)
```
`ingest_log` has no foreign key (it must outlive a deleted day). The ingest process, as `fbm_app_<env>`, is the only
writer and may only `SELECT` and `INSERT` (append-only; `UPDATE` and `DELETE` are never granted). `ingest_host` and
`source_label` identify the machine that ran the ingest and the source collection it read.

**The fingerprint** is SHA-256 (planned as Windows CNG `bcrypt.dll`; built in 0.28.0 as a portable SHA-256 in `src/core/SalesRows.h` instead, same result, no new dependency and testable without Windows) of a **canonical text** built by the same
function that builds the rows, so the fingerprint and the stored rows cannot drift apart. The canonical text is the
tag `FBMFP1`, the finalized date, then for every entry row in file order: supplier, species, kgs as one-decimal text,
price as four-decimal text, entry date (ISO or empty), flagged (0/1), separated by a control character, UTF-8,
LF-terminated. It therefore represents exactly: the day's identity, every quantity and price, names, entry dates, the
flag and row order - everything the Price Guide can show. It excludes the header lines (Debtor/Cash text, draft
fields), notes, book labels, the typed kgs expression, line-ending style, a BOM and file times. `fingerprint_version`
changes if the definition ever changes, which makes every day look "changed" once and re-ingests it.
*Why not raw file bytes:* hashing bytes is simpler and acceptable, but any harmless edit (a note, the Debtor box text, an
editor changing line endings or adding a BOM) would look like a corrected day and trigger a pointless replace; the
canonical text costs one small function that is unit-tested without a database.

**Decisions made from the database, not from a local file:**

| Question | How it is decided |
|---|---|
| Is the day present? | a row in `fbm.sheet` for that finalized date |
| Which source revision was ingested? | its `source_fingerprint` and `fingerprint_version` |
| Has the source changed? | recomputed fingerprint differs from the stored one |
| Is re-ingestion needed? | day absent, or fingerprint or version differs |
| Did an interrupted attempt commit? | do not guess: the next run reads the row; same fingerprint = it committed, otherwise it did not and the day is retried |
| Was the database replaced, recreated or restored from an older backup? | needs no special detection: its rows are what they are, so a restored older database lacks newer days or holds older fingerprints and the ingester re-ingests them. Completed source days can never be skipped because of anything outside the database |
| Is it the intended environment? | the private connection file names the expected database and environment; on connect the application reads `current_database()` and `fbm.environment` and refuses to write unless both match; a missing identity row is also refused |

**The local `pg_ingest.txt` file from revision 2 is eliminated.** The comparison needs one small query (a few hundred or
thousand rows at most), so there is nothing to cache; a local file could only be wrong. "Pending" is therefore computed,
survives restarts for free, and when the database cannot be reached the application says "not checked" instead of
showing a stale count. No durable queue, no coordination.

### 6.6 Numeric precision (checked against the code)

| Value | Evidence in the repository | Column |
|---|---|---|
| **kgs** | one decimal place enforced at entry and at load (v0.25.15, Jack's rule); `ValidateWeightKg` also requires `>= 0` and `<= 10,000`; stored in the file as `ToFixed(kgs,4)` (so `13.8000`) | `numeric(9,1)`, `CHECK (kgs >= 0)` (the smallest sufficient type is `numeric(6,1)`; `(9,1)` leaves headroom if the 10,000 limit is raised) |
| **price** | `ValidatePriceDollars` requires `>= 0` and `<= 250`; the entry form does not limit decimals; displayed to 2 dp; written to the file by `ToFixed(price,4)` | `numeric(12,4)`, `CHECK (price >= 0)` (smallest sufficient `numeric(7,4)`; `(12,4)` retained as approved) |
| **line amount** | `kgs * price`: both non-negative, so never negative; maximum 10,000.0 x 250.0000 = 2,500,000 | **not stored**; computed in SQL as an exact decimal (scale 5) |
| **totals** | up to `kMaxEntryRecords` (100,000) rows per sheet, about 2.5e11 worst case; SQL `SUM` of `numeric` has no fixed precision, so totals cannot overflow | not stored |
| negative quantities | impossible for entries (both validated non-negative). Debtor/Cash book text can contain negative terms but is **not** ingested | n/a |

*Where rounding happens:* (1) price is rounded to four decimals once, when the application writes the file; (2) kgs is
now refused unless it is already a whole tenth, so nothing is rounded for it; (3) the ingester copies the file's decimal
text exactly into `numeric`, never through a binary double, and rounds nothing; (4) display rounds (1 dp kgs, 2 dp
money). A historical value is therefore never altered by ingestion; a file the loader rejects is reported, not repaired.
Price Guide amounts shown to two decimals may differ by a cent from the app's own double-arithmetic totals in rare
rounding cases; the app's balance check stays authoritative.
*Not yet measured:* the largest and most precise values in Jack's real files (none are in the repository, by design).
They already satisfy the load-time ceilings if the app opens them. Stage 0 includes a read-only scan on Jack's PC to
report the observed maximum kgs and price and the number of prices with more than two or four decimals. **[Needs
approval: confirm `numeric(9,1)` / `numeric(12,4)` after that scan]**

### 6.7 One active ingestion writer (initial release)

**The initial design has one designated ingestion process, run from one PC. Multiple active writers are not supported.**
This is an operating arrangement. **It is not enforced by the database**, and this document does not claim it is.

- *A connection limit is resource protection, not writer exclusion.* `fbm_app_<env>` allows 2 connections so a
  runaway process cannot exhaust a small shared server and so the ingest PC can read while it ingests. A role with two
  permitted connections can perform competing writes, so the limit proves nothing about there being one writer.
- *What establishes the arrangement:* the designated ingestion process, and access to its credentials: the
  `fbm_app_<env>` password lives in one private connection file on one PC and is not copied elsewhere (moving the
  ingest role means moving the file). This is custody and procedure, backed by audit: each `ingest_log` row records the
  ingest host, so a run from an unexpected machine is visible afterwards. It is not a technical lock.
- *The process detects and reports unexpected conflicting source revisions* (two different originals for one trading
  day, a changed file for a day already ingested, a database day whose fingerprint matches no source): it reports and
  stops for that day; it does not choose. **No automatic last-writer-wins behaviour is permitted.**
- *What the single ingester does:* ordinary per-day transactions; safe to retry; replaces a day only with the file now
  in the authoritative source collection (4.1b); confirms the expected environment at connect (6.4); detects change by
  the stored fingerprint (6.5); tolerates PostgreSQL being down; after an interrupted or uncertain commit it re-reads
  the day's row and either finds the new fingerprint (committed) or retries.
- *Not added:* advisory locks, distributed coordination, a queue, a lease, or a service framework for hypothetical extra
  writers. If a **demonstrated** risk ever requires exclusive-writer enforcement, the smallest appropriate safeguard
  will be documented for separate approval; none is proposed now.

## 7. Backups, recovery, environment safety (F)

Three different things, kept apart:

1. **The `.fbd` source files (irreplaceable).** `history\`, `backups\` and named files on the PC(s) that hold them.
   Not a PostgreSQL concern, but a rebuild is only as good as these. Recommendation: a copy outside that PC and
   outside the Dell, kept for a long time (history is never pruned by the app). Verification: the app's own loader can
   open a restored file; the verify report (below) compares hashes. **Destination not chosen - Jack decides.**
2. **PostgreSQL logical backups.** `pg_dump -Fc --no-owner --no-privileges` of the single database `fbm_live`
   (never `pg_dumpall`, which would include BinTracker's roles and password hashes). Taken as `fbm_app_live` (it
   has SELECT), so no extra role - **to verify:** `pg_dump` also reads sequence state, and the runtime role is deliberately granted no sequence privilege (T8); if the dump fails on the `ingest_log` identity sequence, the safe alternative is to dump as the owner role (a separate decision), not to widen the runtime role. Recommended style: a client-side pull from the ingest-and-display PC over the same
   tunnel, so **nothing is scheduled or mounted on the Dell**. Retention suggestion: 7 daily, 4 weekly, 6 monthly
   (dumps will be small). Failure reporting: the script writes a dated status file and the app shows "last
   PostgreSQL backup: N days ago" after 2 days. **[Needs approval: destination, schedule, any scheduled task, installing
   the client tool `pg_dump`]**
3. **Role and privilege definitions.** One repo script, `db/roles_and_grants.sql`, containing role creation (no
   passwords), the explicit grants in 3.2/section 8 and the T1-T15 inspection checks. That script, not a dump, is how roles are
   recreated on a replacement server.

**Recovery cases:**

| Case | Procedure |
|---|---|
| A day's source file missing or unreadable | incremental ingest reports it and keeps what the database has; the database copy (and the latest dump) may then be the only record of that day, which is exactly why deleting database-only days needs the explicit reconciliation step (6.3) |
| Interrupted ingest | nothing to repair: the next run compares fingerprints (6.5) and retries; repeating is harmless |
| Database lost or damaged | recreate roles and databases from the repo script, run migrations, run incremental ingest from the authoritative `history\` (preferred), then verify; or `pg_restore` the latest dump if source files are gone |
| Database restored from an older dump | the ingester simply sees fewer or older days and fills them in; no local state can hide a day |
| Replacement server | install PostgreSQL 18, run the role/database/migration scripts, ingest or restore, change the host in the private connection file |
| Verifying recovered history | run reconciliation against a fresh scratch database and compare scratch with the recovered database per day by fingerprint, plus per-day entry counts (read-only on both); list days present in one and not the other |

**Restore drills never use `fbm_test` or `fbm_live`.** A dedicated disposable database, `fbm_scratch_<yyyymmdd>`, is
created fresh by `<ADMIN LOGIN>` (which owns it; no `fbm_` role owns it) with `REVOKE CONNECT ... FROM PUBLIC` at
creation, so no `fbm_` role can connect. The script refuses to run if that name already exists.

*Restore sequence (documentation only; nothing here is executed).*
1. Create the scratch database as `<ADMIN LOGIN>` (stage 7 commands) and revoke `PUBLIC` connect.
2. `pg_restore` with `--no-owner --no-privileges` into `fbm_scratch_<date>` as `<ADMIN LOGIN>` (exact commands, with host, port and user for each execution location, are in stage 7 of section 8). With these two options the
   dump's `OWNER TO` and `GRANT` lines are skipped, so every restored object is **owned by the connecting role
   (`<ADMIN LOGIN>`)** and **carries no privileges for any other role** (there are no default privileges to bring along).
   The restored `fbm` schema is created by the restore.
3. **No ownership adjustment is needed or made.** A scratch database containing restored live data is administered only
   by `<ADMIN LOGIN>` through SQL; the `fbm_` roles have neither `CONNECT` nor table rights there, which is the intended
   state. Do not run `ALTER ... OWNER TO fbm_owner_*` and do not grant any `fbm_` role access to a restored database.
4. Inspect the identity (6.4): exactly one `fbm.environment` row, reading `live` or `test`; relabel to `scratch` in one
   deliberate statement; re-check.
5. Verify per-day fingerprints and entry counts with read-only SQL as `<ADMIN LOGIN>`; drop the database by hand when
   finished.

*Rebuild-from-source scratch (comparison of a rebuilt database against live).* A fresh scratch database is created and
owned by `<ADMIN LOGIN>`; migrations are applied as `<ADMIN LOGIN>` (so objects are owned by it); the identity row is
inserted as `scratch`. Because the ingester must connect with a runtime-style role (never `<ADMIN LOGIN>`), the scratch
database receives **`fbm_app_test` only**: `CONNECT` on that database, `USAGE` on schema `fbm`, and the same explicit
table grants as 3.2. **The live runtime role is never granted access to any scratch database.** Everything is removed by
dropping the database. The comparison reads each database separately (the rebuilt one as `fbm_app_test`, live as
`fbm_app_live`, `SELECT` only) and diffs `(finalized_date, fingerprint, entry_count)` outside the database.

**Destructive operations, by where they are allowed:**

| Operation | Where | Guard |
|---|---|---|
| Incremental ingest (replaces changed days, never deletes) | `fbm_test`, `fbm_live` | connect-time check: `current_database()` and `fbm.environment` match the connection file |
| Reconciliation, apply missing/changed | `fbm_test`, `fbm_live`, scratch | same check, plus the completeness gate and typed count (6.3) |
| Reconciliation, delete database-only days | the database the operator names | gate passed, exact count and the word DELETE typed, every deletion logged |
| Test reset / fixtures, permission tests T17-T19 (classes W and M) | **`fbm_test` only** | refuse unless name = `fbm_test` and marker = `test`; test code never reads the live connection file |
| Drop and recreate a database | **never by the app or scripts**; only by Jack, by hand, in a controlled administration session | not automated anywhere |
| Restore drill | `fbm_scratch_*` only, and only a database whose marker is `scratch` or was just relabelled by the 6.4 procedure | fresh database, no application access |

## 8. Proposed setup commands, classified by readiness (D) - documentation only, NOT executed

Nothing here has been run, and **this section is not an executable runbook.** Read each stage's classification first.
**No password appears in any command**; passwords are typed at a prompt. Each stage is approved separately (section 11).
The names `fbm_*` are checked for availability in the section 12 inventory first.

**Four activities are kept apart:** *database provisioning* (roles and empty databases, by `<ADMIN LOGIN>`, section 8
stage 2), *schema migration* (objects and grants, by the environment's owner role, stage 3, to be written as numbered
migration files in the repository), *application ingestion* (the Fish Balance application as `fbm_app_<env>`, never SQL
typed here, section 6) and *scratch-restore verification* (a disposable database administered by `<ADMIN LOGIN>`,
stage 7). `<ADMIN LOGIN>` is an **administration** identity only; it is never used as the application's runtime identity.

| Stage | What it is | Readiness | Where it runs |
|---|---|---|---|
| 0 | read-only inventory | **prepared** (section 12); not executed | split by machine in section 12 |
| 2 | provisioning: four roles, two databases, database-level isolation | **scripted as `tools/stage2_dell.sh` (check / create / passwords / verify / undo) and rehearsed on PostgreSQL 16 in the workspace, including undo; not yet run on 18.7** (role-membership and `SET ROLE` behaviour marked "to verify"); interactive (`\password` prompts), so not a non-interactive script | see "Where commands run" below |
| 3 | schema, identity table, explicit grants | **illustrative only - NOT a complete or executable migration procedure.** It shows the privilege design; the real tables (`sheet`, `entry`, `ingest_log`, section 6.5) are placeholders here and the migration files do not exist yet (implementation stage 4, section 11) | as the owner role, same two routes |
| 7 | scratch restore | **reviewable; needs a `pg_restore` client** (not installed anywhere yet) and an approved dump location | on the Dell, or on a Windows PC through the tunnel |

**Where commands run - do not assume the pgAdmin tunnel is up.** Two different execution locations exist, and every
command below names its own endpoint:

| Location | Endpoint to use | Precondition |
|---|---|---|
| **A. On the Dell** (Linux shell) | `-h 127.0.0.1 -p 5432` (TCP loopback, password authentication; the local-socket peer authentication path is not relied on) | Jack at the Dell or in an SSH session to it; client tools (`psql`, `pg_restore`) are installed with the server there |
| **B. On the Windows PC through the existing admin tunnel** (PowerShell) | `-h 127.0.0.1 -p 15432` | **the Windows OpenSSH tunnel must be running first**; if a command fails to connect, **stop** - do not start, change or recreate the tunnel as part of these stages. Needs `psql` / `pg_restore` installed on that PC, which is **not yet approved** |

**Stage 0 - read-only inventory:** prepared in **section 12** (per step: machine and shell, what is collected, elevation, whether it can modify anything, what is retained, how sensitive data is excluded). Not executed; needs separate approval.
**Stage 2 - provisioning (needs approval), `<ADMIN LOGIN>` in database `postgres`, interactive psql at location A or B above:**

```
-- 2a. roles (no passwords here)
CREATE ROLE fbm_owner_test LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE NOREPLICATION NOBYPASSRLS CONNECTION LIMIT 1;
CREATE ROLE fbm_owner_live LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE NOREPLICATION NOBYPASSRLS CONNECTION LIMIT 1;
CREATE ROLE fbm_app_test   LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE NOREPLICATION NOBYPASSRLS CONNECTION LIMIT 2;
CREATE ROLE fbm_app_live   LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE NOREPLICATION NOBYPASSRLS CONNECTION LIMIT 2;
-- 2b. passwords, typed at the prompt (never on a command line)
\password fbm_owner_test
\password fbm_owner_live
\password fbm_app_test
\password fbm_app_live
-- 2c. let <ADMIN LOGIN> create databases owned by them (temporary; to verify on PG 18.7)
GRANT fbm_owner_test TO <ADMIN LOGIN> WITH INHERIT FALSE, SET TRUE;
GRANT fbm_owner_live TO <ADMIN LOGIN> WITH INHERIT FALSE, SET TRUE;
-- 2d. databases (locale only if the section 12 inventory shows en_AU.UTF-8 exists)
CREATE DATABASE fbm_test OWNER fbm_owner_test TEMPLATE template0 ENCODING 'UTF8' LOCALE 'en_AU.UTF-8';
CREATE DATABASE fbm_live OWNER fbm_owner_live TEMPLATE template0 ENCODING 'UTF8' LOCALE 'en_AU.UTF-8';
-- 2e. database-level isolation (these two databases only; nothing on shared databases).
--     Only the owner may change a database's privileges, so act as the owner for these lines.
SET ROLE fbm_owner_test;
REVOKE ALL ON DATABASE fbm_test FROM PUBLIC;
GRANT CONNECT ON DATABASE fbm_test TO fbm_app_test;
RESET ROLE;
SET ROLE fbm_owner_live;
REVOKE ALL ON DATABASE fbm_live FROM PUBLIC;
GRANT CONNECT ON DATABASE fbm_live TO fbm_app_live;
RESET ROLE;
-- 2f. remove the temporary membership
REVOKE fbm_owner_test FROM <ADMIN LOGIN>;
REVOKE fbm_owner_live FROM <ADMIN LOGIN>;
-- 2g. verify: T1-T15 (class I) from section 3.5 on each new database; T16 (class N) as described there
```
(If `SET ROLE` is refused in 2e, stop and review: the alternative is to run 2e logged in as the owner role, as stage 3
does. `fbm_owner_*` keep CONNECT because they own their database.)

**Stage 3 - schema, grants and environment identity (needs approval), once per environment, logged in AS the owner role. ILLUSTRATIVE: this is NOT a complete or executable migration procedure - the price-history tables below are comments only; the real numbered migration files do not exist yet:**
```
psql -h 127.0.0.1 -p 15432 -U fbm_owner_test -d fbm_test      (password at the prompt)
```
```
REVOKE ALL ON SCHEMA public FROM PUBLIC;          -- this database's public schema only
CREATE SCHEMA fbm;                                 -- owned by the connected role
GRANT USAGE ON SCHEMA fbm TO fbm_app_test;
-- NO "ALTER DEFAULT PRIVILEGES": every table below is granted explicitly, so nothing is granted by accident.
CREATE TABLE fbm.environment (
    singleton boolean PRIMARY KEY DEFAULT true CHECK (singleton),
    env text NOT NULL CHECK (env IN ('test','live','scratch')),
    restored_from text CHECK (restored_from IN ('test','live')),
    set_at timestamptz NOT NULL DEFAULT now());
INSERT INTO fbm.environment (env) VALUES ('test');          -- 'live' in fbm_live
GRANT SELECT ON fbm.environment TO fbm_app_test;
CREATE TABLE fbm.schema_migrations (version int PRIMARY KEY, description text NOT NULL,
    applied_at timestamptz NOT NULL DEFAULT now(), checksum text NOT NULL);
GRANT SELECT ON fbm.schema_migrations TO fbm_app_test;
-- the price-history tables (full definitions in 6.5) are created by migration 0001, each followed by its own grants:
--   GRANT SELECT, INSERT, DELETE ON fbm.sheet TO fbm_app_test;
--   GRANT SELECT, INSERT, DELETE ON fbm.entry TO fbm_app_test;
--   GRANT SELECT, INSERT         ON fbm.ingest_log TO fbm_app_test;     -- append-only
```
(`psql -h 127.0.0.1 -p 15432 ...` above is location B and needs the tunnel running; at location A use `-h 127.0.0.1 -p 5432`. Interpret the commented lines as the *intent* of migration 0001, not as SQL to paste: their column definitions are in 6.5 and the migration runner and file set are implementation work, not designed or written here.)
and for live: connect as `fbm_owner_live` to `fbm_live`, use `fbm_app_live` and `'live'`. Application SQL always uses
schema-qualified names and the app's connection sets `search_path = fbm` itself (no role-level setting needed). In the
real flow all of the above is migration 0001 and later migrations; they are shown here to make the privilege design
concrete. Each future migration states the grants for the tables it creates and nothing else. Then run the matrix in 3.5:
T1-T15 (class I) on both databases, T16 (class N) as described, and T17-T19 (classes W and M) on `fbm_test` only.
**Stage 7 - restore drill (needs approval), `<ADMIN LOGIN>`; the full sequence and the ownership reasoning are in section 7. Reviewable, not executed; requires a `pg_restore` client and an approved dump file:**

*Create the scratch database* (psql as `<ADMIN LOGIN>` connected to database `postgres`; location A or B above):
```
CREATE DATABASE fbm_scratch_20261201 OWNER <ADMIN LOGIN> TEMPLATE template0 ENCODING 'UTF8';  -- name must not already exist
REVOKE CONNECT ON DATABASE fbm_scratch_20261201 FROM PUBLIC;
```
*Restore into it - location A, on the Dell (Linux shell; the dump file must be on the Dell):*
```
pg_restore -h 127.0.0.1 -p 5432 -U <ADMIN LOGIN> -d fbm_scratch_20261201 --no-owner --no-privileges -W <dump file on the Dell>
```
*Restore into it - location B, on a Windows PC through the admin tunnel (PowerShell; the tunnel must already be running):*
```
pg_restore -h 127.0.0.1 -p 15432 -U <ADMIN LOGIN> -d fbm_scratch_20261201 --no-owner --no-privileges -W <dump file on this PC>
```
`-W` forces the password prompt. The target is the scratch database, never `fbm_test` or `fbm_live`. These commands
use `<ADMIN LOGIN>` because they administer a throw-away database; **no application or ingestion process ever uses it.**
```
-- psql as <ADMIN LOGIN>, connected to fbm_scratch_20261201 (same host/port as the restore).
-- inspect and recognise the identity: must be exactly one row reading 'live' or 'test', otherwise STOP
select count(*) as rows, min(env) as env, min(restored_from) as restored_from from fbm.environment;
-- then, as one deliberate statement (must report UPDATE 1):
UPDATE fbm.environment SET restored_from = env, env = 'scratch' WHERE env IN ('live','test');
select current_database(), env, restored_from from fbm.environment;   -- must read scratch / (live or test)
```
Then verify per-day fingerprints read-only, and (manually, by Jack) `DROP DATABASE fbm_scratch_20261201` when finished. No
script drops a database. The name `fbm_scratch_*` alone never makes a database disposable; the marker does (6.4).

## 9. Independence from BinTracker, and what can be eliminated (G)

- Fish Balance creates nothing for BinTracker: no databases, roles, schemas, tables or credentials; shares no tables,
  authentication or settings; changes no cluster configuration; imposes no SSH, API, firewall or deployment
  requirement; touches no BinTracker code or its SQLite. It does not assume BinTracker will use ODBC/libpq, its
  migrations or its tunnel. No `pg_dumpall` or cluster-wide backup: only `pg_dump` of `fbm_live`.
- **Isolation limits (Model A):** the four-role model isolates the two Fish Balance databases from each other and from
  the application's own runtime. It does **not** protect against a PostgreSQL superuser (the `postgres` role), against an
  operating-system administrator on the Dell (who can read the data files and `authorized_keys`), or against
  `<ADMIN LOGIN>`, which holds ADMIN OPTION on the `fbm_` roles it created and can grant itself access to them. Roles
  and default `PUBLIC` connection rights on unrelated databases are cluster-wide (3.3).

**Components, each with the problem it solves, and what was removed or kept out:**

| Component | Verdict |
|---|---|
| Four roles, one schema, five small tables (`sheet`, `entry`, `ingest_log`, `environment`, `schema_migrations`); explicit per-table grants, **no default privileges** | kept: separate test/live credentials, least privilege, rebuildable price history, an audit trail for corrections |
| Numbered SQL migrations + one runner script | kept: repeatable, attributable schema changes |
| Local `pg_ingest.txt` pending file (revision 2) | **eliminated**: the database comparison is the record; a local file could contradict it |
| `pg_advisory_xact_lock` (revision 1) and any multi-writer retry logic | **eliminated**: one active ingestion writer, enforced by credential custody and audit (6.7) |
| Reconciliation framework / job queue / synchronisation platform | **not added**: one reconcile command, one consolidation copy-in step, one report, one `originals\` archive with one manifest file, one log table |
| Default privileges (`ALTER DEFAULT PRIVILEGES`) | **eliminated**: explicit grants in each migration are simpler to reason about and test |
| `UPDATE` privilege for the runtime role | **eliminated**: replacing a day is delete + insert |
| `fbm_read_live` read-only role | **not added yet**: becomes justified only when a PC that merely displays the Price Guide holds credentials |
| Forwarding-only SSH account and one key per PC | kept as a *possible* solution only, **not approved** |
| Server/API, extensions, pooling, ORM, tuning, a database-aware Finalize | not added |

## 10. Decision register (E)

| # | Decision | Class |
|---|---|---|
| 1 | PostgreSQL holds derived, rebuildable data; `.fbd` files remain authoritative | Approved in principle |
| 2 | Finalize works when PostgreSQL, the Dell or central storage is unavailable (save locally, copy later) | Established / Jack, 2026-12-01 |
| 3 | Ingest is transactional and repeatable per trading day | Approved in principle |
| 4 | Databases `fbm_test`, `fbm_live` | Approved in principle |
| 5 | **Model A: four roles** (`fbm_owner_test`, `fbm_app_test`, `fbm_owner_live`, `fbm_app_live`); owner = migration identity; no separate migration roles | Approved in principle |
| 6 | Plain numbered SQL migrations; no ORM; no extensions; no shared-configuration change; no tuning | Approved in principle |
| 7 | Supplier and species stay text for now | Approved in principle |
| 8 | Scratch databases for restore drills, never `fbm_test` or `fbm_live` | Approved in principle |
| 9 | `<ADMIN LOGIN>`, Tailscale and the pgAdmin tunnel unchanged and not used at runtime | Established |
| 10 | Win7 has no PostgreSQL connectivity initially | Established (planning assumption) |
| 11 | **kgs = one decimal place** (`numeric(9,1)`), enforced in app and loader since v0.25.15 | Established (Jack) |
| 12 | price `numeric(12,4)` provisional until the Stage 0 real-data scan | **Needs approval** |
| 13 | Environment identity: singleton row (at most one by constraint; exactly one valid required at start-up/migration, fail closed); runtime role `SELECT` only; destructive tools check name + marker; relabel procedure (6.4, 7) | Recommended |
| 14 | Database is the record of what was ingested; per-day canonical fingerprint; no local ingest file (6.5) | Recommended |
| 15 | Incremental ingest never deletes; reconciliation is separate, attended, gated, logged (6.2, 6.3) | Recommended |
| 16 | **Trading-day identity = operator-selected Finalize date** (file name = `FINALIZED=`); entry date is separate data, never rewritten and never replaced by the Finalize date (6.1) | Established business rule (Jack, 2026-12-01); schema Recommended |
| 17 | Price Guide time axis = **entry date**; reports of entries whose date differs from the Finalize date | **Decided** |
| 17a | Dateless historical rows: preserve as missing; options 1-4 in 6.1 | **Settled (Jack, 2026-12-18):** none expected (no test files loaded); preserve, count and disclose |
| 17b | Entry-date vs Finalize-date mismatch policy | **Settled (Jack, 2026-12-18):** allowed, with a warning on entry and at Finalise (built, 0.25.44) |
| 18 | Several PCs hold local history, one PC finalizes a given day; each has its own `history\` today; central location preferred; Finalize when central unreachable = save locally, copy later | Jack, 2026-12-01 |
| 18a | One complete authoritative finalized file per trading day; no partial Finalize; corrections = Unfinalize, edit, Re-finalize | **Established (Jack, 2026-12-01)**; no longer open |
| 18d | The current app keeps **no version history** of finalized days (verified, 4.1c); superseded-file preservation is a proposed safeguard of the future consolidation step only | **Verified fact**; safeguard Recommended |
| 18b | Conflict protection and original-file preservation: copy-in, `originals\` archive plus `manifest.csv`, identical / equivalent / conflicting, Jack decides; same-label correction auto-accept (default no); who assigns labels | Recommended; **needs approval** |
| 18c | Initial ingest PC; central location; whether `history\` lives centrally | **Settled (Jack, 2026-12-18):** central location = `/srv/fbm` on the Linux Dell (built); the loader runs on the Linux Dell |
| 19 | **One designated ingestion process** (operating arrangement, not database-enforced): credential custody, audit, conflict reporting, no last-writer-wins; the connection limit is resource protection only (6.7); no advisory locks; read-only role `fbm_read_live` only when needed | Recommended; **needs approval** |
| 20 | Forwarding-only SSH identity (4.3) | Recommended; **Jack: "not yet"**; nothing created |
| 21 | Client library | **Settled (Jack, 2026-12-18): libpq.** ODBC dropped |
| 22 | Verification matrix T1-T19, four classes I, N, W, M; T17-T19 on `fbm_test` only; T16 is class N and contacts both endpoints | Recommended |
| 23 | Backups: `.fbd` sources, `pg_dump` of `fbm_live`, roles-and-grants script; **destination, schedule, scheduled task, `pg_dump` install** | Direction: second PC or NAS share; rest **needs approval** |
| 24 | Explicit grants, no default privileges; runtime role has no `UPDATE` anywhere (3.2) | Recommended |
| 25 | Executing any command in section 8 or section 12 | Stage 0 **approved 2026-12-18**; every later stage still needs its own approval |

## 11. Implementation sequence (F)

Each stage is independently verifiable and approved separately. No stage is combined into a script with another.

0. **Read-only inventory** (section 12): source-file scan (dates, duplicates, precision), Dell catalog and SSH/UFW/Tailscale
   facts, client PC facts. No changes anywhere. This file is updated from the results.
1. **Decisions:** items 12, 17a, 17b, 18b, 18c, 19, 21, 23 of the register (some may wait).
2. **Roles and databases** (stage 2). Verify with T9, T10 and the database list. Stop on any surprise.
3. **Schema, explicit grants, environment identity** per environment (stage 3). Verify T1-T15 on both databases, T16 as class N, then T17-T19 on `fbm_test` only.
4. **Repository-only work, no server needed:** the pure "sheet -> rows + fingerprint" boundary with unit tests, migration files and runner, the consolidation copy-in step.
5. **Connectivity:** restricted key (if approved), tunnel lifecycle, ODBC deployment check on the real PC, connect to `fbm_test` only; the F1-F10 matrix.
6. **Incremental ingest wiring and reconciliation**, against `fbm_test` first, then `fbm_live`; Finalize unaffected (tested with the database unreachable).
7. **Backups and a restore drill** into a scratch database; destination chosen before live data relies on any of this.
8. **Price Guide tab** (read-only queries), after the data path is proven.

Nothing here has started. Nothing is executed until Jack approves a stage.
## 12. Stage 0 - read-only inventory plan (PREPARED, NOT EXECUTED; needs Jack's separate approval)

**Purpose:** replace assumptions with facts before any server change or code. Everything below only *reads*. Nothing
here connects to the Dell until Jack approves, creates or alters anything, installs anything, or changes the pgAdmin
tunnel. Work in small steps, each independently checkable, in this order: **A** (files, no server involved), **C**
(client facts), then **B** (the Dell). Each step can be run, reviewed and stopped on its own.

**General safeguards for every step**
- **Output** is printed to the terminal; Jack copies it for review. Nothing is written into `C:\BalancingAct\data`,
  `history\`, `backups\` or the repository, and no `.fbd` file is rewritten, normalised, migrated or repaired.
- **Sensitive data is excluded by what is asked for, not by trimming afterwards:** no passwords, keys or tokens are ever
  requested; `pg_roles` (no password hashes) is read, never `pg_authid`; the file scan prints **no supplier names,
  species names, notes or individual prices** - only file names (which are trading dates), counts, minima/maxima and
  SHA-256 hashes. `names.txt` and `client_secret.json` are never opened. Output that shows other devices' names or
  addresses (`tailscale status`) is shared only after Jack redacts them.
- **Every database step runs in a read-only session:** set once per window, `PowerShell: $env:PGOPTIONS='-c default_transaction_read_only=on'`
  or `Linux: export PGOPTIONS='-c default_transaction_read_only=on'` (a process environment variable only), so even a
  mistyped statement cannot write.
- **Do not assume files on one PC are the whole business archive** (step A7).

### A. Fish Balance source files - on **each PC that may hold finalized files** (Windows PowerShell)

| # | Machine - shell | Command or action | Collects | Elevation | Can it modify anything? | Retain | Sensitive data |
|---|---|---|---|---|---|---|---|
| A1 | each PC - PowerShell | `Get-ChildItem -Directory C:\BalancingAct\data`; check the exe's own folder too (`backups\` and a fallback `history\` can live next to the exe) | where `.fbd` files are stored | no | no (listing) | folder paths | none |
| A2 | each PC - PowerShell | `Get-ChildItem C:\BalancingAct\data\history -Filter *.fbd \| Select-Object Name,Length` | number of finalized files; first and last trading date (file names); gaps | no | no | the name list and count | none (names are dates) |
| A3 | each PC, then offline | compare the A2 lists between PCs by eye or `Compare-Object` | dates present on more than one PC | no | no | the list of shared dates | none |
| A4-A6 | each PC - PowerShell | **`tools\stage0_scan_fbd.ps1 -Path C:\BalancingAct\data -Label <PC name>`** (new, read-only, **not run, not yet tested on Windows - review first**) | per file: SHA-256, `FINALIZED=`, row count, rows with no entry date, rows whose date differs from `FINALIZED=`, distinct dates, kgs and price min/max, counts of kgs with more than one decimal, price with more than 2 and more than 4 decimals, negatives; names with more than one copy and how many distinct contents | no | no (reads files, prints only) | the CSV-style output | prints counts and numbers only, no names, notes or per-row prices |
| A7 | each PC | answer in words: is this PC's `history\` known to be complete, partial or a copy? any older drives, exports or e-mailed files? | whether the archive is complete | no | no | Jack's notes | none |

What A4-A6 answers: where files are, how many, the date range, same-date duplicates and **distinct contents for the
same date** (equal name, different SHA-256, across PCs or `history\` versus `backups\`), historical rows without
entry dates, entry dates that differ from the file's Finalize date (and whether by one fixed offset or a few rows),
actual kgs and price ranges and precision, files that would not pass the one-decimal kgs rule, and **evidence of
corrections** (several `backups\` snapshots carrying the same `FINALIZED=` date, because Unfinalize writes one - 4.1c).

### C. Network and client facts - on each candidate ingest PC (Windows PowerShell)

| # | Machine - shell | Command or action | Collects | Elevation | Can it modify anything? | Retain | Sensitive data |
|---|---|---|---|---|---|---|---|
| C1 | Jack, in words | which PC is the likely first ingestion PC; which PCs hold authoritative history; does a central storage location already exist (and its path) | decisions 18b, 18c | - | no | Jack's answers | none |
| C2 | each candidate PC - PowerShell | `[Environment]::OSVersion.VersionString` | Windows version | no | no | the line | none |
| C3 | each candidate PC - PowerShell | `Get-Command tailscale -ErrorAction SilentlyContinue`; `tailscale status` | whether Tailscale is installed and the PC connected | no | no | installed yes/no | **redact other devices' names before sharing** |
| C4 | each candidate PC - PowerShell | read the executable's machine type: `$b=[IO.File]::ReadAllBytes('<full path to FishBalanceManager.exe>'); $pe=[BitConverter]::ToInt32($b,0x3C); '{0:X4}' -f [BitConverter]::ToUInt16($b,$pe+4)` (`014C` = x86, `8664` = x64, `AA64` = ARM64); repeat for the WinUI exe if used | architecture of each executable | no | no (reads the file) | the code per exe | none |
| C5 | each candidate PC - PowerShell | `Get-OdbcDriver \| Select-Object Name,Platform` | whether a PostgreSQL ODBC driver is already installed (and 32 or 64-bit) | no | no | the list | none |
| C6 | the PC that normally runs pgAdmin - PowerShell | `Get-NetTCPConnection -LocalPort 15432 -State Listen -ErrorAction SilentlyContinue` | whether the existing admin tunnel is currently listening **locally** (this does not contact the Dell) | no | no | yes/no | none |
| C7 | each candidate PC - PowerShell | `ssh -V` | whether the OpenSSH client exists | no | no | the version line | none |

Not done in Stage 0: installing any driver, creating any account, creating or changing any SSH key or tunnel.

### B. Dell PostgreSQL server (only after A and C are reviewed)

Two ways to reach the same read-only SQL; **do not assume the tunnel is up** - if C6 shows nothing listening, either
ask Jack to start his usual pgAdmin tunnel (not changed by this plan) or run location A.
**Location A:** Linux shell on the Dell, `psql -X -h 127.0.0.1 -p 5432 -U <ADMIN LOGIN> -d postgres`.
**Location B:** PowerShell on the Windows PC with the tunnel running, `psql -X -h 127.0.0.1 -p 15432 -U <ADMIN LOGIN> -d postgres` (needs a `psql` client on that PC; if there is none, use location A). The password is typed at the prompt.

| # | Machine - shell | Statement or command | Collects | Elevation | Can it modify anything? | Retain | Sensitive data |
|---|---|---|---|---|---|---|---|
| B1 | A or B - psql | `select version(); select pg_is_in_recovery();` and, on the Dell, `pg_lsclusters` | PostgreSQL version and cluster | no | no (read-only session) | output | none |
| B2 | A or B - psql | `select datname, datdba::regrole, datacl from pg_database order by 1;` | existing databases and their database-level privileges | no | no | output | none |
| B3 | A or B - psql | `select rolname, rolsuper, rolcreatedb, rolcreaterole, rolcanlogin, rolconnlimit from pg_roles order by 1;` | existing roles incl. `<ADMIN LOGIN>`'s attributes | no | no | output | **password hashes are not in `pg_roles`** (never query `pg_authid`) |
| B4 | A or B - psql | `select roleid::regrole, member::regrole, admin_option, inherit_option, set_option from pg_auth_members;` | role memberships (PostgreSQL 16+ columns) | no | no | output | none |
| B5 | A or B - psql | `select rolname from pg_roles where rolname like 'fbm\_%'; select datname from pg_database where datname like 'fbm\_%' or datname like 'bintracker%';` | any unexpected Fish Balance objects already present (BinTracker names are only **listed**, never touched) | no | no | both results (expected empty for `fbm_`) | none |
| B6 | A or B - psql; fallback on the Dell | `show listen_addresses; show max_connections; show password_encryption; show ssl;`. `pg_hba_file_rules` is normally **superuser-only**, so `select line_number,type,database,user_name,address,auth_method from pg_hba_file_rules;` may be refused for `<ADMIN LOGIN>`; if so, on the Dell: `sudo grep -v '^[[:space:]]*#' /etc/postgresql/18/main/pg_hba.conf` | listener and authentication settings | **sudo only for the fallback** (read of a config file) | no | output | pg_hba holds no passwords; share addresses at Jack's discretion |
| B7 | A or B - psql | connect to `postgres`, then to `template1`: `select nspname, nspowner::regrole, nspacl from pg_namespace where nspname='public'; select * from pg_default_acl;` | existing privileges relevant to the proposed objects (default `PUBLIC` rights) | no | no | output | none |
| B8 | the Dell - Linux shell | `df -h /var/lib/postgresql`; `free -h`; `nproc`; `locale -a \| grep -i en_AU` | storage, memory, CPU, whether `en_AU.UTF-8` exists | no | no | output | none |
| B9 | the Dell - Linux shell | `sudo ufw status verbose`; `sudo sshd -T \| grep -iE '^(port\|listenaddress\|allowtcpforwarding\|permitopen\|passwordauthentication\|pubkeyauthentication\|authorizedkeysfile) '`; `tailscale status`; `tailscale debug prefs \| grep -i runssh` | firewall rules, SSH forwarding and key settings, whether Tailscale SSH is on | **sudo for `ufw` and `sshd -T`** | no (`sshd -T` only prints the effective configuration; neither command reloads or edits anything) | output | **redact other tailnet devices** before sharing; no keys are printed |

If a statement in B1-B7 is refused for lack of privilege, **stop and report it**; do not grant anything and do not
switch to the `postgres` superuser. (`pg_database_size` and `show data_directory` are deliberately not used: they can
require extra privileges.)

### Decisions this inventory informs
The dateless-row policy and the entry-versus-Finalize date mismatch policy (6.1); numeric limits and price precision
(6.6); whether same-date copies exist at all and the consolidation need (4.1b); the ingest PC and central location
(4.1, 18c); the ODBC deployment check (5); the SSH, firewall and `pg_hba` facts the connection design assumes (4.3).

## 13. Sales History requirements (revision 3d) - design only; nothing here is built, approved for build, or executed

Source: Jack's Sales History requirements (ROADMAP.md) and the reviewer's reply to the supplementary note. The reviewer
accepted the direction, asked for **no** summary tables, extra service or extra roles, and asked that the entry schema not
be frozen until 13.2 is settled. Classification used here: **[Settled]** (Jack decided), **[Proposed]** (this document,
awaiting Jack), **[Needs approval]** (a business-data change), **[Open]**.

### 13.1 What is settled and what is only proposed

| Item | Status |
|---|---|
| Raw name text kept, plus an application-generated `GroupKey` (computed by the app's own function, not SQL) | [Settled in principle]; provisional until the first-load check in 13.5 |
| No PostgreSQL alias table | [Settled for now]; revisit only if several PCs display Sales History |
| Mixed or combined lots (names flagged by Jack in Manage Names, including the "x" lots): never in any species' price statistics, always in supplier dollars and kg | [Settled] (Jack) |
| Price 0 = distributed (not a sale, not in price statistics); handling fees are not sales | [Settled] (Jack) |
| An optional line-type field in the `.fbd` (sale / fee / distributed) | **[Approved by Jack, 2026-12-01]**, to ship in the app before production; not yet built; database ingestion still only reserves the nullable column until the app version exists |
| Production data starts at installation; no import of earlier history; test sheets are chosen by hand | [Settled] (Jack) |
| Summary tables, another service, more roles | not required |

### 13.2 Line classification

Meaning of each type in every figure:

| Line type | Sale kg | Gross sales | Species price statistics | Reported separately |
|---|---|---|---|---|
| sale | in | in | in, subject to the mixed-lot, dated and price-above-0 rules | normal sale |
| distributed | out | out | out | distributed kg |
| fee | out | out | out | fee amount, only if wanted |

**Legacy or absent classification.** Existing `.fbd` files carry no type. The database stores what the file says and
nothing more: a nullable `line_type_stored` column (NULL = the file had no type). It does **not** guess at ingest. A
second, **derived** value is computed at query time by one documented compatibility rule: stored type if present;
otherwise price 0 means distributed and price above 0 means *sale by compatibility rule*. No fourth stored type is
needed, and an explicitly classified sale stays distinguishable from a legacy row. Consequences, stated plainly:

- A legacy handling-fee row (a small nominal price such as one placed under the holder supplier) is **indistinguishable
  from a real sale** by price and kg, so the rule cannot find it. Sales History must therefore show, whenever any
  rule-classified rows are in the result, "N rows not explicitly classified" (a count, not a warning dialog).
- Production should not contain such rows: Jack's data starts at installation, and the line-type change is intended to
  ship **before** production, with the Finalize review of holder-supplier rows (ROADMAP.md) making every such row
  explicit. Legacy rows therefore matter mainly for test files, which the manifest in 13.5 keeps out of `fbm_live`.
- If any legacy file is deliberately approved into `fbm_live`, its fee rows must be marked by hand first or accepted as
  a known inaccuracy; that is a decision for Jack at the manifest step, not a default.
- Until the `.fbd` addition is approved, the ingestion design only reserves the nullable column; it does not read a
  field that does not exist.

### 13.3 Names, aliases and mixed lots

Two separate concepts, resolved in this order at **query time**, never stored in the row: (1) **identity** - raw text,
then `GroupKey`, then the master-list alias or canonical name, giving a canonical species; (2) **classification** - does
that canonical name carry the mixed-or-combined flag. A name can resolve to a species and still be flagged. The raw
text and key are always kept, so a later change of interpretation never destroys evidence.

- **Key collisions.** `GroupKey` keeps letters and digits (Unicode-aware by the platform's `iswalnum`) in lower case, so
  two names collide only if they differ solely in case, spacing or punctuation, which is intended. Because the function
  is platform-dependent for non-ASCII text, a `key_version` is stored with each row; the database is derived, so a
  changed rule means re-deriving keys from the files. The first live-load report lists every key with more than one raw
  spelling, for Jack to look at once. [Proposed]
- **Merge or rename after finalize.** Finalized files are never rewritten; the app expands aliases from `names.txt` at
  query time, so a later merge applies to all history. A rename must carry the mixed-lot flag with the name (a test
  case); an alias of a flagged name inherits the flag.
- **Which names.txt is authoritative.** **[Settled, Jack]: one shared `names.txt` for every PC**, so every PC interprets
  history the same way. No DB-side copy is made.
- **One implementation.** The same resolution and flag rules are one shared function used by the Sales History query
  layer and by the tests that read `.fbd` files directly (13.6).

### 13.4 Calculation populations

Different figures use different rows; they are never one filtered set.

| Figure | Rows that qualify |
|---|---|
| Supplier gross sales and sold kg | sale rows, including mixed-lot names; excludes distributed and fee |
| Species price statistics (average, weighted average, highest, lowest, last price, graph) | sale rows only, price above 0, name not flagged mixed, entry date present and inside the range |
| Distributed kg | distributed rows, shown separately, never mixed into sales |
| Handling fees | in neither sales nor sold kg |
| Date-filtered results | rows with no entry date are excluded and **disclosed** ("N rows without a date left out"), counted separately from the rows eligible for the query |

Weighted average price = sum(kg x price) / sum(kg) over qualifying rows only. The validator in the loader accepts
**zero** kg and zero price and rejects negative values, so the database gets `CHECK (kgs >= 0 AND price >= 0)` and the
query returns "no data" (not an error) when the qualifying kg sum is 0; a zero-kg row neither moves any average nor
counts as the last sale. **Rounding is separate:** sums are computed unrounded, and only the final display is rounded
(money to cents, weighted price to cents, kg to one decimal). Tests compare computed figures to the app's displayed
ones with a half-cent tolerance because the app uses floating point. [Proposed]

### 13.5 First live load - approved source manifest

The first load into `fbm_live` does not ingest everything in `history\`. The app builds a **manifest list**, one line
per candidate day: trading date, source file, SHA-256, row count, and a class: **Approved legitimate / Known test /
Conflicting or duplicate / Needs review**. Nothing is pre-approved; Jack ticks the exact set and confirms it before any
row is written, and the confirmed manifest is kept (it belongs to the archive of 4.1b). A test day loaded by mistake is
removed only by the existing attended reconciliation step in 6.3 (named database, completeness gate, exact count, the
word DELETE typed, every deletion logged); the runtime role never gets DELETE and no general automatic deletion is added.
Jack has said production data starts at installation and some existing files are test sheets chosen by hand; this step
is how that choice is made safely.

### 13.6 One shared query and calculation boundary

One small application-specific boundary, no repository framework: a query description (species set, supplier set, date
range, grouping, which comparison) and a calculation function that takes a list of rows and returns the figures in
13.4. Two row sources feed the **same** calculation: rows parsed from `.fbd` files in memory (the existing doctest
suite, no database) and rows fetched from `fbm_test`. [Proposed] The database does only coarse filtering (date range and
keys); sums, weighted averages, alias expansion and the mixed-lot rule are done once, in the app, over a few hundred rows
a day (tens of thousands a year). That keeps one set of semantics instead of a SQL version and a C++ version; the cost is
fetching rows rather than pre-aggregated totals, acceptable at this volume. If SQL aggregation is ever wanted for speed,
it must be proven equal to the shared calculation on the same test data first. The test plan is built on real
Sales History calculations: species price, weighted average, supplier totals, mixed-lot exclusion, date filters,
comparisons, undated rows, zero-kg rows, legacy classification.

### 13.7 Smaller points

- **Indexes.** `(species_key, entry_date)` and `(supplier_key, entry_date)` are candidates only; create them after real
  query plans at real volume show a need, not speculatively.
- **Dates.** Ranges include both end days, on the entry date. Presets (7, 30, 365 days, calendar, financial and previous
  year) are computed from the viewing PC's local date when the screen is opened. The open sheet is never in the database
  and the comparison baseline ends **yesterday**, so today is never compared with itself even if today was finalized.
  "Last sold" with several rows on the latest date: show that date, the day's weighted price and its low-high range,
  with rows ordered by supplier key then sheet order for a deterministic list.
- **Backups.** `pg_dump` includes sequence data; whether the chosen backup identity can read the needed sequence state is
  **verified in the stage 7 scratch test, not assumed**. Backups use an existing owner or an approved backup identity;
  runtime privileges are not widened to make `pg_dump` succeed.
- **Completeness.** The database must tell "no sales occurred" from "no data": a loaded trading date with no matching
  rows is a real zero; a date with no loaded file, a date before installation, and rows left out for missing dates are
  "history unavailable" or are counted and disclosed. Needs a record of loaded trading dates (already implied by the
  per-day ingest record in section 6); Sales History reads it for its freshness line.

### 13.8 Decisions (Jack, 2026-12-01)

1. Line-type `.fbd` field: **[Approved, Jack]**, to ship before production (own app version, not yet built; see ROADMAP.md).
2. **One shared `names.txt` for all PCs: [Settled].** Reason: separate copies could hold different aliases for the same
   species and give different search results from the same database. Replaces the per-PC proposal in 13.3. Open
   implementation point: what happens if two PCs edit it at the same time (check the existing names-file save behaviour
   before relying on it).
3. **Calculate in the app over fetched rows: [Settled]** (13.6).
4. **Money and prices display to 2 decimal places** (cents), kg to 1 decimal: [Settled]. Sums stay unrounded until display.
   The "N rows not explicitly classified" count: explanation requested, still to be accepted.
