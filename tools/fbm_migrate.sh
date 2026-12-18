#!/bin/bash
# Fish Balance database migrations. Run ON the Linux Dell (or anywhere with psql and a route to the database).
#
#   bash fbm_migrate.sh test status     read-only: which migrations are applied, which are waiting
#   bash fbm_migrate.sh test apply      apply the waiting migrations from db/migrations (each in its own transaction)
#   bash fbm_migrate.sh test verify     read-only: checks tables, who may do what, and the environment marker
#   (use  live  instead of  test  for the real database - only when told to)
#
# It logs in AS the owner user (fbm_owner_test / fbm_owner_live) and asks for that user's password once.
# Safety checks before anything is changed:
#   - the database name must be fbm_<env>, and if the environment marker exists it must say <env> (exactly one row)
#   - every migration already applied must still match the file it was applied from (checksum), or it stops
# It stops at the first error and never retries. Migration files are numbered 0001_name.sql, 0002_name.sql, ...
# Settings can be overridden by environment variables: PGHOST (127.0.0.1), PGPORT (5432), FBM_MIGRATIONS (db/migrations next to this script's parent).
set -u
env_name="${1:-}"; mode="${2:-}"
case "$env_name" in test|live) ;; *) echo "Usage: bash fbm_migrate.sh test|live status|apply|verify"; exit 2 ;; esac
case "$mode" in status|apply|verify) ;; *) echo "Usage: bash fbm_migrate.sh test|live status|apply|verify"; exit 2 ;; esac
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
dir="${FBM_MIGRATIONS:-$here/../db/migrations}"
[ -d "$dir" ] || dir="$here/db/migrations"
[ -d "$dir" ] || { echo "Cannot find the migrations folder (looked for db/migrations). Copy the db folder next to this script."; exit 1; }

export PGHOST="${PGHOST:-127.0.0.1}" PGPORT="${PGPORT:-5432}"
export PGUSER="fbm_owner_$env_name" PGDATABASE="fbm_$env_name"
app_role="fbm_app_$env_name"
read_role="fbm_read_$env_name"
if [ -z "${PGPASSWORD:-}" ]; then read -r -s -p "Password for $PGUSER: " PGPASSWORD; echo; export PGPASSWORD; fi
trap 'unset PGPASSWORD' EXIT
Q=(psql -X -q -At -v ON_ERROR_STOP=1)

db_now="$("${Q[@]}" -c "SELECT current_database()")" || { echo "Could not connect as $PGUSER to $PGDATABASE."; exit 1; }
[ "$db_now" = "$PGDATABASE" ] || { echo "STOP: connected to '$db_now', expected '$PGDATABASE'."; exit 1; }

have_env="$("${Q[@]}" -c "SELECT to_regclass('fbm.environment') IS NOT NULL")"
if [ "$have_env" = "t" ]; then
  n="$("${Q[@]}" -c "SELECT count(*) FROM fbm.environment")"
  e="$("${Q[@]}" -c "SELECT env FROM fbm.environment LIMIT 1")"
  if [ "$n" != "1" ] || [ "$e" != "$env_name" ]; then
    echo "STOP: the environment marker in $PGDATABASE is wrong (rows: $n, value: '$e', expected exactly one row saying '$env_name'). Nothing was changed."; exit 1
  fi
fi

applied=""   # lines "version|checksum"
if [ "$("${Q[@]}" -c "SELECT to_regclass('fbm.schema_migrations') IS NOT NULL")" = "t" ]; then
  applied="$("${Q[@]}" -c "SELECT version || '|' || checksum FROM fbm.schema_migrations ORDER BY version")"
fi

