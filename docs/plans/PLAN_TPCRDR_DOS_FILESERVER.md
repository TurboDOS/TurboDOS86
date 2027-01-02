# TPCRDR & `tdfsd` DOS Fileserver Evolution Plan

> **Master Index:** Part of the [TurboDOS Evolution Roadmap](ROADMAP.md) — see `ROADMAP.md` for cross-plan sequencing (Phase 3 `FT_MSG2` lands right after initial TCP/IP turnup Steps 1–4), shared invariants, and agent rules.

**Repositories Covered:**
- Client redirector: [TurboDOS/tpcnet](https://github.com/TurboDOS/tpcnet) (`src/tpcrdr.asm`, `src/link.inc`, `src/linkdef.inc`, `run/`)
- Linux file server: [TurboDOS/tdfsd](https://github.com/TurboDOS/tdfsd) (`src/fs.c`, `src/link.c`, `src/prt.c`, `src/tdfsd.h`, `src/tdfsd.c`)
- Lab integration: `~/src/turbodos-lab` on John's machine (`images/dos331rdr*.img`, `images/fd14*.img`, `lab`)

**Audience:** Written both for **human review & prioritization** and for **autonomous coding agents** to execute phase-by-phase and advise the user on trade-offs before starting.

---

## 1. Executive Summary & Current Baseline

`TPCRDR.COM` (~12.5 KB plain-8086 TSR) + `tdfsd` already deliver a working DOS network drive solution over raw Ethernet (`EtherType 0x88B5`, any Crynwr/PCI/UNDI packet driver):
- Hooks the standard **MS-DOS 3.1+ / FreeDOS `INT 2Fh AX=11xxh` network redirector API** (CDS/SFT/SDA), so `EXEC`, `truename` (`60h`), `6Ch` extended open, `CX=0` truncation (`op_write .trunc`), FCB opens (`INT 2Fh AX=120Ch`), and FreeCOM work natively without `TURBOPC3`/`TPCNAME`.
- Speaks **link protocol v3** (`LK_HF_POLLED | LK_HF_ASSIGN`) with per-drive server node routing (`X:=[HHHH:]Y`), reaching both `tdfsd` Linux drives and `OSMASTRS` FAT12/FAT16 drives.
- Supports **native `FATDIR` (`T-41` `BL=0..7`)** on `tdfsd` (`fs.c:1955-2024`): real Linux subdirectories, `MKDIR`/`RMDIR`/`CHDIR`/`GETCWD`, `DOFIND` with real Linux `st_mtime`, `DOATTR`, and cross-directory `DOMVRN`.
- `tdfsd` already implements **byte-exact file lengths (`T-44..T-49`)**, **sharing/deny modes**, **byte-range locks (`T-46`/`T-47`)**, **print spooling (`prt.c`: `T-29`/`T-30`/`T-32`)**, and **host clock (`T-10`)**.

**Why it isn't yet a "complete" DOS fileserver:** Several capabilities already exist on one side (`tdfsd`) and aren't wired on the other (`TPCRDR`), a few DOS-critical semantics are stubbed (`110Ah` locking, `1107h` commit, SFT timestamps, `LPT` printing), and throughput/scaling hit historical 128-byte CP/M record limits and $O(N^2)$ directory scans.

---

## 2. Agent Advisory Guide: Decisions to Confirm With the User

Before implementing, an agent should review these 5 choices with the user:

1. **Backward compatibility with non-`tdfsd` TurboDOS servers (`OSMASTRS` / Z80):**
   - *Recommendation:* Keep all new capabilities **auto-probed / negotiated** (`FATDIR` subfunctions `BL >= 8`, `HELLO` capability flags) so `TPCRDR` still degrades cleanly to `OSMASTRS` (`FATMGR.A`) and vintage CP/M-style TurboDOS masters with zero config changes.
2. **DOS Compatibility Target:**
   - Confirm whether **MS-DOS 3.31 + FreeDOS 1.4** is sufficient, or whether **MS-DOS 6.22** and **Windows 3.1 (Standard / 386 Enhanced Mode)** should be added to the automated test matrix (Windows 3.1 stresses `110Ah` locks, `1122h` process termination, and `NFILE >= 40`).
3. **Printing Model (`LPT1`–`LPT3`):**
   - Option A: Redirector-only (`INT 2Fh 1125h/1126h` + `INT 17h` capture inside `TPCRDR` → `T-32` `prt_list_out` on `tdfsd`) — works for both DOS `PRN` and BIOS `INT 17h` apps (WordPerfect, Lotus 1-2-3).
   - Option B: Separate lightweight `TPCPRN.COM` TSR sharing `TPCRDR`'s link via a mux API (keeps `TPCRDR.COM` minimal for PCs that don't print).
4. **Linux Non-8.3 Filenames:**
   - Keep current behavior (hide non-8.3 files cleanly), add deterministic **8.3 short-name mangling (`PROGRA~1`)** in `tdfsd`, or also add an optional `INT 21h AX=71xxh` LFN provider later?
5. **Security / Access Control (`tdfsd`):**
   - Single-trust LAN (current) vs. optional per-user `LOGIN.COM` + per-drive ACLs / per-user home directories in `tdfsd.conf`?

---

## 3. Phased Engineering Plan

### Phase 1: DOS Correctness & Data Integrity *(Highest ROI — ~2–3 days)*

Fixes the gaps that break real DOS applications (`MAKE`, `XCOPY /D`, `PKZIP`, `dBASE`, `Clipper`, `FoxPro`, editors, installers).

#### 1.1 Mandatory Byte-Range Locking (`INT 2Fh 110Ah`/`110Bh` ↔ `T-46`/`T-47`)
- **In `tdfsd/src/fs.c`:**
  - Currently `t_region()` (`fs.c:1347-1373`) checks byte-range overlap only against other `T-46` calls; `write_blocked()` (`fs.c:856-869`) ignores `locks[k].bytes == 1`, and reads don't check byte locks at all.
  - Add `range_blocked(struct handle *h, uint64_t off, uint64_t len)` checking all other owners' `all_lock` and overlapping `locks[k]` (converting `bytes == 0` record locks to `[start*128, len*128)` and checking `bytes == 1` directly).
  - Enforce `range_blocked()` in both `rec_read()` and `rec_write()` (returning error `8` / lock violation) when another owner holds a conflicting `T-46` byte lock.
  - Ensure `t_region()` maps lock conflict cleanly and supports `T-46`/`T-47` cleanly on `FATDIR` paths too.
- **In `tpcnet/src/tpcrdr.asm`:**
  - Replace `op_ok` at `optab` entries `0Ah` (`110Ah`, lock/unlock region) and `0Bh` (`110Bh`, DOS 3.x unlock region) with `op_lock` / `op_unlock`.
  - Handle both **DOS 3.x** (`CX:DX = offset`, `SI:DI = len`, `BL = 0 lock / 1 unlock`) and **DOS 4+** (`DS:DX` points to 8-byte parameter block `{offset(u32), len(u32)}`, `BL = 0 lock / 1 unlock`, `CX = count`).
  - Translate to `RQ_T46` (`0xAE18`) / `RQ_T47` (`0xAF18`) with the 8-byte `{off, len}` in `reqbuf+M_REC`; return DOS error **`0x21` (`ERR_LOCK_VIOLATION`)** on failure.

#### 1.2 Real File Timestamps (`mtime` on Open + `INT 21h AH=57h` Save on Close)
- **In `tdfsd/src/fs.c`:**
  - Add `FATDIR` **`BL = FATDIR_BASE + 8` (`SET_MTIME`)**: receives FCB (or path + open handle) + DOS `ftime` (`u16`) + `fdate` (`u16`), converts DOS local date/time → `struct timespec` via `mktime()`, and calls `futimens(h->fd, ...)` (or `utimensat()`).
  - Optionally return `ftime`/`fdate` on `FATDIR` open/probe (`DOATTR` already returns them at `rec+14..17`!).
- **In `tpcnet/src/tpcrdr.asm`:**
  - In `fillsft` (`tpcrdr.asm:745-780`): on `FATDIR` drives, populate SFT `+0Dh` (`ftime`) and `+0Fh` (`fdate`) from `DOATTR` (or open reply) instead of hardcoding `0` / `DOSDATE` (`0021h`).
  - In `op_close` (`tpcrdr.asm:867-882`): if the file was written **or** DOS `AH=5701h` explicitly set the SFT timestamp (SFT device-info word `[es:di+5]` bit `14` = `0x4000`, *"date/time already set"*), call `FATDIR SET_MTIME` with `[es:di+0Dh]` and `[es:di+0Fh]` before `C-16` close!
  - *(Note: Verify exact SFT bit 14 semantics on both MS-DOS 3.31 and FreeDOS 1.4 in QEMU: `COPY` and `PKUNZIP` set `AH=5701h` before `close` and expect the extracted file's timestamp to stick!)*

#### 1.3 Real `COMMIT` (`1107h` / `INT 21h AH=68h`)
- **In `tpcnet/src/tpcrdr.asm`:** Replace `op_ok` at `optab[07h]` with `op_commit`: flush current SFT length via `T-48` (if dirty) and send `T-26` (or `FATDIR FLUSH`).
- **In `tdfsd/src/fs.c`:** On flush/commit for an open handle, call `fsync(h->fd)`.

#### 1.4 Volume Labels & Large-Disk Free Space (`op_space` / `T-19`)
- **In `tdfsd/src/tdfsd.h` & `tdfsd.c`:** Allow optional `label A = MYDISK` in `tdfsd.conf` (default `"TDFSD_A"`, up to 11 chars).
- **In `tdfsd/src/fs.c`:**
  - In `fat_dofind()`: if `sattr == 0x08` (`ATTR_VOLUME` exact query) and `start_idx == 0` in root, synthesize a single volume-label entry (`attr = 0x08`, `size = 0`).
  - In `T-19` / `blocks_info()` (`fs.c:2076-2081`): scale block size from 2 KB up to 16 KB (TurboDOS `BLKSIZ` codes `4..7`) when host free space exceeds 128 MB, and cap cleanly at `65534` clusters so DOS `INT 21h AH=36h` reports up to ~1–2 GB accurately without 16-bit wraparound.

#### 1.5 Cache `fat_dofind` Directory Snapshots in `tdfsd` (Fix $O(N^2)$ `DIR`)
- **In `tdfsd/src/fs.c`:**
  - Currently `fat_dofind()` (`fs.c:1750-1839`) calls `opendir()` + `stat()` on every file + `qsort()` on **every single `FindNext`**.
  - Store a small per-session `fat_search` cache (e.g. 4 LRU slots per `struct session`, keyed by `(drv, dir_id, pat, sattr)`, invalidated after e.g. 10 s or on directory mutation).
  - `start_idx == 0` populates the sorted `fat_ent[]` snapshot; `start_idx > 0` serves directly from memory in $O(1)$!

**Phase 1 Verification Criteria:**
- Automated QEMU test (`run/rdrtest.sh` + FreeDOS 1.4):
  1. Two DOS VMs (or two handles with different sharing owners) test `INT 21h AH=5Ch` lock/unlock + confirm cross-handle read/write fails with `0x21` while locked and succeeds after unlock.
  2. `INT 21h AX=5701h` sets a custom timestamp (`1995-07-04 12:34:56`), closes, reopens, and `DIR` / `AX=5700h` reads back the exact timestamp; Linux `stat` matches.
  3. `VOL F:` shows configured volume label; `DIR` in a 500-file directory completes in < 1 second.
  4. `INT 21h AH=68h` (`COMMIT`) succeeds and persists bytes on host immediately.

---

### Phase 2: Network Printing (`LPT1`–`LPT3`) & DOS Utility Suite (`TPCNET.COM`)

Turns `tdfsd` into an office/lab print + file server and eliminates rebooting to manage mounts.

#### 2.1 Remote Printing (`TPCRDR` → `tdfsd/src/prt.c`)
- `tdfsd` already implements `T-32` (`prt_list_out`: `DH = printer 0..15`, `DL = 1..128` bytes, `DL = 0` flush, `DL = 0xFF` end of job) and pipes finished `.prn` files into `printer X = <cmd>` (`lpr`, `enscript`, `ps2pdf`, etc.).
- **In `tpcnet/src/tpcrdr.asm` (or companion `tpcprn.asm`):**
  - Support CLI mapping `LPT1:=A` (or `LPT1:=0101:A`).
  - Hook **`INT 17h`** (BIOS printer services `AH=00h` write char, `01h` init, `02h` status) for redirected `DX` (`0..2`), buffering up to 128 bytes and flushing via `T-32` when full, on form-feed/explicit flush, or after an idle timeout (e.g., 3–5 seconds via `INT 1Ch` / BIOS tick check on next call, or `TPCNET FLUSH`) so jobs close cleanly into `tdfsd`'s spooler!
  - Also hook `INT 2Fh AX=1125h` (redirector printer mode) if needed by DOS `PRINT` / `NET` utilities.

#### 2.2 Multiplex Control API & `TPCNET.COM` Management Utility

> **Done, 2026-12-26, as `NET.COM`** (John's choice of name; `tpcnet/src/net.asm`): `NET`, `NET USE`, `NET TIME` and `NET STOP` stand for `STATUS`, `USE`, `TIME` and `UNLOAD`. The call is `INT 2Fh AX=11FEh, BX=4E45h` and returns a table of offsets (`src/netapi.inc`). Not made: link counters, and `FLUSH` (a print job already ends with the next program, NET included). Printing stays with TURBOPRN, so there is no `prtmap`.

- Add a clean private `INT 2Fh` multiplex subfunction in `TPCRDR` (e.g. `AX=11FFh` with signature `BX='TP', CX='CR'` → returns `ES:BX` pointing to a versioned resident control block: `drvmap[26]`, `drvnod[26]`, `prtmap[3]`, link stats `tx/rx/retries/drops`, server node, assigned local node, resident segment).
- Build **`TPCNET.COM`** (tiny non-resident utility, ~2–3 KB):
  - `TPCNET STATUS` — lists mapped drives, target nodes, FAT/CP/M mode, printer mappings, and link counters.
  - `TPCNET USE H: A` / `TPCNET USE H: /D` — dynamically maps/unmaps CDS entries without rebooting!
  - `TPCNET TIME` — queries `tdfsd` **`T-10`** (`fs.c:2058`) and sets the DOS system date & time (`INT 21h AH=2Bh`/`2Dh`)!
  - `TPCNET FLUSH` — closes any open `LPT` print job (`T-32 DL=0xFF`).
  - `TPCNET UNLOAD` — unhooks `INT 2Fh` (and `INT 17h`) safely if nothing chained on top, releases packet driver `access_type`, clears CDS network bits, and frees resident MCB!

#### 2.3 Scaling & Ergonomics in `TPCRDR`
- Make open-file table size configurable via `/F:NN` (default `32` or `40`, up from `24`, ~40 bytes/slot = +640 bytes for 40 slots).
- Test `LOADHIGH TPCRDR` in FreeDOS (`JEMMEX`/`HIMEMX`) and MS-DOS 6.22 (`EMM386`).

**Phase 2 Verification Criteria:**
- `DIR F: > LPT1` on FreeDOS & MS-DOS 3.31 produces a complete `.prn` file in `tdfsd`'s `spooldir` containing the exact directory listing.
- `TPCNET TIME` sets the DOS VM's clock to the Linux host's current date/time.
- `TPCNET USE K: C` mounts `K:` live, `DIR K:` works, `TPCNET USE K: /D` unmounts it cleanly.
- `TPCNET UNLOAD` unloads cleanly and restores conventional memory.

---

### Phase 3: Unified Big Message v2 (`FT_MSG2`) & High-Throughput Bulk Transfer *(5–10× Speed Boost)*

*Sequencing note:* Scheduled **after** the initial TCP/IP turnup (`PLAN_MULTITASKING_TCPIP.md` Steps 1–4: reset cleanup, IP bridge, ping, Telnet) so `FT_MSG2` lands cleanly alongside Step 5's socket API, `TPCRDR` bulk I/O, and Phase 5 LFN.

Currently an 80 KB copy sends **~640 separate 128-byte TurboDOS records** (~25 KB/s), and larger payloads (260 B LFN paths, 318 B `WIN32_FIND_DATA`, 1,408 B TCP segments) do not fit in classic 184-byte `FT_DATA` messages. Standard Ethernet carries **1,500 bytes per frame**, and `tdfsd.h`'s `ETH_LINKHDR` *already* has a 16-bit `payload_len`!

#### 3.1 Negotiated Big Message v2 Envelope (`FT_MSG2 = 0x07` over `ETH_TDFS`)
- **Capability negotiation:** Add **`LK_HF_BIGMSG = 0x10`** in `HELLO` flags (`tdfsd.h`). Enabled on Ethernet links (`ETH_TDFS`) and future 64-bit SMP shared-memory rings (`PLAN_TURBODOS_1_5.md`); serial, Z80, and legacy 8086 links remain untouched at `LK_MAXFRAME = 196`.
- **Unified 24-byte Big Message v2 header** (up to `1,480 B` total on Ethernet; `4 KB–64 KB` on SMP SHM):
  ```text
  +0x00  u16  len       Total message bytes (24..1480 on Ethernet)
  +0x02  u16  flags     version=2, REPLY, CONT, MORE
  +0x04  u16  did       Destination TurboDOS node ID (same 16-bit node space)
  +0x06  u16  sid       Source node ID
  +0x08  u16  oid       Originator node ID
  +0x0A  u8   pid       Process / task ID
  +0x0B  u8   opr       Originator process ID
  +0x0C  u16  opcode    0x01xx: Bulk File/VFS (READ, WRITE, DIR_BATCH, TRUNC, STAT)
                        0x02xx: LFN (Phase 5: INT 21h 71xxh ops)
                        0x03xx: Sockets / TCP/IP (PLAN_MULTITASKING_TCPIP Step 5)
                        0x04xx: Admin / Auth / RPC
  +0x0E  u16  status    0 = OK, else standardized DOS/TurboDOS error code
  +0x10  u32  handle    32-bit server file/search/socket handle (replaces 36-byte FCB on hot paths)
  +0x14  u32  arg0      Byte offset (low 32) or count/flags
  +0x18  u8[] payload   0..(len - 24) bytes
  ```
- **Reliability (define before coding):** the link protocol is stop-and-wait with one alternating sequence bit. Decide how `FT_MSG2` frames are acknowledged and retried, how duplicates are recognised (a repeated `OP_BULK_WRITE` must be harmless), how the frames of a streamed 16 KB transfer stay in order, and what happens after a peer restart. Write it in `docs/link-protocol.md` in the tdfsd repo first.
- **Phase 3 Opcodes (`0x01xx`):**
  - `OP_BULK_READ` (`0x0101`): `{handle, byte_offset, count}` → up to **1,024 B** per Ethernet reply (or streamed up to 16 KB in 16×1 KB frames instead of 128×128 B!).
  - `OP_BULK_WRITE` (`0x0102`): `{handle, byte_offset, data[1..1024]}` — byte-exact writes eliminating **both** 128-byte record framing AND partial-record read-modify-write + separate `T-48` length RPCs!
  - `OP_DIR_BATCH` (`0x0103`): packs 25–40 directory entries per Ethernet reply (making `DIR` instantaneous).
  - Mandatory byte-range lock checks (`range_blocked`) apply identically to `OP_BULK_READ`/`OP_BULK_WRITE`.
- **8086 Footprint & Fallback:** Using `1,024 B` chunks adds only ~1.2 KB of buffer to `TPCRDR.COM`. If a drive targets a remote non-`BIGMSG` node (`OSMASTRS` or older `tdfsd`), `TPCRDR` transparently falls back to classic `C-33`/`C-34` 128-byte records.
- **Piggybacked ACKs (`LK_PIGGY`):** Verify `link.inc` piggybacks ACKs on outbound frames whenever `cfg_ver >= 2`.

**Phase 3 Verification Criteria:**
- Copy a 1 MB binary file to/from `tdfsd` in QEMU and on real 10/100 Mbps Ethernet: byte-identical SHA-256, ≥ 5–8× faster than baseline 128-byte mode.
- Confirm mixed-mode works simultaneously: `F:` (`tdfsd` `FT_MSG2` bulk) + `O:` (`OSMASTRS` classic 128 B) in the same DOS session.

---

### Phase 4: Multi-User LAN Server Features (`tdfsd` ACLs, Auth & Linux Filename Interop)

Turns `tdfsd` from a lab server into a real multi-user LAN DOS fileserver.

#### 4.1 Per-Client / Per-User Auth, ACLs & Home Drives (`tdfsd.conf`)
- Add optional config directives in `tdfsd.conf`:
  ```ini
  # Optional auth (off by default for backward compatibility)
  auth     = /etc/tdfsd/users.conf     # user:sha256_or_crypt:home_dir:groups
  drive A  = /srv/dos/sys   ro
  drive H  = $HOME          rw         # per-user home directory after LOGIN
  acl   G  = @accounting:rw *:ro
  ```
- Implement `T-41` `"AUTH    "` module (`BL=1` challenge nonce, `BL=2` login response, `BL=3` logout, `BL=4` whoami) + tiny **`LOGIN.COM`** / **`LOGOUT.COM`** DOS tools.
- Track authenticated `uid`/`user` per `(link, oid)` session in `tdfsd` (cleared on `T-0` / link drop).

#### 4.2 Stateless Full-Path `FATDIR` Mode (Multitasker Safety)
- Today `TPCRDR` sends `FATDIR CHDIR` before file ops, mutating server-side `cwd` per `(link, oid)`.
- Add an optional stateless open/delete/stat path (or include the parent `dir_id` returned by `FATDIR` in open/make/delete calls) so concurrent DOS multitaskers (DESQview, Windows 3.1, or background TSRs) cannot race on a shared `cwd`.

#### 4.3 Deterministic 8.3 Short Names for Non-8.3 Linux Files (`tdfsd`)
> **Built, January 2027, in another form:** ` long` at the end of the line of a drive in `tdfsd.conf`, names of the form `TH~71T37.TXT` (two characters and five base-36 digits of a 64-bit FNV-1a hash), and nothing is cached: see "Files with long names" in tdfsd `docs/link-protocol.md`. The proposal below is kept as it was.

- Optional `mangle83 = yes` per drive in `tdfsd.conf` (and required foundation for Phase 5 LFN):
  - Map Linux files like `Quarterly Report.txt` → deterministic hash-based 8.3 alias (`QUAR~A3F.TXT`, Samba `hash2` style using a 16-bit hash of the UTF-8 name) so aliases never shift when other files are added/deleted or when `tdfsd` restarts.
  - Real 8.3 names map 1:1 with no tilde; guard against hash collisions with a per-directory lookup cache; preserve the original Linux filename on open/read/write.

#### 4.4 Expanded OS Compatibility Test Matrix
- Add automated QEMU tests in `run/` in tpcnet for:
  - **MS-DOS 3.31** (existing)
  - **FreeDOS 1.4** (existing)
  - **MS-DOS 6.22** (DOS 4+ SDA/CDS layout, `EMM386`/`LOADHIGH`, `XCOPY /D`, `EDIT`, `MAKE`)
  - **Windows 3.1** (launching Win 3.1 apps from `tdfsd`, `1122h` process cleanup, multi-window file locking)

---

### Phase 5: Long File Name (LFN) Provider (`INT 21h AX=71xxh` — `TPCLFN.COM` + `tdfsd/src/lfn.c`)

Provides full Windows 95 / FreeDOS `INT 21h AX=71xxh` Long File Name support on `tdfsd` drives while keeping base `TPCRDR.COM` tiny (~12–14 KB) for 8088/MS-DOS 3.31 systems that don't need LFN.

**Prerequisites:** Phase 2.2 (`TPCRDR` multiplex control block for link sharing), Phase 3 (`FT_MSG2` Big Message v2 envelope), and Phase 4.3 (deterministic hash-based 8.3 short aliases in `tdfsd`).

#### 5.1 Core Design: Short-Alias Delegation for Open Handles
To avoid reimplementing DOS's PSP handle table or SFT:
1. `TPCLFN.COM` (~3.5–5 KB plain-8086 TSR, loaded *after* `TPCRDR` and *after* local `DOSLFN` if present) hooks `INT 21h` and intercepts `AX=71xxh` **only** for drives mapped by `TPCRDR` (and search handles in `TPCLFN`'s private range `0x4000..0x401F`). All local drives/handles chain straight to the previous `INT 21h` vector (`DOSLFN` or DOS).
2. On **`716Ch` (LFN Extended Open/Create)**:
   - `TPCLFN` sends the long path + open/create flags to `tdfsd` via `FT_MSG2` (`opcode = 0x02xx`).
   - `tdfsd` resolves (or creates with exact long name/case) the Linux file and returns its **8.3 short alias path** (`F:\MYDOC~3A\QUART~9F.TXT`).
   - `TPCLFN` delegates to standard DOS **`INT 21h AX=6C00h`** (or `3Dh`/`3Ch` on DOS 3.x) on that 8.3 short path.
   - DOS allocates the real handle & SFT entry; all subsequent `read`/`write`/`seek`/`lock`/`dup`/`close`/`EXEC` run unchanged through `TPCRDR`!

#### 5.2 Wire Protocol (Rides on Phase 3 `FT_MSG2`, Opcodes `0x02xx`)
> **Changed (John, 2027-01-01):** long names don't wait for `FT_MSG2`. `tdfsd` has the T-function 41 module `LONGNAME`, with classic messages, and `TPCLFN.COM` should use it. So Phase 3 is no prerequisite, and short names are those of 4.3.

- Reuses `FT_MSG2 = 0x07` (`LK_HF_BIGMSG = 0x10`) directly—no separate Ethernet frame type needed! LFN support is advertised via `OP_LFN_VOLINFO` (`0x02A0`) or `HELLO` flag `LK_HF_LFN = 0x20`.
- Single Ethernet round-trip (`len` up to `1,480 B`):
  - Request payload (`opcode = 0x0200 | subfn`, `handle` = search handle, `arg0` = flags/attr): `{ drv(u8), rsvd(u8), path1_len(u16), path1[...], [path2_len(u16), path2[...]] }`
  - Reply payload (`status` = DOS error, `arg0` = returned `AX`/handle): `{ data_len(u16), data[...] }` (318-byte `WIN32_FIND_DATA`, 8.3 short path, 260-byte long path, or stat metadata).

#### 5.3 Required `INT 21h AX=71xxh` Subfunction Matrix

| `INT 21h` | Function | `TPCLFN` ↔ `tdfsd/src/lfn.c` Behavior |
|---|---|---|
| **`71A0h`** | Get Volume Info | Returns `CASE_PRESERVING \| LFN_APIS`, `max_name = 255`, `max_path = 260`, FS name `"TDFSLFN"`. (Probed first by `FreeCOM`, `4DOS`, `DJGPP`, `Info-ZIP`, `7-Zip`.) |
| **`714Eh`** | LFN FindFirst | Sends long path/pattern + allowed/required attr masks (`CX`); allocates handle `0x4000..0x401F` in `tdfsd`'s per-session LFN search table; fills 318-byte `WIN32_FIND_DATA` (`cFileName[260]` + `cAlternateFileName[14]` + FILETIME/DOS time per `SI`). |
| **`714Fh`** | LFN FindNext | Returns next cached `WIN32_FIND_DATA` entry for handle `BX`. |
| **`71A1h`** | LFN FindClose | Frees handle `BX` on `tdfsd`. |
| **`716Ch`** | LFN Extended Open/Create | `tdfsd` resolves/creates long file & returns 8.3 short path → `TPCLFN` calls DOS `6C00h` (`3Dh`/`3Ch`). |
| **`7160h`** | LFN Truename (`CL=0/1/2`) | `CL=0` canonicalize, `CL=1` **GetShortPathName** (used heavily before `EXEC` `4Bh`), `CL=2` **GetLongPathName**. |
| **`7139h` / `713Ah`** | LFN `MKDIR` / `RMDIR` | Direct Linux `mkdir()` / `rmdir()` preserving exact case. |
| **`713Bh` / `7147h`** | LFN `CHDIR` / `GETCWD` | `tdfsd` stores authoritative 260-byte CWD per `(link, oid, drv)`; `713Bh` also updates DOS's CDS to the 8.3 short path when ≤ 64 chars (parks CDS safely if deeper and resolves relative LFN calls server-side). |
| **`7141h`** | LFN Delete | Direct Linux unlink with wildcard matching, respecting R/O & open-file locks. |
| **`7156h`** | LFN Rename / Move | Direct Linux `rename()` (cross-directory + case-only renames like `foo.txt` → `Foo.txt`). |
| **`7143h`** | LFN Attr / Size / Times | `BL=0/1` get/set attr, `BL=2` size, `BL=3..8` mtime/atime/ctime (`stat`/`utimensat`). |
| **`71A7h`** | FILETIME ↔ DOS Date/Time | Pure local 8086 conversion inside `TPCLFN` (no RPC). |
| **`71A6h`** | Get File Info by Handle | Optional: maps SFT slot → `tdfsd` handle token → `fstat()`. |

#### 5.4 Codepage & Server Hygiene (`tdfsd/src/lfn.c`)
- Include a 128-entry **CP437 ↔ UTF-8** translation table in `tdfsd/src/lfn.c` (optionally selectable codepage in `tdfsd.conf`) so accented DOS filenames map cleanly to valid UTF-8 on Linux.
- Reject path traversal (`..` escaping drive root) and invalid DOS characters (`< > : " | ? *`).
- Reclaim all open LFN search handles on `T-0` session reset or link drop.

**Phase 5 Verification Criteria:**
- FreeDOS 1.4 (`FreeCOM` with `LFN=Y`): `MD "Long Folder Name"`, `CD "Long Folder Name"`, `COPY C:\AUTOEXEC.BAT "My Long Test File.txt"`, `DIR /LFN` (shows both long name and deterministic 8.3 alias), `REN "My Long Test File.txt" "Renamed File.txt"`, `DEL "Renamed File.txt"`, `CD ..`, `RD "Long Folder Name"`.
- `Info-ZIP` (`ZIP`/`UNZIP`) creates and extracts an archive with nested long filenames directly on `F:` and matches Linux `sha256sum`.
- Coexistence test: `DOSLFN` loaded for local `C:` + `TPCLFN` loaded for `F:`–`M:` both work simultaneously without interfering.
- `DJGPP` (or 32-bit DOS tool) compiles/reads long `.c`/`.h` filenames directly off `F:`.

---

## 4. Recommended Execution Order & Subagent Split

| Stage | Workstream | Recommended Model | Primary Files |
|---|---|---|---|
| **1A** | `tdfsd` mandatory byte-lock enforcement (`range_blocked`), `fat_dofind` session cache, `FATDIR SET_MTIME`, volume labels, `T-19` scaling, `fsync` | `flash` | `tdfsd/src/fs.c`, `tdfsd/src/tdfsd.h`, `tdfsd/src/tdfsd.c` |
| **1B** | `TPCRDR` `110Ah`/`110Bh` locks, SFT `mtime` load/save, `1107h` commit, `/F:NN` open-file slots | `pro` *(x86 16-bit DOS SFT/SDA internals)* | `tpcnet/src/tpcrdr.asm` |
| **2A** | `TPCRDR` `INT 17h` / `LPT` spooler (`T-32`) + mux control block | `flash` | `tpcnet/src/tpcrdr.asm` |
| **2B** | `TPCNET.COM` (`STATUS`, `USE`, `TIME` via `T-10`, `FLUSH`, `UNLOAD`) | `flash` | `tpcnet/src/tpcnet.asm`, `tpcnet/build.sh` |
| **3** | Unified Big Message v2 (`LK_HF_BIGMSG`, `FT_MSG2 = 0x07`, `OP_BULK_READ`/`WRITE`/`DIR_BATCH`) in `tdfsd` + `link.inc` + `tpcrdr.asm` | `pro` *(wire protocol + 8086 ASM)* | `tdfsd/src/link.c`, `tdfsd/src/fs.c`, `tpcnet/src/link.inc`, `tpcnet/src/tpcrdr.asm` |
| **4** | `tdfsd` auth/ACLs/`$HOME` + `LOGIN.COM` + deterministic `mangle83` + MS-DOS 6.22 / Win 3.1 tests | `flash` | `tdfsd/src/*`, `tpcnet/run/*` |
| **5A** | `tdfsd` LFN server (`FT_MSG2` `0x02xx` opcodes, `WIN32_FIND_DATA`, CP437↔UTF-8, search handles) | `flash` | `tdfsd/src/lfn.c`, `tdfsd/src/link.c`, `tdfsd/src/tdfsd.h` |
| **5B** | `TPCLFN.COM` modular `INT 21h AX=71xxh` TSR (`~4 KB` 8086 ASM, short-alias `716Ch`, `DOSLFN` chaining) | `pro` *(8086 DOS `INT 21h` / CDS / `71xxh` reentrancy)* | `tpcnet/src/tpclfn.asm`, `tpcnet/build.sh` |

---

## 5. Verification & Regression Guardrails for Any Agent

1. **Always test BOTH backends:** Every change to `TPCRDR` or `tdfsd` must pass against:
   - `tdfsd` native `FATDIR` drives (`F:=A`),
   - `tdfsd` legacy CP/M user-area drives (if `FATDIR` disabled/unavailable), AND
   - Routed `OSMASTRS` FAT16 drives (`O:=0120:O` via `route = allow`).
2. **Preserve 8086 compatibility & small footprint:** `TPCRDR.COM` (and optional `TPCLFN.COM`) must remain `cpu 8086` clean (no 186/286/386 instructions!); keep base `TPCRDR.COM` under **~16 KB resident** and `TPCLFN.COM` optional (~4–5 KB) so 8088/XT PCs with 512–640 KB RAM remain first-class citizens.
3. **Never break TurboDOS Z80 / 8086 slaves:** All `tdfsd` wire extensions must be strictly opt-in via `HELLO` flags or `T-41` module lookup so existing `x86-1..3`, `z80-1..3`, `sc126-1`, and `pcsmp` nodes in `turbodos-lab` continue passing `./lab test` with zero regressions.
4. **Keep `tdfsd` sync clean:** the canonical repo is [TurboDOS/tdfsd](https://github.com/TurboDOS/tdfsd) on GitHub. `turbodos-lab/tdfsd` and `tpcnet/tdfsd` are clones: make changes on a branch and open a pull request.
