# TurboDOS 86 SMP: TCP/IP, Telnet sessions and CPU sharing

> **Master Index:** Part of the [TurboDOS Evolution Roadmap](ROADMAP.md) — see `ROADMAP.md` for overall sequencing (Steps 1–4 active now, then `LOGON` and Big Message v2 `FT_MSG2`), shared memory/syscall invariants, and agent rules.

Revised 2026-12-22 after review with John, against TurboDOS86 `main` e928bc1.
Corrections come from reading the source, not from tests, unless a line says otherwise.

## 1. Decisions (John, 2026-12-22)

| Subject | Decision |
|---|---|
| Machines | Both real PCs and VMs (QEMU, Proxmox). |
| Address | One fixed IP address for the whole machine, on its one network card. DHCP later. |
| Telnet | Native, on the machine's own address, port 23. No host port forwarding. |
| Choosing an AP | A simple menu on connect. |
| Dropped connection | The session stays and its program keeps running. You can reconnect from the menu. No screen redraw. |
| Login | `TCPIP.386` asks for user id and password before the menu, like `LOGON` and with its file `USERID.SYS` (2026-12-23). No restrictions after that; they come with John's System Manager. A separate system for remote APs (`OSSLAVER.SYS`) is put off until then. |
| Background programs | Run on another slave through the `BATCH` queue, not as several programs in one session. Landed: PR `#16` (worker AP) and tdfsd PR `#19` (FIFO files). The worker is off in the lab. |
| Slave OS download | After the reset work, as its own PR. `OSSLAVES.SYS` comes only from `A:`; no copy in memory and no fallback (2026-12-23). |
| Watchdog | Resets APs that crash or hang. Own PR after the reset work, its AP side in the circuit driver. |
| Delivery | Small PRs to `main`, each approved by John. |

**Still open:** whether the CPU-sharing work (step 6) gets a long-term branch,
the idle timeout for detached sessions, and trying it all on
Proxmox.

**Telnet default:** off, and turned on in `TCPIP.CFG` (PR `#25`).
Every AP logs on automatically as a privileged user
(`AUTUSR = 0x80` in `OSSLAVES.PAR`), so whoever logs in to Telnet gets a
privileged session, including the tdfsd drives.

## 2. Order of work *(Status synced to `main` `efc141d`)*

| Step | What | Status / Where |
|---|---|---|
| 1a | Master AP reset cleanup in `CKTSMPM`; repeatable multi-AP test | Test harness **landed** (`smptest.py`, PR `#18`); reset cleanup **built** (PR `#34`) |
| 1b | AP watchdog | **Built** (branch `ap-watchdog`), own PR after 1a |
| 1c | Slave OS download (`MCNCPS`/`DLC86`/`NETSVC:SVDNLD` model), without a copy in memory | Open, own PR after 1a |
| 2 | IP frames through the network drivers and `MON32` | **Landed for virtio-net** (`CKTANY`, `0x140000` 128-slot RX ring, `INT 0x30` `242..244`, PR `#20`/`#22`); UNDI/`CKTUND` still open |
| 3 | `TCPIP.386` with a fixed address answers a ping | **Landed** (`tools/tcpip386`, lwIP 2.2.1, PR `#21`) |
| 4 | Telnet: menu, sessions, detach and reconnect | **Landed** (`INT 0x30` `245..247`, `0xFE40`/`0xFE50`, `TELNET <aps>` in `TCPIP.CFG`, PR `#24`/`#25`); AP-initiated reset & idle timeout still open |
| 5 | Login for Telnet: **landed** (PR `#40`); FTP server for the files of all drives: **landed** (PR `#41`, section 6b); SSH and SFTP in `TCPIPS.386`, section 6c: part 1 of 3 **landed** (PR `#42`), part 2 **landed** (PR `#52`), part 3 **built** (branch `sftp-server`); then DHCP; socket API (riding on unified `FT_MSG2` Big Message v2 `0x03xx` up to 1,408 B/pkt; needs a big-message path between APs first, see `ROADMAP.md` 3.1) and tools | PRs to `main` |
| 6a | Virtual interrupt flag for 8086 code in `MON32` (`IOPL=0`), see section 7 | Open, own PR to `main`, before 6 |
| 6 | Several slaves sharing one CPU (`vslave`) | long-term branch proposed |

