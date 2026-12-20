# TurboDOS 86 SMP / V86 — Architecture & Enhancement Notes

This document describes the design, boot flow, memory layout, IPC protocol, and
technical constraints of the multi-CPU **TurboDOS 86 (1.43)** SMP/V86 system in
[smp/](file:///home/jrl/src/turbodos-lab/smp), along with a prioritized list of
ideas for future enhancements.

For quick build and run commands, see [README.md](file:///home/jrl/src/turbodos-lab/smp/README.md).

---

## 1. Overview & Design Goals

- **One VM, many independent TurboDOS CPUs**: A single SMP QEMU guest (`-smp 4`)
  runs one TurboDOS 86 master on the Bootstrap Processor (BSP, CPU 0) and one
  isolated TurboDOS 86 slave per Application Processor (AP 1..*N*).
- **1 MB private address space per AP**: Each AP runs unmodified-style 16-bit
  TurboDOS 86 in **Virtual 8086 mode (`VM=1`, `IOPL=3`)** with its own `CR3`
  page directory and page tables.
- **100% self-hostable toolchain**: Every source file is assembled and linked
  exclusively with TurboDOS 86's own `TASM.CMD`, `PACKAGE.CMD`, and `TLINK.CMD`
  running under `emu2` (no NASM, gas, or gcc).
- **Modern host I/O (`virtio-net`)**: The BSP master uses `CKTVIO`
  (`virtio-net-pci`, legacy mode) to talk to `tdfsd` for shared drives `A:`–`J:`.
  AP slaves have no NIC driver of their own; they route disk/spool/load traffic
  over shared-memory SPSC rings to the BSP master, which forwards it via
  `NETFWD`.

---

## 2. System Architecture

```mermaid
flowchart TB
    TDFSD["tdfsd (Host File Server)"]
    VIO["CKTVIO (virtio-net-pci)"]

    subgraph BSP["CPU 0 — BSP Master (OSMASTRS.SYS, ~510 KB RAM)"]
        NETREQ["NETREQ / NETLOD / NETFWD / MSGFMT"]
        CKTDRA["Circuit 01 (CKTDRA): CKTVIO"]
        CKTDRB["Circuit 02 (CKTDRB): CKTSMPM (0x0200)"]
        COM1["COM1 (0x3F8)"]
        NETREQ --- CKTDRA
        NETREQ --- CKTDRB
    end

    IPC["Shared IPC Region (phys 0x00080000, 32 KB)<br/>Aliased to 0xF000:0000 in every AP<br/>4 KB per AP: 2 KB RX + 2 KB TX SPSC rings"]

    subgraph MON["MON32 (phys 0x00100000, Ring-0 Supervisor)"]
        V86["Per-AP CR3, TSS + 128B IOPB, IDT<br/>0xCD nn INT reflector & LAPIC timer reflector"]
    end

    subgraph AP1["CPU 1 — AP 1 (OSSLAVES.SYS, 958 KB V86)"]
        S1["Node 0x0201 · CKTSMP · COM2 (0x2F8)"]
    end
    subgraph AP2["CPU 2 — AP 2 (OSSLAVES.SYS, 958 KB V86)"]
        S2["Node 0x0202 · CKTSMP · COM3 (0x3E8)"]
    end
    subgraph AP3["CPU 3 — AP 3 (OSSLAVES.SYS, 958 KB V86)"]
        S3["Node 0x0203 · CKTSMP · COM4 (0x2E8)"]
    end

    TDFSD <--> VIO
    VIO <--> CKTDRA
    CKTDRB <--> IPC
    IPC <--> S1
    IPC <--> S2
    IPC <--> S3
    MON -.-> AP1
    MON -.-> AP2
    MON -.-> AP3
```

---

## 3. Boot Sequence

1. **Boot sector ([BOOTSEC.A](file:///home/jrl/src/turbodos-lab/smp/BOOTSEC.A))**
   - Loaded by BIOS to `0x7C00`. Saves the BIOS boot drive in `DL` and loads
     `SMPMAIN.SYS` (LBA 1..16, up to 8 KB) to `0x6000:0000`.
2. **BSP startup ([SMPMAIN.A](file:///home/jrl/src/turbodos-lab/smp/SMPMAIN.A))**
   - Initializes `COM1` (`0x3F8`) for boot status output.
   - Loads `OSSLAVES.SYS` (LBA 17, 48 sectors = 24 KB) into staging buffer
     `0x2000:0000`.
   - Enables Fast A20 via port `0x92` and enters unreal mode (flat 4 GB `ES`).
   - Zeroes and initializes the 32 KB shared IPC region at `0x00080000` with
     signature `"TDOS"`, version `2`, `ap_count = 0`, `ap_max = 7`.
   - Copies the 16-bit AP trampoline (`TRMP0`) to `0x0800:0000` (linear
     `0x00008000`, SIPI vector `0x08`).
   - Patches `GPISR` and `TMRISR` IDT offsets relative to `MON32` and copies
     `MON32` to physical `0x00100000`.
   - Builds the shared Local APIC page table at `0x0010F000` mapping
     `0xFEE00000` supervisor-only (`PCD`/`PWT`).
   - For each AP *k* (`1..N`):
     - Replicates `OSSLAVES.SYS` into the AP's private slice at
       `0x00200000 + (k-1)*0x100000 + 0x500` (guest `0050:0000`).
     - Stamps `AP_SLOT = k` at `slice + 0x04F0` (guest `0000:04F0`).
     - Allocates per-AP page directory, low-4 MB page table, TSS + 128-byte
       zeroed IOPB, GDT, IDT, and Ring-0 stack at `0x00110000 + k*0x4000`.
     - Sends **INIT–SIPI–SIPI** via the Local APIC ICR.
3. **AP entry (`TRMP0` → `MON32` → V86)**
   - AP wakes in real mode at `0x0800:0000`, enables protected mode + paging
     with its own `CR3`, jumps into `MON32`, configures its Local APIC timer,
     and `IRETD`s into Virtual 8086 mode at `0050:0000` (`OSSLAVES.SYS`).
   - [NITSMP.A](file:///home/jrl/src/turbodos-lab/smp/NITSMP.A) reads `0000:04F0`
     to select its UART (`1→COM2 0x2F8`, `2→COM3 0x3E8`, `3→COM4 0x2E8`),
     installs `RTCISR` at private IVT vector `0x08`, and avoids touching the
     8254 PIT or 8259 PICs.
   - [CKTSMP.A](file:///home/jrl/src/turbodos-lab/smp/CKTSMP.A) reads `0000:04F0`,
     sets its unique TurboDOS node address `0x0200 + k` in `CKTAST#`, computes
     its RX/TX ring bases in `0xF000:0000`, and links `POLL` with `DSPCHRID`.
4. **BSP master boot (`OSMASTRS.SYS`)**
   - Loads `OSMASTRS.SYS` (LBA 65, 64 sectors = 32 KB) to `0x0050:0000` and
     transfers control to it in real mode.
   - [NITSMM.A](file:///home/jrl/src/turbodos-lab/smp/NITSMM.A) programs a 50 Hz
     PIT channel 0 tick and calls both `CKTINA#` (`CKTVIO`) and `CKTINB#`
     (`CKTSMPM`).

---

## 4. Memory & Disk Layout

### Physical RAM

| Range | Size | Owner / Purpose |
|---|---|---|
| `0x00000500 – 0x00076FFF` | ~474 KB | **BSP Master** `OSMASTRS.SYS`, heap, and TPA |
| `0x00077000 – 0x0007FFFF` | 36 KB | `DSKVIO` (**virtio-blk**) queue (32 KB, `QSIZE<=1024`) + hdr/512B buf/status |
| `0x00080000 – 0x00087FFF` | 32 KB | **Shared IPC Region** (BSP seg `0x8000`, aliased to AP seg `0xF000`) |
| `0x00088000 – 0x0009E7FF` | ~90 KB | `CKTVIO` (`virtio-net`) rings and packet buffers |
| `0x0009F000 – 0x0009F03F` | 64 B | `TRMP0` AP real-mode trampoline (SIPI vector `0x9F`, safe above `OSMASTRS.SYS` & `CKTVIO`) |
| `0x00100000` | — | `MON32` shared 32-bit V86 monitor (identity-mapped, supervisor-only) |
| `0x0010F000` | 4 KB | Shared Local APIC page table (`0xFEE00000`, supervisor-only, `PCD`/`PWT`) |
| `0x00110000 + k*0x4000` | 16 KB/AP | Per-AP PD, low-4 MB PT, TSS + 128B IOPB, GDT, IDT, Ring-0 stack |
| `0x00150000 – 0x001DFFFF` | 576 KB | `VSERSMP` (**virtio-serial-pci** multiport) queues `0..17` (32 KB each, `QSIZE<=1024`) |
| `0x001E0000 – 0x001E07FF` | 2 KB | `VSERSMP` control & per-port RX/TX buffers (`0x001E0000` ctrl, `0x001E0200` RX, `0x001E0600` TX) |
| `0x001E8000 – 0x001EDFFF` | 24 KB | Pristine `OSSLAVES.SYS` backup copy for `SMPRESET.CMD` hot-reset |
| `0x00200000 + (k-1)*0x100000` | 1 MB/AP | **AP *k*** private backing RAM slice (`MAXAPS = 7`) |

### Per-AP Linear View (1 MB V86)

| Linear Range | Mapped Physical | Contents |
|---|---|---|
| `0x00000 – 0xEFFFF` | `slice + 0x00000` | Private RAM (960 KB; `MEMTBL` = `0x0050–0xF000`, ~958 KB usable) |
| `0xF0000 – 0xF7FFF` | `0x00080000` | Shared IPC window (aliased across all APs and BSP) |
| `0xF8000 – 0xFFFFF` | `slice + 0xF8000` | Private upper 32 KB |

### Floppy Image Layout (`work/smpbuild/smp.img`, 1.44 MB)

| LBA Range | Sectors (1-based) | Max Size | File | Load Address |
|---|---|---|---|---|
| `0` | `1` | 512 B | `BOOTSEC.SYS` | `0x0000:7C00` |
| `1..16` | `2..17` | 8 KB | `SMPMAIN.SYS` | `0x6000:0000` |
| `17..64` | `18..65` | 24 KB | `OSSLAVES.SYS` | AP `0x0050:0000` (via `0x2000:0000`) |
| `65..144` | `66..145` | 40 KB | `OSMASTRS.SYS` | BSP `0x0050:0000` |

### Shared IPC Region (`0x8000:0000` on BSP / `0xF000:0000` on AP)

Header:

| Offset | Type | Field |
|---|---|---|
| `+0x00` | 4 B | Signature `"TDOS"` |
| `+0x04` | `WORD` | Protocol version (`2` = SPSC rings) |
| `+0x06` | `WORD` | `ap_count` (online APs) |
| `+0x08` | `WORD` | `ap_max` (`7`) |
| `+0x18` | `WORD` | `tx_cnt` (diagnostic counter, BSP → AP) |
| `+0x1A` | `WORD` | `rx_cnt` (diagnostic counter, AP → BSP) |
| `+0x1C` | `WORD` | `reset_slot` (non-zero tells `MON32` to reuse slot *k* on AP hot-reset) |
| `+0x20..+0x21F` | — | `MON32` per-AP 64-byte slot table (`slot_ptr = 0x0020 + k*64`) |
| `+0x240..+0x2AF` | 16 B × 7 | **TurboDOS per-AP status table** (`state`, `node`, `com`, `ticks`, `ap_rx`, `ap_tx`, `bsp_tx`, `bsp_rx`) |
| `+0x7400..+0x7AFF` | 256 B × 7 | **`CONSMP` virtual console rings** (128 B `IN` + 128 B `OUT`, 64-byte FIFOs, via BSP `VSERSMP`) |

Per-AP rings (base = `0x0400 + (k-1)*0x1000`):

- **RX ring (BSP → AP)**: `base + 0x0000` (2 KB)
- **TX ring (AP → BSP)**: `base + 0x0800` (2 KB)
- Each ring:
  - `+0x00` `WORD` `head` (`0..7`, written by producer)
  - `+0x02` `WORD` `tail` (`0..7`, written by consumer)
  - `+0x04` 8 slots × 192 bytes (holds raw `MSGLEN..body`, ≤ 188 bytes)

---

## 5. Module & Configuration Inventory

| File | Role |
|---|---|
| [BOOTSEC.A](file:///home/jrl/src/turbodos-lab/smp/BOOTSEC.A) | Floppy boot sector (`TLINK "HB"`) |
| [SMPMAIN.A](file:///home/jrl/src/turbodos-lab/smp/SMPMAIN.A) | BSP bring-up, AP trampoline (`TRMP0`), and 32-bit V86 monitor (`MON32`) |
| [NITSMM.A](file:///home/jrl/src/turbodos-lab/smp/NITSMM.A) | BSP 50 Hz PIT channel 0 init; calls `CKTINA#` and `CKTINB#` |
| [MSTSMM.A](file:///home/jrl/src/turbodos-lab/smp/MSTSMM.A) | BSP `MEMTBL` (`0x0050–0x8000`, ~510 KB) |
| [CKTSMPM.A](file:///home/jrl/src/turbodos-lab/smp/CKTSMPM.A) | BSP circuit 02 driver (`CKTINB`/`CKTDRB`, round-robin AP TX polling) |
| [OSMASTRS.GEN](file:///home/jrl/src/turbodos-lab/smp/OSMASTRS.GEN) / [.PAR](file:///home/jrl/src/turbodos-lab/smp/OSMASTRS.PAR) | BSP dual-circuit master (`STDMASTR`, `NETREQ`, `NETLOD`, `MSGFMT`, `CKTVIO`, `CKTSMPM`, `NETFWD`, `NMBCKT = 2`, `NMBSVC = 4`) |
| [NITSMP.A](file:///home/jrl/src/turbodos-lab/smp/NITSMP.A) | AP IVT vector `0x08` tick handler and slot-based COM2–COM4 selection |
| [MSTSMP.A](file:///home/jrl/src/turbodos-lab/smp/MSTSMP.A) | AP `MEMTBL` (`0x0050–0xF000`, ~958 KB private RAM) |
| [CKTSMP.A](file:///home/jrl/src/turbodos-lab/smp/CKTSMP.A) | AP circuit 02 driver (`CKTIN_`/`CKTDR_`, node `0x0200 + k`) |
| [OSSLAVES.GEN](file:///home/jrl/src/turbodos-lab/smp/OSSLAVES.GEN) / [.PAR](file:///home/jrl/src/turbodos-lab/smp/OSSLAVES.PAR) | AP slave config (circuit 02, `DEFDID = 0x0200`, `NMBSVC = 2`) |
| [build.sh](file:///home/jrl/src/turbodos-lab/smp/build.sh) | Builds all modules with `TASM.CMD`, packages with `PACKAGE.CMD`, links with `TLINK.CMD`, writes `work/smpbuild/smp.img` |

---

## 6. Key Technical Details & Gotchas

- **TASM self-hosting limits**:
  - 6-character maximum symbol names.
  - Explicit `BYTE 0x26` prefix bytes for `ES:` overrides.
  - External symbols require explicit `WORD` / `BYTE` width.
  - `GPISR` / `TMRISR` IDT offsets are patched at runtime relative to `MON32`.
- **Virtual 8086 mode traps**:
  - x86 hardware zeroes `DS/ES/FS/GS` on V86 → Ring-0 transition; `GPISR` and
    `TMRISR` save and reload `DS = 0x10` and address shared IPC via its paged
    linear address `0x000F0020`.
  - `IN`/`OUT` always consult the TSS I/O permission bitmap even at `IOPL=3`.
    Because APs now use [CONSMP.A](file:///home/jrl/src/turbodos-lab/smp/CONSMP.A)
    (pure shared-memory rings), each AP TSS fills all 128 bytes of its IOPB
    (`TSS+0x88..0x107` + terminator at `TSS+0x108`) with **`0xFF`** — blocking
    all legacy ports `0x000–0x3FF` for full hardware I/O isolation.
  - With **`CR4.VME=1`** enabled in `MON32` (32-byte zeroed Interrupt Redirection
    Bitmap at `TSS+0x68..0x87`, `IOPB` shifted to `TSS+0x88..0x107`, terminator
    at `TSS+0x108`, GDT at `ESI+0x2140`), software `INT n` (`0xCD nn`, used by
    `.CMD` programs for `INT 0xE0` / `INT 0xDF`) dispatches directly in V86
    hardware with zero `#GP` exits. The `0xCD nn` reflector in `GPISR` remains
    as a fallback for CPUs without VME.
- **BSP master requirements**:
  - `STDMASTR` + `NETREQ` requires **`MSGFMT`** (`CP1FMT`/`TDXFMT`) — without
    it, `T0` reads garbage `0000:0000` and overwrites the BSP IVT.
  - Remote program loading (`T15`) requires **`NETLOD`**.
  - `NMBSVC = 7` (one server process per AP slave `1..7`) requires the `TXMSG`
    mutex fix in `CKTVIO.A` / `CKTNE2.A` / `CKTSER.A` (PR
    [TurboDOS/tdfsd#10](https://github.com/TurboDOS/tdfsd/pull/10)), moving
    `MOV TXMSG,DI` inside `CALL WAIT#(&TXMX)`.
- **Semaphore guard**: `CKTSMP` / `CKTSMPM` `POLL` only invokes `SIGNAL#` when
  `BYTE RXSPH <= 0`, preventing the signed 8-bit semaphore count from wrapping
  negative.

---

## 7. Thoughts on Enhancements

### Near-Term (Low Effort, High Value)

1. ~~**Integrate into `./lab` CLI**~~ *(done)*: `./lab build smp` and
   `./lab smp` are wired into [build.sh](file:///home/jrl/src/turbodos-lab/build.sh)
   and [lab](file:///home/jrl/src/turbodos-lab/lab), outputting `images/smp.img`.
2. ~~**Break past the COM1–COM4 console limit**~~ *(done)*: Implemented
   [CONSMP.A](file:///home/jrl/src/turbodos-lab/smp/CONSMP.A) (lock-free 64-byte
   `IN`/`OUT` rings in `0xF000:7400–7AFF` for AP `1..7`) and
   [VSERSMP.A](file:///home/jrl/src/turbodos-lab/smp/VSERSMP.A) (above-1 MB
   unreal-mode legacy `virtio-serial-pci` multiport driver at `0x00150000+`,
   zero BSP conventional RAM lost). `OSSLAVES.GEN` now uses `CONSMP` and
   `./lab smp` exposes per-AP `virtserialport` sockets on TCP `:2352`–`:2358`
   (AP `1..7`). Fixed `CCOUT` (`DL=10`) in `CONSMP.A` to return `AL=0xFF`
   (previously returned `next_head`, which wrapped to `0` every 64 bytes and
   caused the caller to re-send the character) — verified clean output on
   `SMPLIST`, `DIR B:`, and `DIR K:` with zero duplicate characters.
4. ~~**Per-AP boot/health status in IPC**~~ *(done)*: Added the lock-free
   16-byte-per-AP status table at `IPCSEG:0x0240` (`state`, `node`, `com`,
   `ticks`, `ap_rx`, `ap_tx`, `bsp_tx`, `bsp_rx`) updated by
   [NITSMP.A](file:///home/jrl/src/turbodos-lab/smp/NITSMP.A),
   [CKTSMP.A](file:///home/jrl/src/turbodos-lab/smp/CKTSMP.A), and
   [CKTSMPM.A](file:///home/jrl/src/turbodos-lab/smp/CKTSMPM.A), plus the
   pure-TASM [SMPLIST.A](file:///home/jrl/src/turbodos-lab/smp/SMPLIST.A)
   (`SMPLIST.CMD`) utility that runs on both BSP and APs.

### Medium-Term (Performance & Robustness)

5. **IPI doorbells instead of 50 Hz polling**: Right now `CKTSMP` and `CKTSMPM`
   rely on `POLL` running off the 50 Hz tick, adding up to 20 ms latency per
   hop. Sending a Local APIC fixed IPI when transitioning a ring from empty to
   non-empty (with `WAKIRQ` implemented in `NITSMP.A`) would dramatically cut
   file-load and `DIR` latency across APs while keeping idle CPUs halted.
6. ~~**Enable `CR4.VME=1` (Virtual-8086 Mode Extensions)**~~ *(done)*: Enabled
   `CR4.VME=1` in [SMPMAIN.A](file:///home/jrl/src/turbodos-lab/smp/SMPMAIN.A)
   with a 32-byte zeroed Interrupt Redirection Bitmap (`TSS+0x68..0x87`, `IOPB`
   at `TSS+0x88`, terminator at `TSS+0x108`, GDT shifted to `ESI+0x2140`).
   Software `INT 0xE0` / `INT 0xDF` now execute directly inside V86 mode with
   zero `#GP` traps.
7. **Larger / configurable SPSC rings**: Increasing `NRINGS` (e.g., 16 or 32
   slots per direction) or moving IPC rings out of the 32 KB window into
   dedicated memory above 1 MB (still aliased cleanly into `0xF000:0000` per AP)
   would support more concurrent APs and higher throughput under parallel builds.
8. ~~**AP reset & hot-reload protocol**~~ *(done)*: Implemented
   [SMPRESET.A](file:///home/jrl/src/turbodos-lab/smp/SMPRESET.A)
   (`SMPRESET.CMD <1..7>`), pristine `OSSLAVES.SYS` stash at `0x001E8000`,
   `reset_slot` reuse in `MON32` (`0x8000:001C`), relocated `TRMP0` to
   `0x0009F000` (SIPI vector `0x9F`, safe above `OSMASTRS.SYS`), and wrapped
   the directed `INIT`–`SIPI`–`SIPI` sequence in `CLI`/`STI` so `IRQ0`/`VPOLL`
   cannot race with Local APIC ICR writes. Verified live over
   `virtio-serial-pci` + `CONSMP`: `SMPRESET 3` cleanly reboots AP 3 to a fresh
   `UP / 0203 / 0A}` banner with reset ticks (`16` → `14`) while AP 1–2 keep
   running uninterrupted (`15/16` → `56/56`).
9. **True RTC / time synchronization**: Wire `RTCMGR` into `OSSLAVES` and
   expose a shared wall-clock structure in the IPC header maintained by the BSP
   so every AP reports consistent timestamps on directory listings and file
   writes.
10. **Lock-free memory ordering hygiene**: On real SMP hardware (beyond QEMU
    TCG), add explicit `LOCK`/`MFENCE`-equivalent serializing barriers (or
    `XCHG` on x86) when publishing ring `head`/`tail` updates.

### Long-Term (Ambitious)

11. **Run the BSP inside V86 too (symmetric monitor)**: Moving `OSMASTRS.SYS`
    into its own 1 MB V86 slice (with only `MON32` and a thin `virtio-net`
    proxy in Ring 0) removes the 510 KB BSP RAM limit and isolates the monitor
    from master crashes.
12. ~~**Tighter per-AP I/O isolation**~~ *(done)*: Since APs now use
    [CONSMP.A](file:///home/jrl/src/turbodos-lab/smp/CONSMP.A), each AP's
    128-byte TSS IOPB (`TSS+0x88..0x107`) is filled with **`0xFF`** in
    [SMPMAIN.A](file:///home/jrl/src/turbodos-lab/smp/SMPMAIN.A), blocking all
    legacy ports `0x000–0x3FF`. Verified across all 8 CPUs (`BSP` + `AP 1..7`).
13. **Self-hosted SMP build inside TurboDOS 86 SMP**: Run `TASM.CMD`,
    `PACKAGE.CMD`, and `TLINK.CMD` directly on AP 1..3 in parallel against
    shared `tdfsd` drives to rebuild `smp.img` natively inside TurboDOS itself.
14. **Multi-master / distributed routing**: Bridge multiple SMP VMs together
    via `CKTVIO` + `tdfsd` (or a multi-circuit `NETFWD` mesh) so several SMP
    clusters appear as one larger TurboDOS network.
15. **Per-AP banked / EMS-like memory**: Since each AP already runs behind its
    own `CR3` page directory, `MON32` could expose a tiny page-remapping call
    (e.g., via a software `INT` or `OUT` port) giving individual APs switchable
    data banks backed by extended memory beyond 1 MB.

---

## 8. Implemented: BSP `virtio-blk` Driver (`DSKVIO.A`) for RomWBW HD Layouts

Implemented in [DSKVIO.A](file:///home/jrl/src/turbodos-lab/smp/DSKVIO.A) and
wired into [OSMASTRS.GEN](file:///home/jrl/src/turbodos-lab/smp/OSMASTRS.GEN) /
[OSMASTRS.PAR](file:///home/jrl/src/turbodos-lab/smp/OSMASTRS.PAR) (`K:`–`N:` =
local `DSKDRA` slices `0..3`) and
[OSSLAVES.PAR](file:///home/jrl/src/turbodos-lab/smp/OSSLAVES.PAR) (`K:`–`N:` =
remote `(0x0200)` via BSP `NETFWD`). Uses 36 KB at `0x77000–0x7FFFF` (32 KB
virtqueue supporting `QSIZE <= 1024` + 4 KB hdr/512 B bounce buffer/status),
lowering [MSTSMM.A](file:///home/jrl/src/turbodos-lab/smp/MSTSMM.A)'s top to
`0x7700` (~474 KB BSP RAM).

Since the **BSP master** (`OSMASTRS.SYS`) owns host hardware, adding a legacy
`virtio-blk-pci` disk driver (`DSKVIO.A`) on the BSP gives the whole SMP
cluster direct, local block storage compatible with existing RomWBW `hd1k` disk
images (such as `images/z80-base.img` and `images/sc126-base.img`):

- **Device & discovery**: Reuse [CKTVIO.A](file:///home/jrl/src/turbodos-lab/tdfsd/turbodos/CKTVIO.A)'s
  16-bit PCI BIOS discovery (`INT 0x1A`, `AX=0xB102`) for legacy
  `virtio-blk-pci` (`vendor 0x1AF4`, `device 0x1001`, `disable-modern=on`).
  All registers are 16-bit I/O ports, so `DSKVIO.A` assembles purely with
  `TASM.CMD`.
- **Sharing with APs**: Register `DSKDRA` on the BSP master and map local slices
  (e.g., `K:`–`O:`) in `OSMASTRS.PAR`. AP slaves reach those drives transparently
  over `CKTSMP` → `CKTSMPM` → `NETFWD` by pointing `DSKAST` at `(0x0200)`.
- **RomWBW `hd1k` slice geometry** (from `vendor/RomWBW-upstream/Tools/cpmtools/diskdefs`):
  - `seclen = 512`, `sectrk = 16`, `tracks = 1024`, `blocksize = 4096`,
    `maxdir = 1024`, `skew = 0`, `boottrk = 2`, `os = 2.2`.
  - Standard 1 MB prefix = `128` tracks (`2048` 512-byte sectors).
  - Slice *s* base LBA = `2048 + 16384 * s` (8 MB per slice, 16,384 sectors).
  - TurboDOS 128-byte logical record → `LBA = slice_base + track*16 + (sec >> 2)`,
    byte offset `(sec & 3) * 128`.
- **Memory budget below 640 KB**:
  - Today, `CKTVIO` uses `0x88000–0x9E7FF` (90 KB), leaving only 6 KB
    (`0x9E800–0x9FFFF`).
  - Carve out 16 KB below the IPC region (`0x7C000–0x7FFFF`) by lowering
    `MSTSMM`'s top from `0x8000` to `0x7C00` (~494 KB BSP RAM), enough for a
    4 KB-aligned legacy virtqueue (up to 256 entries) plus the 16-byte
    `virtio_blk_outhdr`, 512-byte sector buffer, and 1-byte status byte.
- **QEMU invocation**:
  ```bash
  -drive file=state/smp-hd.img,format=raw,if=none,id=hd0 \
  -device virtio-blk-pci,drive=hd0,disable-modern=on
  ```
- **Standalone mode (`./lab smp-sa`)**:
  - [OSMASTSA.PAR](file:///home/jrl/src/turbodos-lab/smp/OSMASTSA.PAR) &
    [OSSLAVSA.PAR](file:///home/jrl/src/turbodos-lab/smp/OSSLAVSA.PAR) build
    `images/smp-sa.img` alongside `images/smp-hd.img` (seeded from
    `images/z80-base.img` with all 8086 `.CMD` tools including `SMPLIST.CMD`
    and `SMPRESET.CMD`).
  - **`A:`–`D:`** = local `virtio-blk` RomWBW `hd1k` slices `0..3` (boots and
    runs all 8 CPUs with `DEFDID = 0x0200` even without `tdfsd`).
  - **`E:`–`J:`** = `tdfsd` Linux `drives/A`–`F` over `virtio-net` (`CKTVIO`)
    for effortless file transfer into/out of the local disk from any CPU.
  - Verified live: BSP ran `SMPLIST` from local `A:`, AP 1 ran `DIR F:` (Linux
    `drives/B` over `virtio-net`), and AP 2 ran `DIR A:SMP*.CMD` (local
    `virtio-blk`).
- **Bonus**: Because the slice format is identical to RomWBW `wbw_hd1k_0..3`,
  files and `.SYS`/`.COM` builds can be shared directly between Z80/Z180
  RomWBW machines and TurboDOS 86 SMP.
