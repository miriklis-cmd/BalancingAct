# Setting up the file share on the Linux Dell

**Status (2026-12-17): DONE and in use.** Written 2026-12-09 as a plan to run by hand; Parts 3 to 5 were run on 2026-12-09 and the share passed Part 6 from the Lenovo over the LAN (2026-12-09) and over Tailscale (2026-12-14). The HP test (Part 6 step 6) is still to do. See "What was actually done" below, which replaces the steps where they differ. Claude never touches the Linux Dell: Jack runs every command.
Written 2026-12-09. See ROADMAP.md, "Plan agreed with Jack, 2026-12-09".

## What this is for

The Linux Dell (Dell Vostro 3750 laptop, Linux Mint, PostgreSQL 18, <LAN ADDRESS> on the office network) gets one shared
folder that the HP and the Lenovo can reach. It holds:

- the finalized days (`history`), copied there by the app after each Finalize;
- `names.txt` and `mixedlots.txt` (later; each PC keeps its own local copy as well).

Nothing else goes there. The working sheet travels between the PCs through OneDrive, not through this share. The 2008 R2 Dell
is not involved and is not joined to anything.

## Safety rules for this guide

- Do the parts in order. **Stop and tell Claude if any output differs from what is described.**
- Part 1 only looks. It changes nothing. Send Claude the output (nothing in it is secret; hide the names of other devices
  from `tailscale status` first).
- Part 3 onwards changes the Linux Dell. Each change can be undone (Part 7).
- The share password is typed at a prompt. **Never type it into a chat or a file.** Keep it in your password manager.
- PostgreSQL, pgAdmin, the SSH tunnel and Tailscale are not changed by anything here.

## Part 1 - look first (changes nothing)

Run these on the Linux Dell, in a terminal:

```
lsb_release -a
ip -br addr
systemctl is-active smbd nmbd
dpkg -l samba | tail -1
df -h /srv /home
sudo ufw status verbose
tailscale status
ls -la /srv
```

What we want to know: the Linux version; the network address (expected <LAN ADDRESS> on the <LAN SUBNET> network);
whether Samba is already installed (expected: not); how much free space there is; the current firewall rules; the Tailscale
network interface name (expected `tailscale0`).

## Part 2 - the decisions this guide assumes

| Item | Value | Why |
|---|---|---|
| Folder | `/srv/fbm` | outside anyone's home folder |
| Share name | `fbm` (reached as `\\<LAN ADDRESS>\fbm`) | short; not listed when browsing the network |
| Account | `fbmshare`, a share-only account that cannot log in to the Linux Dell | not tied to your own login, and not joined to the 2008 R2 domain, so the share works even if the 2008 R2 Dell is off |
| Who can connect | the office network <LAN SUBNET> and Tailscale only | not the internet |
| Protocol | SMB 2.1 or newer, port 445 only | old SMB1 and NetBIOS are off |

### What Part 1 showed (2026-12-09)

