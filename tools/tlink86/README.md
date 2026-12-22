# tlink86 — Open-Source TurboDOS 86 Linker (Host, Native `.CMD` & CP/M-386 `.386`)

`tlink86` is a freestanding, zero-libc C99 drop-in replacement for TurboDOS `TLINK.CMD` available in three targets:

1. **Linux / POSIX host** (`tlink86`) — fast native cross-linking on the build host.
2. **Native TurboDOS 86 `.CMD`** (`TLINK86.CMD`, ~13 KB) — runs directly on TurboDOS 86 (no `CPM386.CMD` or protected mode required). Built with `gcc -Os -m16` (16-bit real/V86 mode with 32-bit operand overrides), uses 2-pass streaming + BDOS `MC_ALLOC` 64 KB far segments, and opens with a pure-8086 CPU guard that prints a warning and exits cleanly if run on an 8086/80186/80286 processor.
3. **CP/M-386 `.386` executable** (`TLINK86.386`, ~17 KB) — full 32-bit self-hosted linking (including `.386` output) on any TurboDOS 86 PC SMP Application Processor (`Alt-F1..Alt-F11`) via `CPM386.CMD`.

## Features

- **TurboDOS `.O` relocatable objects** — full support for single-module `.O` files and multi-module `PACKAGE.CMD` archives (`STDSLAVE.O`, `STDMASTR.O`).
- **16-bit & 32-bit ELF32 `.o` objects** — links standard `elf32-i386` relocatable objects from FASM (`format ELF`), NASM (`-f elf32`), or GNU `as --32` / `gcc -m16` / `gcc -m32`:
  - 16-bit `.CMD`/`.SYS`: `R_386_16`, `R_386_PC16`, `R_386_32`, `R_386_PC32`, `R_386_PLT32`, `R_386_8`, `R_386_PC8`, and mixed `.O` + `.o` linking (including `gcc -m16` `.code16gcc` objects).
  - 32-bit CP/M-386 `.386`: flat layout at `TPA+0x100` (`.text._start` -> `.text*` -> `.rodata*` -> `.data*` -> `.bss*`/`SHN_COMMON`), auto-synthesizes `__bss_start` and `_end`, supports `R_386_32`, `R_386_PC32`, `R_386_PLT32`, `R_386_GOT32X` call/jmp relaxation, dynamic ELF32 section tables (no 128-section cap, supporting Zig/LLVM `-ffunction-sections` objects), `R_386_NONE` handling, the symbol rules below, and prepends the 32-byte `M386` header (replacing `ld` + `objcopy` + `mk386`).
- **Unix Static Archives (`.a`, `!<arch>\n`)** — iterative selective member resolution supporting libraries like `libc386.a` on both host `tlink86` and native `TLINK86.386`, including CP/M trailing-NUL padding tolerance.
- **Byte-Exact File I/O in `TLINK86.386`** — robust reads/writes via `TDOS_GET_LEN` (`239`) / `TDOS_SET_LEN` (`238`). The length from `TDOS_GET_LEN` is used only when it ends inside the file's last 128-byte record; otherwise (stale value, non-FAT drive) the file is read as whole records.
- **Native `.GEN` & `.PAR` support** — parses TurboDOS `.GEN` module lists and applies `.PAR` byte/word (`(expr)`) parameter patches directly to `Data`/`Code`.
- **Full `TLINK.CMD` semantics**:
  - 2-byte word alignment per module for `Code` and `Data`.
  - Trailing `_` wildcard auto-lettering (`CKTDR_` -> `CKTDRA`, `CKTDRB`, ...; `CONDR_`, `DSKDR_`, `USRFC_`, `USRIN_`).
  - Synthesized symbols: `EndCode` (paragraph-aligned), `EndData` (paragraph-aligned), `Mod8080`.
  - Optional unresolved externals automatically resolve to `UndCode` (PC-relative) / `UndData` (absolute) when linked with `COMSUB`, or `0x0000` otherwise.
  - Emits byte-exact TurboDOS `.SYS` (with 4-byte `JMP entry; NOP` stub or `TLINK "HB"` raw binary) and CP/M-86 `.CMD` (128-byte header + 256-byte basepage) executables.

## `.386` symbol rules

As in `ld`:

- A strong (`STB_GLOBAL`) definition beats a COMMON symbol, which beats a weak (`STB_WEAK`) one. References to a global or weak symbol use the winning definition, also inside the object that has its own weak one. `STB_LOCAL` symbols stay local.
- COMMON symbols of one name share one block with the largest size and alignment.
- Two strong definitions are an error (`multiple definition of NAME`), also when one comes from an archive member pulled in for another symbol. Exceptions: equal `SHN_ABS` values, and copies in a section group (`SHF_GROUP`, COMDAT), which count as weak (the duplicate code stays in the image).
- An undefined weak reference is 0 and pulls no archive member. An undefined strong reference pulls a member, and is an error if nothing defines it.
- `__bss_start` and `_end` are supplied unless an object has its own strong definition.
- Offsets, sizes and indexes in ELF32 objects and archive members are checked; malformed input and a full symbol table (8192 names) stop the link with a message and a nonzero exit status (host; a `.386` program returns none).

