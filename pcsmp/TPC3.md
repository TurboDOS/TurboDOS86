# `TPC3.CMD` — MS-DOS 3.30 Emulator & Program Loader for TurboDOS 86

`TPC3.CMD` is a clean-room MS-DOS 3.30 (`INT 21h AH=30h` → `3.30`) emulator and `.COM` / `MZ` `.EXE` program loader for TurboDOS 86 (`pcsmp`), replacing the legacy PC-DOS 1.10-only `TPC2.CMD`.

It consists of two TurboDOS `TASM.CMD` modules linked via `TLINK.CMD`:
- [`TPC3.A`](TPC3.A) — transient arena & MCB manager, `.COM`/`MZ` `.EXE` loader, interrupt vector hooking, and `INT 20h`/`21h`/`2Fh` dispatch
- [`TPC3FS.A`](TPC3FS.A) — DOS 2.x/3.x handle table, path/directory/file/find/rename/attribute layer backed by `FATDIR` (`T-41`) and `TPCSUP` (`T-44`/`T-48`)

---

## Command Summary

```text
TPC3 <prog> [args]      Load and run a DOS .COM or .EXE program, then exit to TurboDOS
TPC3                    Start interactive DOS shell (']' prompt; type EXIT to quit)
```

- Searches `<prog>`, `<prog>.COM`, then `<prog>.EXE` in the current drive/directory.
- Forward slashes (`/`) in paths are normalized to backslashes (`\`) so paths can be passed safely from the TurboDOS `0A}` prompt (where `\` is a command separator).
- Runs on both the BSP master (`Alt-F12`) and any AP V86 slave (`Alt-F1`..`Alt-F11`).

---

## Architecture

### 1. Memory & MCB Arena
1. On startup, `TPC3.CMD` calls TurboDOS `C-53` (`MC_MAX`) to allocate the largest contiguous transient memory block (up to `0xA000` paragraphs / 640 KB; minimum `0x0800` paragraphs / 32 KB), and frees it on exit via `C-57` (`MC_FREE`).
2. Before launching a program, `RUNCMD` builds standard DOS Memory Control Blocks (`'M'` / `'Z'`) inside the arena:
   - `ARENA+0`: `'M'` MCB owning `ENVSEG` (16 paragraphs / 256 bytes, initialized with `PATH=A:\;O:\` and `COMSPEC=A:\TPC3.CMD`).
   - `ARENA+17`: `'Z'` MCB owning `PSPSEG` (`ARENAL - 18` paragraphs).
3. `INT 21h AH=48h` (allocate), `49h` (free), and `4Ah` (resize) walk, split, and coalesce these MCBs directly.
4. `PSPSEG` is initialized with `INT 20h` (`+00h`), memory-top segment (`+02h`), CP/M `CALL FAR` stub (`+05h`), `ENVSEG` (`+2Ch`), `INT 21h; RETF` (`+50h`), command tail (`+80h`), and default DTA (`PSPSEG:0080`).

### 2. `.COM` and `MZ` `.EXE` Loader
- **`.COM`**: Rewinds the file and loads it at `PSPSEG:0100`, pushes `0x0000` onto the stack (`PSP:0000` → `INT 20h`), and launches with `CS=DS=ES=SS=PSPSEG`, `SP=0xFFFE`, `IP=0x0100`.
- **`.EXE` (`MZ`)**: Reads the 28-byte header (`EXEHDR`), loads `(e_cp * 32) - e_cparhdr` paragraphs at `LOAD_SEG = PSPSEG + 16`, seeks to `e_lfarlc`, applies all `e_crlc` far-segment relocations (`[LOAD_SEG+seg:off] += LOAD_SEG`), and launches with `SS:SP = (LOAD_SEG + e_ss):e_sp`, `CS:IP = (LOAD_SEG + e_cs):e_ip`, `DS=ES=PSPSEG`.

### 3. Interrupt Hooking
- Saves and restores **only** DOS vectors `INT 20h..27h` and `INT 2Fh`.
- Installs a TurboDOS `T-8` Ctrl-C abort trap (`TDCBRK`: `INT 23h; RETF`) and clears it on exit with `T-0`.
- Console/keyboard (`01h..0Ch`), drive/date/time (`0Dh..0Eh`, `19h`, `2Ah..2Dh`), and legacy FCB (`0Fh..17h`, `21h..24h`) calls are routed to TurboDOS `INT E0h` / `INT DFh`.

### 4. File System & Handle Layer (`TPC3FS.A`)
- **Handle table (`MAXH = 20`)**: handles `0..2` (`CON`), `3` (`AUX`), and `4` (`PRN`) are pre-opened (`0x80..0x82`); handles `5..19` map into a 16-slot open-file table (`MAXSLOT = 16`, with slot `15` reserved for the program loader) with reference counting for `DUP` (`45h`) and `DUP2` (`46h`).
- **FAT12/FAT16 vs. CP/M drives**:
  - `PRBFAT` probes each drive once via `T-41` (`"FATDIR  "`, `BL=2`).
  - On FAT12/FAT16 drives (`O:`–`P:`), directory paths are resolved by saving/restoring `CWD` around `T-41` `CHDIR` (`BL=0`/`BL=1`), byte-exact file lengths are read via `TPCSUP` `T-44` (`BL=0xFF`) and persisted via `T-48` (`SFLFCN`), and `MKDIR`/`RMDIR`/`FINDFIRST`/`FINDNEXT`/`CHMOD`/`RENAME` map directly to `T-41` (`BL=3..7`).
  - On CP/M and `tdfsd` network drives (`A:`–`N:`), file sizes fall back to `C-35` (128-byte records) and I/O uses `C-33`/`C-34`.

### 5. Supported `INT 21h` Functions

| Group | Functions |
|---|---|
| Process / Exit | `00h`, `31h` (TSR exits cleanly), `4Ch`, `4Dh` (exit code) |
| Console / Char I/O | `01h`, `02h`, `06h`, `07h`, `08h`, `09h`, `0Ah`, `0Bh`, `0Ch` |
| System / Vectors / PSP | `25h`, `30h` (`3.30`), `33h`, `35h`, `50h`, `51h`, `54h`, `62h` |
| Date / Time / Disk | `0Dh`, `0Eh`, `19h`, `2Ah`–`2Dh`, `36h` |
| Memory (MCB) | `48h`, `49h`, `4Ah` |
| DTA / Find / FCB | `1Ah`, `29h`, `2Fh`, `4Eh`, `4Fh`, and legacy `0Fh`–`17h`, `21h`–`24h` |
| Directories & Paths | `39h` (`MKDIR`), `3Ah` (`RMDIR`), `3Bh` (`CHDIR`), `47h` (`GETCWD`), `60h` (`TRUENAME`) |
| Handle File I/O | `3Ch`–`46h` (`CREAT`, `OPEN`, `CLOSE`, `READ`, `WRITE`, `UNLINK`, `LSEEK`, `CHMOD`, `IOCTL`, `DUP`, `DUP2`), `56h` (`RENAME`), `57h` (`FDATE`), `5Ah` (`CREATEMP`), `5Bh` (`CREATNEW`), `6Ch` (`EXTOPEN`) |

---

## Gotchas & Implementation Notes

1. **Do not hook BIOS `INT 10h`, `INT 16h`, or `INT 1Ah` (or save/restore all 256 IVT entries).**
   TurboDOS BSP drivers (`DSKBIO`, `CONVC`, PXE UNDI `NITSMU`) depend on the real BIOS interrupt vectors. Hooking them or restoring unrelated vectors hangs the BSP. Only DOS vectors `20h..27h, 2Fh` and `T-8`/`T-0` may be touched.

2. **TurboDOS `C-53` (`MC_MAX`) already allocates the memory block.**
   `C-53` returns the largest free block *and allocates it* up to `TDMCB+2`. Calling `C-55` (`MC_ALLOC`) afterward fails with insufficient memory.

3. **`.COM` programs own the entire `'Z'` MCB.**
   A `.COM` program starts with all remaining arena memory in its `PSPSEG` block (`ARENAL - 18` paragraphs). Any `.COM` program calling `INT 21h AH=48h` must first shrink its own block with `AH=4Ah` (`ES=PSPSEG`).

4. **TurboDOS `CMDINT` treats `\` as a command separator.**
   On the `0A}` prompt, `TPC3 O:\DIR\PROG` splits at `\`. Use forward slashes (`TPC3 O:/DIR/PROG`) from TurboDOS, or run inside `TPC3`'s `]` prompt where `\` is passed verbatim.

5. **`T-41` (`FATDIR`) returns `0xFF` on non-FAT drives.**
   On `tdfsd` network drives (`A:`–`J:`) and CP/M drives (`K:`–`N:`), `T-41` returns `AL = 0xFF` ("not served"). `PRBFAT` must convert `0xFF` → `0` (not FAT) rather than treating `0xFF` as a valid `BASEFN`.

6. **Small-model `CS != DS` and register preservation.**
   `TASM`/`TLINK` small model places `Code#` and `Data#` in separate segments, so `INT21H` and `PROGRET` reload `DS` from `CS_DSEG` (stored in `Code#`). Helper routines must also preserve caller registers: for example, `SLOTPTR` (`MOV CL, =SLOTSZ`) must save/restore `CX` because `SEEKPROG` is called inside `__EREL` while `CX = e_crlc`; clobbering `CL = 0x30` (`48`) otherwise forces 48 bogus relocations. Likewise, `GETLEN`/`SETLEN` must preserve `DX` (handle) and `RESTPATH` must preserve `RAX#`.

