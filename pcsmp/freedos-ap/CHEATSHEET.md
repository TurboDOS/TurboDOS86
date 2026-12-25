# FreeDOS-on-AP Cheat Sheet

## Build

```sh
cd pcsmp/freedos-ap
# Build OSSLAVED.SYS (from freedos_bios.asm) and run termgfx unit tests
make NASM=/path/to/nasm clean all test

# Build CKTRDR.COM (needs tpcnet/src/tpcrdr.asm with CKTSMP)
nasm -f bin -i /path/to/tpcnet/src/ -i . -o CKTRDR.COM cktrdr.asm
```

## Enable FreeDOS on an AP

1. Copy `OSSLAVED.SYS` to `A:` of the TurboDOS master.
2. Put `FREEDOS.IMG` (or `PCIMAGE.DSK`) in user 0 of `A:`–`P:` (e.g. `tdfsd` drive `E:`).
3. Set AP `k`'s byte in `SSTCSB` (11 bytes, 0-indexed: AP 1 = byte 0, AP 2 = byte 1, ...) from `'S'` to `'D'`.
   - `OSSLAVFC.SYS` lab example: `SSTCSB` was at offset `0xE216` (`SSSSSSSSSSS` → `SDSSSSSSSSS` puts FreeDOS on AP 2).
4. Make sure `FREEDOS.IMG`'s `AUTOEXEC.BAT` does **not** load `NE2000Q.COM` (blocked `IN`/`OUT`). Minimal version:
   ```bat
   @ECHO OFF
   PROMPT $P$G
   ```
   Optional `FDCONFIG.SYS` line for lower idle CPU:
   ```ini
   IDLEHALT=1
   ```

## Mount Live Drives Inside FreeDOS

```bat
CKTRDR A:=A E:=0101:A
```
- Replaces virtual boot drive `A:` with the live BSP FAT16 `A:`.
- `A:` then needs FreeDOS's `COMMAND.COM` in its root.
- Mounts `tdfsd` drive `A`, which is `E:` on a FAT-booted master. `E:=E` works too, but without Linux directories and dates. Never mount one drive both ways.
- Run `CKTRDR` as the **last** line of `AUTOEXEC.BAT` if automating it (because `A:` swaps underneath FreeDOS).
- Uses ~11 KB RAM (`498K` largest executable remains free).

## Print and Set the Clock

With the TurboDOS/PC programs, after `CKTRDR`:

```bat
TURBOPRN
PRINT PRINTER=A
DATETIME
```

The printers are those of the default server, the master, or `tdfsd` after `CKTRDR /N:0101 ...`.

## Run Compilers on `tdfsd` `E:\`

This is how it was tested with `E:=E`, where Linux directories are not visible, so the files are flat on `E:\`. With `E:=0101:A` Linux directories work, but the compilers have not been tested that way:

- **Turbo Pascal 7.0:** copy `TPC.EXE` + `BIN/TURBO.TPL` to `E:\`, put `/UE:\` in `E:\TPC.CFG`:
  ```bat
  E:
  TPC.EXE HELLOP.PAS
  HELLOP.EXE
  ```
- **Borland C++ 2.0 (real-mode):** concatenate `CMDLINE.CA1[4:] + CMDLINE.CA2[4:]` as a ZIP, extract `BCC.EXE` + `TLINK.EXE` + `INCLUDE\*` + `SLIB\*` (`C0S.OBJ`, `CS.LIB`, `EMU.LIB`, `MATHS.LIB`) to `E:\`, put `-IE:\` and `-LE:\` in `E:\TURBOC.CFG`:
  ```bat
  E:
  BCC.EXE HELLO.C
  HELLO.EXE
  ```

## Terminal Graphics (`termgfx.h` / `termgfx.c`)

Probe sequence sent once at startup (stop immediately on `DA1` `\x1b[?...c` or 250–500 ms timeout):
```c
TERMGFX_PROBE_SEQ  /* Kitty APC 1x1 + XTVERSION + DA1 sentinel */
```
Fallback order:
1. **`GFX_KITTY`** — saw `\x1b_Gi=31;OK\x1b\\` (Kitty, WezTerm, Ghostty)
2. **`GFX_SIXEL`** — saw param `4` in `DA1` (Windows Terminal 1.22+, xterm, foot)
3. **`GFX_HALFBLOCK`** — Unicode `▀` + 24-bit true color (universal modern ANSI)
4. **`GFX_ASCII`** — timeout / dumb terminal / local `CONVC`

Encoders: `termgfx_render_kitty()`, `termgfx_render_sixel()`, `termgfx_render_halfblock()`.  
Manual override parser: `termgfx_parse_mode("auto|ascii|ansi|halfblock|sixel|kitty", &out)`.

## Useful Diagnostics

- **`PCSLIST` (on BSP):** verify both TurboDOS and FreeDOS APs show `STATE = UP` and advancing `TICKS`.
- **`PCSRESET <k>` (on BSP):** cleanly reloads `OSSLAVED.SYS` on AP `k`.
- **Isolated `tdfsd` in sandbox:** copy `turbodos-lab/tdfsd/tdfsd` to a scratch folder if `cap_net_raw` blocks exec, and run on unused UDP port (e.g. `17011`) with `listen = none`.
- **QEMU `-snapshot` in sandbox:** drop `snapshot=on` on a disposable scratch copy of the disk image if `/var/tmp` is read-only.
