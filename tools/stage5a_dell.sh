#!/bin/bash
# Stage 5a - create the READ-ONLY database user for the apps. Run ON the Linux Dell.
#
#   bash stage5a_dell.sh test check        read-only: does the user exist yet?
#   bash stage5a_dell.sh test create       creates fbm_read_test and lets it connect to fbm_test (nothing else yet)
#   bash stage5a_dell.sh test passwords    asks you to type its password (twice; never saved)
#   bash fbm_migrate.sh  test apply        (the other script) gives it SELECT on four tables: migration 0002
#   bash fbm_migrate.sh  test verify       (the other script) proves what it can and cannot do
#   bash stage5a_dell.sh test undo         removes the user again and the grants (asks you to type YES)
#   (use  live  instead of  test  only when told to)
#
# create / check / passwords ask for the admin password. undo asks for it and for the fbm_owner_<env> password.
# Nothing else on the server is touched. Environment overrides (testing only): PGHOST (127.0.0.1), PGPORT (5432), PGUSER or FBM_ADMIN_USER, FBM_OWNER_PASSWORD.
set -u
env_name="${1:-}"; mode="${2:-}"
case "$env_name" in test|live) ;; *) echo "Usage: bash stage5a_dell.sh test|live check|create|passwords|undo"; exit 2 ;; esac
export PGHOST="${PGHOST:-127.0.0.1}" PGPORT="${PGPORT:-5432}" PGDATABASE=postgres
PGUSER="${PGUSER:-${FBM_ADMIN_USER:-}}"
if [ -z "$PGUSER" ]; then read -r -p "Admin login name (the PostgreSQL administrator): " PGUSER; fi
export PGUSER
role="fbm_read_$env_name"; owner="fbm_owner_$env_name"; db="fbm_$env_name"; app="fbm_app_$env_name"
PSQL=(psql -X -q -v ON_ERROR_STOP=1)

case "$mode" in
check)
  "${PSQL[@]}" -c "SELECT rolname, rolcanlogin AS login, rolsuper AS super, rolcreatedb AS createdb, rolcreaterole AS createrole, rolconnlimit AS conn_limit FROM pg_roles WHERE rolname = '$role'"
  "${PSQL[@]}" -At -c "SELECT 'database $db exists: ' || EXISTS (SELECT 1 FROM pg_database WHERE datname = '$db'), 'owner user exists: ' || EXISTS (SELECT 1 FROM pg_roles WHERE rolname = '$owner'), 'app user exists: ' || EXISTS (SELECT 1 FROM pg_roles WHERE rolname = '$app')"
  ;;
create)
  ok="$("${PSQL[@]}" -At -c "SELECT EXISTS (SELECT 1 FROM pg_database WHERE datname='$db') AND EXISTS (SELECT 1 FROM pg_roles WHERE rolname='$owner') AND NOT EXISTS (SELECT 1 FROM pg_roles WHERE rolname='$role')")" || exit 1
  [ "$ok" = "t" ] || { echo "STOP: $db or $owner is missing, or $role already exists. Nothing was changed. Run 'check' and tell Claude."; exit 1; }
  "${PSQL[@]}" <<SQL || { echo; echo "STOPPED at an error above. Run 'check' and tell Claude; do not retry."; exit 1; }
CREATE ROLE $role LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE NOREPLICATION NOBYPASSRLS CONNECTION LIMIT 3;
GRANT $owner TO CURRENT_USER WITH INHERIT FALSE, SET TRUE;
SET ROLE $owner;
GRANT CONNECT ON DATABASE $db TO $role;
RESET ROLE;
REVOKE $owner FROM CURRENT_USER;
SQL
  echo "Created $role. Next: bash stage5a_dell.sh $env_name passwords   then   bash fbm_migrate.sh $env_name apply   then   bash fbm_migrate.sh $env_name verify"
  ;;
passwords)
  echo "Type a password for $role (twice). Use one that is different from every other fbm_ password; keep it in your password manager."
  "${PSQL[@]}" <<SQL || { echo "The password was NOT set (see the error above, usually a mistyped admin password). Just run 'passwords' again."; exit 1; }
\password $role
SQL
  echo "Done."
  ;;
undo)
  echo "This removes ONLY the user $role and its grants in $db. It does not touch any data."
  read -r -p "Type YES to continue: " a; [ "$a" = "YES" ] || { echo "Cancelled. Nothing changed."; exit 1; }
  if [ -z "${FBM_OWNER_PASSWORD:-}" ]; then read -r -s -p "Password for $owner: " FBM_OWNER_PASSWORD; echo; fi
  # step 1, as the owner, inside the database: take back every right and forget that migration 0002 was applied
  PGUSER="$owner" PGPASSWORD="$FBM_OWNER_PASSWORD" PGDATABASE="$db" "${PSQL[@]}" <<SQL || { echo "STOPPED at an error (step 1). Tell Claude."; exit 1; }
REVOKE ALL ON ALL TABLES IN SCHEMA fbm FROM $role;
REVOKE ALL ON SCHEMA fbm FROM $role;
REVOKE ALL ON DATABASE $db FROM $role;
DELETE FROM fbm.schema_migrations WHERE version = 2;
SQL
  # step 2, as the admin login: remove the user
  "${PSQL[@]}" -c "DROP ROLE IF EXISTS $role" || { echo "STOPPED at an error (step 2). Tell Claude."; exit 1; }
  echo "Removed $role."
  ;;
*) echo "Usage: bash stage5a_dell.sh test|live check|create|passwords|undo"; exit 2 ;;
esac
