#!/usr/bin/env bash
# stage5d_dell.sh - step 5d (v0.28.25): the locked-down account that can ONLY carry a database tunnel. Run on the Linux Dell.
#
# Proposal (approved by Jack 2026-12-19): STAGE5D_TUNNEL_ACCOUNT_PROPOSAL.md. In short:
#   - one account, fbm-tunnel: no password, no shell (nologin), no groups, nothing else;
#   - one key per PC; every key line is limited by SSH's own per-key options, so NOTHING global in SSH is changed:
#       restrict,port-forwarding,permitopen="127.0.0.1:<postgres port>",from="<allowed networks>" ssh-ed25519 AAAA... fbm-<pc label>
#   - this script never touches /etc/ssh, the firewall, Tailscale, PostgreSQL or any other account, and never restarts anything.
#   - it never sees a private key or a password; it only handles PUBLIC keys that you paste.
#
# Usage (needs your normal login with sudo; it asks for your sudo password):
#   bash stage5d_dell.sh check               read only: would SSH's own rules let the new account work? (changes nothing)
#   bash stage5d_dell.sh create              make the account (asks you to type YES)
#   bash stage5d_dell.sh addkey <pc label>   add one PC's public key (you paste the key line; asks which networks may use it)
#   bash stage5d_dell.sh list                show the keys that are installed
#   bash stage5d_dell.sh setfrom <label>     change which networks/addresses one PC's key may be used from (no need to paste the key again)
#   bash stage5d_dell.sh removekey <label>   remove one PC's key: that PC can no longer open a tunnel
#   bash stage5d_dell.sh verify              read only: prove on THIS machine that the account and every key line are as locked down as intended,
#                                            and that there is no other way in (key commands, certificate authorities, passwords...)
#   bash stage5d_dell.sh undo                remove the account and all its keys (asks you to type YES)
#
# Settings you can override: FBM_TUNNEL_USER (account name, default fbm-tunnel), FBM_PG_PORT (PostgreSQL port on this machine,
# default 5432), FBM_SUDO (default "sudo"; empty when already root), FBM_SSHD_CONFIG (a different sshd_config, used only for rehearsal).

set -u
MODE="${1:-}"
ARG2="${2:-}"
USERNAME="${FBM_TUNNEL_USER:-fbm-tunnel}"
PGPORT_LOCAL="${FBM_PG_PORT:-5432}"
SUDO="${FBM_SUDO-sudo}"
SSHD="${FBM_SSHD:-$(command -v sshd || echo /usr/sbin/sshd)}"
SSHD_CONFIG="${FBM_SSHD_CONFIG:-}"

if ! [[ "$USERNAME" =~ ^[a-z][a-z0-9-]{1,30}$ ]]; then echo "The account name must be lower case letters, digits and dashes." >&2; exit 2; fi
if ! [[ "$PGPORT_LOCAL" =~ ^[0-9]{1,5}$ ]]; then echo "FBM_PG_PORT must be a number." >&2; exit 2; fi

NOLOGIN="/usr/sbin/nologin"
[ -x "$NOLOGIN" ] || NOLOGIN="$(command -v nologin || echo /usr/sbin/nologin)"

home_of() { getent passwd "$USERNAME" | cut -d: -f6; }
account_exists() { getent passwd "$USERNAME" >/dev/null 2>&1; }

