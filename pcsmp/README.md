# TurboDOS 86 PC SMP (PXE UNDI + Virtual Consoles)

Runs TurboDOS 86 1.43 across all cores of a real x86 PC booted over PXE (`bootsmp.0`):

- **BSP (CPU 0)** runs `OSMASTRS.SYS` (TurboDOS master, `~396 KB` RAM):
  - **Circuit 01 (`CKTDRA`)**: `CKTUND` — PXE UNDI link to `tdfsd` (drives `A:`–`J:`).
  - **Circuit 02 (`CKTDRB`)**: `CKTSMPM` — shared-memory SPSC rings to AP `1..11`.
  - **Local disk (`DSKDRA`)**: `DSKBIO` — BIOS `INT 13h` EDD driver for CP/M partitions (`0x2E`, `0xD8`, `0x52`, `0xDB`), exposing 8 MB slices as `K:`–`N:`, plus FAT12/FAT16 partitions (`0x01`, `0x04`, `0x06`, `0x0E`) as `O:`–`P:` via `FATMGR`.
  - **Virtual consoles (`CONDRA`)**: `CONVC` — VGA text mode + ANSI emulation with 12 consoles switched by `Alt-F1`..`Alt-F11` (AP `1..11`) and `Alt-F12` (BSP master), plus a row-25 status bar (`*` marks consoles with new output).
  - **Server processes**: `NMBSVC = 11` (one per AP slave).
- **APs (CPU `1..N`, capped at 11)** run `OSSLAVEP.SYS` → `OSSLAVES.SYS` in **Virtual 8086 mode (`VM=1`, `IOPL=3`, `CR4.VME=1`)** with per-CPU paging (`CR3`), blocked TSS IOPB (`0xFF`), `CONSMP` IPC console rings, and **`~958 KB` private RAM** each.

Everything TurboDOS-side builds purely with TurboDOS 86's `TASM.CMD`, `PACKAGE.CMD`, and `TLINK.CMD` under `emu2`. NASM is used only for the PXE loader (`bootsmp.0`) and to emit `BYTE` tables from `blobs.asm` for `SMPMAIN.A`.

## Quick Start

```bash
./lab build pcsmp
```

Outputs:
- `drives/A/OSSLAVEP.SYS` — concatenated boot image fetched by `bootsmp.0` from `tdfsd`:
  - `+0x0000`: `SMPMAIN.SYS` (≤ 8 KB, relocates itself to `6000:0000`)
  - `+0x2000`: `OSSLAVES.SYS` (≤ 24 KB, copied to `0x001E8000` and each AP slice `+0x0500`)
  - `+0x8000`: `OSMASTRS.SYS` (≤ 60 KB, moved to `0050:0000` for the BSP)
- `images/bootsmp.0` — PXE NBP (`tdfsd/boot/bootser.asm -DUNDI -DSUFX="'P'"`)
- `work/OSSLAVEF.SYS` & `work/TDOSBOOT.BIN` — standalone FAT16 SMP image (`OSMASTFT.SYS` + `OSSLAVES.SYS` + `SMPMAIN.SYS`) and SYSLINUX real-mode bzImage loader
- `drives/A/PCSLIST.CMD`, `PCSRESET.CMD`, `TDFDISK.CMD`, `CD.CMD`, `TPC3.CMD`

On a real PC (needs ≥ 16 MB RAM for 11 APs), press **F8** at `pxe01`'s PXE prompt and choose **"TurboDOS 86 SMP: master + one slave per CPU (Alt-F1..F11, Alt-F12)"**.

## Standalone FAT16 & Dual-Boot (SYSLINUX + FreeDOS)

TurboDOS 86 SMP can also boot directly from a local **FAT16** partition with no PXE server or `tdfsd` required, optionally sharing the same FAT16 partition with **FreeDOS** behind a **SYSLINUX** boot menu:

```bash
bash pcsmp/build.sh
bash pcsmp/mkfatimg.sh [output.img] [size_mb]
```

Host requirements: `syslinux`, `syslinux-common`, `mtools`, `dosfstools`, `sfdisk`.

### How it boots