Steps 1 to 4 must change nothing for a machine that does not run `TCPIP.386`.

## 3. Step 1: AP reset cleanup, watchdog and slave OS download

Three PRs. The reset work comes first and the download after it (John,
2026-12-23). The watchdog needs 1a, not 1c.

### 1a. Reset cleanup

**Built** (PR `#34`). The header of `pcsmp/CKTSMPM.A` describes the steps.

Before, `PCSRESET` (`SMPRESET.A`) restarted an AP with hardware `INIT` without
telling the master that the AP died. Answers to requests of the old session could
reach the new one, and a request that waited on a FIFO kept its server process.

Now the circuit driver `CKTSMPM` does the work, with the crash protocol of the 8086
Implementor's Guide (5-10, 5-11):

1. `PCSRESET`, on the master or on any AP, only sets a request in the AP's IPC slot.
2. `CKTSMPM` stops the AP with `INIT` and ignores its rings from then on.
3. When the server processes have finished with the old session, or after 3 seconds
   (`DRNTIM`), `RECV` returns **`AL=-1`, `DX = 0x0200 + k`**.
4. `NETMGR` runs `CRASH` and `NETSVC` runs `FNRESET`, which closes files and
   locks. Then `NETMGR` sends **`MSGLEN = 0`**. If a server was busy in step 3,
   steps 3 and 4 are done once more.
5. On that message, `RESTRT` clears the rings, and the AP starts with the next session
   number and loads its system (1c). The number is also in
   `MSGPID` (bits 5-7) and keeps late answers away from the new session.

The `MSGLEN = 0` message alone does **not** rule out every race: steps 3 and 5
need the wait for busy server processes and the session number.

What the first plan did not have:

- **Hung AP:** one that takes nothing from its full receive ring for 1.5 seconds
  (`STLTIM`) has lost a message, so it is stopped (steps 2 to 4) and stays stopped.
  The master's console says so, and `PCSLIST` shows `HUNG` until `PCSRESET`. The
  other APs keep working. An AP that hangs while nothing is sent to it is not
  noticed. 1b notices it, and starts such APs again on its own.
- **`SEND` to a stopped AP** drops a reply without an error, and a request waits
  until the AP runs again. `NETMGR` makes a crash notice of each `AL=-1`, and a
  late one would close the files of the new session.
- **`pcsmp/FFOMGR.A`:** a copy of the stock module in which a request that waits on
  a FIFO ends when its AP is stopped.
- **Memory of the master:** `MAXMBS` = 40 and 24 KB (`OSMLEN`), because TurboDOS
  never gives message buffers back.

**`INIT` stays.** 8086 code on an AP runs with `IOPL=3` and can switch interrupts
off, so a hung AP may never take a wake IPI.

### 1b. Watchdog

**Built** (branch `ap-watchdog`). The header of `pcsmp/CKTSMPM.A` describes it.

`CKTSMP` counts a heartbeat on the AP. Once per second `CKTSMPM` looks at each AP
and stops a dead one through the path of 1a: its files are closed, and it starts
again. `MON32` only marks a fatal stop and a running `.386` program. The watchdog
needs **two** signs of life, because each has a gap:

- **Heartbeat** (`CKTSMP`, slot `+0x30`): counts the calls of the poll routine. It
  stops when TurboDOS on the AP stops, but also while a healthy `.386` program
  computes.
- **`MON32` tick counter** (slot `+0x0C`, 50 Hz from the LAPIC timer): keeps
  running during a `.386` program and stops when the CPU is stuck with interrupts
  off. It also keeps running when an AP loops with interrupts on.

| Tick counter | Heartbeat | `.386` program marked (slot `+0x2E`) | Meaning |
|---|---|---|---|
| stopped | any | any | dead: restart |
| runs | runs | any | healthy |
| runs | stopped | yes | busy: leave it alone |
| runs | stopped | no | hung: restart |

