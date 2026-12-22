# FASM386 — Flat Assembler 1.73.32 for TurboDOS 86 `.386` Mode

`FASM.386` is a native 32-bit Ring-3 port of Tomasz Grysztar's Flat Assembler (`1.73.32`, ~108 KB on disk) for TurboDOS 86 PC SMP Application Processors (`LOD386.A` / `CPM386.CMD`, `INT 0x30` ABI). It assembles both standalone `.386` Ring-3 executables (`format binary as '386'`) and relocatable `format ELF` object files (`.O`) directly inside TurboDOS 86.

## Files

- `fasm.asm` — 32-byte `M386` v1 header (`load_off = 0x00000100`, `min_kb = 1792`), `_img_end.._bss_end` BSS zeroing, Base Page (`0x0080`) command-line parser, and FASM core includes.
- `system.inc` — TurboDOS-386 `INT 0x30` system layer (`TPA_HEAP_TOP = 0x001E8000`, 16-slot 128-byte cached file I/O with `TDOS_GET_LEN`/`TDOS_SET_LEN` + `F_SIZE` fallback, `TDOS_GETCWD`/`TDOS_CHDIR` directory handling, `BDOS_C_WRITE` console output, `BDOS_T_GET` Unix epoch timestamps).
- `hello386.asm` — Minimal standalone `.386` test program (`FASM386_HELLO:OK`, 79 bytes assembled).
- `Makefile` — Bootstraps `FASM.386` (`108,218` bytes) and `HELLO386.386` (`79` bytes) using host `fasm` (or `../../work/tools/fasm/fasm.x64`).
- [`PROGRAMMERS_GUIDE.md`](PROGRAMMERS_GUIDE.md) — Complete Programmer's Guide covering architecture, CLI reference, standalone `.386` authoring, `format ELF` modules for `TLINK86`, x87 FPU usage, worked examples, and `system.inc` internals.

## Bootstrapping on Linux Host

Build and verify the `M386` headers and image bounds with `fasm.x64` (or system `fasm`):

```bash
cd tools/fasm386
make verify
```

`make verify` assembles `FASM.386` and `HELLO386.386` and checks the 32-byte `M386` v1 header, exact payload size (`32 + img_size`), and `load_off + img_size < 0x001F0000` (`min_kb <= 2048`).

## Deploying to TurboDOS `A:`

Copy `FASM.386` (and optionally `HELLO386.ASM` for testing) onto TurboDOS drive `A:` (for example via your disk image / shared drive workflow, or `tdfsd`). Because `CMDINT38.A` searches `.386` before `.CMD` and `.EXE` on PC SMP APs, typing `FASM` at the AP prompt launches `A:FASM.386` directly via `LOD386` (or `CPM386 FASM ...` on slaves without resident `LOD386`).

## Quick Command-Line Usage

```text
0A}FASM HELLO386.ASM HELLO386.386
flat assembler  version 1.73.32 (TurboDOS 386)
  (1280 kilobytes memory)
2 passes, 79 bytes.
0A}HELLO386
FASM386_HELLO:OK
```

General syntax:

```text
FASM <source> [output] [-m kb] [-p passes] [-d name=val] [-s symfile]
```

Options:
- `-m <kb>` — Memory limit in KB (default `1280`; clamped to free heap below `0x001E8000`)
- `-p <passes>` — Maximum assembly passes (default `100`)
- `-d <name>=<value>` — Predefine symbolic variable
- `-s <file>` — Dump symbolic information to `<file>`

> **Note:** On TurboDOS `0A}`, the CLI normalizes the Base Page (`0x0080`) command tail to uppercase and caps it at `125` characters.

## Further Reading

- [FASM.386 Programmer's Guide](PROGRAMMERS_GUIDE.md) — Architecture, standalone `.386` template, `format ELF` with `TLINK86.386` / `TLINK86`, x87 FPU examples, and `system.inc` callback reference.
- [TurboDOS 86 32-Bit Mode Programmer's Guide & API Reference](../../pcsmp/PROGRAMMERS_GUIDE_386.md) — `MON32` execution model, `M386` header & Base Page layout, and full `INT 0x30` function reference (`0`–`241`).