1. **SYSLINUX** boots from the active FAT16 LBA (`0x0E`) partition and presents `SYSLINUX.CFG` (`menu.c32`):
   - **1. TurboDOS 86 SMP (Standalone FAT16)**: loads `TDOSBOOT.BIN` (Linux `bzImage` protocol 2.02 stub) with `INITRD OSSLAVEF.SYS`.
   - **2. FreeDOS 1.4**: chainloads `KERNEL.SYS` directly via `chain.c32 freedos=/KERNEL.SYS`.
2. **`TDOSBOOT.BIN`** (`pcsmp/tdosboot.asm`) relocates itself from `1000:0000` (SYSLINUX 6 setup load address) to `5000:0000`, enables Fast A20 and unreal mode, copies `OSSLAVEF.SYS` from `ramdisk_image` (`[0x0218]`, `ramdisk_size` `[0x021C]`) down to `0050:0000`, and jumps to `0050:0000`.
3. **`SMPMAIN.SYS`** brings up all AP cores (`1..N`) with `OSSLAVES.SYS` and starts **`OSMASTFT.SYS`** (`OSMASTFT.GEN` / `OSMASTFT.PAR`) on the BSP:
   - `NMBCKT = 2`, `CKTAST = (0x0100),(CKTDRA)` (`CKTVIO` virtio-net -> `tdfsd`) and `(0x0200),(CKTDRB)` (`CKTSMPM` -> AP slaves), `DEFDID = (0x0200)` (no boot stall when standalone without virtio-net or `tdfsd`).
   - **Local drives first**: `A:`–`D:` map to BIOS disk FAT12/FAT16 partitions `0..3` (`0x10..0x13,(DSKDRA)`), so the shared FAT16 boot partition is `A:` on both the BSP and every AP slave. `E:`–`J:` map to `tdfsd` drives `A:`–`F:` (`0x80..0x85,(0x0101)`), `K:`–`N:` map to optional local RomWBW hd1k CP/M slices `0..3`, and `O:`–`P:` map to `tdfsd` drives `G:`–`H:`.
   - Under FreeDOS (Entry 2), `C:` is the local FAT16 partition; running `TDFSD` loads `NE2000Q` + `TPCRDR` to mount `tdfsd` drives when an NE2000 NIC is attached.

### Testing in QEMU

```bash
qemu-system-i386 -m 64 -smp 4 -drive file=work/pcsmp-fat.img,format=raw,if=ide -net none
```

## AP Discovery & Timer Calibration

1. `SMPMAIN.A` (`blobs.asm`) scans the **ACPI MADT** (falling back to the Intel MP table) for enabled Local APICs other than the BSP (`0xFEE00020`), up to **11 APs**.
2. It calibrates the Local APIC timer against the BIOS 18.2 Hz tick (`0040:006C`) and stores the 50 Hz initial count at `0x7000C` (read by APs via the `0xF000C` IPC alias after paging is enabled).
3. It copies the 16-bit trampoline to `0x6F000` (SIPI vector `0x6F`) and the 32-bit V86 monitor (`MON32`) to `0x100000`, sends directed `INIT`–`SIPI`–`SIPI` to each discovered AP, waits for `ap_count`, and starts `OSMASTRS.SYS` on the BSP.
4. `NITSMU.A` keeps the BIOS 18.2 Hz IRQ0 running (chaining to `OLD8`) because the PXE UNDI stack times its own operations via `0040:006C`.

## Memory Map

| Physical Range | Purpose |
|---|---|
| `0x00500` – `0x637FF` | BSP TurboDOS (`MSTSMU.A`, `~396 KB`) |
| `0x63800` – `0x6EBFF` | `CONVC` off-screen console buffers (12 × 3,840 B) |
| `0x6F000` – `0x6FFFF` | AP real-mode trampoline (SIPI vector `0x6F`) |
| `0x70000` – `0x7FFFF` | Shared IPC block (`0x7000` on BSP, aliased to `0xF000` on each AP) |
| `0x80000` – `INT 12h` | Free / PXE UNDI stack |
| `0x100000` | `MON32` (32-bit V86 monitor) |
| `0x110000 + k*0x4000` | Per-AP page directory/tables, IDT, TSS |
| `0x1E8000` | Pristine `OSSLAVES.SYS` copy (used by `PCSRESET`) |
| `0x200000 + (k-1)*1MB` | AP `k` private 1 MB RAM (`k = 1..11`) |

