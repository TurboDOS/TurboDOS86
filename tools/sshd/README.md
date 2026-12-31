# SSHD: SSH for TurboDOS-Zig

`SSHD` lets users work on a [TurboDOS-Zig](https://github.com/TurboDOS/TurboDOS-Zig) machine
over a network that nobody has to trust. It is `TELNETD` with encryption: each connection
gets a session of its own, Ctrl-S `D` disconnects and leaves it running, and whoever logs
on again can go back to it. See `docs/TURBODOS_ZIG_TELNET.md` there for all of that.

It is here and not in TurboDOS-Zig because it contains wolfSSH and wolfSSL, which are in C
and under the GPL, as `TCPIPS.386` does (`../tcpip386`).

## Setting it up

1. The `.GEN` file needs the modules `SVCMGR`, `NETFRM`, `SOCMGR`, `PTYMGR` and `RNDMGR`.
2. **The machine needs random numbers** (`docs/TURBODOS_ZIG_RANDOM.md` there). Without them
   `SSHD` ends at once and says so.
3. `TCPIP` must have an address (`TCPIP.CFG`), and `USERID.SYS` must be on drive A, best in
   the library of user 31, which no user can get into. In library 0 every user with the
   number 0 can read it.
4. Copy `SSHD.R64`, `SSHD.R32` or `SSHD.X64` to drive A. In `SERVICES.SYS`:

   ```
   TCPIP, RESTART READY,             TCPIP
   SSH,   RESTART READY AFTER=TCPIP, SSHD
   ```

Then `ssh barbara@machine`. `SSHD {port} {file}` uses another port than 22, and another file
for the host key. `SERVICE LOG SSH` shows the fingerprint of the host key, who has logged on
and from where, and which connections have ended without a log-on.

## Who may log on

- **With a password:** the user id and the password of `USERID.SYS`, in capitals or not. **A
  user without a password can't log on this way.** Each wrong one takes a second, and after
  three the connection ends. TurboDOS passwords have 8 characters at most and are not
  encrypted in the file, so a key is better.
- **With a key:** `AUTHKEYS.SYS`, in the same library as `USERID.SYS` and nowhere else, has a line for each key, as `AUTHKEYS`
  of `TCPIPS.386`: the user id, and then what `ssh-keygen -t ed25519` writes into its `.pub`
  file.

  ```
  barbara ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAA... barbara@home
  ```

  Only Ed25519 keys work, and no options. The user must be in `USERID.SYS` too, with or
  without a password.

Both files are read at every log-on, so a change counts at once. `LOGON` doesn't run: the
session begins with the user number, the drive and the command line of `USERID.SYS`. If there
is a `SYSLOG.SYS`, the log-on is written there with the activity `SSH`, and without that line
nobody gets in. All of these files can be 16 KB at most.

## The host key

Clients recognize the machine by it. `SSHD` makes `HOSTKEY.SYS` at its first start, beside
`USERID.SYS`, in the format of OpenSSH. **Whoever can read this file can pretend to be this
machine.** The file server can, and whoever has its disk, and in library 0 also users with the
number 0.

- It must be in the same library as `USERID.SYS`. If it is in library 0 and `USERID.SYS` is
  not, `SSHD` says so and ends.
- It is never replaced. If it is damaged, `SSHD` says so and ends. Delete it for a new key:
  all clients then warn that the machine has changed.
- Machines that share drive A need a file each: `SSHD 22 HOST2.SYS`.
- One of your own: `ssh-keygen -t ed25519 -N "" -C "" -f HOSTKEY.SYS`.

## What it can do

- Key exchange `curve25519-sha256`, host key `ssh-ed25519`, `aes128-gcm@openssh.com` and
  `aes128-ctr` with `hmac-sha2-256`. OpenSSH has had these since 2014.
- One session for each connection, with a terminal or without (`ssh -T`). The size of the
  window goes to the session. All 256 bytes go through both ways, but a program must switch
  the session to 8 bits first (`SETATTN RAW`).
- **Not here:** commands (`ssh host VER`), SFTP and SCP, forwarding, agents.
- 8 sessions together with those of `TELNETD`, and 4 connections where nobody has logged on,
  which have two minutes, and 20 seconds for the first key exchange. After a key exchange with a stranger the next one waits twice as
  long as it took.
- AES here uses tables. A program on the same machine that can measure the cache could in
  theory learn something about a key from that.

## Building it

Zig 0.17.1, and the source of TurboDOS-Zig:

```bash
cd tools/sshd
../tcpip386/fetch-wolf.sh wolf-source           # once: wolfSSL 5.9.6 and wolfSSH 1.6.0, checksums verified
zig build -Dturbodos=/path/to/TurboDOS-Zig      # zig-out/bin/SSHD.R64, .R32 and .X64
zig build test                                  # the files of keys, on this machine
```

`-Dwolf=DIR` keeps the sources elsewhere.

## Tests

```bash
TURBODOS_ZIG=/path/to/TurboDOS-Zig TDFSD_BIN=/path/to/tdfsd python3 tests/run_sshd.py
```

It needs what `tests/run_sockets.py` of TurboDOS-Zig needs, and `ssh`, `ssh-keygen`,
`mkfs.fat` and mtools, and Python's `paramiko` for the client that never reads (without it
that one test says SKIPPED). With the client of OpenSSH, on all three CPUs: right and wrong
passwords and keys, the host key (made, found again, from `ssh-keygen`, damaged), a long
text, all 256 bytes, new keys in the middle of it, going back to a session also from Telnet,
what is refused, strangers, damaged connections (`FUZZ_SECONDS`, 10), idle connections, and
the files in library 31, in the wrong library and on a FAT disk, and a client that asks and
never reads the answers.

Not tested: a real machine, KVM, and other clients than OpenSSH 9.6 and paramiko.

## Files

- `sshd.zig`: the program: who may log on, and the connection between SSH and a session
- `ssh.c`, `ssh.h`: wolfSSH for one connection, made from `../tcpip386/ssh.c`
- `hostkey.zig`, `authkeys.zig`: the two files of keys
- `wolf/user_settings.h`: what differs from the options of `TCPIPS.386`
- `src/user/remote/server.zig` in TurboDOS-Zig: sessions and limits, shared with `TELNETD`

## Licence

wolfSSL and wolfSSH are under the **GNU General Public License, version 3**, so the whole
program is when you give it to others: with it go the licence text
(`wolf-source/wolfssl/COPYING`) and the sources or an offer of them. For your own machines
there is nothing to do. More in `../tcpip386/README.md`.