shopt -s nullglob
files=("$dir"/[0-9][0-9][0-9][0-9]_*.sql)
pending=()
for f in "${files[@]}"; do
  base="$(basename "$f")"; ver=$((10#${base%%_*})); sum="$(sha256sum "$f" | cut -d' ' -f1)"
  rec="$(printf '%s\n' "$applied" | grep "^$ver|" || true)"
  if [ -n "$rec" ]; then
    [ "${rec#*|}" = "$sum" ] || { echo "STOP: migration $base was applied from a different version of the file (checksum differs). Nothing was changed."; exit 1; }
    echo "applied   $base"
  else
    echo "waiting   $base"; pending+=("$f")
  fi
done
# a migration recorded in the database that has no file here is also a problem
while IFS='|' read -r v _; do
  [ -z "$v" ] && continue
  ok=0; for f in "${files[@]}"; do b="$(basename "$f")"; [ $((10#${b%%_*})) -eq "$v" ] && ok=1; done
  [ $ok -eq 1 ] || { echo "STOP: the database records migration $v but its file is missing here."; exit 1; }
done <<< "$applied"

case "$mode" in
status) echo "${#pending[@]} waiting." ;;
apply)
  [ ${#pending[@]} -gt 0 ] || { echo "Nothing to apply."; exit 0; }
  for f in "${pending[@]}"; do
    base="$(basename "$f")"; ver=$((10#${base%%_*})); sum="$(sha256sum "$f" | cut -d' ' -f1)"; desc="${base#*_}"; desc="${desc%.sql}"
    echo "applying  $base ..."
    # the migration and its record are ONE transaction (-1): either both happen or neither
    psql -X -q -v ON_ERROR_STOP=1 -v env="$env_name" -v app_role="$app_role" -v read_role="$read_role" -1 -f "$f" \
         -c "INSERT INTO fbm.schema_migrations (version, description, checksum) VALUES ($ver, '$desc', '$sum')" \
      || { echo "STOPPED at an error in $base. Nothing from it was kept. Do not retry; tell Claude."; exit 1; }
  done
  echo "Done. Next: bash fbm_migrate.sh $env_name verify" ;;
verify)
  [ ${#pending[@]} -eq 0 ] || echo "(note: ${#pending[@]} migration(s) still waiting)"
  psql -X -q -v ON_ERROR_STOP=1 -v app_role="$app_role" -v read_role="$read_role" -v env="$env_name" <<'SQL'
\pset format aligned
\echo -- 1. environment marker (expect one row, matching this database)
SELECT current_database() AS database, env, restored_from FROM fbm.environment;
\echo -- 2. tables in schema fbm and who owns them (all should be the owner user)
SELECT c.relname AS "table", pg_get_userbyid(c.relowner) AS owner FROM pg_class c JOIN pg_namespace n ON n.oid = c.relnamespace
 WHERE n.nspname = 'fbm' AND c.relkind = 'r' ORDER BY 1;
\echo -- 3. what the app user may do, one privilege at a time (t = allowed). Expected:
\echo --    environment, schema_migrations: SELECT only. sheet, entry: SELECT, INSERT, DELETE. ingest_log: SELECT, INSERT. Never UPDATE, TRUNCATE, REFERENCES, TRIGGER.
SELECT t.tbl AS "table", p.priv,
       has_table_privilege(:'app_role', 'fbm.' || t.tbl, p.priv) AS allowed,
       CASE WHEN (t.tbl, p.priv) IN (('environment','SELECT'),('schema_migrations','SELECT'),('sheet','SELECT'),('sheet','INSERT'),('sheet','DELETE'),
                                      ('entry','SELECT'),('entry','INSERT'),('entry','DELETE'),('ingest_log','SELECT'),('ingest_log','INSERT'))
            THEN 'expected yes' ELSE 'expected NO' END AS expect,
       (has_table_privilege(:'app_role', 'fbm.' || t.tbl, p.priv) =
        ((t.tbl, p.priv) IN (('environment','SELECT'),('schema_migrations','SELECT'),('sheet','SELECT'),('sheet','INSERT'),('sheet','DELETE'),
                             ('entry','SELECT'),('entry','INSERT'),('entry','DELETE'),('ingest_log','SELECT'),('ingest_log','INSERT')))) AS ok
  FROM (VALUES ('environment'),('schema_migrations'),('sheet'),('entry'),('ingest_log')) t(tbl)
  CROSS JOIN (VALUES ('SELECT'),('INSERT'),('UPDATE'),('DELETE'),('TRUNCATE'),('REFERENCES'),('TRIGGER')) p(priv)
 ORDER BY 1, 2;
\echo -- 4. the app user on the schemas (expect: fbm USAGE yes, CREATE no; public USAGE no, CREATE no)
SELECT s.sch AS schema, has_schema_privilege(:'app_role', s.sch, 'USAGE') AS usage, has_schema_privilege(:'app_role', s.sch, 'CREATE') AS "create"
  FROM (VALUES ('fbm'),('public')) s(sch);
\echo -- 5. summary: number of privilege results that differ from what is expected (must be 0)
SELECT count(*) AS unexpected FROM (VALUES ('environment'),('schema_migrations'),('sheet'),('entry'),('ingest_log')) t(tbl)
  CROSS JOIN (VALUES ('SELECT'),('INSERT'),('UPDATE'),('DELETE'),('TRUNCATE'),('REFERENCES'),('TRIGGER')) p(priv)
 WHERE has_table_privilege(:'app_role', 'fbm.' || t.tbl, p.priv) <>
       ((t.tbl, p.priv) IN (('environment','SELECT'),('schema_migrations','SELECT'),('sheet','SELECT'),('sheet','INSERT'),('sheet','DELETE'),
                            ('entry','SELECT'),('entry','INSERT'),('entry','DELETE'),('ingest_log','SELECT'),('ingest_log','INSERT')));
\echo -- 6. the READ-ONLY user (only if it exists): may it connect, and what may it do? Expected: SELECT on environment, sheet, entry, ingest_log only.
SELECT to_regrole(:'read_role') IS NOT NULL AS read_exists \gset
\if :read_exists
SELECT t.tbl AS "table", p.priv, has_table_privilege(:'read_role', 'fbm.' || t.tbl, p.priv) AS allowed,
       (has_table_privilege(:'read_role', 'fbm.' || t.tbl, p.priv) =
        ((t.tbl, p.priv) IN (('environment','SELECT'),('sheet','SELECT'),('entry','SELECT'),('ingest_log','SELECT')))) AS ok
  FROM (VALUES ('environment'),('schema_migrations'),('sheet'),('entry'),('ingest_log')) t(tbl)
  CROSS JOIN (VALUES ('SELECT'),('INSERT'),('UPDATE'),('DELETE'),('TRUNCATE'),('REFERENCES'),('TRIGGER')) p(priv)
 WHERE p.priv = 'SELECT' OR has_table_privilege(:'read_role', 'fbm.' || t.tbl, p.priv) ORDER BY 1, 2;
\echo -- 7. read-only user: schemas (expect fbm USAGE yes, CREATE no; public both no), and connect rights (expect only this database)
SELECT s.sch AS schema, has_schema_privilege(:'read_role', s.sch, 'USAGE') AS usage, has_schema_privilege(:'read_role', s.sch, 'CREATE') AS "create"
  FROM (VALUES ('fbm'),('public')) s(sch);
SELECT d.datname, has_database_privilege(:'read_role', d.datname, 'CONNECT') AS can_connect FROM pg_database d WHERE d.datname LIKE 'fbm\_%' ORDER BY 1;
\echo -- 8. summary: read-only privilege results that differ from expected (must be 0)
SELECT count(*) AS unexpected_read FROM (VALUES ('environment'),('schema_migrations'),('sheet'),('entry'),('ingest_log')) t(tbl)
  CROSS JOIN (VALUES ('SELECT'),('INSERT'),('UPDATE'),('DELETE'),('TRUNCATE'),('REFERENCES'),('TRIGGER')) p(priv)
 WHERE has_table_privilege(:'read_role', 'fbm.' || t.tbl, p.priv) <>
       ((t.tbl, p.priv) IN (('environment','SELECT'),('sheet','SELECT'),('entry','SELECT'),('ingest_log','SELECT')));
\else
\echo (the read-only user does not exist yet: sections 6 to 8 skipped)
\endif
SQL
  ;;
esac