### Shared IPC Layout (`0x7000:xxxx` / `0xF000:xxxx`)

- `0x0000`–`0x001F`: header (`"TDOS"`, version `3`, `ap_count` `+6`, `ap_max` `+8`, LAPIC 50 Hz count `+0x0C`, spinlock `+0x10`, `reset_slot` `+0x1C`)
- `0x0020 + k*64`: `MON32` per-AP slot counters
- `0x0340 + (k-1)*16`: `CKTSMP`/`CKTSMPM` status table (`state`, `node`, `com`, `ticks`, `ap_rx`, `ap_tx`, `bsp_tx`, `bsp_rx`)
- `0x0400 + (k-1)*0x1000`: SPSC packet rings (`RX` at `+0x000`, `TX` at `+0x800`)
- `0xC000 + (k-1)*0x0400`: `CONSMP`/`CONVC` console rings (256-byte `IN` at `+0x000`, 256-byte `OUT` at `+0x200`)

## Utilities

- **`PCSLIST.CMD`** (runs on BSP or any AP): displays the live AP status table (`STATE`, `NODE`, `TICKS`, `AP_RX`, `AP_TX`, `BSP_TX`, `BSP_RX`).
- **`PCSRESET.CMD <1..11>`** (runs on BSP): hot-resets a single hung AP (`INIT`–`SIPI`–`SIPI`, clears its IPC/console rings, restores pristine `OSSLAVES.SYS`).
- **`TDFDISK.CMD`** (runs on BSP `Alt-F12` only): interactive MBR partitioning utility for BIOS drives `0x80`–`0x83`.
  - Directly manages CP/M partitions (`0x2E` RomWBW hd1k, `0xD8` CP/M-86, `0x52` CP/M-80, `0xDB` CP/M / CCP/M-86) in 2048-sector-aligned whole 8 MB slices (up to 16 slices per partition).
  - Also allows creating (`5) Hex`), retyping (`T`), and deleting (`D`) non-CP/M partitions with explicit warnings; `C)lear` (directory wipe with `0xE5`) is restricted to CP/M partitions. Refuses GPT (`0xEE`) disks.
