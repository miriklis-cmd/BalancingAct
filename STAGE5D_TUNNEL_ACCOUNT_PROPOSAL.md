# Step 5d proposal: a locked-down account that can only open the database tunnel

Status: **APPROVED by Jack 2026-12-19** (decisions below answered: name `fbm-tunnel` OK; no passphrase OK; `from=` limit yes; Lenovo only for now). Scripts written and rehearsed in 0.28.25; nothing is created on the Linux Dell until Jack runs them. Written 2026-12-18 for Jack's approval. Creating a Linux account on the Linux Dell is a change to the shared operating system, so it needs Jack's separate approval (BinTracker's reviewer asked for the same: permissions, key restrictions, allowed forwarding, and how to revoke). No global SSH, firewall, Tailscale or PostgreSQL setting is changed by this step.

## Why

Today a PC reaches the price-history database only if a person opens an SSH tunnel by hand, using Jack's own administrator key. That key must never sit on every PC (it can do everything). Step 5e will let the app open the tunnel itself, silently, so nobody has to type anything. For that each PC needs its **own key that can do exactly one thing**: carry a connection to PostgreSQL on the Linux Dell, and nothing else.

## The account

| | |
|---|---|
| Name | `fbm-tunnel` (made up for this job; not a person) |
| Login password | none (locked). Password login is impossible; the server already refuses passwords for SSH |
| Shell | `/usr/sbin/nologin` (no command line, ever) |
| Groups | none. Not in `sudo`, not in the share's group, no access to `/srv/fbm` or the history folder |
| Home | `/home/fbm-tunnel`, holding only `.ssh/authorized_keys` (folder mode 700, file mode 600, owned by the account) |
| Files it can write | none that matter (its own home only) |
| Programs it can run | none (see key restrictions: even a forced command is refused) |

## The keys (one per PC)

Each PC makes its own key pair (ed25519). The **private** key never leaves that PC. Only the **public** key is added to the Linux Dell, as one line in `/home/fbm-tunnel/.ssh/authorized_keys`, written by a script I supply (`tools/stage5d_dell.sh addkey`). Each line is limited by SSH's own per-key options, so the restriction lives in that one file and **no global `sshd_config` change is needed**:

```
restrict,port-forwarding,permitopen="127.0.0.1:5432",from="<ALLOWED NETWORKS>" ssh-ed25519 AAAA... fbm-<pc label>
```

- `restrict` switches everything off (shell, terminal, agent and X11 forwarding, file copy, `~/.ssh/rc`), then `port-forwarding` switches back on only forwarding.
- `permitopen="127.0.0.1:5432"`: the **only** destination a tunnel can go to is PostgreSQL on the Linux Dell itself. A request to any other port or machine is refused.
- `from="..."`: the key works only from the address(es) typed when the script runs (never stored in the repo). **After BinTracker's review the default is a single address: the PC's own Tailscale address followed by /32** (found on the PC with `tailscale ip -4`), not the whole Tailscale range and not the shop network. A shop-network address is added only if that PC must connect without Tailscale. The app (step 5e) will connect to the Linux Dell's Tailscale address, which works the same at home and at work, so the source address the Linux Dell sees is always the PC's Tailscale address.
- The key has **no passphrase**, because the app must open the tunnel by itself (5e). On the PC the private key sits in `%LOCALAPPDATA%\BalancingAct\` with Windows file permissions that only that Windows user can read (SSH on Windows refuses a key with open permissions, so this is enforced).

## If a PC's source address changes

A PC's Tailscale address is fixed for as long as that device stays registered. If it is ever re-registered (new address), the tunnel simply stops working (it is refused, never opened to anyone else). The fix is one command on the Linux Dell, with no need to paste the key again: `bash stage5d_dell.sh setfrom <pc label>` and type the new address. If the PC must also connect from the shop network, add its address there the same way.

## What a stolen key could and could not do (honest version)

- Could: open a pipe to PostgreSQL's port on the Linux Dell, from an allowed network (if `from=` is used).
- Could not: log in, run anything, copy files, reach any other port, or see the share.
- PostgreSQL still demands a user name and password. The FBM read-only users can only read FBM's tables. The tunnel does not choose the database; PostgreSQL's own login does. Because PostgreSQL is shared with BinTracker later, **the tunnel gives a network path to the whole PostgreSQL server; BinTracker's and FBM's roles are what keep each side out of the other's data** (already set up that way).
- Revoke it in one command (below).

## Revoking

- One PC (lost, replaced, sold): `bash stage5d_dell.sh removekey <pc label>` deletes that PC's line. That PC can no longer open a tunnel; every other PC is unaffected.
- Everything: `bash stage5d_dell.sh undo` deletes the account and its home. PostgreSQL, the share, BinTracker and Jack's own login are untouched.
- Jack's own administrator login and the existing pgAdmin tunnel are not changed.

## What would change on the Linux Dell

- Adds: one user (`fbm-tunnel`), its home folder with one file.
- Changes nothing else: no `sshd_config`, no firewall (ufw), no Tailscale, no `postgresql.conf` or `pg_hba.conf`, no systemd units, no packages installed, no cron.
- Resources: an idle tunnel is one small `sshd` process per connected PC; nothing runs when no PC is connected.

## Proving it on the real Linux Dell (not only on the rehearsal machine)

- `bash stage5d_dell.sh verify` (read only) inspects the real machine: login shell is nologin; no usable password; only its own group; no sudo rights; home, `.ssh` and `authorized_keys` modes and owner; nothing but `authorized_keys` in `.ssh`; every key line has `restrict`, `port-forwarding`, exactly one `permitopen` (127.0.0.1:5432) and a `from=`; and no other way in: no `AuthorizedKeysCommand`, no `TrustedUserCAKeys` (certificate login), no principals file, no host-based or empty-password login, no `authorized_keys2`. Password and keyboard login being on server-wide does not matter for this account because it has no usable password; the output says so. It ends `RESULT: VERIFIED` or `PROBLEMS FOUND`.
- `create` and `undo` each print a before/after snapshot of what must not change (every other user and group, open SSH connections, PostgreSQL listening and its service) and say `Nothing else changed`.
- Tests F1 to F10, run by Jack from the Lenovo against the real Linux Dell, prove the behaviour end to end: public-key forwarding works; interactive login, commands, scp, sftp, other ports and other machines are refused. The scratch-server rehearsal is evidence only; these are the real proof.

Note found on the real machine (2026-12-19): the Linux Dell runs Linux Mint, whose sudoers gives every ordinary user four Mint helper commands without a password. The account has **no sudo rights of its own** (not named in sudoers, no sudo group). It only receives what every other user receives, and its nologin shell means it can never run them. We do not change global sudoers (agreed boundary), so `verify` lists them and explains.

## Review outcome (BinTracker, 2026-12-19)

No objection and no conflict with BinTracker; `permitopen="127.0.0.1:5432"` on the shared PostgreSQL port is acceptable (the tunnel grants no database permissions; FBM and BinTracker keep separate roles, credentials and databases). Two refinements asked for and added in 0.28.26: (1) the narrow `from=` above, with a documented way to change it; (2) verification on the real machine (`verify`, the snapshots, F1 to F10). Existing safeguards kept: no sudo, no access to the FBM share or BinTracker files, no global sshd change, no PostgreSQL network or authentication change, no Tailscale or UFW change, no change to the administrator's login or Jack's SSH administration, no new background service, independent key revocation and safe removal.

## Before it is created: read-only checks

`bash stage5d_dell.sh check` only reads. It must show: that SSH's global rules would not block a new account (no `AllowUsers` / `AllowGroups` list that excludes it), that `AllowTcpForwarding` is on, that no global `PermitOpen` / `Match` block conflicts, that the name is free and that `/usr/sbin/nologin` exists. If any of these would need a **global** SSH change, I stop and come back to Jack with options; I do not change global SSH.

## Scripts I would write (not written yet; they come after approval)

- `tools/stage5d_dell.sh check | create | addkey | removekey | list | undo`: run on the Linux Dell (with sudo); rehearsed on a scratch system here first, like the Stage 2 and 5a scripts. It never handles a private key or a password.
- `tools/stage5d_pc.ps1`: run on a PC; makes that PC's key pair with the private key in `%LOCALAPPDATA%\BalancingAct\` and locked down, and prints only the public key for Jack to paste into `addkey`.

## Tests (to be run by Jack, listed in chat and Testing.md as F1 to F10)

| # | Test | Expected |
|---|---|---|
| F1 | Try the account from a PC with no key added | refused |
| F2 | Log in as the account with an added key | no shell: the connection closes at once |
| F3 | Ask it to run a command (`whoami`) | refused |
| F4 | Open a tunnel to 127.0.0.1:5432 with the PC's key, then press the Test database connection button | "Connected to the test database" |
| F5 | Ask for a tunnel to another port on the Linux Dell (for example 22) | refused ("administratively prohibited") |
| F6 | Ask for a tunnel to another machine | refused |
| F7 | Try `scp` / `sftp` as the account | refused |
| F8 | Repeat F4 from home over Tailscale | works |
| F9 | Repeat F4 at work on the shop network | works |
| F10 | Add a throwaway key, confirm it works, `removekey` it, confirm refused; finally check your own login, PostgreSQL and the share are unchanged | all as stated |

## Decisions needed from Jack

1. **Account name `fbm-tunnel`:** OK? (Recommended.)
2. **No passphrase on the PC keys** so the app can open the tunnel by itself (5e), protected by Windows file permissions: OK? (Recommended. The alternative is typing a passphrase each time the app starts, which defeats the point.)
3. **`from=` limit:** yes (decided 2026-12-19), narrowed after the BinTracker review to the Lenovo's own Tailscale address followed by /32. Jack types it when the script runs.
4. **Which PCs get a key now:** the Lenovo; the HP later when the app runs on it.
5. **BinTracker's reviewer** (ChatGPT) sees this proposal before creation. A paste-ready summary is in the chat.

## Sequence once approved

1. I write and rehearse the two scripts and send the zip. Nothing touches the Linux Dell yet.
2. Jack copies `stage5d_dell.sh` to the Linux Dell and runs `check` (read-only) and shows me the output.
3. If clean: `create`, then on the Lenovo `stage5d_pc.ps1`, then `addkey`, then tests F1 to F10 (F8 at home, F9 at work).
4. Only then step 5e (the app opens the tunnel itself).