# Is the machine's SSH setup going to allow this account, without any global change? Prints findings; returns 0 = ready, 1 = blocked.
preflight() {
  local blocked=0 cfg get v
  echo "== 1. the account"
  if account_exists; then echo "  '$USERNAME' already exists (home $(home_of))"; else echo "  the name '$USERNAME' is free: yes"; fi
  if [ -x "$NOLOGIN" ]; then echo "  $NOLOGIN exists: yes"; else echo "  $NOLOGIN exists: NO"; blocked=1; fi
  echo
  echo "== 2. SSH's own rules as they would apply to this account (read only; nothing is changed)"
  cfg="$(sshd_cfg)"
  if ! echo "$cfg" | grep -qi '^port '; then
    echo "  could not read SSH's effective settings:"; echo "$cfg" | head -5 | sed 's/^/    /'
    echo "  RESULT: UNKNOWN - paste this to Claude; nothing was changed."
    return 1
  fi
  get() { echo "$cfg" | awk -v k="$1" '$1==k { $1=""; sub(/^ /,""); print }'; }
  has_word() { # $1 = value list, $2 = name: true when the list names it, or has a wildcard that would match
    local w; for w in $1; do case "$2" in $w) return 0 ;; esac; done; return 1; }
  v="$(get pubkeyauthentication)";      echo "  public-key login allowed:      ${v:-?}"; [ "$v" = "yes" ] || { echo "    -> BLOCKS the account"; blocked=1; }
  v="$(get allowtcpforwarding)";        echo "  port forwarding allowed:       ${v:-?}"; case "$v" in yes|all|local) ;; *) echo "    -> BLOCKS the account"; blocked=1 ;; esac
  v="$(get allowusers)";                echo "  AllowUsers list:               ${v:-(none)}"
  if [ -n "$v" ] && ! has_word "$v" "$USERNAME"; then echo "    -> a new account would be refused (needs a GLOBAL SSH change: not doing that)"; blocked=1; fi
  v="$(get allowgroups)";               echo "  AllowGroups list:              ${v:-(none)}"
  if [ -n "$v" ] && ! has_word "$v" "$USERNAME"; then echo "    -> a new account would be refused (needs a GLOBAL SSH change: not doing that)"; blocked=1; fi
  v="$(get denyusers)";                 echo "  DenyUsers list:                ${v:-(none)}"
  if [ -n "$v" ] && has_word "$v" "$USERNAME"; then echo "    -> this name is denied"; blocked=1; fi
  v="$(get denygroups)";                echo "  DenyGroups list:               ${v:-(none)}"
  if [ -n "$v" ] && has_word "$v" "$USERNAME"; then echo "    -> this group is denied"; blocked=1; fi
  v="$(get permitopen)";                echo "  global PermitOpen:             ${v:-any}"
  if [ -n "$v" ] && [ "$v" != "any" ] && ! echo "$v" | grep -q "127.0.0.1:$PGPORT_LOCAL"; then echo "    -> a global PermitOpen would stop the tunnel (needs a GLOBAL SSH change: not doing that)"; blocked=1; fi
  v="$(get authorizedkeysfile)";        echo "  where keys are read from:      ${v:-?}"
  echo "$v" | grep -q '\.ssh/authorized_keys' || { echo "    -> per-key restrictions in ~/.ssh/authorized_keys would not be used"; blocked=1; }
  v="$(get usepam)";                    echo "  PAM:                           ${v:-?}"
  v="$(get passwordauthentication)";    echo "  password login:                ${v:-?} (not used by this account either way)"
  echo
  echo "== 3. PostgreSQL on this machine (only looked at)"
  if ss -ltnH 2>/dev/null | awk '{print $4}' | grep -qE "(^|:)127\.0\.0\.1:$PGPORT_LOCAL$|(^|:)\[::1\]:$PGPORT_LOCAL$"; then
    echo "  something is listening on 127.0.0.1:$PGPORT_LOCAL: yes"
  else
    echo "  something is listening on 127.0.0.1:$PGPORT_LOCAL: NOT SEEN (check FBM_PG_PORT; the tunnel would have nothing to reach)"
  fi
  echo
  if [ "$blocked" -eq 0 ]; then echo "RESULT: READY - nothing global needs changing."; return 0; fi
  echo "RESULT: BLOCKED - do not change SSH settings yourself; paste this output to Claude."
  return 1
}

AK() { echo "$(home_of)/.ssh/authorized_keys"; }

