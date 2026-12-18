#!/usr/bin/env bash
# stage0_dell.sh - READ-ONLY inventory of the Linux Dell for the PostgreSQL Stage 0 (POSTGRES_INTEGRATION_PROPOSAL.md, section 12, steps A on the
# central folder and B1-B9). Run it ON the Linux Dell:   bash tools/stage0_dell.sh
# It changes nothing, installs nothing and writes NO file: everything is printed in this terminal window.
#  - The database part runs in a read-only session (default_transaction_read_only=on), so even a mistake cannot write.
#  - It asks for the admin password ONCE (typed at the prompt, never stored) and sudo's password for the firewall / ssh checks.
#  - It never queries pg_authid (password hashes) and never opens names.txt, settings or any credential file.
# Copy everything it prints back to Claude. Before pasting, black out other devices' names in the Tailscale lines if you want to.
CENTRAL="${1:-/srv/fbm}"

echo "===== Stage 0 (Linux Dell), $(date '+%Y-%m-%d %H:%M') ====="
echo
echo "===== A. Central folder $CENTRAL (file names are trading dates; no contents shown; sudo password may be asked) ====="
# The share folder is owned by the share account and closed to other users (mode 2770), so reading it needs sudo. These are listings only.
if sudo test -d "$CENTRAL/history"; then
  echo "folder owner and permissions: $(sudo stat -c '%U:%G %a' "$CENTRAL" "$CENTRAL/history" 2>/dev/null | tr '\n' ' ')"
  echo "history files: $(sudo ls -1 "$CENTRAL/history" 2>/dev/null | grep -c '\.fbd$')"
  sudo ls -l --time-style=long-iso "$CENTRAL/history" 2>/dev/null | awk '{print $5, $6, $7, $8}'
  echo "sub-folders of history:"; sudo find "$CENTRAL/history" -mindepth 1 -type d 2>/dev/null
  echo "SHA-256 of each history file:"; sudo sh -c "cd '$CENTRAL/history' && sha256sum -- *.fbd" 2>/dev/null
  echo "shared folder:"; sudo ls -l --time-style=long-iso "$CENTRAL/shared" 2>/dev/null | awk '{print $5, $6, $7, $8}'
  echo "disk use of $CENTRAL: $(sudo du -sh "$CENTRAL" 2>/dev/null | cut -f1)"
else
  echo "No $CENTRAL/history found even with sudo (pass the folder as the first argument if it is elsewhere)."
fi
echo
echo "===== B8. Machine ====="
df -h /var/lib/postgresql "$CENTRAL" 2>/dev/null
free -h
echo "CPUs: $(nproc)"
echo "en_AU.UTF-8 locale: $(locale -a 2>/dev/null | grep -i 'en_au' | tr '\n' ' ')"
echo
echo "===== B1. PostgreSQL clusters ====="
pg_lsclusters 2>&1
echo
ADMIN="${FBM_ADMIN_USER:-${PGUSER:-}}"
if [ -z "$ADMIN" ]; then read -r -p "Admin login name (the PostgreSQL administrator): " ADMIN; fi
echo "===== B1-B7. Database facts (you will be asked for the admin password once) ====="
PGOPTIONS='-c default_transaction_read_only=on' psql -X -h 127.0.0.1 -p 5432 -U "$ADMIN" -d postgres <<'SQL'
\echo --- B1 version
select version();
select pg_is_in_recovery();
\echo --- B2 databases and their privileges
select datname, datdba::regrole, datacl from pg_database order by 1;
\echo --- B3 roles (no password hashes: pg_roles, never pg_authid)
select rolname, rolsuper, rolcreatedb, rolcreaterole, rolcanlogin, rolconnlimit from pg_roles order by 1;
\echo --- B4 role memberships
select roleid::regrole, member::regrole, admin_option, inherit_option, set_option from pg_auth_members;
\echo --- B5 anything Fish Balance already present (expected: nothing for fbm_)
select rolname from pg_roles where rolname like 'fbm\_%';
select datname from pg_database where datname like 'fbm\_%' or datname like 'bintracker%';
\echo --- B6 settings
show listen_addresses;
show max_connections;
show password_encryption;
show ssl;
\echo --- B6 pg_hba rules (may be refused for this account - that is fine, the shell part below covers it)
select line_number, type, database, user_name, address, auth_method from pg_hba_file_rules;
\echo --- B7 public schema privileges (postgres, then template1)
select nspname, nspowner::regrole, nspacl from pg_namespace where nspname = 'public';
select * from pg_default_acl;
\c template1
select nspname, nspowner::regrole, nspacl from pg_namespace where nspname = 'public';
select * from pg_default_acl;
SQL
echo
echo "===== B6 (shell fallback). pg_hba.conf without comment lines (sudo password may be asked) ====="
sudo grep -v '^[[:space:]]*#' /etc/postgresql/*/main/pg_hba.conf 2>&1 | grep -v '^[[:space:]]*$'
echo
echo "===== B9. Firewall, SSH and Tailscale (sudo password may be asked) ====="
sudo ufw status verbose 2>&1
sudo sshd -T 2>&1 | grep -iE '^(port|listenaddress|allowtcpforwarding|permitopen|passwordauthentication|pubkeyauthentication|authorizedkeysfile) '
tailscale status 2>&1 | sed 's/^/  /'
tailscale debug prefs 2>&1 | grep -i runssh
echo
echo "===== Done. Nothing was changed. ====="
