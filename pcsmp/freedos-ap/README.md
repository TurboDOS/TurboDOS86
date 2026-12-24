# FreeDOS-on-AP for TurboDOS 86 PC SMP

Run a **real FreeDOS 1.4 kernel** (`KERNEL.SYS`, `FreeCom`, `EDIT.EXE`, Turbo Pascal 7.0, Borland C++ 2.0, etc.) natively inside Hardware Virtual 8086 mode (`VM=1`) on one or more Application Processors (APs) of a TurboDOS 86 PC SMP system — **concurrently** alongside standard TurboDOS 1.43 APs.

Zero changes are required to `tdfsd`, `OSMAST*`, or `MON32`.

For users: [Chapter 6 of the TurboDOS/PC Guide](../../docs/manuals/turbodos-pc-guide/PCG6-freedos-on-an-ap.md) explains installation, drives, restarts and limits.

## How It Works

```text
  BSP (CPU 0, 16-bit TurboDOS master)
    NETSVC / virtio-net -> tdfsd (serves E:FREEDOS.IMG and live drives)
    CKTSMPM loads OSSLAVED.SYS via existing SSTCSB patch point (suffix 'D')
    CONVC / VSERSMP bridges CONSMP rings <-> screen / serial / Telnet / SSH
                 │                        │
                 │ CKTSMP ring            │ CONSMP ring (raw ANSI/escape stream)
                 ▼                        ▼
  AP k (MON32 V86 mode, private 1 MB slice 0x00000..0xEFFFF)
    1. OSSLAVED.SYS (from freedos_bios.asm, relocated to E800:0000)
       • SLVHDR v3 header (checked by DLCSMP)
       • bootrom.a C-15 (shared RO F6) + C-33 random-record INT 13h loader
       • Full 640 KB conventional RAM (00000..9FFFF)
       • INT 08h timer (50 Hz -> ~18.2 Hz BDA tick, heartbeat, 10 Hz B800 diff)
       • INT 10h video (with ANSI/CSI/APC/DCS/OSC pass-through, no line-wrap)
       • INT 16h keyboard (CONSMP IN + ANSI CSI/SS3 escape decoder)
    2. FreeDOS 1.4 boots from E:FREEDOS.IMG (A:)
    3. CKTRDR.COM (from cktrdr.asm + cktlink.inc) mounts live drives:
       • Replaces virtual boot drive A: underneath FreeDOS with live A:
       • Mounts live tdfsd drives (e.g. E:) with full read/write/cross-OS sharing
       • Hooks INT 28h and INT 2Fh AX=1680h to HLT when idle
```

## Files

| File | Purpose |
| --- | --- |
| `freedos_bios.asm` | FreeDOS-on-AP mini-BIOS & `CKTSMP` boot loader (`bootrom.a` port). Assembles to `OSSLAVED.SYS` (5,376 B, 42 records, zero `IN`/`OUT`). |
| `cktlink.inc` | Minimal `CKTSMP` shared-memory SPSC ring transport replacing `tpcnet`'s packet-driver `link.inc`. |
| `cktrdr.asm` | `TPCRDR` adapted for AP V86 mode (`CKTSMP` transport, `MAXRD=8`, no `T0 PID=0xFF` on init, allows replacing `A:`, `INT 28h` / `INT 2Fh AX=1680h` idle hooks). Assembles to `CKTRDR.COM` (~9.7 KB, ~8 KB resident). |
| `termgfx.h`, `termgfx.c` | Zero-dependency C terminal capability probe (`Kitty APC` + `XTVERSION` + `DA1` sentinel) and encoders (Unicode half-block 24-bit color, DEC Sixel, Kitty Graphics APC). |
| `test_termgfx.c` | Host unit tests for `termgfx`. |
| `Makefile` | Builds `OSSLAVED.SYS` and `test_termgfx`; `make test` runs `test_termgfx`. |
| `CHEATSHEET.md` | Quick-reference commands for building, configuring, and running. |

## Building

```sh
cd pcsmp/freedos-ap
make NASM=/path/to/nasm clean all test
```

To build `CKTRDR.COM` (requires a checkout of `TurboDOS/tpcnet` for `linkdef.inc`):

```sh
nasm -f bin -i /path/to/tpcnet/src/ -i . -o CKTRDR.COM cktrdr.asm
```

## Setup

1. Put `OSSLAVED.SYS` on `A:` of the master (same directory as `OSSLAVES.SYS`).
2. Patch the desired AP's byte in `SSTCSB` (11 bytes, one per AP, default `'S'`) in the master's `.PAR`/`.SYS` from `'S'` to `'D'`.
3. Put a bootable `FREEDOS.IMG` (or `PCIMAGE.DSK`) in user 0 of any drive `A:`–`P:` (e.g., `E:FREEDOS.IMG` on `tdfsd`).
   - Replace `fd14.img`'s stock `AUTOEXEC.BAT` (which runs `NE2000Q.COM` and touches blocked `IN`/`OUT` ports) with a clean `AUTOEXEC.BAT`.
   - Copy `CKTRDR.COM` onto `FREEDOS.IMG` (and optionally `A:`).
4. Boot the system. AP `k` prints `OSSLAVED FreeDOS-on-AP mini-BIOS (AP k)`, boots `FREEDOS.IMG`, and lands at `A:\>`.
5. Run `CKTRDR E:=0101:A` to mount `tdfsd` drive `A` (`E:` on a FAT-booted master) with real directories and dates. `A:=A` replaces virtual `A:` with live `A:`, which then needs FreeDOS's `COMMAND.COM` in its root. See the limits below first.