sshd_cfg() { # shellcheck disable=SC2086
  $SUDO "$SSHD" -T ${SSHD_CONFIG:+-f "$SSHD_CONFIG"} -C "user=$USERNAME,host=localhost,addr=127.0.0.1" 2>&1; }

# A fingerprint of what must NOT change when this account is created or removed: every OTHER user and group, how many SSH
# connections are open, and whether PostgreSQL is still listening / running. Printed before and after, then compared.
snapshot() {
  local sshport conns pglisten pgsvc users groups
  users="$(getent passwd | grep -v "^$USERNAME:" | sort | sha256sum | cut -c1-12)/$(getent passwd | grep -vc "^$USERNAME:")"
  groups="$(getent group | grep -v "^$USERNAME:" | sort | sha256sum | cut -c1-12)"
  sshport="$(sshd_cfg | awk '$1=="port"{print $2; exit}')"
  conns="$(ss -tnH state established 2>/dev/null | awk -v p=":${sshport:-22}" 'substr($3,length($3)-length(p)+1)==p' | wc -l)"
  pglisten="$(ss -ltnH 2>/dev/null | awk '{print $4}' | grep -cE "(^|:)127\.0\.0\.1:$PGPORT_LOCAL$")"
  pgsvc="$(systemctl is-active postgresql 2>/dev/null || echo n/a)"
  echo "other users $users | other groups $groups | open SSH connections $conns | PostgreSQL listening $pglisten | postgresql service $pgsvc"
}
compare_snapshots() { # $1 before, $2 after
  if [ "$1" = "$2" ]; then echo "  Nothing else changed: other users, groups, open SSH connections and PostgreSQL are as before."
  else echo "  NOTE - something differs (an SSH connection opened or closed meanwhile is normal; anything else is not):"; echo "    before: $1"; echo "    after:  $2"; fi; }

# Warn about wide address ranges: one PC is a single address (/32).
warn_wide() {
  local item bits
  for item in ${1//,/ }; do
    if [[ "$item" =~ ^[0-9.]+/([0-9]+)$ ]]; then bits="${BASH_REMATCH[1]}"; [ "$bits" -lt 24 ] && echo "  note: $item is a wide range. One PC is a single address ending in /32 (for example its Tailscale address followed by /32): safer."; fi
  done; return 0; }

need_account() { account_exists || { echo "The account '$USERNAME' does not exist yet. Run: bash stage5d_dell.sh create" >&2; exit 1; }; }

case "$MODE" in
check)
  preflight; exit $?
  ;;

create)
  preflight || { echo; echo "Not creating anything."; exit 1; }
  account_exists && { echo; echo "The account already exists. Nothing to do (use addkey / list)."; exit 0; }
  echo
  echo "About to create the account '$USERNAME': no password, shell $NOLOGIN, no groups but its own, home /home/$USERNAME."
  echo "Nothing else on this machine is changed."
  read -r -p "Type YES to create it: " ans
  [ "$ans" = "YES" ] || { echo "Nothing created."; exit 0; }
  snap_before="$(snapshot)"
  $SUDO useradd --create-home --shell "$NOLOGIN" --user-group --comment "Fish Balance database tunnel only (no login)" "$USERNAME" || { echo "useradd failed; nothing more was done."; exit 1; }
  # "*" = no usable password, but NOT locked: a locked account ("!") can be refused for key login when SSH's PAM setting is off.
  $SUDO usermod -p '*' "$USERNAME" || { echo "usermod failed"; exit 1; }
  H="$(home_of)"
  $SUDO install -d -m 700 -o "$USERNAME" -g "$USERNAME" "$H/.ssh" || exit 1
  $SUDO touch "$H/.ssh/authorized_keys" && $SUDO chown "$USERNAME:$USERNAME" "$H/.ssh/authorized_keys" && $SUDO chmod 600 "$H/.ssh/authorized_keys" || exit 1
  echo
  echo "Created. What it looks like:"
  $SUDO getent passwd "$USERNAME" | sed 's/^/  /'
  echo "  groups: $(id -nG "$USERNAME")"
  compare_snapshots "$snap_before" "$(snapshot)"
  echo "Next: bash stage5d_dell.sh verify     then on the PC make its key (stage5d_pc.ps1), then here:  bash stage5d_dell.sh addkey <pc label>"
  ;;

