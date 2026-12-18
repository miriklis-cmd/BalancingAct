#!/bin/bash
# Stage 2 - create the Fish Balance databases and users on the Linux Dell.   Run ON the Linux Dell.
#
#   bash stage2_dell.sh check       read-only: shows what exists now (nothing is changed)
#   bash stage2_dell.sh create      creates 4 users and 2 databases; stops if any fbm_ name already exists
#   bash stage2_dell.sh passwords   asks you to type a password for each of the 4 users (typed twice, never saved)
#   bash stage2_dell.sh verify      read-only: checks the result
#   bash stage2_dell.sh undo        removes ONLY the fbm_ databases and users (asks you to type YES)
#
# Each mode asks once for the admin password. It never touches any other database or user.
# Nothing is written to a file. Settings can be overridden by environment variables (used only for testing):
#   PGHOST (default 127.0.0.1)  PGPORT (default 5432)  PGUSER or FBM_ADMIN_USER (otherwise it asks for the admin login name)  FBM_LOCALE (default en_AU.UTF-8)
set -u
export PGHOST="${PGHOST:-127.0.0.1}" PGPORT="${PGPORT:-5432}" PGDATABASE=postgres
PGUSER="${PGUSER:-${FBM_ADMIN_USER:-}}"
if [ -z "$PGUSER" ] && [ "${1:-}" != "" ]; then read -r -p "Admin login name (the PostgreSQL administrator): " PGUSER; fi
export PGUSER
LOC="${FBM_LOCALE:-en_AU.UTF-8}"
PSQL=(psql -X -q -v ON_ERROR_STOP=1)
mode="${1:-}"

fbm_exists() {   # prints how many fbm_ roles/databases exist
  "${PSQL[@]}" -At -c "SELECT (SELECT count(*) FROM pg_roles WHERE rolname LIKE 'fbm\_%') + (SELECT count(*) FROM pg_database WHERE datname LIKE 'fbm\_%')"
}

case "$mode" in
check)
  echo "== Connected as: $("${PSQL[@]}" -At -c 'SELECT current_user') =="
  echo "-- fbm_ roles:";     "${PSQL[@]}" -c "SELECT rolname, rolcanlogin, rolconnlimit FROM pg_roles WHERE rolname LIKE 'fbm\_%' ORDER BY 1"
  echo "-- fbm_ databases:"; "${PSQL[@]}" -c "SELECT datname, pg_get_userbyid(datdba) AS owner FROM pg_database WHERE datname LIKE 'fbm\_%' ORDER BY 1"
  echo "-- locale $LOC present? $(locale -a 2>/dev/null | grep -ci "^$(echo "$LOC" | sed 's/UTF-8/utf8/')$")  (1 = yes)"
  ;;
create)
  n=$(fbm_exists) || exit 1
  if [ "$n" != "0" ]; then echo "STOP: $n fbm_ role(s)/database(s) already exist. Nothing was changed. Run 'check' and tell Claude."; exit 1; fi
  "${PSQL[@]}" <<SQL || { echo; echo "STOPPED at an error above. Run 'check' and tell Claude; do not retry."; exit 1; }
CREATE ROLE fbm_owner_test LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE NOREPLICATION NOBYPASSRLS CONNECTION LIMIT 1;
CREATE ROLE fbm_owner_live LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE NOREPLICATION NOBYPASSRLS CONNECTION LIMIT 1;
CREATE ROLE fbm_app_test   LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE NOREPLICATION NOBYPASSRLS CONNECTION LIMIT 2;
CREATE ROLE fbm_app_live   LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE NOREPLICATION NOBYPASSRLS CONNECTION LIMIT 2;
GRANT fbm_owner_test TO CURRENT_USER WITH INHERIT FALSE, SET TRUE;
GRANT fbm_owner_live TO CURRENT_USER WITH INHERIT FALSE, SET TRUE;
CREATE DATABASE fbm_test OWNER fbm_owner_test TEMPLATE template0 ENCODING 'UTF8' LOCALE '$LOC';
CREATE DATABASE fbm_live OWNER fbm_owner_live TEMPLATE template0 ENCODING 'UTF8' LOCALE '$LOC';
SET ROLE fbm_owner_test;
REVOKE ALL ON DATABASE fbm_test FROM PUBLIC;
GRANT CONNECT ON DATABASE fbm_test TO fbm_app_test;
RESET ROLE;
SET ROLE fbm_owner_live;
REVOKE ALL ON DATABASE fbm_live FROM PUBLIC;
GRANT CONNECT ON DATABASE fbm_live TO fbm_app_live;
RESET ROLE;
REVOKE fbm_owner_test FROM CURRENT_USER;
REVOKE fbm_owner_live FROM CURRENT_USER;
SQL
  echo "Created. Next: bash stage2_dell.sh passwords   then   bash stage2_dell.sh verify"
  ;;
