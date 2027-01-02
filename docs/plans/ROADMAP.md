# TurboDOS Evolution Roadmap (Master Index)

> **Start here** — whether you are a **human reviewer** or an **autonomous coding agent**.  
> This 1-page index ties together the four detailed engineering plans in this directory, locks down the **execution order**, and acts as the **single source of truth for shared technical invariants** (packet formats, memory map, syscall numbers, and guardrails).

---

## 1. The Four Plans & When to Read Each

| Plan Document | Scope & Repositories | Read When Working On… |
|---|---|---|
| **[`PLAN_MULTITASKING_TCPIP.md`](PLAN_MULTITASKING_TCPIP.md)** | `TurboDOS86` (`pcsmp/`, `tools/tcpip386/`) | **Active Now:** AP reset cleanup (built, PR `#34`), then the AP watchdog and the slave OS download; UNDI IP frames; Step 5 `LOGON`/FTP/SSH/DHCP/sockets; Step 6 `vslave` CPU sharing. The IP bridge, ping, Telnet and the multi-AP test have landed |
| **[`PLAN_TPCRDR_DOS_FILESERVER.md`](PLAN_TPCRDR_DOS_FILESERVER.md)** | `tpcnet` (`src/tpcrdr.asm`, `src/link.inc`), `tdfsd` (`src/*.c`), `turbodos-lab` | DOS redirector correctness (byte locks, `mtime`, `COMMIT`, `DIR` cache), `LPT` printing + `TPCNET.COM`, **Unified Big Message v2 (`FT_MSG2`)**, multi-user auth/ACLs/`mangle83`, modular `TPCLFN.COM` LFN |
| **[`PLAN_TURBODOS_1_5.md`](PLAN_TURBODOS_1_5.md)** | `TurboDOS86` (`pcsmp/`, `tools/tlink86/`, `tools/libc64/`, `tools/zig64/`, `tools/fasm64/`) | **TurboDOS 1.5** 64-bit `.X64` mode (`MON64`, `ELF64`, Zig, `LUA.X64`/`TCC.X64`/`WASM3.X64`) and **TurboDOS 2.0** slow-roll 64-bit Zig kernel (`KER64`, `EMU86.X64`, `BOOTX64.EFI`) |
| **[`PLAN_TURBODOS_ZIG.md`](PLAN_TURBODOS_ZIG.md)** | [`TurboDOS-Zig`](https://github.com/TurboDOS/TurboDOS-Zig) | **Side project** (John, 2026-12-30): the portable Zig kernel, first as a diskless RISC-V slave of `tdfsd` in QEMU. The same core becomes `KER64` in Stage E |

*(The roadmap and the first three plans used to live in the `turbodos-lab` folder on John's machine. This directory is the only copy to edit; change it with a pull request.)*

---

## 2. Master Execution Sequence

```text
[STAGE A: IN PROGRESS, main efc141d]  TCP/IP Initial Turnup (PLAN_MULTITASKING_TCPIP Steps 1–4)
                ✓ DONE: smptest.py multi-AP harness (#18), virtio-net IP frames + 128-slot RX ring (#20,#22),
                        TCPIP.386 fixed-IP ARP/ping (#21), AP console share INT 0x30 245..247 (#24),
                        Native Telnet port 23 menu/detach/reconnect (#25), batch worker AP (#16, tdfsd #19)
                • REMAINING, in this order, each its own PR:
                    1. AP reset cleanup in CKTSMPM (built, PR #34)
                    2. AP watchdog (built, PR #35)
                    3. Slave OS download (built, branch ap-download): OSSLAVES.SYS only from A:, no copy in memory
                • ALSO OPEN: UNDI/CKTUND IP frames (real PCs), AP-initiated reset for Telnet
                      │
                      ▼  (TPCRDR Phases 1–2 can run in parallel on tpcnet/tdfsd)
[STAGE B: NEXT] LOGON, then Unified Big Message v2 (FT_MSG2 = 0x07, LK_HF_BIGMSG = 0x10)
                • FIRST: login for Telnet (landed, PR #40: USERID.SYS, asked by TCPIP.386)
                • FTP server in TCPIP.386 (landed, PR #41), for the same users
                • SSH and SFTP in TCPIPS.386 (Pentium or later, GPLv3), three PRs: random numbers and host key
                  (landed, PR #42), SSH to the Telnet menu (landed, PR #52), SFTP (landed, PR #58)
                • Before any FT_MSG2 code: ACK/retry/duplicate rules (3.1) and a 32-bit AP-to-AP path for big messages
                • TPCRDR Phase 3: 1,024 B OP_BULK_READ/WRITE + OP_DIR_BATCH (0x01xx)
                • TCPIP  Step 5:  Socket API (0x03xx, up to 1,408 B/pkt), DHCP, tools
                      │
                      ▼
[STAGE C]       LAN Fileserver Maturity & CPU Sharing
                • TPCRDR Phases 4–5: Auth/ACLs/$HOME, TPCLFN.COM (short names and LONGNAME are in tdfsd)
                • TCPIP  Step 6a:    virtual interrupt flag for 8086 code (V86 at IOPL=0), own PR before vslave
                • TCPIP  Step 6:     vslave (several virtual slaves per AP; extended-memory layout to lift the 11-slave cap; how far is unproven, see 3.4)
                      │
                      ▼
[STAGE D]       TurboDOS 1.5 — Native 64-Bit .X64 Mode (PLAN_TURBODOS_1_5 Phases 1–4)
                • CHKLM + GETE820, MON32 ↔ MON64 dynamic switching, M64 header
                • tlink86 ELF64 (SHT_RELA), libc64 (+ posix_spawn/wait across spare APs), zig64, fasm64
                • STRES64.X64, LUA.X64, TCC.X64 + TLINK86.X64 self-hosting, WASM3.X64
                      │
                      ▼
[STAGE E]       TurboDOS 2.0 — Slow-Roll 64-Bit Zig Kernel (PLAN_TURBODOS_1_5 Phase 5)
                • KER64 = the x86-64 target of the shared core in TurboDOS-Zig (PLAN_TURBODOS_ZIG), not a second kernel
                • KER64 (-OReleaseSafe) on AP 1 with 16-bit BSP I/O proxy
                • Module-by-module migration (FATMGR → NETSVC → native virtio/AHCI/NIC)
                • Full POSIX task layer: preemptive SMP scheduler, 4 KB COW fork()/execve()/pipe()/waitpid(), pthread
                • Promote KER64 to CPU 0 + hardware .386 Compat Mode + EMU86.X64 + BOOTX64.EFI
```

**Beside the stages:** `PLAN_TURBODOS_ZIG.md` may be worked on at any time. It holds nothing else up, and no stage before E waits for it (John, 2026-12-30).

---

## 3. Single Source of Truth: Shared Technical Invariants

Every agent working in **any** of the plans MUST obey these shared contracts so components compose cleanly without rework or address collisions.

### 3.1 Unified Big Message v2 Wire Contract (`FT_MSG2`)
Classic 184-byte `FT_DATA` messages remain **100% unchanged** for Z80, SC126, vintage 8086, `OSMASTRS`, and legacy 16-bit slaves. High-bandwidth services negotiate **Big Message v2**:

- **Negotiation flags (`HELLO`):** `LK_HF_BIGMSG = 0x10`, `LK_HF_LFN = 0x20`
- **Frame type:** `FT_MSG2 = 0x07` over `ETH_TDFS` (`EtherType 0x88B5`, max **`1,480 B`**) and over 64-bit SMP SHM (`4,096 B` slots at `0x00E80000`)
- **24-byte header:** `len(u16)`, `flags(u16)`, `did(u16)`, `sid(u16)`, `oid(u16)`, `pid(u8)`, `opr(u8)`, `opcode(u16)`, `status(u16)`, `handle(u32)`, `arg0(u32)`, `payload[]`
- **Reliability (open, decide before coding):** the link protocol is stop-and-wait with one alternating sequence bit. How `FT_MSG2` frames are acknowledged, retried and checked for duplicates, how several frames of one transfer are kept in order, and what happens to them after a peer restart (`HELLO` with a new boot id) is not defined yet. Write it in `docs/link-protocol.md` in the tdfsd repo first; that file is the authority for the wire format, and this section only summarises it.
- **In the circuit driver (proposed; John asked on 2026-12-23 to plan for it in the driver design):** on 32-bit SMP, large messages are a second channel in `CKTSMPM`/`CKTSMP`, next to the unchanged classic rings: descriptors in the spare bytes behind each ring, 4 KB buffers above 1 MB, a feature bit per AP and a session number in each message. The design, and what the reset and download PRs must keep free for it, is in `PLAN_MULTITASKING_TCPIP.md` 1d.
- **AP-to-AP path (proposed there, not built):** the 32-bit rings between the BSP and the APs hold 188 bytes per message, and the 4 KB ring below needs `MON64` (Stage D). The Stage B socket API therefore needs its own big-message path between APs in `MON32`, or it must cut its data into classic messages. **Proposed:** a ring in extended memory that `MON32` writes and reads directly, as it reads `CKTANY`'s ring at `0x140000`, so the 16-bit BSP is not involved. Points to test when it is built:
  - **Address:** `0x0017_0000`–`0x001D_FFFF` (448 KB) is not in use, and `MON32` already maps it (supervisor only).
  - **Layout:** many APs talk to the one that runs `TCPIP.386`, so there is one descriptor ring per pair of APs and the sender owns its buffers. No locks: a reset can stop an AP while it holds one.
  - **Wake-up:** `MON32` can already wake another AP (`wake_cpu`, used by console sharing). The receiving side must also check the large-message rings.
  - **Reset:** a message from or to an old session is recognised by its session number and dropped, and the other AP's program is told.
  - **16-bit programs** cannot reach this memory; they need an `INT 0x30` call that copies for them.
  - **Stage D:** this does not turn into the ring at `0x00E8_0000` by itself. `MON32` does not map that area, and the layout proposed there is between the BSP and the slaves.
- **Reserved opcode namespaces:**
  - `0x01xx` — Bulk File/VFS (`OP_BULK_READ` `0x0101`, `OP_BULK_WRITE` `0x0102`, `OP_DIR_BATCH` `0x0103`, `1,024 B`/pkt on Ethernet)
  - `0x02xx` — LFN: not needed any more. Long names are the T-function 41 module `LONGNAME` of `tdfsd` (`src/longname.c`, described in its `docs/link-protocol.md`) with classic messages; John agreed on 2027-01-01. `TPCLFN.COM` should use it, too
  - `0x03xx` — Sockets / TCP/IP (`TCPIP.386` Step 5, up to `1,408 B`/pkt)
  - `0x04xx` — Auth / Admin / Cross-Node RPC

### 3.2 SMP Physical Memory Map (Synced to `main` `efc141d`)

| Physical Address | Owner | Purpose |
|---|---|---|
| `0x0007_0000` (base IPC) | `SMPMAIN` / `CKTSMP` | Current 11-AP IPC block (`+0x0A` CPU caps, `+0xB400` `tpa64` table, `+0xC000` `CONSMP` rings) |
| `0x0007_EC00` – `0x0007_FE5F` | `TCPIP` / `CKTANY` / `MON32` | Ethernet IP control (`EC00`), TX staging (`F840`), console owner (`FE40+k`) & lock (`FE50+k`) tables *(landed on `main`)* |
| `0x0010_0000` | `MON32` / `MON64` | Identity-mapped 32↔64 mode-switch trampoline and Ring-0 monitor |
| `0x0011_0000 + k * 0x4000` | `MON32` (`k = 1..11`) | Current per-AP 32-bit page directory/tables, IDT, TSS (`k = 12` hits `0x140000`; `vslave` moves this to extended block) |
| `0x0014_0000` – `0x0016_FFFF` | `CKTANY` → `MON32` | 128-slot × 1,536 B received Ethernet IP frame ring *(landed on `main`, written via BSP unreal mode)* |
| `0x0017_0000` – `0x001D_FFFF` | `CKTSMPM` / `MON32` | *Proposed:* large-message buffers (Stage B, `PLAN_MULTITASKING_TCPIP.md` 1d): master and APs up to `0x001C_7FFF`, AP to AP above. Free today, keep it free |
| `0x001E_0000` – `0x001E_1BFF` | `VSERSMP` | Buffers (serial consoles only) |
| `0x0020_0000` – `0x00CF_FFFF` | `MON32` (`k = 1..11`) | Current AP 1..11 private 1 MB V86 RAM slices (`v >= 12` allocated from `E820` above `0x0100_0000`) |
| `0x00D0_0000` – `0x00DC_FFFF` | `VSERSMP` | Virtual serial port virtqueues `0..25` (32 KB each, serial consoles only) |
| `0x00E1_0000` – `0x00E1_FFFF` | `MON64` | *Proposed:* 64-bit tables shared by all slaves: high-half `PDPT` + 4 `PD` (20 KB, maps the low 4 GB), IDT (256 × 16 B = 4 KB) |
| `0x00E2_0000 + v * 0x8000` (`v = 1..11`, ends at `0x00E7_FFFF`; `E820` pool for `v > 11`) | `vslave` + `MON64` | *Proposed:* **Extended Per-vslave Block** (32 KB each): `+0x0000..3FFF` 64-bit page tables (`PML4`, `PDPT`, `PD`, and a `PT` for the first 2 MB, which the 4 KB guard page and base page need), `+0x4000..41FF` 512 B 16B-aligned `FXSAVE`/`FNSAVE`, `+0x4200..43FF` `vslave` state (`mode` ∈ `{V86, R3_32, R3_64, PURE64}`, `wake_pending`, `reset_req`, `R64_SAVE`), `+0x4400..4FFF` `TSS64`/GDT, rest free. **Never overlap `struct_base + 0x2AA0..0x2FFF` Ring-0 stack.** |
| `0x00E8_0000` – `0x00ED_7FFF` | `KER64` / `MON64` | *Proposed:* 64-bit SMP **Big Message v2** SHM rings: 4 slots of 4 KB per direction for each of 11 slaves (352 KB) |
| `0x0100_0000` – `0x025F_FFFF` | `MON32` (`k = 1..11`) | Current AP 1..11 32-bit `.386` private TPA pools (2 MB per slave) |
| `0x0400_0000+` | `E820` Dynamic Pool | 64-bit `.X64` TPA pools (16–256 MB+/vslave, mapped at VA `0x0040_0000`) + extended-memory rings/RAM for `vslave` `v >= 12` |

The 64-bit rows are a proposal that has never been built. Check them again when Stage D starts.

### 3.3 `INT 0x30` Syscall Numbering (32-Bit & 64-Bit)

| Range | Owner | Meaning |
|---|---|---|
| `0..241` | Existing ABI | CP/M-86, Concurrent DOS 386, and TurboDOS T-functions |
| `242..244` | `TCPIP.386` *(landed on `main`)* | `242` net control/MAC/ms clock, `243` RX (blocking + non-blocking), `244` TX |
| `245..247` | AP Console Share *(landed on `main`)* | `245` `tdos_con_ctl` (claim/release AP console), `246` `tdos_con_read`, `247` `tdos_con_write` |
| `248` | Comm channels *(`LOD386`, `CPM386`)* | `tdos_comm`: passes T-functions 34 to 40 on. `COM1` to `COM4` are channels of the master (`COMPC.A`) |
| `249` | Free | Not assigned |
| `250..255` | TurboDOS 1.5 (`.X64`) | `250` `MEM_INFO`, `251` `MALLOC_PAGES`, `252` `BULK_IO`, `253` `GET_TICKS`, `254` `SPAWN` (sync or spare-AP async), `255` `WAIT` |
| `256..261` | `TurboDOS-Zig` (reserved) | `VFS_OPEN`, `VFS_READ`, `VFS_WRITE`, `VFS_SEEK`, `VFS_CLOSE`, `VFS_READDIR`/`STAT`: `PLAN_TURBODOS_ZIG.md` 4.3 |

### 3.4 Shared `vslave` ↔ `MON64` Runtime Contracts
- **Scaling past 11 slaves (`NMBSVC` decoupled from slave count):** `11` is only the **current** fixed-offset layout limit (`Alt-F1..F11`, `0x70000` IPC rings, `0x110000` `MON32` tables hitting `0x140000`, `0x200000` RAM hitting `VSERSMP` at `0xD00000`). `NMBSVC` is the BSP's pool of concurrent server workers (`NETMGR` queues across it), so it need not equal the slave count. **Whether `NMBSVC = 11..16` can serve 32–64 virtual slaves is unproven:** a request that waits on an empty FIFO holds its worker, and the master's message buffers are limited (`MAXMBS`, `OSMLEN`). Load-test it before planning for more than 11. It also needs `vslave` to move per-vslave IPC/`CONSMP` rings and `v >= 12` RAM slices into extended memory (accessed via BSP unreal mode, just like `CKTANY` at `0x140000` and `VSERSMP` at `0xD00000`), keeping `CONVC` VGA hotkeys on `1..11` while `12..N` run headless via Telnet/serial/`BATCH`.
- **Per-vslave wake-ups:** BSP sets `wake_pending[v]` in IPC before sending the wake IPI; **both** `MON32` (`wake_isr`) and `MON64` (`wake_isr64`) handle it and EOI LAPIC.
- **Watchdog:** needs both the `CKTSMP` heartbeat and the `MON32` tick counter (`PLAN_MULTITASKING_TCPIP.md` 1b). The counter alone keeps running when an AP loops with interrupts on.
- **Room for large messages:** the reset and download PRs follow `PLAN_MULTITASKING_TCPIP.md` 1d (one stop-and-clear routine, session number published in the IPC slot, areas left free).
- **AP reset (one slave per CPU):** `CKTSMPM` stops the AP with `INIT`, lets the server processes finish the old session, reports `AL=-1, DX=0x0200+k`, and starts the AP again only after `NETMGR` has cleaned up (`CRASH`/`FNRESET`) and sent `MSGLEN=0`. Replies to the old session are recognised and dropped. An AP that takes nothing from its full ring for 1.5 s is stopped too, and `PCSLIST` shows it as `HUNG` until `PCSRESET`. Built in PR `#34`. **Keep `INIT`:** 8086 code runs with `IOPL=3` and can switch interrupts off, so a hung AP may never take a wake IPI.
- **Reset with several slaves on one CPU (`vslave`):** `INIT` would stop them all, so `reset_req[v]` plus a wake IPI resets one. A slave that hangs with interrupts off would block its whole CPU, scheduler tick included. So first, as its own PR, run V86 at `IOPL=0` (`CR4.VME` is already on): `CLI`/`STI` then change only a virtual flag. `MON32` needs several changes for it, listed in `PLAN_MULTITASKING_TCPIP.md` 6a. `INIT` stays as the last resort, for when `MON32` itself hangs.
- **Slave OS download (`DLCSMP` + `NETSVC:SVDNLD`, built on branch `ap-download`):** the code is in the circuit driver, as in `MCNCPS` with its loader `DLC86`: `CKTSMPM` holds the restart logic and the suffix table `SSTCSB` (`'S'` → `OSSLAVES.SYS`, `'6'` → `OSSLAVE6.SYS`), and `DLCSMP` is linked with it. `CKTSMPM` copies `DLCSMP` to `0010:0000` in the slave's memory, and that loads `OSSLAVE<x>.SYS` from `A:`. There is no copy in memory and no fallback (John, 2026-12-23). If the download fails, a message goes to the master's console and the AP keeps retrying. The header `SLVHDR` in the file must match the ring layout of the boot image before the file starts.
- **Global clock:** Single monotonic 64-bit `global_ticks` (50 Hz) in IPC so descheduled V86 vslaves catch up ticks and `.X64` never drifts.

### 3.5 Binary Size, CPU & Toolchain Floors
- **16-bit SMP binaries (`pcsmp/build.sh` checks):** `SMPMAIN.SYS <= 57,344 B`, because it runs at `0x60000`, below the AP start code at `0x6F000`; `OSSLAVES.SYS <= 131,072 B` (22,144 B now), since the slave OS download removed the fixed places in the boot image; masters `<= 61,440 B` (`OSMASTFT.SYS` has 60,416 B, so only 1 KB is left; `TASM` symbols `<= 6` chars).
- **16-bit DOS redirector (`tpcnet`):** `cpu 8086` clean (no 186+ instructions); base `TPCRDR.COM < 16 KB` resident; `TPCLFN.COM` optional (`~4–5 KB`).
- **64-bit toolchain standard:** **Zig 0.17.1**, pinned (`fetch-zig.sh`, `-OReleaseSafe`; John, 2026-12-30), for the shared core in `TurboDOS-Zig`, `KER64`, `zig64` and `BOOTX64.EFI`. `tools/zig386` stays on 0.13 or 0.14; NASM for the ~450-line `MON64` mode-switch trampoline; `tlink86` for both `ELF32` (`.386`) and `ELF64` (`.X64`).

---

## 4. Agent Operating Rules (Read Before Coding)

1. **Confirm open decisions first** (Section 5 below and the "Decisions" section of the plan you are executing) — do not silently invent policy choices.
2. **Small PRs to `main`, approved by John:** Every SMP PR lands on `main` (never create a long-term branch without John's explicit approval, per `AGENTS.md`).
3. **Zero regressions on non-participating systems:**
   - SMP network code (Steps 2–5) must change nothing for a machine not running `TCPIP.386`.
   - TurboDOS 1.5 must leave `qemu-system-i386` / 32-bit CPUs (`CPUID LM=0`) behaving identically to 1.43-SMP.
   - `tdfsd` / `TPCRDR` extensions must be strictly negotiated (`HELLO` flags / `T-41` probes) so Z80, SC126, vintage 8086, and `OSMASTRS` nodes pass `./lab test` untouched.
4. **Mandatory gating tests:**
   - **SMP (`TurboDOS86`):** Run the multi-AP test (`pcsmp/tests/smptest.py`, stress and reset) on every PR (on both virtio-net and PXE UNDI for driver PRs; on both `qemu-system-i386` and `qemu-system-x86_64` for 1.5 PRs).
   - **Fileserver (`tpcnet`/`tdfsd`):** Verify against `tdfsd` `FATDIR`, `tdfsd` legacy CP/M mode, and routed `OSMASTRS` FAT16 drives.
5. **Canonical `tdfsd` repo:** [TurboDOS/tdfsd](https://github.com/TurboDOS/tdfsd) on GitHub. The copies in `turbodos-lab/tdfsd`, `tpcnet/tdfsd` and `~/src/tdfsd` are clones: work on a branch and open a pull request there.

---

## 5. Open Decisions Awaiting Human Confirmation

| Plan | Open Decision | Default / Proposal |
|---|---|---|
| `PLAN_MULTITASKING_TCPIP.md` | Telnet enabled by default vs. off in `TCPIP.CFG` (until `LOGON` exists) | **Resolved:** off by default (`#25`) until `TELNET <aps>` is set in `TCPIP.CFG`. |
| `PLAN_MULTITASKING_TCPIP.md` | Copy of `OSSLAVES.SYS` in memory as a fallback for the download | **Resolved (John, 2026-12-23):** none. Reset work first, then the download as its own PR |
| `PLAN_MULTITASKING_TCPIP.md` | Idle timeout for detached Telnet sessions | Open — confirm minutes/hours or manual-only |
| `PLAN_MULTITASKING_TCPIP.md` | Whether Step 6 (`vslave`) gets a long-term branch (`AGENTS.md` exception) | Proposed: long-term branch, merge `main` after each PR |
| `PLAN_TPCRDR_DOS_FILESERVER.md` | DOS test matrix target (`MS-DOS 3.31 + FreeDOS 1.4` vs. adding `MS-DOS 6.22` + `Win 3.1`) | Recommend adding MS-DOS 6.22 + Win 3.1 in Phase 4 |
| `PLAN_TPCRDR_DOS_FILESERVER.md` | Printing inside `TPCRDR` vs. separate `TPCPRN.COM` TSR | Recommend inside `TPCRDR` if `<16 KB` holds, else `TPCPRN.COM` |
| `PLAN_TURBODOS_1_5.md` | Default 64-bit TPA sizing, `.X64` extension, and `TDOS_NODE_INFO.version` (`0x15` vs `0x14`) | Auto-scale from `E820` (16–64 MB/AP), `.X64`, confirm version byte |
