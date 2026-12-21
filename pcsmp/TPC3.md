# `TPC3.CMD` — MS-DOS 3.30 Emulator & Program Loader for TurboDOS 86

`TPC3.CMD` is a clean-room MS-DOS 3.30 (`INT 21h AH=30h` → `3.30`) emulator and `.COM` / `MZ` `.EXE` program loader for TurboDOS 86 (`pcsmp`), replacing the legacy PC-DOS 1.10-only `TPC2.CMD`.

It consists of three TurboDOS `TASM.CMD` modules linked via `TLINK.CMD`:
- [`TPC3.A`](TPC3.A) — transient arena & MCB manager, `.COM`/`MZ` `.EXE` loader, `INT 21h AH=4Bh` EXEC, interrupt vector hooking, and `INT 20h`/`21h`/`2Fh` dispatch
- [`TPC3FS.A`](TPC3FS.A) — DOS 2.x/3.x handle table, path/directory/file/find/rename/attribute layer backed by `FATDIR` (`T-41`) and `TPCSUP` (`T-44`/`T-48`), with automatic fallback for stock TurboDOS 86 1.43
- [`TPC3SH.A`](TPC3SH.A) — `COMMAND.COM`-like interactive shell, environment/PROMPT/PATH, internal commands, I/O redirection (`<`, `>`, `>>`), `.BAT` batch processor, and stock 1.43 detection/warning

---

## Command Summary

```text
TPC3 <cmd> [args]       Run an internal command, .COM/.EXE program, or .BAT file, then exit
TPC3                    Start interactive COMMAND.COM-style shell (A:\> prompt; EXIT to quit)
```