A fatal stop (slot `+0x2F`, `0x80` + vector) restarts the AP at once.

**The limit is 10 seconds** (`WDTIM`). The longest pauses measured on healthy APs, in
QEMU without KVM:

| AP does | Tick counter stands | Heartbeat stands |
|---|---|---|
| nothing | 0.3 s | 0.3 s |
| `.386` program computes for 50 s | 1.05 s | 52 s (marked) |
| 8086 or DOS program computes for 50 s | 0.13 s | 0.13 s |
| copies files under load | 1.86 s | 1.86 s |

- The time counts in checks of the master, so a pause of the master or of the whole
  VM does not count.
- After 3 restarts (`WDMAX`) the AP stays stopped at the next hang, and `PCSLIST`
  shows `HUNG`. `PCSRESET` or 5 good minutes (`WDGOOD`) set the count back.
- An AP that takes no messages (1a) is now started again too, with the same limit.
- `WDTIM` = 0 switches it off. A hung AP of 1a then waits for `PCSRESET`, as before.
- Not noticed: a program that hangs while TurboDOS on the AP still runs, and a
  `.386` program in an endless loop with interrupts on. Both need `PCSRESET`.

### 1c. Slave OS download

Load the slave system the way TurboDOS masters load their slave boards
(`MCDCPS_MCNCPS.A`, `MCDCPS_DLC86.A`). The server side, `NETSVC.A:SVDNLD`, is
already in `STDMASTR`.

**Built** (branch `ap-download`). How it works is in `pcsmp/README.md`, "How an AP gets
its system". What was decided:

- **Where the code is:** in the circuit driver, as is normal in TurboDOS (John;
  8086 Implementor's Guide 5-11, 5-12). `MCNCPS` holds the reload logic and the
  suffix table, and carries the slave's loader `DLC86` as a second module. Here the
  restart logic and the table `SSTCSB` are in `CKTSMPM.A`, and the loader
  `DLCSMP.A` is linked with it. `SMPMAIN` only stops copying `OSSLAVES.SYS`, `MON32`
  enters the loader instead of the system, and `PCSRESET` waits until the system is
  loaded. `NETSVC` is unchanged.
- **No copy in memory and no fallback** (John): `OSSLAVES.SYS` is not in the boot image
  any more, and the copy at `0x1E8000` is gone.
- **One path:** at boot `SMPMAIN` starts each AP once, `MON32` gives it its slot, and
  it halts. The master reports it as crashed at the first poll, as `MCNCPS` does, and
  `RESTRT` starts it on `MSGLEN = 0`, as after a reset. The first session has
  number 1.
- **Transfer:** as `DLC86` does it, 128-byte records from `SVDNLD`, 173 requests for
  today's 22,144 bytes. `DLCSMP` is about 440 bytes.
- **Two at a time** (`LODMAX`): `RECV` leaves the requests of the other loading APs in
  their rings. No server process waits for its turn, so the loading ones always find
  one.
- **Failure:** `DLCSMP` starts from the first record again, after 1 second and then every
  5 seconds, for ever. The first failure is not reported, because a server that was busy
  with this AP before its reset can leave the file open in the middle.
- **Messages:** a process in `CKTSMPM` (`LODPRC`) looks at the slots once per second and
  writes one line for all waiting APs. It writes again when an AP or the reason changes,
  at most every 10 seconds, or after 5 minutes (`LDAGN`).
- **Watchdog:** an AP that loads or waits for the file server is alive. `DLCSMP` counts
  the heartbeat, and the 50 Hz ticks go on. A loader that dies is restarted like any
  hung AP, and only that counts for `WDMAX`.
- **Requests to a loading AP** wait, as for one that is stopped.
- **Version check:** `SLVHDR.A`, the first module of `OSSLAVES.SYS`, holds a name, the
  version of the ring layout and the lengths of code and data from `TLINK`. The version
  must be the one at IPC `+4`, from the boot image. The length finds a file that was
  cut off.
- **Sizes:** the fixed places in the boot image are gone. The master follows `SMPMAIN.SYS`
  in the next record. `build.sh` checks `SMPMAIN.SYS` against 57,344 bytes (it runs at
  `0x60000`, below the AP start code at `0x6F000`) and `OSSLAVES.SYS` against 128 KB.
- **Install:** `OSSLAVES.SYS` must be on `A:` of the master: `mkfatimg.sh` and `mkdemo.sh`
  put it there, and for PXE it goes into `tdfsd`'s drive `A:`.

### 1d. Design rule for 1a-1c: leave room for large messages

John, 2026-12-23: think about large messages while designing the circuit driver.
Large messages themselves come in Stage B (`ROADMAP.md` 3.1). This proposal says how
they fit, so that the driver does not have to be redone. Read from source, not
built or tested.

**Classic messages stay as they are.** `MSGLEN` is one byte, `NETMGR` and the driver
allocate 188-byte buffers, and the 64 KB IPC block has no room for larger slots
(1.5 KB slots would need about 270 KB). So large messages are a **second channel in
the same circuit driver**, next to the classic rings and not through `NETMGR`.

| Part | Proposal |
|---|---|
| Header | the 24-byte `FT_MSG2` header, as on Ethernet. Shared memory loses nothing and keeps the order, so no ACK or retry is needed here |
| Descriptors, master and AP | a small ring in the unused 508 bytes behind each classic ring (`+0x604`-`+0x7FF` of each 2 KB) |
| Buffers, master and AP | 4 buffers of 4 KB per direction and AP (352 KB) at `0x170000`-`0x1C7FFF` |
| AP to AP | 2 buffers of 4 KB owned by each sending AP (88 KB) at `0x1C8000`-`0x1DDFFF`, and one small descriptor ring per pair of APs in the 8 KB at `0x1DE000`. `MON32` moves the data and the master is not involved |
| Geometry | base, size and count are published in the IPC block (for example at `+0xB800`) and never fixed in the code, so Stage D can move or enlarge the buffers |
| Who can do it | one feature bit per AP in its `MON32` slot, set by `CKTSMP` at start and cleared at every reset. Large messages are used only if both sides have the bit, so an older `OSSLAVES.SYS` from `A:` keeps working with classic messages |
| Locks | none between CPUs: each ring has one writer and one reader, and the sender owns its buffers. `INIT` can stop an AP while it holds a lock |
| Ring or buffers full | the sender gets "busy". It must not hold a server process, `TXMX` or the classic messages |
| Driver calls | new public entries for send and receive. `NETMGR` keeps calling `CKTDR_` with `CL` 0 and 1 only |
| Copying | straight between the 4 KB buffer and the destination, never through the master's 16 KB of message buffers. The master copies in short pieces in unreal mode, as `LOADER` does |
| 16-bit programs | they cannot reach the buffers, so `INT 0x30` gets new `AH=C3` subfunctions (`AL=8` and up) that copy for them |

**Reset.** Every descriptor carries the sender's and the receiver's session number.
The reader checks them before and after copying and drops the message if either AP
was reset. The master clears its own rings with the AP while the AP is stopped. The
rings between two APs are not cleared, because the other AP may be using them: the
restarted AP skips what is old. `MON32` tells a program that its partner was reset.

**What 1a-1c do now** (small, no large-message code):

1. Keep one routine that stops and clears everything of one AP, and one place that
   changes its session number. It already clears the whole 4 KB ring area.
2. Publish the session number in the AP's `MON32` slot as a 16-bit number, before the
   AP starts: at slot `+0x2C`, after the reset request at `+0x28`. Slot `k`
   starts at IPC `+0x20 + k*64`, so this is IPC `+0x4C + k*64`. **Confirmed and built
   in 1a**: 1 after boot, one more before each restart, never 0. The 3 bits in
   `MSGPID` come from it.
3. Loading the system is separate from clearing: 1c replaced only the loading.
4. Leave free: the 508 bytes behind each ring, IPC `+0xB400`-`+0xBFFF`,
   `0x170000`-`0x1DFFFF`, and `INT 0x30` `AH=C3` from `AL=8`.
5. The version check of 1c compares the ring layout only. Optional abilities go into
   the feature bits, so that a new one does not make older files unusable.

The download itself keeps the classic 128-byte records. `SVDNLD` already serves them.

### Test

`pcsmp/tests/smptest.py`: all APs under load while APs are reset that hold files
and locks, are in the middle of file I/O, or hang (also with interrupts off). For
1c also: a new `OSSLAVES.SYS` taken from `A:` after a reset, a missing file, a
wrong version, and a file server that goes away and comes back, on both FAT16
and PXE/`tdfsd`. Later PRs use the same test.

## 4. Step 2: IP frames

**Landed for virtio-net** in `CKTANY` (PR `#20`, `#22`). UNDI (real PCs) is open,
as its own PR; its points below still apply.

**Drivers.** The masters use `CKTANY` (FAT boot: UNDI or virtio-net) and
`CKTUND` (PXE boot). `CKTVIO` is in no `pcsmp` master, so leave it alone.

- Link frames (EtherType 0x88B5) keep their present path unchanged.
- IPv4 (0x0800) and ARP (0x0806) frames go to the IPC area only while
  `TCPIP.386` has set its ready flag. Otherwise they are dropped as now.
- UNDI: `RXONE` cuts every frame to 212 bytes (`16+MAXRX`) for a queue of 4.
  IP frames must be taken out before that queue, straight from the UNDI buffer.
  Handle a frame that UNDI returns in several pieces, or drop it.
- virtio: take the frame from its 1536-byte receive buffer, not from `RXPKT`.
- Transmit: `CKTANY` has 256-byte transmit buffers. IP needs one 1536-byte
  buffer inside the area already reserved below 0x9F000.
- The card's address is shared by tdfsd traffic and IP. tdfsd identifies a
  machine by its MAC address, so do not use a second one.

**Shared memory.** As built: header at `0x7000:EC00`, one transmit buffer at
F840, console owner table at FE40 and a "driver uses the rings" table at FE50.
Received frames wait in 128 slots of 1,536 bytes at `0x140000-0x16FFFF`, not in
the IPC block.

**MON32.** `INT 0x30` functions 242 (control and MAC address), 243 (receive)
and 244 (transmit), handled in ring 0. Check every program pointer against the
2 MB program area. There is no `slot_priv` in `MON32`, so the first plan's
privilege check does not exist: let one AP claim the interface, and refuse the
others.

**Waiting.** Use the wake-up interrupts now on `main`. The BSP wakes the AP
when a frame arrives, and the AP wakes the BSP after a transmit. Give 243 a
blocking form that halts until a frame or a clock tick, so `TCPIP.386` does not
spin.

**Limits.** `SMPMAIN.SYS` 57,344 bytes (it contains `MON32`), `OSSLAVES.SYS`
131,072, each master 61,440 (the largest, `OSMASTFT.SYS`, has 60,416 now). `build.sh` checks them. 16-bit driver code should
grow by less than 1 KB.

**Gate.** These drivers serve every SMP machine: run the step 1 test on
virtio-net and on PXE UNDI, with and without IP traffic.

## 5. Step 3: ping

**Landed** (PR `#21`).

- lwIP without an OS (`NO_SYS`), IPv4, ARP and ICMP only at first, in
  `tools/tcpip386/`, linked with `libc386` and `tlink86`. Fetch it with a script
  that checks hashes, as `tools/fasm386/fetch-fasm.sh` does.
- `TCPIP.CFG` holds the address, mask and gateway.
- Millisecond clock from the 50 Hz tick, returned by function 242.
- Done when a host on the same network segment gets ping replies, including
  large ones, while the step 1 test passes on the tdfsd drives over the same
  card.

## 6. Step 4: Telnet

**Landed** (PR `#24`, `#25`) and on the lab: menu, detach and reconnect, through
`INT 0x30` functions 245-247. Off unless `TCPIP.CFG` has a `TELNET`
line. Not built yet: the session timeout, and resetting the AP when a session ends.

- `TCPIP.386` listens on port 23. The menu lists each AP as free, detached or
  in use, and offers a new session or a reconnect.
- A console ring has one reader. The owner table says who: the console driver
  or `TCPIP.386`. `CONVC` **and** `VSERSMP` must both check it.
- While a session is detached, `TCPIP.386` keeps reading its output and throws
  it away. An unread ring would stop the program after 255 characters.
- A dropped connection detaches the session. The AP is reset only when the user
  ends the session or a timeout expires. Use TCP keepalive to notice dead
  clients.
- A detached session belongs to the user who started it; privileged users can take it over.

## 6b. Step 5: FTP

**Landed** (PR `#41`). Off unless `TCPIP.CFG` has an `FTP` line, and
for the users of Telnet. `tools/tcpip386/README.md` says how it behaves.

- `ftp.c` has the commands and connections, `files.c` the files. `files.c` knows
  nothing of either, so that SFTP can use it later.
- Lists, attributes and renames go through the T-function 41 module `FATDIR`,
  which FAT drives and `tdfsd` have; CP/M drives use the FCB calls.
- The current directory belongs to the whole AP. So each operation sets it, does
  its work and puts it back. An open file does not depend on it.
- The speed is that of `INT 0x30`: one call for each 128 bytes. A call for
  several records would help all `.386` programs. Not needed for this step.

## 6c. Step 5: SSH and SFTP, `TCPIPS.386`

John, 2026-12-23: a second program from the same source, for a Pentium or
later. The GPL (wolfSSL, wolfSSH) is fine there. Three PRs:

1. CPU check, random numbers, host key. **Landed** (PR `#42`).
2. SSH to the menu of Telnet. **Landed** (PR `#52`).
3. SFTP, with `files.c`. **Built** (branch `sftp-server`).

### Part 1

`tools/tcpip386/README.md` ("TCPIPS.386") says how it behaves, what was measured
and what is assumed. `TCPIP.386` did not change by a byte.

Read for it: 8086 Programmer's Guide, chapter 2 ("Buffer Management" and
T-function 26, when a write is on the disk) and the User's Guide (`LOGON`). No
system file changes. What decided the design:

- **Where a write is on the disk when the call returns.** `FATMGR` does it
  (`UNLKF` calls `CFLUSH` at the end of each operation). `BUFMGR`, for CP/M
  drives, writes seconds later, and T-function 26 cannot be reached through
  `INT 0x30`. So the seed and the key may only be on FAT drives. `FATMGR` ignores
  an error of that write, so the program reads back what it wrote, after a
  directory search has taken the driver's only sector buffer.
- **`FATDIR` says "not found" for a directory that it cannot read.** So "there is
  no key" can be wrong on a failing disk. The program looks again before it writes
  and never replaces a file. A better answer needs a change in `FATMGR`.
- **`MON32` allows `RDTSC`** in ring 3 (`CR4.TSD` is clear). It does not set
  `CR4.OSFXSR`, so there is no SSE and no AES instructions.
- **A disk that forgets** cannot be recognised. So no source is enough alone, and
  64 bits must always be from events of this run.

### Part 2

Read for it: User's Guide, `LOGON`; 8086 Implementor's Guide, chapter 5 ("Console
Driver"). No system file changes: SSH uses the consoles through `INT 0x30`
245-247, as Telnet does. `README.md` says how it behaves and what it costs. What
decided the design:

- **One set of sessions for both servers.** `session.c` has the check of the login,
  the menu and the claimed APs; `telnet.c` and `ssh.c` only have their protocols. So
  one AP has one user over both, and a session can be left with one and taken up with
  the other. `TCPIP.386` has other bytes than before, but does the same.
- **wolfSSH never waits.** It gets one packet in each turn of the main loop. One key
  exchange is one call of 6.4 million instructions and cannot be divided without
  changing wolfSSL, so everything else waits that long. How often it may happen is
  limited.
- **The login waits outside wolfSSH** (`WOLFSSH_USERAUTH_WOULD_BLOCK`): the check of
  the password takes its turn with those of Telnet, and a wrong one is answered after
  two seconds, without stopping anybody else.
- **Until the login, output that TCP does not take ends the connection.**
  `wolfSSH_accept()` can lose a packet otherwise. All that is sent until then fits
  into the send buffer.
- **wolfSSH's own options for terminals, commands and forwarding are not compiled
  in.** A callback sees each request of the channel and accepts three of them.
- `wolfSSH_Init()` sets the seed callback of wolfSSL again, and wolfSSH makes a
  generator for each connection. `random.c` sets its own callback again and seeds
  those from its generator.
- A listener's backlog in lwIP counts connections that are not complete yet, and
  lwIP drops a request when it is full. 4 was too few for Telnet: the check "40 at
  once" failed because of it.

### Part 3

Read for it: 8086 Programmer's Guide, chapter 2 (file and directory functions, C-102)
and the sources `FATMGR` and `FILDAT` for dates; `draft-ietf-secsh-filexfer-02`; WinSCP's source for what it sends. No
system file changes. `README.md` of `tcpip386` says how it behaves and what was measured.
What decided the design:

- **A small server of our own** (`sftp.c`), not that of wolfSSH. Theirs wants a file
  system of Unix kind under it, keeps whole requests in memory, and closes a file in the
  same way after a lost connection as after a finished upload.
- **Only the client's `CLOSE` finishes an upload.** Everything else that ends it leaves
  the old file.
- **`NAME.EXT.filepart` of WinSCP is no file but a state:** an upload that keeps its
  temporary 8.3 name until it is renamed. It belongs to the connection. That is why a
  resume works only within one, and why WinSCP starts over by itself after a lost one.
  When WinSCP deletes the old file before the rename, that is only moved aside.
- **One request at a time**, taken when there is room for its answer. The window of the
  channel (4 KB) holds up a client that sends ahead, so nothing is ever queued here.
- **Dates cannot be set.** `FATMGR` stamps files from the clock and has no call for a
  given date. `SETSTAT` is accepted without doing anything. A call for it would be a
  small change in `FATMGR` (and `tdfsd`), worth it if John wants to compare directories
  by date in WinSCP.
- Until there is a System Manager every user can read the host key over a console, and
  all users see all files.

## 7. Step 6: several slaves on one CPU

### 6a. First: a virtual interrupt flag for 8086 code

Own PR to `main`, with its own test, before `vslave`. Run 8086 code with `IOPL=0`
instead of 3. `CR4.VME` is already on, so `CLI`/`STI` then change only a virtual
flag (`VIF`), and the scheduler tick and the wake IPI always get through. From
reading `mon32.asm` and the Intel rules, not tested; `MON32` must also:

- **Handle `INT 0x30` from 8086 code in `gp_isr`.** With `IOPL` below 3 it arrives
  as `#GP`, not through its own gate, and today `gp_isr` would pass it on to the
  8086 vector. `CKTSMP` uses it for every message it sends.
- **Test `VIF`, not the real `IF`,** in `tmr_isr` and in the `HLT` path of `gp_isr`
  before passing on a clock tick. Otherwise ticks arrive inside protected sections.
  `v86_reflect_ecx` must save and clear `VIF` in the same way.
- **Set `VIP` when a tick has to wait,** and handle the `#GP` that `STI`, `POPF` or
  `IRET` then causes. Today an unknown `#GP` stops the AP for good.
- **Start the AP with the real `IF` on** and `VIF` off. Today `IF` starts off.
- Check for 8086 code that uses `PUSHFD`, `POPFD` or `IRETD`: they fault below
  `IOPL=3`.

Test: the full multi-AP test, a program that loops with interrupts off while the
tick counter runs on, and clock and message speed before and after.

### 6. `vslave`

Needed only when a machine runs out of APs. `TCPIP.386` takes one and the batch
worker another, so a 4-CPU machine has one left for a session.

The first plan's scheduler design is the starting point, but it must also cover:

- **Wake-ups:** the BSP sends to the APIC ID in the slot, and `wake_isr` marks
  the slave that happens to be running. Both assume one slave per CPU. Use a
  per-vslave `wake_pending[v]` bitmask in IPC before sending the IPI.
- **Reset:** `INIT` stops a whole CPU, and every slave on it. Use the lifecycle
  of Step 1 (1a and 1c), but without `INIT`: setting `reset_req[v]` in IPC
  makes `CKTSMPM` report `AL=-1, DX=0x0200+v` to `NETMGR` (`CRASH`/`FNRESET`),
  and on `MSGLEN=0`, `CKTSMPM` drops `DLCSMP` at `0010:0000` in vslave `v`'s
  slice and sends a wake IPI so only vslave `v` downloads `OSSLAVE<suffix>.SYS`
  and restarts (covering both `PCSRESET` and Step 4 Telnet's AP-initiated
  reset). A slave that hangs with interrupts off would block the whole CPU, the
  scheduler tick included; step 6a above solves that. Keep `INIT` as the last
  resort, for a CPU on which `MON32` itself hangs.
- **Clock:** a slave that is not running misses ticks, so its delays run slow.
  Keep a single monotonic 64-bit `global_ticks` (50 Hz) counter in IPC and
  catch up elapsed ticks when a vslave resumes.
- **Slave count (lifting the current 11-slave cap; 32–64 is a goal, not proven):** `11` is only a limit of the *current* fixed-offset layout (`Alt-F1..F11`, `0x70000` IPC rings colliding with `CONSMP` at `0xC000`, `MON32` tables at `0x110000 + k*0x4000` hitting the `0x140000` IP RX ring, and `0x200000 + (k-1)*1 MB` RAM hitting `VSERSMP` at `0xD00000`). Note also that **`NMBSVC` is decoupled from the slave count**: `NMBSVC` is just the BSP's pool of concurrent server workers (`NETMGR` queues across it), so it need not equal the slave count. Whether `NMBSVC = 11..16` can serve 32 or more slaves is **unproven**: a request that waits on an empty FIFO holds its worker, and the master's message buffers are limited. Load-test it first. To scale past 11 in `vslave`:
  - Move per-vslave IPC & `CONSMP` rings into extended memory (the BSP already uses unreal mode for `0x140000` in `CKTANY` and `0xD00000` in `VSERSMP`), leaving only a small control header in `0x70000`.
  - Move per-vslave `MON32` page tables/IDT/TSS into the extended per-vslave block below, and allocate `v >= 12` 1 MB V86 RAM slices dynamically from BIOS `E820` above `0x01000000`.
  - Keep local VGA `CONVC` on `Alt-F1..F11` while virtual slaves `12..N` run headless via Telnet, serial, `BATCH`, or service programs (`TCPIP.386`, etc.).
- **FPU state and scheduler data** must not overlap the ring-0 stack, which
  starts at `struct_base + 0x2AA0`. Place per-vslave scheduler state (including
  a `mode` byte: `V86`, `R3_32`, with `R3_64`/`PURE64` reserved for
  `PLAN_TURBODOS_1_5.md`) and a 512-byte 16-byte-aligned `FXSAVE`/`FXRSTOR`
  buffer (falling back to `FNSAVE` if no `CPUID.FXSR`) in `0x00E20000 + v*0x8000`
  (or an `E820`-allocated array of 32 KB blocks for `v > 11`; layout in `ROADMAP.md` 3.2), leaving room for
  future 64-bit page tables without moving `vslave` structures. Note also that
  with Step 1c `SMPMAIN.SYS` is no longer constrained by the old 8,192-byte splice
  slot. The new limit is 57,344 bytes: it runs at `0x60000`, below the AP start code
  at `0x6F000`. `build.sh` checks it.

If it gets a long-term branch: small PRs into it, merge `main` in after every
`main` PR, never rebase it, and one final PR to `main`. `AGENTS.md` sends every
PR to the default branch, so John must approve that exception.