addkey)
  need_account
  label="$ARG2"
  [[ "$label" =~ ^[A-Za-z0-9_-]{1,32}$ ]] || { echo "Usage: bash stage5d_dell.sh addkey <pc label>   (letters, digits, - and _ only, up to 32)" >&2; exit 2; }
  echo "Paste the PUBLIC key line from the PC (it starts with ssh-ed25519), then press Enter."
  echo "(Never paste a private key. A private key starts with -----BEGIN.)"
  read -r keyline
  case "$keyline" in *"PRIVATE KEY"*|-----*) echo "That looks like a PRIVATE key. Stopping; do not share it. Make a new key pair." >&2; exit 1 ;; esac
  set -- $keyline
  ktype="${1:-}"; kblob="${2:-}"
  [ "$ktype" = "ssh-ed25519" ] || { echo "The line must start with ssh-ed25519." >&2; exit 1; }
  [[ "$kblob" =~ ^[A-Za-z0-9+/]{60,}={0,2}$ ]] || { echo "That does not look like a public key." >&2; exit 1; }
  tmpk="$(mktemp)"; printf '%s %s\n' "$ktype" "$kblob" > "$tmpk"
  fp="$(ssh-keygen -l -f "$tmpk" 2>/dev/null)"; rm -f "$tmpk"
  [ -n "$fp" ] || { echo "ssh-keygen could not read that key." >&2; exit 1; }
  AKF="$(AK)"
  if $SUDO grep -q " fbm-$label\$" "$AKF" 2>/dev/null; then echo "A key labelled '$label' is already installed. Use removekey first, or pick another label." >&2; exit 1; fi
  if $SUDO grep -qF "$kblob" "$AKF" 2>/dev/null; then echo "That exact key is already installed under another label." >&2; exit 1; fi
  echo "Key fingerprint: $fp"
  echo "Which address(es) may use this key? Best: only this PC's own Tailscale address followed by /32 (find it on the PC with: tailscale ip -4)."
  echo "Add the shop network only if the PC must also connect without Tailscale. Comma separated. (Empty = no limit; not recommended.)"
  read -r -p "Allowed networks: " nets
  nets="${nets// /}"
  if [ -n "$nets" ] && ! [[ "$nets" =~ ^[0-9A-Fa-f.:/,]+$ ]]; then echo "Networks may only contain digits, letters a-f, dots, colons, slashes and commas." >&2; exit 1; fi
  [ -z "$nets" ] && echo "  (no network limit)"
  warn_wide "$nets"
  opts="restrict,port-forwarding,permitopen=\"127.0.0.1:$PGPORT_LOCAL\""
  [ -n "$nets" ] && opts="$opts,from=\"$nets\""
  echo
  echo "This line will be added to $AKF:"
  echo "  $opts $ktype ${kblob:0:20}... fbm-$label"
  read -r -p "Type YES to add it: " ans
  [ "$ans" = "YES" ] || { echo "Nothing added."; exit 0; }
  printf '%s %s %s fbm-%s\n' "$opts" "$ktype" "$kblob" "$label" | $SUDO tee -a "$AKF" >/dev/null || { echo "Could not write the key file." >&2; exit 1; }
  echo "Added. '$label' can now open a tunnel to 127.0.0.1:$PGPORT_LOCAL on this machine, and nothing else."
  ;;