- Searches the current directory and `PATH` for `.COM`, `.EXE`, then `.BAT` (or exact filename if an extension is given).
- Internal commands: `DIR [/W] [/P]`, `TYPE`, `COPY`, `DEL`/`ERASE`, `REN`/`RENAME`, `CD`/`CHDIR`, `MD`/`MKDIR`, `RD`/`RMDIR`, `CLS`, `VER`, `VOL`, `DATE`, `TIME`, `MEM`, `ECHO [ON|OFF|text]`, `REM`, `PAUSE`, `SET [VAR=VAL]`, `PATH`, `PROMPT` (`$P $G $L $B $N $D $T $V $_ $$`), `EXIT`, `HELP`/`?`, and drive switching (`A:`, `E:`, `F:`, ...).
- Supports `<`, `>`, and `>>` I/O redirection, `%VAR%` expansion, and `.BAT` scripts (`@`, `%0`–`%9`, `:label`, `GOTO`, `IF [NOT] EXIST`, `IF [NOT] ERRORLEVEL`).
- Forward slashes (`/`) in paths are normalized to backslashes (`\`) so paths can be passed safely from the TurboDOS `0A}` prompt (where `\` is a command separator).
- Runs on `pcsmp` (BSP `Alt-F12` and APs `Alt-F1`..`Alt-F11`) as well as **stock TurboDOS 86 1.43** (prints `Warning: stock TurboDOS 86 (no TPCSUP); 128B records, no subdirs/locks` and falls back to 128-byte `C-35` file sizes).

---

## Architecture

### 1. Memory & MCB Arena
1. On startup, `TPC3.CMD` calls TurboDOS `C-53` (`MC_MAX`) to allocate the largest contiguous transient memory block (up to `0xA000` paragraphs / 640 KB; minimum `0x0800` paragraphs / 32 KB), and frees it on exit via `C-57` (`MC_FREE`).
2. Before launching a program, `RUNCMD` builds standard DOS Memory Control Blocks (`'M'` / `'Z'`) inside the arena:
   - `ARENA+0`: `'M'` MCB owning `ENVSEG` (32 paragraphs / 512 bytes, copied from the shell's persistent `ENVBUF`, initialized with `COMSPEC=A:\TPC3.CMD`, `PATH=A:\;O:\`, `PROMPT=$P$G`).
   - `ARENA+33`: `'Z'` MCB owning `PSPSEG` (`ARENAL - 34` paragraphs).
3. `INT 21h AH=48h` (allocate), `49h` (free + coalesce), and `4Ah` (resize) walk, split, and coalesce these MCBs directly, allowing child processes via `INT 21h AH=4Bh` (`EXEC`) once the parent shrinks its MCB.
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
| Process / Exit | `00h`, `31h` (TSR exits cleanly), `4Bh` (`EXEC`, `AL=0`), `4Ch`, `4Dh` (exit code) |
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

8. **Stock TurboDOS 86 1.43 unimplemented T-functions return `AL=0`.**
   In `OSNTRY.A`, an unlinked optional T-function (such as `TPCSUP` `T-44` or `USRSUP` `T-41`) leaves `AX=0` rather than returning `0xFF`. `TPC3FS.A`'s `GETLEN` therefore pre-fills `FCB+32..35` with `0xFFFFFFFF` before calling `T-44` (`BL=0xFF`) and falls back to `C-35` if unchanged, while `TPC3SH.A`'s `SHINIT` probes `T-44` against a non-existent FCB (`$$$TPC3$$$$`): `TPCSUP` returns `AL=0xFF`, whereas stock 1.43 returns `AL=0` and triggers the compatibility warning.

9. **Always load full 16-bit `CX` before `LOOP` instructions.**
   In `SLOTREAD`/`SLWRITE`, setting only `MOV CL,=7` before `LOOP __SHR` when `CH` held the upper byte of a `>= 256`-byte read/write count shifted `DX:AX` right `CH*256 + 7` times, resetting the record number to `0` on every large I/O. Use `MOV CX,=7`.

10. **Per-PSP handle ownership and `C-51` DMA Base restoration.**
    - `FSCLSPSP` closes only handles owned by the exiting program (`HNDOWN[h] == CURPSP`) so shell handles (`BATHND`, `<`/`>`/`>>` redirection) stay open across external commands inside `.BAT` scripts.
    - Legacy FCB calls (`__FCB`) switch TurboDOS's DMA Base (`C-51`) to `DTASEG` and **must restore `C-51` back to `TPC3`'s `DSEG`** before returning, or subsequent `T-48`/`C-33` calls read/write the caller's segment instead of `RECBUF`.
    - `GETLEN` passes `CH=0x05` (`ACC_R | ACC_W` shared) to `T-44` for writable handles (and `CH=0x01` for read-only) so `tdfsd` does not downgrade `3Dh` R/W opens to read-only.
    - `INT21H` offsets its stack by `EXECST * 256` (`4 × 256 B` re-entrant slots) so nested `INT 21h` calls from a `4Bh` child do not clobber the parent `DO4BH` frame.

---

## Building & Verification

```bash
./lab build pcsmp
./pcsmp/tests/build.sh [out_dir]   # builds TPC3TEST.COM, TPC3CHLD.EXE, TPC3TEST.BAT
```

Builds `TPC3.CMD` (`~21 KB`) and stages it to `drives/A/TPC3.CMD` (`user.turbodos.attr = 0x10`).

Verified under QEMU on `pcsmp` (`Alt-F1` / `Alt-F12`):
- **Verbatim `dosemu2` `INT 21h` functional tests (`13/13 PASS`)**: `ds2_file_seek_read` (`SET`/`CUR`/`END`), `ds2_read_eof`, `ds2_read_alt_dta`, `fcb_read` (exact `AL=3` partial record), `ds2_rename` (ok / missing src / target exists), `ds2_delete` (ok / missing), and `command_com_psp_fcbs` (`PSP:005Ch` / `PSP:006Ch`).
- **Built-in regression suite ([`pcsmp/tests/`](tests/))**:
  - `E:` (`tdfsd` network drive): `SHELL_BUILTINS: PASS`, `TPC3TEST.COM` **`PASS=16 FAIL=0`** (including `T03` `T-10` date/time, `T08` 512 B R/W + EOF, `T09` seek/truncate, `T10` `DUP`, `T16` `4Bh` `EXEC` of `MZ`-relocated `TPC3CHLD.EXE` + `4Dh` exit code `42`).
  - `O:` (local FAT16): `TPC3TEST.COM FAT` **`PASS=17 FAIL=0`** (including `T17` `MKDIR`/`CHDIR`/`GETCWD`/`RMDIR`).
- **Real DOS compilers**:
  - **A86 v4.02** (`A86.COM`): assembled `HELLO.8` → `HELLO.COM` + `HELLO.SYM`, ran `HELLO.COM`.
  - **DeSmet Personal C Compiler v1.2c** (`PCC.EXE` → `PC2.EXE` → `PCCA.EXE` → `PCCL.EXE`): compiled `HELLO.C` → `HELLO.O`, linked with `PCCS.S` → `HELLO.EXE`, ran `HELLO.EXE`.