## Verified Results (Isolated QEMU `-m 64 -smp 3` + Isolated `tdfsd`)

- Concurrent boot: **AP 1** running TurboDOS 1.43 and **AP 2** running FreeDOS 1.4 (`KERNEL.SYS` 2043 + `FreeCom 0.86`), both `UP` in `PCSLIST`.
- Boot from `tdfsd` (`E:FREEDOS.IMG`): automatic `A:`–`P:` scan, `C-15` (`F6` shared RO) + `C-33` random reads.
- `CKTRDR A:=A E:=E`: replaced virtual `A:` with live FAT16 `TURBODOS` (40 files, 64.9 MB free) and mounted live `tdfsd` `E:`.
- File I/O & cross-OS sharing: `ECHO > E:\FDTEST.TXT`, `COPY`, `REN`, `DEL`, `FC.EXE`, visible immediately on Linux host and AP 1 TurboDOS (`TYPE E:FDTEST.TXT`).
- Memory: `640K` conventional, `509K` free before `CKTRDR`, `501K` free (`500K` / `512,416 B` largest program) after `CKTRDR`.
- Full-screen TUI: FreeDOS `EDIT.EXE` 0.9a (DFlat+) loaded straight off `tdfsd` `E:` and rendered ANSI colors + menus + `HELLO FROM TDFSD`. A later test found cells at wrong positions, see "Open bugs".
- Graphics pass-through: `GFXDEMO.COM` (not in the repository) verified 24-bit ANSI true-color half-blocks (no mid-escape line wrap) and direct `B800:0000` shadow-diff color box.
- Compilers on `tdfsd` `E:\`:
  - **Turbo Pascal 7.0** (`TPC.EXE HELLOP.PAS` → `HELLOP.EXE`): compiled 7 lines (2,480 B code, 674 B data) and printed `Hello from Turbo Pascal 7.0 on FreeDOS AP 2! sum(1..10) = 55`.
  - **Borland C++ 2.0** (`BCC.EXE HELLO.C` + `TLINK 4.0` → `HELLO.EXE`): compiled and linked with `278,352 B` available memory and printed `Hello from Borland C++ 2.0 on FreeDOS AP 2! sum(1..10) = 55`.
- `make test` (`test_termgfx`): `ALL termgfx tests passed!`

## Known Limits & Quirks

- **No `IN`/`OUT` ports on APs:** `MON32` blocks all I/O ports via TSS IOPB. Programs that touch hardware directly (like `NE2000Q.COM`) fault, and the AP is reset. `MON32` treats every other V86 exception except `#MF` in the same way, so a divide error or an `INT3` also resets the AP instead of reaching the DOS handler.
- **Linux subdirectories on `tdfsd`:** address `tdfsd` itself (`E:=0101:A`) and `CKTRDR` uses real Linux directories, with dates. Through the master (`E:=E`) the `FATDIR` probe is answered for the master, not for `tdfsd`, so `CKTRDR` falls back to TurboDOS-style `f2`+`t1` marker files. Don't mount one drive both ways: `tdfsd` keeps one current directory per node and drive, so a directory used under one letter shows up as the root of the other. With `E:=E`, keep compiler files/headers/libs flat (e.g., `TURBOC.CFG` = `-IE:\ -LE:\`, `TPC.CFG` = `/UE:\`).
- **CP437 vs UTF-8:** `OSSLAVED.SYS` emits raw CP437 bytes (native on CP437 terminals; UTF-8 terminals show latin1 glyphs unless translated).
- **Borland C++ 2.0 real-mode binaries:** `BCC.ZIP` only contains protected-mode `BCCX.EXE`; real-mode `BCC.EXE` + `TLINK.EXE` live in `CMDLINE.CA1` + `CMDLINE.CA2` (strip the 4-byte Borland header from each part before concatenating into a ZIP).
- **`termgfx` is not used by FreeDOS yet:** it is a C module with host tests only.
- **`FDCONFIG.SYS` idle tip:** Add `IDLEHALT=1` in addition to `CKTRDR`'s `INT 28h` / `INT 2Fh AX=1680h` hooks for lowest CPU usage.
- **No `T0 PID=0xFF` at `CKTRDR` startup:** Deliberately skipped so `CKTRDR` does not drop `OSSLAVED.SYS`'s open `FREEDOS.IMG` handle before `A:` is swapped.

## Open Bugs (found in review, 2026-12-24)

Seen in QEMU on a FAT-booted master with serial consoles.

- **Wrong cursor positions:** `con_putc` destroys `AX`, so `con_put_dec_al` sends every row or column from 10 up with 0 as its last digit. Full-screen programs look garbled. Saving `AX` in `con_putc` fixed `EDIT` in a test build. The same bug makes `INT 10h` `AH=09h` print wrong characters after the first.
- **`INT 10h` `AH=09h`/`0Ah` write the wrong count:** `get_page0_offset` destroys `CX`, so the count becomes the cursor column. Saving `CX` there fixed it in a test build.
- **An AP may not load after a reset:** `CKTRDR` changes the node's current directory in `FATMGR` or `tdfsd`, and a reset does not clear it. `OSSLAVED.SYS` or `FREEDOS.IMG` is then searched in that directory. TurboDOS APs have the same problem after `CD`.
- **`X:=Y:` is refused:** `cktrdr.asm` is a copy of an older `tpcrdr.asm`, without the fix of tpcnet PR 8.
- **No clock:** `INT 1Ah` `AH=02h`/`04h` fail, so DOS starts on 1980-01-01.