7. **`TASM.CMD` / `TLINK.CMD` assembler quirks.**
   - No `EXTRN` directive: reference externals with `#` (`FSINIT#`) and define them with `::` *without* `#` (`FSINIT::`; using `#::` breaks `__` local label scoping).
   - Constants use `==` (not `EQU`), non-local labels must be `≤ 8` characters, segment overrides go before the opcode (`ES MOV [DI],AL`), and `[0]`/`[1]` without an index register is invalid (`XOR BX,BX; ES MOV 1[BX],AX`).
   - `\'` inside character literals escapes the quote; use `=0x5C` for backslash.
   - `TLINK.CMD` writes lowercase `tpc3.cmd`; `pcsmp/build.sh` renames it to `TPC3.CMD`.

---

## Building & Verification

```bash
./lab build pcsmp
```

Builds `TPC3.CMD` (`11,008` bytes) and stages it to `drives/A/TPC3.CMD` (`user.turbodos.attr = 0x10`).

Verified under QEMU on both BSP (`Alt-F12`) and AP1 (`Alt-F1`):
- `.COM` + DOS 3.30 + FAT16 (`DOSTEST.COM`): `VER:OK MCB:OK DIR:OK IO:OK ALL_PASS` (`30h`, `48h`/`49h`/`4Ah`, `39h`–`42h`, `47h`, `4Eh`, `56h`), plus interactive `]` → `EXIT` back to `0A}`.
- `MZ` `.EXE` relocation (`EXETEST.EXE`): `1172:1172 EXE_RELOC:OK` on BSP and `4D7A:4D7A EXE_RELOC:OK` on AP1.