All as expected: Linux Mint 22.3, Samba not installed, `/srv` empty on the main disk (100 GB free), the firewall allows only SSH
from the office network, Tailscale is `tailscale0`. **One thing to fix before the HP goes live:** the Linux Dell is on **Wi-Fi**
(`wlp2s0b1`, <LAN ADDRESS>); its cable port `enp4s0` is not connected. A file share on Wi-Fi works for testing but drops out more
easily. Before real use: plug in the cable, and reserve the address in the router so it never changes (the router needs the
network card's MAC address from `ip link show`). If the address changes, use the new one everywhere below.

## Part 3 - install and create the folder

```
sudo apt update
sudo apt install samba
sudo adduser --system --no-create-home --shell /usr/sbin/nologin --group fbmshare
sudo mkdir -p /srv/fbm/history /srv/fbm/shared
sudo chown -R fbmshare:fbmshare /srv/fbm
sudo chmod -R 2770 /srv/fbm
sudo smbpasswd -a fbmshare
```

The last command asks you to type the share password twice (it does not show it). Use a long one (20+ characters).

## What was actually done on 2026-12-09 (this replaces the steps below where they differ)

Parts 3 to 5 were run on the Linux Dell and Part 6 steps 1 to 4 passed from the Lenovo on the home network (PowerShell `copy` replaces a file silently; it does not ask). Differences from the text below:

- The original `/etc/samba/smb.conf` is saved as `/etc/samba/smb.conf.orig` (not `.bak-before-fbm`). Use `.orig` in Part 7.
- The whole Samba file was written in one go instead of editing it, with `workgroup = WORKGROUP`, `server role = standalone server`, `map to guest = never`, `load printers = no`, and the share set to `browseable = yes`, `force user = fbmshare`, `force group = fbmshare`. `testparm -s` read it cleanly.
- `nmbd` is disabled and `samba-ad-dc` is masked (installing Samba had switched both on).
- Only the home-network firewall rule was added (`445/tcp` from <LAN SUBNET>). The `tailscale0` rule was not added.
- Part 6 step 5 (Tailscale, `TAILSCALE IP`) passed on 2026-12-14 from the Lenovo: connect, list, copy in, delete. The Lenovo can use `\\TAILSCALE IP\fbm` as its central folder at work and at home (the Tailscale address does not change when the Linux Dell moves to a cable). The HP (no Tailscale) uses the LAN address.
- Still to do: Part 6 step 6 (the HP).
- The Linux Dell is still on Wi-Fi at <LAN ADDRESS>. When it moves to a cable its address will change: reserve it in the router, then on each PC `net use \\<old address>\fbm /delete`, connect again with the new address, and change the address in Settings in both apps.

## Part 4 - the Samba settings

Make a backup first, then edit:

```
sudo cp /etc/samba/smb.conf /etc/samba/smb.conf.bak-before-fbm
sudo nano /etc/samba/smb.conf
```

In the existing `[global]` section, add these lines (keep everything else as it is):

```
   server min protocol = SMB2_10
   smb ports = 445
   disable netbios = yes
   hosts allow = 127.0.0.1 <LAN SUBNET> 100.64.0.0/10
   hosts deny = ALL
```

At the very end of the file add the share:

```
[fbm]
   path = /srv/fbm
   valid users = fbmshare
   read only = no
   browseable = no
   create mask = 0660
   directory mask = 2770
```

Check the file reads cleanly (this changes nothing), then start Samba:

```
testparm -s
sudo systemctl enable --now smbd
sudo systemctl disable --now nmbd
```

`testparm` must print the settings and no error. If it complains, send Claude the message.

## Part 5 - the firewall (the Linux Dell currently denies everything not listed)

```
sudo ufw allow from <LAN SUBNET> to any port 445 proto tcp
sudo ufw allow in on tailscale0 to any port 445 proto tcp
sudo ufw status verbose
```

Send Claude the last output. The second rule is probably not needed: Tailscale usually lets its own traffic past the firewall by
itself, so Samba's own `hosts allow` line and the share password are what really limit access over Tailscale. It does no harm to
have it. Part 6 step 5 shows whether it matters.

## Part 6 - connect from a Windows PC and test (the Lenovo first)

In a normal PowerShell window:

```
net use \\<LAN ADDRESS>\fbm /user:fbmshare * /persistent:yes
dir \\<LAN ADDRESS>\fbm
```

The first command asks for the password (typed, not shown) and remembers it for this PC. Then check, in order:

1. `dir` lists `history` and `shared`.
2. Copy any small file in: `copy C:\Windows\win.ini \\<LAN ADDRESS>\fbm\history\test1.txt`
3. Copy it again with the same name: it should ask or overwrite as you expect, and the file is still readable afterwards.
4. Delete it: `del \\<LAN ADDRESS>\fbm\history\test1.txt`
5. From the Lenovo at HOME (Tailscale on, office network not available), repeat steps 1-4 using the Linux Dell's Tailscale address in place of <LAN ADDRESS>.
6. Then repeat on the HP.

If Windows says the connection "requires signing" or "is not allowed", send Claude the exact message.

## Part 7 - how to undo it all

```
sudo systemctl disable --now smbd
sudo ufw delete allow from <LAN SUBNET> to any port 445 proto tcp
sudo ufw delete allow in on tailscale0 to any port 445 proto tcp
sudo smbpasswd -x fbmshare
sudo cp /etc/samba/smb.conf.bak-before-fbm /etc/samba/smb.conf
```

The files in `/srv/fbm` stay until you delete them.

## Things to know

- **The Linux Dell has one mechanical disk.** The share is not a backup. Every finalized day also stays on the PC that finalized
  it, and the backup drive gets a copy of `/srv/fbm` and the PostgreSQL dump.
- **Anyone using the HP or the Lenovo can reach the share** once the password is saved there. That is the same trust as the PCs
  themselves.
- **If the Linux Dell is off,** Finalize still works (it saves on the PC first), and the copy happens when it is back.
- The app's own checks (never silently replace a different file for the same day, keep a replaced record in `history\replaced`, give up quickly when unreachable) are built (v0.25.45-0.25.51) and are separate from this guide.
