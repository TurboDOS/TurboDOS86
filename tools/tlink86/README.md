# tlink86 — Open-Source TurboDOS 86 Linker (Host & CP/M-386 `.386`)

`tlink86` is a freestanding, zero-libc C99 drop-in replacement for TurboDOS `TLINK.CMD` that compiles from the **same portable core** (`tlink86.c`) for:

1. **Linux / POSIX host** (`tlink86`) — fast native cross-linking on the build host.
2. **CP/M-386 `.386` executable** (`TLINK86.386`, ~14 KB) — self-hosted linking directly on any TurboDOS 86 PC SMP Application Processor (`Alt-F1..Alt-F11`) via `CPM386.CMD`.

## Features

- **TurboDOS `.O` relocatable objects** — full support for single-module `.O` files and multi-module `PACKAGE.CMD` archives (`STDSLAVE.O`, `STDMASTR.O`).
- **16-bit ELF32 `.o` objects** — links standard `elf32-i386` 16-bit relocatable objects from FASM (`format ELF`), NASM (`-f elf32`), or GNU `as --32` (`.code16`) / `gcc -m16` (`R_386_16`, `R_386_PC16`, `R_386_8`, `R_386_PC8`, and mixed `.O` + `.o` linking).
- **Native `.GEN` & `.PAR` support** — parses TurboDOS `.GEN` module lists and applies `.PAR` byte/word (`(expr)`) parameter patches directly to `Data`/`Code`.
- **Full `TLINK.CMD` semantics**:
  - 2-byte word alignment per module for `Code` and `Data`.
  - Trailing `_` wildcard auto-lettering (`CKTDR_` -> `CKTDRA`, `CKTDRB`, ...; `CONDR_`, `DSKDR_`, `USRFC_`, `USRIN_`).
  - Synthesized symbols: `EndCode` (paragraph-aligned), `EndData` (paragraph-aligned), `Mod8080`.
  - Optional unresolved externals automatically resolve to `UndCode` (PC-relative) / `UndData` (absolute) when linked with `COMSUB`, or `0x0000` otherwise.
  - Emits byte-exact TurboDOS `.SYS` (with 4-byte `JMP entry; NOP` stub or `TLINK "HB"` raw binary) and CP/M-86 `.CMD` (128-byte header + 256-byte basepage) executables.

## Verification

Verified **12/12 byte-for-byte identical** (`cmp`) against `TLINK.CMD` on the full PC SMP build:
- `OSMASTFT.SYS` (54,272 B), `OSMASTRS.SYS` (53,504 B), `OSSLAVES.SYS` (17,792 B), `SMPMAIN.SYS` (3,840 B)
- `TPC3.CMD` (20,736 B), `TDFDISK.CMD` (15,616 B), `CPM386.CMD` (3,456 B), `CD.CMD`, `MKDIR.CMD`, `RMDIR.CMD`, `SMPLIST.CMD`, `SMPRESET.CMD`

Verified **self-hosted on TurboDOS 86 PC SMP AP1** (`CPM386 TLINK86`):
- `CPM386 TLINK86 CDTEST.CMD` -> 896 B, byte-for-byte identical to `CD.CMD` (and executed on AP1).
- `CPM386 TLINK86 TESTSLV.SYS` -> 17,792 B (full 10-module `OSSLAVES.SYS` with `STDSLAVE.O` + `.PAR`), byte-for-byte identical to `OSSLAVES.SYS`.

## Building

```bash
# Build both host 'tlink86' and CP/M-386 'TLINK86.386'
# (CPM386_DIR defaults to ~/src/cpm386 for user.ld and mk386)
make

# Host binary only (no 32-bit cross-compile or cpm386 repo needed)
make tlink86
```

## Usage

```bash
# Link using <stem>.GEN and optional <stem>.PAR (same workflow as TLINK.CMD)
tlink86 [-v] [-w] [-I objdir] OSSLAVES.SYS
tlink86 [-v] [-w] [-I objdir] CD.CMD

# Direct object list (TurboDOS .O and/or 16-bit ELF32 .o)
tlink86 -o HELLO16.CMD hello16.o msg16.o

# Self-hosted on a TurboDOS 86 PC SMP AP (Alt-F1..Alt-F11)
0A}cpm386 tlink86 osslaves.sys
0A}cpm386 tlink86 cd.cmd
```