These rules and checks cover the `.386` output only. The 16-bit ELF path (`.CMD`/`.SYS`) keeps the first definition of a name and does not validate its input.

## Verification

`python3 test_elf32.py [linker]` (needs `gcc -m32` and `ar`) checks the symbol rules, malformed input, and the file length handling of `io_cpm386.c` (with a mock BDOS).

Verified **12/12 byte-for-byte identical** (`cmp`) against `TLINK.CMD` on the full PC SMP build:
- `OSMASTFT.SYS` (54,272 B), `OSMASTRS.SYS` (53,504 B), `OSSLAVES.SYS` (17,792 B), `SMPMAIN.SYS` (3,840 B)
- `TPC3.CMD` (20,736 B), `TDFDISK.CMD` (15,616 B), `CPM386.CMD` (3,456 B), `CD.CMD`, `MKDIR.CMD`, `RMDIR.CMD`, `SMPLIST.CMD`, `SMPRESET.CMD`

Verified **native 16-bit `TLINK86.CMD` on TurboDOS 86 PC SMP AP1 (no `CPM386.CMD`)**:
- `TLINK86 CDTEST.CMD` -> 896 B, byte-for-byte identical to `CD.CMD` (and executed on AP1).
- `TLINK86 TESTSLV.SYS` -> 17,792 B (full 10-module `OSSLAVES.SYS` with `STDSLAVE.O` + `.PAR`), byte-for-byte identical to `OSSLAVES.SYS`.
- **8086 CPU guard** verified in `emu2` (8086 emulator): prints `TLINK86: requires an 80386 or higher processor.` and exits cleanly (`exit_code=0`).

Verified **self-hosted on TurboDOS 86 PC SMP AP1** (`CPM386 TLINK86`):
- `CPM386 TLINK86 CDTEST.CMD` -> 896 B, byte-for-byte identical to `CD.CMD` (and executed on AP1).
- `CPM386 TLINK86 TESTSLV.SYS` -> 17,792 B (full 10-module `OSSLAVES.SYS` with `STDSLAVE.O` + `.PAR`), byte-for-byte identical to `OSSLAVES.SYS`.
- `CPM386 TLINK86 -m 1536 -o SELF.386 IOCPM386.O TLINK386.O` -> 17,256 B payload, byte-for-byte identical to host-linked `TLINK86.386`, and `CPM386 SELF` executed cleanly on AP1.

## Building

```bash
# Build host 'tlink86', self-linked CP/M-386 'TLINK86.386', and native 'TLINK86.CMD'
# (no GNU ld, objcopy, user.ld, or mk386 required — tlink86 links both targets itself!)
make

# Host binary only
make tlink86
```

## Usage

```bash
# Link using <stem>.GEN and optional <stem>.PAR (same workflow as TLINK.CMD)
tlink86 [-v] [-w] [-I objdir] OSSLAVES.SYS
tlink86 [-v] [-w] [-I objdir] CD.CMD

# Direct object list (16-bit .O/.o -> .CMD/.SYS, or 32-bit ELF32 .o -> .386)
tlink86 -o HELLO16.CMD hello16.o msg16.o
tlink86 -m 1536 -o TLINK86.386 io_cpm386.o tlink86_386.o

# Native 16-bit TurboDOS 86 (386+ CPU, no CPM386 required)
0A}tlink86.cmd osslaves.sys
0A}tlink86.cmd cd.cmd

# Native 32-bit .386 on a TurboDOS 86 PC SMP AP (Alt-F1..Alt-F11; CMDINT38 picks .386 first!)
0A}tlink86 osslaves.sys
0A}tlink86 -m 1536 -o self.386 iocpm386.o tlink386.o
```

## 32-Bit Programming Header & Toolchain Integration

- **[tdos386.h](tdos386.h)** — Freestanding C header defining the Concurrent DOS 386 (`42`–`163`) and TurboDOS-386 (`230`–`247`) `INT 0x30` BDOS numbers, structs, and `tdos_bdos()` inline wrapper.
- **[TurboDOS 86 32-Bit Mode Programmer's Guide & API Reference](../../pcsmp/PROGRAMMERS_GUIDE_386.md)** — Complete architecture, `M386` header/basepage layout, build guide, and full function-by-function API manual.

### Toolchain & Archive Link Examples

- **LibC386 C Runtime (`libc386.a`)**:
  ```bash
  gcc -Os -m32 -ffreestanding -nostdinc -nostdlib -I../libc386/include -c app.c -o app.o
  tlink86 -o APP.386 ../libc386/crt0_386.o app.o ../libc386/libc386.a
  ```
  See the [LibC386 Programmer's Guide](../libc386/PROGRAMMERS_GUIDE.md).

- **Flat Assembler (`FASM.386`, `format ELF`)**:
  ```text
  0A}fasm app.asm app.386
  ```
  See the [FASM.386 Programmer's Guide](../fasm386/PROGRAMMERS_GUIDE.md).

- **Zig 0.13/0.14 (`zig build-obj`)**:
  ```bash
  zig build-obj -target x86-freestanding -mcpu=i386 -OReleaseSmall -fno-PIC -fno-PIE app.zig -femit-bin=app.o
  tlink86 -o APP.386 app.o
  ```
  See the [Zig386 Programmer's Guide](../zig386/PROGRAMMERS_GUIDE.md).
