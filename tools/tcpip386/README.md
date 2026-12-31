# TCPIP.386: TCP/IP for TurboDOS 86 PC SMP

`TCPIP.386` gives the whole machine one fixed IPv4 address on its virtio-net card, next to the `tdfsd` traffic on the same card. It uses [lwIP](https://github.com/lwip-tcpip/lwip) 2.2.1 without an operating system. It answers ARP and ping, and it can be a **Telnet server** for the consoles of other APs, an **FTP server** for the files of all drives and the **guest agent** that Proxmox asks for the IP address and for a clean shutdown. There is no UDP, DHCP or routing yet.

[`TCPIPS.386`](#tcpips386), for a Pentium or later, is the same program with an **SSH server** for the same consoles and an **SFTP server** for the files, which encrypt what Telnet and FTP do not.

It needs a FAT boot with a virtio-net card: `INT 0x30` functions 242-244 ([Programmer's Guide](../../pcsmp/PROGRAMMERS_GUIDE_386.md)) give it the frames, and 245-247 the consoles.

## Running it

Copy `TCPIP.386` and `TCPIP.CFG` to `A:` and set the address in `TCPIP.CFG`:

```text
; comment
ADDRESS 192.168.0.36
MASK    255.255.255.0
;GATEWAY 192.168.0.1
;TELNET 2 3
;USERS A:USERID.SYS
;FTP
;ATTENTION ^S
;AGENT COM1
```

`GATEWAY` is optional: without it the machine answers only its own network. Then start it on a spare AP. It keeps that AP until it ends:

```text
A}TCPIP
TCPIP: address 192.168.0.36 mask 255.255.255.0 gateway none
TCPIP: ready, Q ends it, S shows counts
```

- `TCPIP D:NAME.CFG` reads another file.
- It does not check whether another machine already has the address.
- There are 128 receive buffers, so bursts of frames and the fragments of large pings come through. If they are all full, frames are lost.

## Telnet

> **The login is simple, and nothing is encrypted.** Anyone who can listen on the network sees user ids and passwords. Whoever is logged on has an AP as user 0 with full privileges, can use all drives and can read `USERID.SYS` with everyone's password. The machine's own screens (`Alt-Fn`) ask for nothing. Turn Telnet on only in a network that you trust.

Telnet is off until `TCPIP.CFG` has a line with the APs that it may use, for example `TELNET 2 3`. The AP that runs `TCPIP` is left out. A client that connects logs on and gets a menu:

```text
System log on
Enter user id: barbara
Enter password:

  AP 2   free
  AP 3   detached, BARBARA

Number = connect to that AP, R number = give a detached AP back to the
machine's own console, Q = quit: 2

Connected to AP 2. Ctrl-S D or closing the connection detaches it.
```

Press Return for the prompt.

### Users

The users are in `A:USERID.SYS`, a text file in the format of the `LOGON` command (User's Guide, `LOGON`), one line for each:

```text
userid,password,uu{P},{d:},{cmdline}
barbara,shazam,0
admin,xyzzy,0P
```

- User id and password have up to 8 characters; capitals do not matter. If a user id is there twice, the first one counts.
- **A user with an empty password field gets in without a password**, as with `LOGON`.
- `P` makes a privileged user, who can also use the sessions of others. The user number (0-31) must be there, but it, the drive and the command line do nothing yet: every session is user 0 on the drive where the AP is.
- A line that is wrong is ignored, and so is one that starts with `;`.
- The line `USERS D:NAME.EXT` in `TCPIP.CFG` names another file.
- The file is read at each login, so a change works at once. It does not end sessions that are already there.
- **Without the file, or without a right line in it, Telnet stays off** and the console says why. If the file goes away later, nobody can log on (`Unable to log on`). There is no setting for Telnet without a login.
- As with `LOGON`, a wrong user id gets another answer (`Invalid user id`) than a wrong password (`Incorrect password`), so anyone who can connect can find out which user ids there are.

Each wrong try is answered after two seconds. After three, or a minute without a login, the connection is closed. The console of `TCPIP` shows a line for each login and each connection that ended without one, at most ten of each kind in a minute and then only their number. It never shows what was typed.

While the file is read, everything else in `TCPIP` waits: normally some milliseconds. On a `tdfsd` drive whose server does not answer it was about 3 seconds, and then `TCPIP` tries again only after half a minute. `A:` is the better place. After `^S` on the console of `TCPIP`, its next line stops all sessions until `^Q`.

### Sessions

- **The machine's own console** of that AP shows `[This console is in use by Telnet]`, and keys typed there are lost.
- **Closing the connection detaches the AP.** It and its program go on, but their output is thrown away until its user or a privileged one connects again. The screen is not redrawn. `R 2` in the menu gives AP 2 back to the machine's own console, and only they can do that.
- **`Ctrl-S` and then `D` closes the connection** from the keyboard, in Telnet and SSH alike, and so detaches the AP. `Ctrl-S` is the attention request of TurboDOS and goes to the AP as always, so its other answers (`Ctrl-Q`, `Ctrl-C`, `Ctrl-P`, `Ctrl-L`) work as before. After `Ctrl-S D` the AP gets a `Ctrl-Q`, so its program does not stay stopped. This works at any time, also while a program computes and looks at no key. `D` counts only as the very next key; after a wrong one type `Ctrl-S D` again. Keys that the AP had not taken yet are dropped.
- **If the APs have another attention key**, tell the server: see [The attention key](#the-attention-key).
- A client that crashes or loses its network is noticed after about two minutes. Until then its AP stays `in use`.
- A client that stops reading holds up the program on its AP, and nothing is lost.
- There can be 12 connections at once, also counting those that have not logged on yet. One that chooses nothing in the menu for two minutes is closed.
- When `TCPIP` ends in any way, all consoles go back to the machine.

### The attention key

The attention key of the APs is `ATNCHR` in `OSSLAVES.PAR`, and `RESCHR` is the key that lets a stopped program go on. The server cannot see them. It takes them to be `Ctrl-S` and `Ctrl-Q`, unless the configuration file has an `ATTENTION` line:

```text
ATTENTION ^\
ATTENTION ^\ ^R
ATTENTION OFF
```

- The first key is `ATNCHR`: here `Ctrl-\` and then `D` disconnects, in Telnet and SSH, and `Ctrl-S` goes to the programs like any other key. The message `Connected to AP 2` names the key.
- The second key is `RESCHR`. Without it, it is `Ctrl-Q`.
- `OFF`: no key disconnects, only closing the connection does.
- **Change `ATTENTION` and `OSSLAVES.PAR` together.** If they differ, the key of the `ATTENTION` line still disconnects, but the AP takes both keys as normal typing, and a program that waits for a key gets them.
- The line counts for all APs. An AP that runs FreeDOS has no attention key and gets both keys too.

### Starting it at boot

Each AP runs the command in its own `WARMSTnn.AUT` on `A:`. For AP 1:

```text
A}AUTOLOAD TCPIP
A}RENAME AUTOLOAD.AUT WARMST01.AUT
```

`TCPIP` then starts when the machine boots, after `PCSRESET 1`, and again after `Q` or an abort. To stop that, delete `WARMST01.AUT` first (`DELETE WARMST01.AUT ;N`), from any AP.

### Reaching a VM

- **Bridged virtio-net card** (such as on Proxmox): clients connect to the address in `TCPIP.CFG`. It must be free on that network. This has not been tested yet.
- **QEMU without a bridge:** `TELNET=2323 pcsmp/run-serial.sh fat IMAGE` forwards port 2323 of `BIND` (127.0.0.1) to port 23 of `192.168.0.36` inside the VM's private network. It needs no privileges.

## FTP

> **Nothing is encrypted here either**, and the same file has the users. Everyone who logs on can read, replace and delete the files on all drives, also `USERID.SYS` and the system files. Turn FTP on only in a network that you trust.

FTP is off until `TCPIP.CFG` has the line `FTP`. Like Telnet it also needs the file of users (["Users"](#users)), with the same limits on wrong tries and time. It works with or without Telnet. There is no anonymous login.

```text
FTP                          ; data on ports 50021 and 50022
FTP 40000                    ; data on ports 40000 and 40001
FTP 50021 192.0.2.7          ; and clients are told this address for data
```

- **Two users at once.** Set a client that opens more connections (such as FileZilla) to one or two.
- Clients that were used: `curl`, `wget` and Python's `ftplib` in the tests, and WinSCP (protocol FTP, no encryption) by hand, by John.
- **Passive mode only** (`PASV` and `EPSV`). Each user has a port of their own for data, and it takes only one connection, from the address that the user is logged on from. `PORT` and `EPRT` are refused.
- **The address** in the line matters only behind port forwarding, and only for clients that believe what `PASV` says. Forward port 21, and both data ports to the same numbers.

### Drives, directories and names

- `/` lists the drives: `/A`, `/B` and so on. Below that there are directories on FAT drives and on those of `tdfsd`. CP/M drives have none.
- Names have 8 and 3 characters, and capitals do not matter. `*` and `?` work only in `LIST` and `NLST`, for `mget` of simple clients. `$.DIR` and `$.DSK` are not files here.
- All files are those of user 0. The directories of users 1 to 31 on a `tdfsd` drive are not shown.
- `LIST` looks like that of Unix, with the date but not the time. Files on FAT and `tdfsd` drives have the date of their last change, and `MDTM` gives it with the time, in UTC if there is a [time zone](#time-zone). TurboDOS writes no dates on CP/M drives: such files show 1 January 1980, and `MDTM` says that there is none.

### Time zone

TurboDOS stamps files with the time of its clock and knows no time zones, but `MDTM`, and SFTP in `TCPIPS.386`, give times in UTC. If the clock has local time, tell the program how far that is from UTC, or clients show the files some hours off:

```text
TIMEZONE -5 US
TIMEZONE +1 EU
TIMEZONE +5:30
```

- The number is the normal time (winter), east of UTC with `+` or without a sign, west with `-`.
- `US` or `EU` adds an hour in summer, by the rules there: since 2007 from the second Sunday in March to the first in November (`US`), since 1996 from the last Sunday in March to the last in October (`EU`). Older files get the older rules from 1980 on; in some countries of Europe those were different. Other rules, such as those of the southern half of the world, are not there.
- Without the line the clock is taken to be in UTC. In a VM that is so unless it is started with `-rtc base=localtime`.
- The same zone counts for the files on `tdfsd` drives, whose server gives them its local time.
- It changes only what is told to clients: not the clock, not `DIR`, not the day that `LIST` shows.

### What happens to files

- **No byte is changed**, with `TYPE A` or `TYPE I`. Text files of TurboDOS have CR LF, as FTP wants. A Unix file stays with LF alone. Lengths are exact, except where the drive only knows the number of 128-byte records.
- **An upload has a temporary name** (`$FTP$0.NEW`) until all of it is there. Then it takes the place of the old file. If the client aborts or its connection is lost, or the disk is full (`452`), the new file is deleted and the old one stays as it was.
- FTP has no other sign for "that was all" than the end of the data connection. So if a client closes only that one too early, the server cannot know. If the client's machine crashes or its network fails, the upload is given up after a minute.
- If `TCPIP` itself is aborted or the machine stops in the middle, `$FTP$0.NEW` stays and the next upload into that directory deletes it. If there is a `$FTP$0.OLD` next to it, that is the old file: rename it.
- Read-only files are not replaced, deleted or renamed. `RNTO` never replaces a file.
- A file that another AP or machine has open can be read if they allow it, but not replaced, deleted or renamed. **FAT drives have no such locks:** there a program that is still reading the old file gets an error.

### Limits

- About 150 to 200 KB/s in and 160 to 325 KB/s out for one user in QEMU without KVM. The speed is mostly that of the drive: each 128 bytes are one call.
- A transfer in which nothing moves for a minute is given up, and a login without a command is closed after five minutes.
- There is no `REST` (to go on with a broken transfer), `APPE`, `MLSD` or TLS.

## Guest agent

With an `AGENT` line the program is the QEMU guest agent of the machine. Proxmox then shows the IP address on the Summary page, and its Shutdown and Reboot buttons end TurboDOS cleanly.

```text
AGENT COM1
```

The VM needs `agent: enabled=1,type=isa,freeze-fs=0`, and a full stop and start after that change. `type=isa` adds a serial port, which is `COM1`, or `COM2` if the VM has a `serial0`. A master with serial consoles needs `serial0`, because `COM1` is its console. `freeze-fs=0` is there because the agent cannot hold the file system still during a backup. A backup is then like the disk of a machine that has lost its power: files that were closed are complete.

| Command | Answer |
|---|---|
| `guest-sync-delimited`, `guest-sync` | the number that came |
| `guest-ping` | nothing |
| `guest-info` | this list |
| `guest-get-osinfo` | TurboDOS 1.45 |
| `guest-network-get-interfaces` | `eth0` with the address of the card and the one in `TCPIP.CFG` |
| `guest-shutdown` | none. Modes `powerdown` and `halt` switch the machine off, `reboot` restarts it |

**Shutdown** ends the servers as `Q` does: users are told, and an upload that is not complete is dropped. Then the master (module `PCPOWER`, [`PWRPC.A`](../../pcsmp/PWRPC.A)) writes its disk buffers and the lengths of all open files on the FAT drives, and switches the machine off. Programs on other APs are not asked. What they have written is on the disk, but a program in the middle of its work does not get to finish it. On CP/M drives only files that were closed are complete.

- **On a real PC nothing happens:** the line is ignored with a message, and no port is touched. The master says whether the machine is QEMU by its ACPI tables. So a disk can move from a VM to a PC as it is.
- There is no agent while `TCPIP` does not run. Start it [at boot](#starting-it-at-boot).
- Whoever may use the agent on the host can switch the machine off, and nothing else: there are no commands for files or programs.
- 1000 pings in QEMU without KVM: 41 ms each with the sync before it, the longest 77 ms. If a host asks all the time, FTP has about a third of its speed.

## TCPIPS.386

`TCPIPS.386` is `TCPIP.386` with SSH and SFTP, and with what they need: good random numbers and a host key. **Telnet and FTP are the same as above, and just as open**: whoever wants only SSH and SFTP leaves out their lines.

It is a program of its own because it needs a **Pentium or later**, and because it is under [another licence](#licence-of-tcpips386). It asks the CPU before it does anything else. On a 386, on most 486s and on a CPU without a time stamp counter it says so, points to `TCPIP.386` and ends.

Copy `TCPIPS.386` and `TCPIPS.CFG` to `A:`, set the address, and start it like `TCPIP`. It reads `A:TCPIPS.CFG`, or the file that you name, with the lines of `TCPIP.CFG` and six more (`AUTHKEYS` is [below](#logging-on-with-a-key), and so is [`EXEC`](#single-commands)):

```text
HOSTKEY A:TCPIPS.KEY
SEED    A:TCPIPS.SED
SSH 2 3
SFTP
USERS A:USERID.SYS
```

```text
A}TCPIPS
TCPIP: address 192.168.0.36 mask 255.255.255.0 gateway none
TCPIP: SSH on port 22 for the users in A:USERID.SYS, AP 2 3
TCPIP: SFTP on port 22 for the users in A:USERID.SYS, 4 at once
TCPIPS: no seed file: No such file or directory
TCPIPS: no host key A:TCPIPS.KEY yet, it is made when there are random numbers
TCPIP: ready, Q ends it, S shows counts
TCPIPS: random numbers ready after 2180 ms: events 256 bits, seed file 0, CPU 0
TCPIPS: made a new host key
TCPIPS: host key 256 SHA256:S8oXhCakhKKsC+kvBgcXvkjSYkd3ZXIrNksT6SowBt4 (ED25519) in A:TCPIPS.KEY
```

`S` also shows the CPU, whether the random numbers are ready and what they come from, and the fingerprint. It shows nothing secret.

### SSH

SSH is off until the config file has a line with the APs that it may use, as for Telnet. A number over 11 at its start is the port, 22 if there is none; others must be from 1024 to 65534.

```text
SSH 2 3                      ; AP 2 and 3, port 22
SSH 2222 2 3                 ; the same on port 2222
```

It needs a `HOSTKEY` line and the [file of users](#users). Without them it stays off and the console says why. `SSH` and `TELNET` do not need each other.

```text
$ ssh -p 2222 barbara@192.168.0.36
barbara@192.168.0.36's password:

  AP 2   free
  AP 3   detached, BARBARA
...
```

- **The client asks for user id and password**, and the menu comes at once, with no second login. The rules are those of Telnet: 8 characters, two seconds for a wrong try, three tries. One thing differs: a user with an empty password field gets in with any password, but the client asks for one.
- **At the first connection compare the fingerprint** that the client shows with the one on the console of `TCPIPS`. If a client warns later that the key has changed, find out why.
- **The sessions are the same as those of Telnet.** An AP has one user at a time over both, and what you leave with one you can go on with in the other. See ["Sessions"](#sessions).
- **Only a terminal**, and [SFTP](#sftp) and [single commands](#single-commands) if they are on. Forwarding of ports, X11 and agents are refused. The size of the window does not matter to TurboDOS. Without a terminal (`ssh -T`, a pipe) it works too, and the end of the input ends the connection.
- **[A key](#logging-on-with-a-key)** instead of the password works if the config file names a file with keys.
- **Ten connections at once**, of which four may be without a login. Whoever has no keys after 20 seconds, or no login and terminal after a minute, is closed.
- **Until the random numbers are ready** (some seconds after the start) it refuses everyone with a line of text and says so on the console.

It offers only these, and nothing older:

| | |
|---|---|
| Key exchange | `curve25519-sha256` (also under its old name with `@libssh.org`), with strict key exchange |
| Host key | `ssh-ed25519` |
| Cipher | `aes128-gcm@openssh.com`, `aes128-ctr` |
| MAC | `hmac-sha2-256` |

OpenSSH since 6.5 (2014) and PuTTY since 0.68 (2017) have these. The tests use OpenSSH 10.0, PuTTY's `plink` 0.83 and Dropbear's `dbclient` 2025.89.

#### Logging on with a key

A program such as Ansible, or a script with `scp`, has nobody who types a password. For it, and for whoever prefers that, a line in the config file names a text file with public keys:

```text
AUTHKEYS A:AUTHKEYS.TXT
```

Each line has a user id and then what `ssh-keygen -t ed25519` writes into its `.pub` file:

```text
# who may log on without a password
barbara ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIMfV0bL1pyUrVXyxFLx+gLhnDyEYVdqMBYBtKSlMXlUX barbara@work
```

- **The user must also be in the [file of users](#users)**, which says who is privileged, as ever. The password there does not matter for the key, and goes on working beside it. Without the line in the file of users the key opens nothing.
- **Only Ed25519 keys**, and no options before the key (`from=`, `command=`). A user may have several lines. Empty lines and those that start with `#` or `;` do not count. The file has at most 16 KB, about 150 keys, and lines of at most 255 characters.
- At the start the console says how many keys there are and how many lines are wrong: `TCPIPS: SSH keys in A:AUTHKEYS.TXT: 1`. Without the `AUTHKEYS` line no key works, and clients are not told to try any.
- The file is read at every login, so a new key works at once and a removed one no longer does. A session that is open goes on.
- **A key that is not in the file is no wrong try**, because clients offer all that they have: up to ten are refused at once, and then there are still three tries for the password.
- `S` shows how many logins were with a key and how many keys were refused.

> Public keys are not secret, but **everyone who logs on can change this file**, as they can `USERID.SYS`. Keep the private key as you would a password: it opens all drives, without another question.

#### Single commands

`ssh host DIR` runs `DIR` and returns what it shows, for scripts and [Ansible](../ansible/ansible_collections/turbodos/tdos/README.md). A line in the config file names the APs that may do this, and without it such commands are refused:

```text
EXEC 3
```

```console
$ ssh barbara@192.168.0.36 'TYPE A:TCPIPS.CFG' > TCPIPS.CFG
$ ssh barbara@192.168.0.36 'B:\DIR *.TXT'
```

- **One command at a time on each of these APs.** With more than that, or if a user has the AP, the client gets status 126 and `No processor is free for commands now. Try again later.` It can be an AP of the `TELNET` and `SSH` lines too, but one of its own is better: the menu gives an AP to whoever comes first. `EXEC` works without an `SSH` line.
- **Every command starts on drive A:**, whatever the one before it did. But the current directory of a drive stays as a command leaves it. `\` separates several commands, as at the prompt, and if TurboDOS does not know one of them, it leaves out the rest. So for a file in a directory go there first, and back: `CD B:/TEXTS \TYPE B:NOTES.TXT\CD B:/`. The blank after the directory is needed.
- **At most 120 characters.**
- **The program gets no input.** One that asks something waits until the client goes away. So write `DELETE *.BAK ;N`, which does not ask, rather than `DELETE *.BAK`.
- **If the client goes away**, `^S ^C` stops the program. One that does not listen to that keeps its AP, and `TCPIPS` says so on its console: `PCSRESET 3` helps.
- **The exit status** does not say whether the program did what it should, because TurboDOS programs do not tell:

| Status | |
|---|---|
| 0 | It has ended. `File not found` and the like are in the output, with status 0 |
| 1 | It was stopped, or a program cancelled the rest of the line |
| 126 | No AP is free |
| 127 | TurboDOS does not know the command. The output has its message |

> **Whoever can log on can run every program** with full privileges, as in the menu. With `AUTHKEYS` that needs nobody at a keyboard: a stolen private key is enough. Leave `EXEC` out if you do not need it.

How it works: nothing tells `TCPIPS` when a command has ended, so it types one more name after it, one that no program has, like `TCPIPS-END-0001A2B3`. When TurboDOS says that it does not know that, the command is over. The console of the AP shows it, the client does not. It takes about 0.7 s for each command in QEMU, most of that to be sure that the prompt is there.

#### What it costs

wolfSSH computes everything with plain Pentium instructions. While it computes, nothing else in `TCPIPS` runs: no ping, Telnet or FTP. So it does one packet at a time. Counted in QEMU:

| | Instructions | Pentium 100 | Pentium 166 |
|---|---|---|---|
| Longest single step (the key exchange) | 6.4 million | about 105 ms | about 65 ms |
| A whole login | 8.1 to 9.1 million | about 140 ms | about 85 ms |
| Each KB of output, `aes128-gcm` | 0.5 million | about 8 ms | about 5 ms |
| Each KB of output, `aes128-ctr` | 0.9 million | about 14 ms | about 9 ms |

**The times are estimates**, from a model of the Pentium's pipelines and caches for the key exchange, used for the other rows too. Nobody has measured a real one.

- After a key exchange the next one waits three times as long, so strangers can take about a quarter of the time of this AP and not more. They can still use up the four places for those without a login and so keep others out, as with Telnet.
- A packet costs about as much for one byte as for 200, so after a small one the next output waits up to 20 ms for more. The rows for output are from `TYPE` of a file of 106 KB.
- A connection needs about 9 KB of memory for wolfSSH, and 4.5 KB that are always there. All of wolfSSH together gets 640 KB at most.
- The keys of a connection are changed when the client wants it, and by us after 1 GB.

### SFTP

> **Everyone who logs on can read, replace and delete the files on all drives**, as with FTP: also `USERID.SYS` and the system files. Only the way there is encrypted.

SFTP is a part of SSH. It is off until the config file has a line for it:

```text
SFTP                         ; port 22
SFTP 2222                    ; port 2222
```

- SSH and SFTP have the same port. If both lines are there, the port may be in either.
- It needs `HOSTKEY` and the file of users as `SSH` does, but no `SSH` line and **no APs**: users of SFTP never take one. Without an `SSH` line nobody gets a terminal.
- **Four users at once**, each with four open files and two open directories. They count among the ten connections of SSH.

```text
$ sftp -P 2222 barbara@192.168.0.36
$ scp -P 2222 letter.txt barbara@192.168.0.36:/A/LETTER.TXT
```

`scp` must be one that uses SFTP: OpenSSH's since 9.0, or with `-s` since 8.7.

Drives, directories, names and what happens to files are [as with FTP](#drives-directories-and-names): `/A`, `/B`, 8 and 3 characters, only the files of user 0, the host key and the seed neither shown nor given away, read-only files left alone. The rest:

- **An upload replaces the old file only when the client closes the new one.** After a lost connection, an error or a full disk the old file is still there. FTP cannot tell the end of a file from a lost connection, SFTP can.
- The temporary names are `$FTP$10.NEW` to `$FTP$99.NEW`. If the machine stops in the middle, one can stay. A later upload deletes it when it needs the same number; you can also delete it. If there is a `$FTP$nn.OLD` with the same number, that is the old file: rename it.
- **Files are written from the start to the end.** A client that jumps ahead gets an error. One that opens a file without emptying it (`scp`, `reput` of `sftp`) can also start in the middle: what it does not write stays as it was, and is copied into the new file.
- A file is opened to read or to write, not both. A `RENAME` never replaces a file.
- **Permissions and dates that a client sets are accepted, and nothing happens.** Many clients set them after each upload and would show an error otherwise. TurboDOS has no call that sets the date of a file, so a file has the date of its upload. `get -p` does get the dates.
- If this machine's clock has local time, SFTP needs a [`TIMEZONE`](#time-zone) line, or clients show the files some hours off.
- There are no links, no `df` and no other extensions.
- Whoever takes no answers, or stops in the middle of a request, is closed after a minute, and a login without requests after 30.

#### WinSCP

Take the protocol SFTP, the port, and the user id and password. John has used it by hand from Windows 11. What it sends was read in its source (the `master` branch of 2026-12-23), and the tests send the same requests in the same order.

- **It uploads files of 100 KB and more as `NAME.EXT.filepart`**, then deletes `NAME.EXT` and renames. That is no name of 8 and 3 characters. The server takes it all the same: the file has a temporary name on the drive, and only the connection that sends it sees `NAME.EXT.filepart` in lists. There is nothing to set in WinSCP.
- The old file, which WinSCP deletes shortly before it renames, comes back if the connection is lost between the two.
- **A broken upload goes on only within the same connection.** With the connection the half file goes too, so after it is lost WinSCP starts from the beginning by itself.
- After more than four large uploads that were cancelled, the oldest half file goes.
- Permissions and dates are as above, so "Preserve timestamp" does nothing and gives no error. A comparison of directories by date does not work for files that were uploaded. Compare by size.
- WinSCP has no terminal here, and cannot edit user rights, make links or compute checksums.

#### Speed

1 MB in QEMU without KVM, one user, KB/s in and out. Other tests ran on the same computer, and other runs differed by up to a third, FTP and SFTP alike:

| | FAT drive | `tdfsd` drive |
|---|---|---|
| FTP | 207 / 380 | 280 / 314 |
| SFTP, `aes128-gcm`, requests as WinSCP | 183 / 367 | 246 / 278 |
| SFTP, `aes128-ctr`, requests as WinSCP | 170 / 357 | 245 / 240 |

Most of the time goes into the drive, as with FTP: one call for each 128 bytes. The cipher adds a tenth here. On a real Pentium it would add more (the table above: about 8 ms for each KB at 100 MHz, so SFTP cannot be faster than about 120 KB/s there). That is an estimate.

#### Why a server of our own

wolfSSH has one (`wolfsftp.c`). It was not used:

- It wants a whole file system of Unix kind under it: over a hundred places with open, seek, stat and directory functions, for which TurboDOS has other rules. We would have had to change much of it, or write that layer.
- It closes files in the same way after a lost connection as after a finished upload. Then a half file would replace the old one.
- It keeps whole requests in memory. `sftp.c` passes data on in records of 128 bytes, so four users need 122 KB, which are always there, and a client cannot make it need more.

It takes one request at a time, and the next one only when there is room for its answer. Clients send many ahead: what does not fit stays in the channel's window of 4 KB, in TCP, and then in the client. A turn of the main loop moves at most 1 KB for each user, so the others go on.

### Where the two files go

- **Only on a FAT drive**, in its root directory. A `tdfsd` drive would send the key over the network and share it with other machines, and on a CP/M drive a write is on the disk only seconds later, without a sign when. Without a line there is no such file.
- **On a drive that keeps what is written to it.** Some VMs forget all writes to `A:` when they stop (`SNAPSHOT=on` of `run-serial.sh`, which is the default). There, name another FAT drive that is kept, for example `HOSTKEY B:TCPIPS.KEY`. If not, each start has another host key, and every SSH client will warn about it.
- **Do not copy them to another machine,** also not in the image of a VM. Two machines with one host key can pass for each other. Delete both files on the copy.

> **Everyone who can log on can read the host key**, with `TYPE` over Telnet, until there is a System Manager with access rights. An FTP user can also replace `TCPIPS.386` or `TCPIPS.CFG`. Whoever has the key can pretend to be this machine.

FTP does not list the two files and refuses every command on them (also on the temporary file `TCPIPS.$$$`). That is all it protects against. `TCPIP.386` knows nothing of them: its FTP server gives them away.

### The host key

- It is an Ed25519 key, in a file as OpenSSH writes it, without a passphrase. The line on the console is what `ssh-keygen -l` shows and what a client will ask about.
- It is made once, when the random numbers are ready and there is no such file. It is written under a temporary name, read back and only then renamed, so a power failure leaves no half of a key. (As with any file on a FAT drive it can leave a lost cluster, which `fsck.fat` or `CHKDSK` frees.)
- **It is never replaced.** If the file is damaged, has a passphrase or has another kind of key, that is an error on the console and there is no host key. Repair it, or delete it to get a new one. To the driver, though, a directory that cannot be read looks like one without the file. We look again before writing and `RENAME` never replaces a file, but on a failing disk a second key could still be made.
- You can also make it elsewhere: `ssh-keygen -t ed25519 -N "" -C "" -f TCPIPS.KEY`.
- The private half is in the memory of the program only while SSH is on, because each key exchange needs it. Without an `SSH` line it is wiped at once, and at the end (`Q`) too. A test looks for it in the whole memory of the VM after `Q` and finds nothing. The disk drivers' own buffers can still have the text of the file, until the disk is used for something else. After an abort (`^S ^C`) it stays in memory until that is used again.

### The random numbers

They come from wolfSSL's generator (Hash_DRBG with SHA-256, NIST SP 800-90A). It starts from a pool, one SHA-256 hash of these:

| Source | What it is | Counts for |
|---|---|---|
| Events | The time stamp counter (one step per CPU cycle) when a frame arrives, when the disk has answered and when a key is seen | 1 bit for 4 events; keys nothing; of the frames at most one in 20 ms |
| Seed file | What the last run left | 192 bits, only if it was replaced first |
| CPU | `RDSEED` and `RDRAND`, if it has them | 192 bits; nothing, for good, if it ever gives zeros, ones or one value twice in a row |

- **Ready** means 256 bits, with **at least 64 from events of this run**. So neither the CPU nor the file is ever enough alone. Until then the program reads its config file again and again, only for the time that takes: about 3 seconds in our VM when there is nothing else, and 1 with the seed file. There is no key and no random number before that. It can stay `NOT READY` for ever, and then only Telnet, FTP and ping work.
- An event counts only if its time does not follow from those before it (the first three differences are all over 64 cycles). A source that fails this 32 times in a row loses what it had.
- **The seed file is used once.** At the start a new one, made from the old one and all the rest, is written over it and read back from the disk. Only then does the old one count. If that fails, for example because the file is read-only or damaged, it is mixed in and counts for nothing. A file that is no seed at all, because the line `SEED` has a wrong name, is never written to. The seed is also written when the numbers are ready, each hour, and at `Q`.
- **A disk that forgets** gives the same seed at each start, and the program cannot see that. The 64 bits from events of this run are for that case. The same goes for a copied image and for someone who has read the file.
- Every 10 minutes, or up to 3 later in a quiet network, the generator gets new material: at least 128 more bits from events, and from the CPU.
- Each SSH connection has a generator of its own, which starts from this one. Before each key exchange both get what has happened until then, without a claim of how much that is worth.
- If wolfSSL ever returns an error, there are no more random numbers until the next start.

#### Measured

Each number is how many bits the best of six simple guesses leaves open for one event (the most common value; what followed the last one, two or four; the same as some events ago; the same place in another run). The guesser knows all other runs.

| QEMU without KVM, from power on each time | Starts | Events | Disk, bits per event | Frames, bits per event |
|---|---|---|---|---|
| Normal | 20 | 40,000 | over 13 | |
| Normal, with pings | 5 | 10,000 | over 11 | over 7 |
| `-icount shift=3` | 20 | 40,000 | **4.1** | |
| `-icount shift=3`, with pings | 5 | 10,000 | 4.8 | over 7 |

"Over" means that no guess was right more often than chance allows in a sample of that size. Without the lowest 12 bits of the counter, a normal disk event still had more than 7 bits.

`-icount` is the worst case that we could make: the counter counts instructions, so only the moment at which the disk answers differs. All 20 starts were ready after the same 560 ms, but the longest row of times that any two of them had in common was 11 events. We count a quarter of a bit for each event, 16 times less than the 4.1 there. The 256 events that are always needed then have about 1000 bits by the same measure, instead of 64.

#### Assumed, not measured

- That nobody guesses better than these simple methods. Such a test can only show that a source is bad, never that it is good.
- That real hardware, KVM and Proxmox are not worse than the worst case here. **None of them was measured.** The disk of a real PC, or a RAM disk or a fast cache, can answer much more regularly. If all is regular the 64-cycle rule stops it, but a pattern that only looks irregular would pass.
- That whoever runs the VM is trusted: they can see its memory and set its clock.
- That a snapshot *with memory* (`savevm`, a Proxmox snapshot with RAM) is not started twice: both copies would go on with the same generator until new material comes, up to 10 minutes and more. The events before each key exchange make that less bad, but nobody has measured how much. Start the program again after going back to one.
- That a sector is on the disk when the disk has answered. A drive with a write cache of its own, or QEMU with `cache=unsafe`, can lose it when the power fails, and then the next start sees the old seed as unused. The events of that start are for this case too.
- That `RDRAND` is honest. If it is not, the events and the file are still in the pool.

### Licence of TCPIPS.386

`TCPIPS.386` has [wolfSSL](https://github.com/wolfSSL/wolfssl) and [wolfSSH](https://github.com/wolfSSL/wolfssh) in it, which are under the **GNU General Public License, version 3**. So **the whole program is under the GPLv3 when you give it to others**: with the binary go the licence text (`wolf-source/wolfssl/COPYING`) and lwIP's, and the sources or an offer of them, all of `tools/tcpip386`, `tools/libc386`, wolfSSL and wolfSSH as built. For your own machines there is nothing to do. wolfSSL also sells commercial licences for both.

`TCPIP.386` has nothing of them and stays free of this. The changes for `TCPIPS.386` in the shared files are under `#ifdef TCPIPS`.

## Building it

```bash
cd tools/tcpip386
make fetch      # once: lwIP, wolfSSL and wolfSSH (git-ignored), checksums verified
make            # TCPIP.386 and TCPIPS.386
```

For `TCPIP.386` alone, without anything of wolfSSL: `make fetch-lwip` and `make TCPIP.386`.

`make fetch` needs `curl`, `tar` and `sha256sum`. `LWIP=DIR` and `WOLF=DIR` keep the sources elsewhere. `make` also builds `libc386` and `tlink86` if needed.

`make test` compares the time zones with those of Linux (`make test-zone` does only that), sends right, wrong and a million damaged requests to the code of the guest agent (`make test-qga`; it needs the sanitizers of `gcc`) and builds two programs for the tests into `build/test/`. One of them is a `TCPIPS.386` whose random numbers can be switched off and whose SSH can be told to change keys often. **Never use it for anything else.** It says `TEST BUILD, NOT SAFE` at its start and in `S`, and `make` refuses a normal `TCPIPS.386` that has these words in it.

## Files

- `tcpip.c`: the card, `TCPIP.CFG` and the main loop
- `session.c`, `session.h`: login, menu and the consoles of the APs, for Telnet and SSH
- `telnet.c`, `telnet.h`: the Telnet server
- `ftp.c`, `ftp.h`: the FTP server: commands and connections
- `files.c`, `files.h`: files and directories of all drives, without anything of FTP or TCP
- `users.c`, `users.h`: the file of users
- `zone.c`, `zone.h`: local time and UTC; `test_zone.c` compares it with the time zones of Linux
- `agent.c`, `agent.h`: the guest agent: its port and the end of the machine
- `qga.c`, `qga.h`: the commands of the guest agent, without anything of TurboDOS; `test_qga.c` tests them
- `notes.c`, `notes.h`: a limit on the lines on the console
- `hooks.h`: a function of `tcpip.c` that lwIP calls
- `lwipopts.h`, `arch/cc.h`: lwIP options and compiler settings
- `cpu.c`, `cpu.h`: `TCPIPS.386`: the CPU check, `RDTSC`, `RDRAND` and `RDSEED`
- `ssh.c`, `ssh.h`: the SSH server
- `sftp.c`, `sftp.h`: the SFTP server
- `random.c`, `random.h`: the pool, the seed file and the generator
- `hostkey.c`, `hostkey.h`: the host key and its file
- `keys.c`, `keys.h`: the file of the users' keys
- `exec.c`, `exec.h`: commands over SSH
- `wolf/user_settings.h`, `wolf/time.h`: wolfSSL and wolfSSH options
- `test.c`, `test.h`, `wolf/wolftest.c`, `wolf/wolftest.h`: only for `make test`
- `fetch-wolf.sh`, `wolfssl-source.sha256`, `wolfssh-source.sha256`: the pinned wolfSSL 5.9.6 and wolfSSH 1.6.0 sources
- `fetch-lwip.sh`, `lwip-source.sha256`: fetch and check the pinned lwIP sources, which are not kept in this repository
- `lwip-source/COPYING` (after `make fetch`): lwIP's licence. Ship it with the binary.

`pcsmp/tests/smptest.py --tests ping,telnet,ftp` tests it in QEMU, with `--secure` it does the same with `TCPIPS.386`, `--tests random` tests its random numbers and host key, `--tests ssh` its SSH server, `--tests keys` the keys of users, `--tests exec` single commands and `--tests sftp` its SFTP server. Those also use `plink` and `psftp` (package `putty-tools`) and `dbclient` (`dropbear-bin`) if they are installed, or if `PLINK`, `PSFTP` and `DBCLIENT` name them.