- **`CD.CMD`, `MKDIR.CMD`, `RMDIR.CMD`** (run on BSP or any AP): change/display, create, or remove subdirectories on local FAT12/FAT16 drives (`A:`–`D:` / `O:`–`P:`) and `tdfsd` drives (`E:`–`J:` / `A:`–`J:`).
  - Uses TurboDOS T-function 41 module `"FATDIR  "` so each AP console and the BSP have independent current directories per drive.
  - Note: TurboDOS `CMDINT` treats `\` as a multi-command separator on command lines, so use `/` for multi-component paths (e.g. `CD E:/JRL/SUB`, `MKDIR E:/JRL/SUB`, `RMDIR E:/JRL/SUB`, `CD ..`, `CD /`).
- **`TPC3.CMD [cmd [args]]`** (runs on BSP, any AP, or stock TurboDOS 86 1.43): clean-room MS-DOS 3.30 (`INT 21h`) emulator, `.COM`/`MZ` `.EXE` loader, and `COMMAND.COM`-like interactive shell (see [TPC3.md](TPC3.md) for architecture, commands, and gotchas).
  - Run a single DOS command/program and return to TurboDOS: `TPC3 PROG [args]`
  - Or launch without arguments for a `COMMAND.COM`-style `A:\>` prompt (`DIR [/W][/P]`, `TYPE`, `COPY`, `DEL`/`ERASE`, `REN`/`RENAME`, `CD`/`CHDIR`, `MD`/`MKDIR`, `RD`/`RMDIR`, `CLS`, `VER`, `VOL`, `DATE`, `TIME`, `MEM`, `ECHO`, `REM`, `PAUSE`, `SET`, `PATH`, `PROMPT`, `EXIT`, `HELP`/`?`, `<drv>:`, `<`/`>`/`>>` redirection, `.BAT` batch files with `@`/`%0`-`%9`/`GOTO`/`IF`, and `INT 21h AH=4Bh` EXEC).
  - Allocates a transient DOS arena with real MCBs (`48h`/`49h`/`4Ah`), uses `FATDIR` (`T-41`) and `TPCSUP` (`T-44`/`T-48`) when available, and gracefully degrades with a startup warning on stock TurboDOS 86 1.43 systems without `TPCSUP`/`FATMGR`.

## FAT12/FAT16 Filesystem Support (`FATMGR.A` + `TPCSUP.A`)

`FATMGR.A` hooks `FILMGR.A` and `TPCSUP.A` (`T-44..T-49`) on the BSP master so both local AP slaves and remote `TPCRDR` DOS clients can access FAT12/FAT16 MBR partitions (`O:` and `P:`):
- **User 0**: all FAT files belong to user `0` (searches with `?` match regardless of user; open/make/delete/rename require user `0`).
- **Attributes**: FAT Read-Only (`0x01`) ↔ `F1'`, Hidden|System (`0x06`) ↔ `F2'`, Archive (`0x20`) ↔ `F3'`.
- **128-byte CP/M records & byte-exact `TPCSUP`**: mapped directly to exact FAT byte sizes (`0x1A` `^Z` padded on partial final record reads; `T-44..T-49` `TOFFCN`/`TMFFCN`/`SFLFCN`/`RFLFCN` expose exact 32-bit byte lengths). Open-file handles store `0xFA71, WDIRCL, WDIRIX` in `FCB+16..21` so `FINDOF`/`REOPENF` stay consistent across `NMBSVC=11` server processes.
- **Native DOS/directory operations (`T-41` `"FATDIR  "`)**:
  - `BL=0`: `CHDIR` (per-node/console working directory cluster)
  - `BL=1`: `GETCWD` (ASCIIZ path)
  - `BL=2`: probe FAT drive (`AL=0` if FAT12/FAT16)
  - `BL=3`: `MKDIR` (`DOMKD`)
  - `BL=4`: `RMDIR` (`DORMD`)
  - `BL=5`: `FINDFIRST`/`FINDNEXT` (`DOFIND`, stateless via `dir_cl` in `M_REC+22..23`)
  - `BL=6`: `GETATTR`/`SETATTR` (`DOATTR`, raw FAT attributes + DOS time/date/size)
  - `BL=7`: cross-directory `RENAME` (`DOMVRN`)

## CP/M-386 (`.386`) Ring-3 Execution (`MON32` + `CPM386.CMD`)

Each PC SMP Application Processor (`Alt-F1..Alt-F11`) runs under `MON32`
(`pcsmp/mon32.asm`), which maps a private 2 MB Ring-3 TPA per AP at linear
`0x00400000..0x005FFFFF` (physical `0x01000000 + (k-1) * 0x00200000`),
backed by DPL=3 code/data GDT selectors `0x1B`/`0x23` and an `INT 0x30`
gate (`IRBM[0x30] = 1`, `IDT[0x30]` DPL=3).

`CPM386.CMD` (`pcsmp/CPM386.A`) loads standard [CP/M-386](https://github.com/johnsonjh/cpm386)
`.386` executables (`M386` v1 32-byte header), initializes the 256-byte
basepage (`0x5C`/`0x6C` FCBs and `0x80` command tail), runs the program in
hardware Ring 3 (`IOPL=0`, I/O ports blocked), and thunks `INT 0x30` BDOS
calls (`C-0..C-40`, `C-105`, `C-108`, `C-163`, `C-221`, `C-228`) to
TurboDOS 86 (`INT 0xE0`/`INT 0xDF`) across local FAT16, CP/M, and `tdfsd`
network drives. CPU exceptions (`#DE`, `#UD`, `#GP`, `#PF`, etc.) are caught
by `MON32`, reported by `CPM386.CMD`, and unwound cleanly back to the AP's
TurboDOS prompt without affecting the BSP or other APs.

```
0A}CPM386 HELLO
0A}CPM386 VER
0A}CPM386 LS A:*.386
0A}CPM386 HD HELLO.386
```