list)
  need_account
  AKF="$(AK)"
  n=0
  while IFS= read -r line; do
    [ -z "$line" ] && continue
    n=$((n+1))
    lbl="${line##* }"
    from="$(echo "$line" | grep -o 'from="[^"]*"' || true)"
    opn="$(echo "$line" | grep -o 'permitopen="[^"]*"' || true)"
    blob="$(echo "$line" | grep -o 'ssh-ed25519 [A-Za-z0-9+/=]*' | head -1)"
    t="$(mktemp)"; echo "$blob" > "$t"; fp="$(ssh-keygen -l -f "$t" 2>/dev/null | awk '{print $2}')"; rm -f "$t"
    echo "  $lbl   $fp   ${opn:-NO permitopen!}   ${from:-(no network limit)}"
  done < <($SUDO cat "$AKF")
  [ "$n" -eq 0 ] && echo "  no keys installed"
  echo "  ($n key(s))"
  ;;

setfrom)
  need_account
  label="$ARG2"
  [[ "$label" =~ ^[A-Za-z0-9_-]{1,32}$ ]] || { echo "Usage: bash stage5d_dell.sh setfrom <pc label>" >&2; exit 2; }
  AKF="$(AK)"
  $SUDO grep -q " fbm-$label\$" "$AKF" 2>/dev/null || { echo "No key labelled '$label' is installed (try: list)." >&2; exit 1; }
  echo "Now: $($SUDO grep " fbm-$label\$" "$AKF" | grep -o 'from="[^"]*"' || echo '(no network limit)')"
  echo "New allowed address(es), comma separated (best: this PC's Tailscale address followed by /32). Empty = no limit."
  read -r -p "Allowed networks: " nets
  nets="${nets// /}"
  if [ -n "$nets" ] && ! [[ "$nets" =~ ^[0-9A-Fa-f.:/,]+$ ]]; then echo "Networks may only contain digits, letters a-f, dots, colons, slashes and commas." >&2; exit 1; fi
  warn_wide "$nets"
  read -r -p "Type YES to apply: " ans
  [ "$ans" = "YES" ] || { echo "Nothing changed."; exit 0; }
  tmp="$(mktemp)"
  $SUDO cat "$AKF" | awk -v want="fbm-$label" -v nets="$nets" '$NF==want { o=$1; sub(/,from="[^"]*"/,"",o); if (nets!="") o=o ",from=\"" nets "\""; $1=o } { print }' > "$tmp"
  $SUDO cp "$tmp" "$AKF" || { rm -f "$tmp"; echo "Could not update the key file." >&2; exit 1; }
  rm -f "$tmp"
  echo "Done. Now: $($SUDO grep " fbm-$label\$" "$AKF" | grep -o 'from="[^"]*"' || echo '(no network limit)')"
  ;;

verify)
  need_account
  bad=0
  H="$(home_of)"; AKF="$(AK)"
  echo "== A. the account itself"
  sh="$(getent passwd "$USERNAME" | cut -d: -f7)"
  echo "  login shell: $sh"; [ "$sh" = "$NOLOGIN" ] || { echo "    -> NOT nologin"; bad=1; }
  pw="$($SUDO awk -F: -v u="$USERNAME" '$1==u{print $2}' /etc/shadow)"
  case "$pw" in "*"|"!"|"!!"|"!*") echo "  password: none usable (shadow field is '$pw')" ;; *) echo "  password: a password hash or an EMPTY password exists -> BAD"; bad=1 ;; esac
  g="$(id -nG "$USERNAME")"; echo "  groups: $g"; [ "$g" = "$USERNAME" ] || { echo "    -> more than its own group"; bad=1; }
  sudol="$($SUDO sudo -l -U "$USERNAME" 2>&1)"
  if echo "$sudol" | grep -qi "is not allowed to run sudo"; then echo "  sudo: not allowed (good)"
  else
    # Some systems (Linux Mint) give EVERY user a few helper commands. That is not a right of this account. So compare with
    # an ordinary unrelated account: only rules this account has and that other account does not are a problem.
    mine="$(echo "$sudol" | sed -n '/may run the following commands/,$p' | tail -n +2 | sed 's/^[[:space:]]*//' | sort)"
    ref="$($SUDO sudo -l -U nobody 2>&1 | sed -n '/may run the following commands/,$p' | tail -n +2 | sed 's/^[[:space:]]*//' | sort)"
    own="$(comm -23 <(echo "$mine") <(echo "$ref") | grep -v '^$' || true)"
    named="$($SUDO sh -c 'cat /etc/sudoers /etc/sudoers.d/* 2>/dev/null' | grep -v '^[[:space:]]*#' | grep -cE "(^|[[:space:]%+])$USERNAME([[:space:],]|$)" || true)"
    if [ -z "$own" ] && [ "${named:-0}" -eq 0 ] && echo "$sudol" | grep -qi "may run the following commands"; then
      echo "  sudo: no rights of its own. It only gets the same few commands every ordinary user on this machine gets (set by the system, listed below); the nologin shell means it cannot run them anyway:"
      echo "$mine" | sed 's/^/      /'
    else echo "  sudo: this account has sudo rights of its own, or sudo said something unexpected:"; echo "$sudol" | sed 's/^/    /'; echo "    -> BAD"; bad=1; fi
  fi
  for f in "$H:750:755:home" "$H/.ssh:700:700:.ssh" "$AKF:600:600:authorized_keys"; do
    path="${f%%:*}"; rest="${f#*:}"; want1="${rest%%:*}"; rest="${rest#*:}"; want2="${rest%%:*}"; nm="${rest#*:}"
    m="$($SUDO stat -c %a "$path" 2>/dev/null)"; o="$($SUDO stat -c %U "$path" 2>/dev/null)"
    if { [ "$m" = "$want1" ] || [ "$m" = "$want2" ]; } && [ "$o" = "$USERNAME" ]; then echo "  $nm: mode $m owner $o (good)"; else echo "  $nm: mode $m owner $o -> expected $want1 owned by $USERNAME"; bad=1; fi
  done
  extra="$($SUDO ls -A "$H/.ssh" 2>/dev/null | grep -vx 'authorized_keys' || true)"
  if [ -n "$extra" ]; then echo "  other files in .ssh: $extra -> BAD (only authorized_keys belongs there)"; bad=1; else echo "  .ssh holds only authorized_keys (good)"; fi
  echo
  echo "== B. every key line carries the restrictions"
  n=0
  while IFS= read -r line; do
    [ -z "$line" ] && continue
    n=$((n+1)); lbl="${line##* }"; opts="${line%% *}"; ok=1
    case ",$opts," in *,restrict,*) ;; *) ok=0 ;; esac
    case ",$opts," in *,port-forwarding,*) ;; *) ok=0 ;; esac
    [ "$(echo "$opts" | grep -o 'permitopen="[^"]*"' | wc -l)" -eq 1 ] && echo "$opts" | grep -q "permitopen=\"127.0.0.1:$PGPORT_LOCAL\"" || ok=0
    echo "$opts" | grep -qE 'command=|environment=|principals=|cert-authority|tunnel=' && ok=0
    if echo "$opts" | grep -q 'from="'; then fr="has a network limit"; else fr="NO network limit"; fi
    if [ "$ok" -eq 1 ]; then echo "  $lbl: restrict + port-forwarding + only 127.0.0.1:$PGPORT_LOCAL ($fr)"; else echo "  $lbl: NOT restricted as intended -> BAD"; bad=1; fi
  done < <($SUDO cat "$AKF")
  [ "$n" -eq 0 ] && echo "  no keys installed yet"
  echo
  echo "== C. other ways in: SSH's effective rules for this account"
  cfg="$(sshd_cfg)"
  if ! echo "$cfg" | grep -qi '^port '; then echo "  could not read SSH's effective settings"; bad=1; else
    get() { echo "$cfg" | awk -v k="$1" '$1==k { $1=""; sub(/^ /,""); print }'; }
    for k in authorizedkeyscommand authorizedprincipalscommand trustedusercakeys authorizedprincipalsfile; do
      v="$(get $k)"; echo "  $k: ${v:-none}"; { [ -z "$v" ] || [ "$v" = "none" ]; } || { echo "    -> another source of keys / certificates exists, outside the per-key restrictions"; bad=1; }
    done
    v="$(get hostbasedauthentication)"; echo "  hostbasedauthentication: $v"; [ "$v" = "yes" ] && { echo "    -> BAD"; bad=1; }
    v="$(get permitemptypasswords)";    echo "  permitemptypasswords: $v";    [ "$v" = "yes" ] && { echo "    -> BAD"; bad=1; }
    v="$(get forcecommand)";            echo "  forcecommand: ${v:-none}"
    v="$(get authorizedkeysfile)";      echo "  key files read: $v"
    echo "$v" | grep -q 'authorized_keys2' && $SUDO test -e "$H/.ssh/authorized_keys2" && { echo "    -> authorized_keys2 exists and would also be read"; bad=1; }
    for k in passwordauthentication kbdinteractiveauthentication gssapiauthentication; do
      v="$(get $k)"; echo "  $k: $v (this account has no usable password and no Kerberos identity, so it cannot be used for it)"
    done
  fi
  echo
  if [ "$bad" -eq 0 ]; then echo "RESULT: VERIFIED - the account and its keys are locked down as intended, and no other way in was found."
  else echo "RESULT: PROBLEMS FOUND - do not add or use keys; paste this output to Claude."; exit 1; fi
  ;;

removekey)
  need_account
  label="$ARG2"
  [[ "$label" =~ ^[A-Za-z0-9_-]{1,32}$ ]] || { echo "Usage: bash stage5d_dell.sh removekey <pc label>" >&2; exit 2; }
  AKF="$(AK)"
  before="$($SUDO grep -c ' fbm-'"$label"'$' "$AKF" 2>/dev/null)"
  [ "${before:-0}" -ge 1 ] 2>/dev/null || { echo "No key labelled '$label' is installed (try: bash stage5d_dell.sh list)." >&2; exit 1; }
  tmp="$(mktemp)"
  $SUDO cat "$AKF" | awk -v want="fbm-$label" '$NF != want' > "$tmp"
  $SUDO cp "$tmp" "$AKF" || { rm -f "$tmp"; echo "Could not update the key file." >&2; exit 1; }
  rm -f "$tmp"
  echo "Removed the key '$label'. That PC can no longer open a tunnel. Any tunnel already open from it ends when it next reconnects;"
  echo "to cut it right now:  sudo pkill -u $USERNAME   (ends ALL open tunnels; apps reconnect with their remaining keys)."
  ;;

undo)
  account_exists || { echo "The account '$USERNAME' does not exist. Nothing to undo."; exit 0; }
  echo "About to DELETE the account '$USERNAME' and all its keys. Every PC loses its tunnel. PostgreSQL, the share and your own login are untouched."
  read -r -p "Type YES to delete it: " ans
  [ "$ans" = "YES" ] || { echo "Nothing deleted."; exit 0; }
  snap_before="$(snapshot)"
  $SUDO pkill -KILL -u "$USERNAME" 2>/dev/null
  $SUDO userdel -r "$USERNAME" 2>&1 | grep -v "mail spool"
  if account_exists; then echo "The account is still there; paste this to Claude." >&2; exit 1; fi
  echo "Removed '$USERNAME'."
  compare_snapshots "$snap_before" "$(snapshot)"
  ;;

*)
  sed -n '2,26p' "$0" | sed 's/^# \{0,1\}//'
  exit 2
  ;;
esac