passwords)
  echo "You will be asked for a password for each user, twice. Use four DIFFERENT strong passwords and keep them in your password manager."
  "${PSQL[@]}" <<'SQL' || { echo "The passwords were NOT all set (see the error above, usually a mistyped admin password). Just run 'passwords' again."; exit 1; }
\password fbm_owner_test
\password fbm_owner_live
\password fbm_app_test
\password fbm_app_live
SQL
  echo "Done. Next: bash stage2_dell.sh verify"
  ;;
verify)
  "${PSQL[@]}" <<'SQL'
\pset format aligned
\echo -- 1. the four users: all can log in; none can create databases/users, none is superuser; connection limits
SELECT rolname, rolcanlogin AS login, rolsuper AS super, rolcreatedb AS createdb, rolcreaterole AS createrole,
       rolreplication AS repl, rolbypassrls AS bypassrls, rolconnlimit AS conn_limit
  FROM pg_roles WHERE rolname LIKE 'fbm\_%' ORDER BY 1;
\echo -- 2. the two databases: owner and encoding
SELECT datname, pg_get_userbyid(datdba) AS owner, pg_encoding_to_char(encoding) AS enc, datcollate FROM pg_database WHERE datname LIKE 'fbm\_%' ORDER BY 1;
\echo -- 3. who may connect (should be: each app user to its own database, nobody else)
SELECT d.datname, r.rolname, has_database_privilege(r.rolname, d.datname, 'CONNECT') AS can_connect
  FROM pg_database d CROSS JOIN pg_roles r
 WHERE d.datname LIKE 'fbm\_%' AND (r.rolname LIKE 'fbm\_%' OR r.rolname = current_user) ORDER BY 1, 2;
\echo -- 4. the temporary right to act as the owner users must be gone (expect 0; the automatic admin right of the creator is normal)
SELECT count(*) AS leftover_set_or_inherit FROM pg_auth_members m JOIN pg_roles r ON r.oid = m.roleid WHERE r.rolname LIKE 'fbm\_%' AND (m.set_option OR m.inherit_option);
\echo -- 5. other databases untouched (expect only postgres, template0, template1 besides fbm_)
SELECT datname FROM pg_database WHERE datname NOT LIKE 'fbm\_%' ORDER BY 1;
SQL
  ;;
undo)
  echo "This removes ONLY these: databases fbm_test, fbm_live and users fbm_owner_test, fbm_owner_live, fbm_app_test, fbm_app_live."
  read -r -p "Type YES to continue: " a; [ "$a" = "YES" ] || { echo "Cancelled. Nothing changed."; exit 1; }
  "${PSQL[@]}" <<'SQL'
SELECT format('GRANT %I TO CURRENT_USER WITH INHERIT TRUE, SET TRUE', rolname) FROM pg_roles WHERE rolname IN ('fbm_owner_test','fbm_owner_live') \gexec
DROP DATABASE IF EXISTS fbm_test;
DROP DATABASE IF EXISTS fbm_live;
DROP ROLE IF EXISTS fbm_app_test;
DROP ROLE IF EXISTS fbm_app_live;
DROP ROLE IF EXISTS fbm_owner_test;
DROP ROLE IF EXISTS fbm_owner_live;
SQL
  [ $? -eq 0 ] || { echo "STOPPED at an error above. Run 'check' and tell Claude."; exit 1; }
  echo "Removed."
  ;;
*) echo "Usage: bash stage2_dell.sh check | create | passwords | verify | undo"; exit 2 ;;
esac
