#!/bin/bash
# Loads finalised days from a folder of .fbd files into the Fish Balance database. Run ON the Linux Dell.
#
#   bash fbm_ingest.sh test <folder> report      show what WOULD be loaded; changes nothing
#   bash fbm_ingest.sh test <folder> load        load new and changed days (one transaction per day)
#   bash fbm_ingest.sh test <folder> check       read-only: lists what the database holds
#   (use  live  instead of  test  only when told to)
#
# <folder> is the folder that holds the day files themselves, e.g. /srv/fbm/history  (sub-folders such as "replaced" are never read).
# It logs in as the app user (fbm_app_test / fbm_app_live) and asks for that password once.
# The folder is read with sudo (the share's folder is closed to other users); sudo only reads. It never deletes anything.
# Needs the program fbm_loader next to this script (see the build line in tools/fbm_loader.cpp, or use the prebuilt copy).
set -u
env_name="${1:-}"; folder="${2:-}"; mode="${3:-}"
case "$env_name" in test|live) ;; *) echo "Usage: bash fbm_ingest.sh test|live <folder> report|load|check"; exit 2 ;; esac
case "$mode" in report|load|check) ;; *) echo "Usage: bash fbm_ingest.sh test|live <folder> report|load|check"; exit 2 ;; esac
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
loader="$here/fbm_loader"; [ -x "$loader" ] || { echo "Cannot find the program fbm_loader next to this script."; exit 1; }

export PGHOST="${PGHOST:-127.0.0.1}" PGPORT="${PGPORT:-5432}" PGUSER="fbm_app_$env_name" PGDATABASE="fbm_$env_name"
if [ -z "${PGPASSWORD:-}" ]; then read -r -s -p "Password for $PGUSER: " PGPASSWORD; echo; export PGPASSWORD; fi
tmp="$(mktemp)"; trap 'unset PGPASSWORD; rm -f "$tmp"' EXIT

# The environment check first: the database name and marker must match what was asked for.
chk="$(psql -X -q -At -v ON_ERROR_STOP=1 -c "SELECT current_database() || '|' || (SELECT count(*) FROM fbm.environment WHERE env = '$env_name') || '|' || (SELECT count(*) FROM fbm.environment)")" \
  || { echo "Could not connect as $PGUSER to $PGDATABASE."; exit 1; }
[ "$chk" = "fbm_$env_name|1|1" ] || { echo "STOP: wrong database or environment marker ($chk). Nothing was changed."; exit 1; }

psql -X -q -At -F '|' -v ON_ERROR_STOP=1 -c "SELECT finalized_date, source_fingerprint, fingerprint_version, entry_count FROM fbm.sheet ORDER BY 1" > "$tmp" \
  || { echo "Could not read the days already stored."; exit 1; }

if [ "$mode" = "check" ]; then
  echo "Days stored in fbm_$env_name: $(wc -l < "$tmp")"
  psql -X -q -c "SELECT finalized_date, entry_count, left(source_fingerprint, 12) AS fingerprint_start, fingerprint_version, ingested_at FROM fbm.sheet ORDER BY 1"
  psql -X -q -c "SELECT id, at, action, finalized_date, new_entry_count, ingest_host FROM fbm.ingest_log ORDER BY id"
  exit 0
fi

SUDO="${FBM_SUDO-sudo}"   # empty = do not use sudo (only for testing)
host="$(hostname)"
if [ "$mode" = "report" ]; then
  $SUDO "$loader" --env "$env_name" --dir "$folder" --known "$tmp" --host "$host" --report-only
  exit $?
fi

# load: build all the SQL first (so a problem in any file is seen before anything is written), then run it as one psql session
sqlfile="$(mktemp)"; trap 'unset PGPASSWORD; rm -f "$tmp" "$sqlfile"' EXIT
$SUDO "$loader" --env "$env_name" --dir "$folder" --known "$tmp" --host "$host" > "$sqlfile"; rc=$?
if [ $rc -eq 1 ] || [ $rc -eq 2 ]; then echo "STOP: the loader reported a problem. Nothing was loaded."; exit 1; fi
if [ $rc -eq 3 ]; then
  read -r -p "Some files were skipped (see above). Load the others anyway? Type YES: " a
  [ "$a" = "YES" ] || { echo "Cancelled. Nothing was loaded."; exit 1; }
fi
if [ ! -s "$sqlfile" ]; then echo "Nothing to load."; exit 0; fi
psql -X -q -v ON_ERROR_STOP=1 -f "$sqlfile" && echo "Loaded." || { echo "STOPPED at an error (the day being loaded was rolled back). Tell Claude; do not retry."; exit 1; }
