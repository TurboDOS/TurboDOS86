# FASM.386 Programmer's Guide

**Flat Assembler 1.73.32 for TurboDOS 86 `.386` Ring-3 Mode**

This guide covers the internals, command-line behavior, standalone `.386` development, relocatable `format ELF` workflows for `TLINK86` / `TLINK86.386`, hardware x87 FPU usage, worked examples, and troubleshooting for `FASM.386` in [`tools/fasm386/`](README.md).

For the underlying `INT 0x30` ABI, `M386` loader, and `MON32` architecture, see [TurboDOS 86 32-Bit Mode Programmer's Guide & API Reference](../../pcsmp/PROGRAMMERS_GUIDE_386.md).

---

## Table of Contents

1. [Overview & Architecture](#1-overview--architecture)
2. [Command-Line Reference](#2-command-line-reference)
3. [Writing Standalone `.386` Programs Directly in FASM](#3-writing-standalone-386-programs-directly-in-fasm)
4. [Assembling Relocatable `format ELF` Modules for `TLINK86`](#4-assembling-relocatable-format-elf-modules-for-tlink86)
5. [Worked Examples](#5-worked-examples)
6. [Port Internals (`SYSTEM.INC` Callback Table) & Troubleshooting](#6-port-internals-systeminc-callback-table--troubleshooting)

---

## 1. Overview & Architecture

`FASM.386` (`fasm.asm` + `system.inc`) builds Flat Assembler `1.73.32` as a self-contained native 32-bit Ring-3 executable (`format binary as '386'`, `use32`) that runs inside each PC SMP Application Processor's private **2 MB flat TPA** (`0x00000000`–`0x001FFFFF` segment-relative; linear `0x00400000`–`0x005FFFFF`, `CS=0x1B`, `DS=ES=FS=GS=SS=0x23`, initial `ESP=0x001FFFF0`).

### 1.1 `M386` Header and `.bss` Zeroing (`fasm.asm`)

`fasm.asm` emits the standard 32-byte `M386` v1 header at file offset `0`:

| Offset | Size | Value in `FASM.386` | Meaning |
|---|---:|---|---|
| `0x00` | 4 | `'M','3','8','6'` | `M386` executable magic |
| `0x04` | 1 | `1` | Format version `1` |
| `0x05` | 1 | `32` | Header size in bytes |
| `0x06` | 2 | `0` | Flags |
| `0x08` | 4 | `0x00000100` | `load_off` (immediately after the 256-byte Base Page) |
| `0x0C` | 4 | `_img_end - 0x100` | `img_size` (`108,636` bytes; excludes `.bss`) |
| `0x10` | 4 | `_start` | `entry_off` (`0x00000100`) |
| `0x14` | 4 | `1792` | `min_kb` (minimum TPA required in KB) |
| `0x18` | 8 | `0, 0` | Reserved |

Everything from `0x00000100` through `_img_end` is stored on disk (`32 + img_size = 108,668` bytes). Everything from `_img_end` to `_bss_end` (`variable.inc` state, `timestamp_buf`, `saved_cwd`, `path_buf`, `dir_buf`, `cmdline_buf`, `params`, 4 KB `predefinitions`, and the 16-slot `handle_table`) is **uninitialized `.bss`** omitted from the disk file. At `_start`, `FASM.386` clears that region explicitly before calling any system or assembler routines:

```asm
	cld
	mov	edi,_img_end
	mov	ecx,_bss_end
	sub	ecx,edi
	xor	al,al
	rep	stosb
```

### 1.2 2 MB TPA Memory Map & `TPA_HEAP_TOP`

`system.inc` defines `TPA_HEAP_TOP = 0x001E8000`, reserving the top **96 KB** (`0x001E8000`–`0x001FFFFF`) of the 2 MB Ring-3 TPA for the Ring-3 stack (`ESP` starts at `0x001FFFF0`).

`init_memory` sets up FASM's two memory pools (`additional_memory` and `memory_start`):
1. `stack_limit = TPA_HEAP_TOP` (`0x001E8000`).
2. `additional_memory = _bss_end`.
3. `EDX = TPA_HEAP_TOP - _bss_end` (maximum available heap bytes).
4. Requested memory (`memory_setting * 1024`, defaulting to `1280 * 1024`) is clamped to `EDX`, establishing `memory_end = _bss_end + clamped_bytes`.
5. `1/4` of the pool (`(memory_end - additional_memory) >> 2`) is assigned to `additional_memory..additional_memory_end` (line buffers, macro/symbol structures), and the remaining `3/4` to `memory_start..memory_end` (source, preprocessed text, assembled output).

```text
0x00000000 ── 0x000000FF   CP/M-386 Base Page (0x0080 command tail, default DMA)
0x00000100 ── _img_end     FASM.386 code + initialized data (~106 KiB)
_img_end   ── _bss_end     Zeroed .bss (variables, path buffers, 16x192 B handle_table)
_bss_end   ── memory_end   FASM dynamic heap (1/4 additional_memory, 3/4 main memory)
0x001E8000 ── 0x001FFFFF   96 KB stack guard (TPA_HEAP_TOP; initial ESP = 0x001FFFF0)
```

### 1.3 16-Slot Byte-Exact 128B-Cached File Table

CP/M BDOS operates on 128-byte random records (`BDOS_F_READRAND` `33`, `BDOS_F_WRITERAND` `34`), whereas FASM requires arbitrary byte-level `open`/`create`/`read`/`write`/`lseek`/`close`. `system.inc` bridges this with a 16-slot handle table (`MAX_HANDLES = 16`, `SLOT_SIZE = 192` bytes, 1-based handles `1..16`):

| Offset | Size | Symbol | Purpose |
|---|---:|---|---|
| `+0` | 36 | `SLOT_FCB` | 36-byte CP/M FCB (drive, 8.3 name, `CR`/`R0..R2`) |
| `+36` | 4 | `SLOT_POS` | Current 32-bit byte cursor |
| `+40` | 4 | `SLOT_SIZE_F` | Exact 32-bit byte length of the file |
| `+44` | 4 | `SLOT_SEC_REC` | Currently cached 128-byte record index (`0xFFFFFFFF` = empty) |
| `+48` | 1 | `SLOT_IN_USE` | `0` = free, `1` = open |
| `+49` | 1 | `SLOT_DIRTY` | `1` = `SLOT_SEC_BUF` has unflushed writes |
| `+50` | 1 | `SLOT_MODIFIED` | `1` = file was created or written |
| `+51` | 1 | `SLOT_EXACT` | `1` = the drive keeps an exact byte length for this file |
| `+52` | 128 | `SLOT_SEC_BUF` | Per-handle 128-byte sector cache buffer |

Key I/O behaviors in `system.inc`:
- **Exact byte lengths (`TDOS_GET_LEN` `239` / `TDOS_SET_LEN` `238`):**
  - On `open`, after `BDOS_F_OPEN` (`15`), `system.inc` takes the record count from `BDOS_F_SIZE` (`35`), then asks `TDOS_GET_LEN` (`239`). Drives without exact lengths can answer `239` with uninitialized bytes, so its value is used only if it succeeds and ends in the last 128-byte record. Otherwise the length is records * `128`. Both calls run before the working directory is restored, because `F_SIZE` searches by name.
  - On `create`, `system.inc` deletes any prior file (`BDOS_F_DELETE` `19`), re-initializes the FCB (`reinit_fcb_no_chdir`), creates the file with `BDOS_F_MAKE` (`22`), sets `SLOT_MODIFIED = 1`, and sets `SLOT_EXACT` if `TDOS_GET_LEN` reports length `0` for the new file.
  - On `close`, `flush_slot` writes back any dirty 128-byte sector (`BDOS_F_DMAOFF` `26` + `BDOS_F_WRITERAND` `34`). If `SLOT_MODIFIED != 0`, `SLOT_SIZE_F` is written into `FCB[32..35]` and committed via `TDOS_SET_LEN` (`238`) before `BDOS_F_CLOSE` (`16`). A failed flush or `F_CLOSE`, or a failed `SET_LEN` on a `SLOT_EXACT` file, prints `error: cannot close file, it may be incomplete.` and exits with status `255` (the FASM core ignores the carry flag from `close`).
- **Read-modify-write & aligned fast path:** `read` clamps to `SLOT_SIZE_F - SLOT_POS` and sets `CF=1` on EOF or short reads as required by FASM. A record that was never written (`F_READRAND` result `1` or `4`) reads as zeros. Any other read failure in `read` prints `error: disk I/O failed.` and exits with status `255` (the preprocessor does not test for errors). `write` skips the pre-read (`load_sector`) when writing an entire aligned 128-byte chunk (`(pos & 127) == 0` and `remaining >= 128`), and uses read-modify-write (`load_sector`) for partial records.

### 1.4 Hierarchical Directory Support (`TDOS_GETCWD` `233` / `TDOS_CHDIR` `232`)

`prepare_path_fcb` allows `include`, output paths, and CLI paths to use drive letters and subdirectories (such as `O:\INC\MACRO.INC` or `src/mod.asm`):
1. Copies the ASCIIZ path into `path_buf` (max 126 chars), normalizing `/` to `\` and uppercasing ASCII `a..z`.
2. Parses an optional `A:`–`P:` drive prefix into `FCB[0] = 1..16`, then checks the rest (`check_names`): every component fits 8.3, there is no `?`, `*` or `:`, and the last component is a file name. Anything else is an error.
3. If a `\` appears in the path, extracts the directory prefix into `dir_buf`, saves the target drive's current working directory into `saved_cwd` via `TDOS_GETCWD` (`233`), and switches into `dir_buf` via `TDOS_CHDIR` (`232`).
4. If `TDOS_GETCWD` returns non-zero (a drive without directories), or `TDOS_CHDIR` fails, the `open` or `create` fails.
5. Parses the 8.3 basename into `FCB[1..11]`, runs `BDOS_F_OPEN` / `BDOS_F_MAKE`, and then restores the prior working directory via `restore_cwd` (`TDOS_CHDIR` with `"X:"` written just before the saved path, at `saved_cwd+2`). Reads, writes and close use the open FCB, so they work after the restore.

### 1.5 Unix Timestamps (`BDOS_T_GET` `105`)

`make_timestamp` calls `BDOS_T_GET` (`105`) to read the 5-byte `timestamp_buf` (`uint16_t days` since `1977-12-31`, where `1 = 1978-01-01`, followed by `hour`, `min`, `sec`). It adds `2921` to `days` to convert to Unix days since `1970-01-01`, multiplies by `86400`, and adds `hour * 3600 + min * 60 + sec`, returning 64-bit Unix epoch seconds in `EDX:EAX` (`get_tod_seconds` returns the low 32 bits in `EAX` for elapsed assembly timing).

---

## 2. Command-Line Reference

### 2.1 Syntax & Options

```text
FASM <source> [output] [-m kb] [-p passes] [-d name=val] [-s symfile]
```

| Argument / Flag | Default | Description |
|---|---|---|
| `<source>` | *(required)* | Input assembly source file (8.3 basename, optional `D:` and directory path). |
| `[output]` | Derived by FASM | Output file path. If omitted, FASM uses the source stem with the extension dictated by `format` (e.g., `.386` for `format binary as '386'`, `.o` for `format ELF`). |
| `-m <kb>` / `-M <kb>` | `1280` | Heap limit in kilobytes (`1` .. `4194303`), clamped at runtime to `TPA_HEAP_TOP - _bss_end`. |
| `-p <passes>` / `-P <passes>` | `100` | Maximum assembly passes (`1..65535`; note parser accepts up to `65536` (`10000h`), though `passes_limit` is 16-bit so `65536` wraps to `0`). |
| `-d <name>=<val>` / `-D ...` | *(none)* | Predefines symbolic constant `<name>` with value `<val>` inside the 4 KB `predefinitions` buffer. Use `\ ` to embed a space inside `<val>`. |
| `-s <symfile>` / `-S <symfile>` | *(none)* | Writes FASM symbolic debug dump to `<symfile>`. |

Double-quoted operands (`"..."`) are accepted by the parser, and positional arguments (`<source>`, `[output]`) may appear before, between, or after `-m`/`-p`/`-d`/`-s` options. Passing no arguments, an unknown `-` flag, or a third positional argument displays the usage banner and exits with code `1`.

### 2.2 Base Page `0x0080` Command Tail Notes

`get_params` reads the command tail directly from the CP/M-386 Base Page:
- **125-character limit:** Byte `[0x0080]` holds the tail length; `fasm.asm` clamps it to at most `125` bytes (`0x0081..0x00FD`) into `cmdline_buf`. Keep long `-d` definitions and paths within 125 characters total.
- **Uppercase normalization:** TurboDOS `CMDINT38.A` converts the command tail at `0x0081` to **uppercase** before launching `.386` programs. As a result, `-d myvar=abc` arrives as `-D MYVAR=ABC` (so `define` symbols passed via `-d` are always uppercase when invoked from `0A}`).

---

## 3. Writing Standalone `.386` Programs Directly in FASM

### 3.1 Minimal `.386` Header & `.bss` Separation Template

Because `LOD386.A` / `CPM386.CMD` loads `img_size` bytes from file offset `32` directly to TPA offset `load_off` (`0x00000100`), separating initialized data from uninitialized `.bss` keeps binaries small on disk:

```asm
	format	binary as '386'
	use32

; --- 32-byte M386 v1 header (file offset 0..31) ---
	db	'M','3','8','6'		; magic
	db	1, 32			; version = 1, hdr_size = 32
	dw	0			; flags = 0
	dd	0x00000100		; load_off
	dd	_img_end - 0x100	; img_size (initialized bytes only)
	dd	_start			; entry_off
	dd	256			; min_kb (64..2048)
	dd	0, 0			; reserved

	org	0x00000100

_start:
	cld
	; Zero .bss explicitly (recommended whenever _bss_end may exceed 1 MB)
	mov	edi,_img_end
	mov	ecx,_bss_end
	sub	ecx,edi
	xor	al,al
	rep	stosb

	; ... program body ...

	; Optional return code via BDOS_P_CODE (108), then BDOS_P_TERM (0)
	xor	edx,edx			; exit code 0
	mov	eax,108			; BDOS P_CODE
	int	0x30
	xor	eax,eax			; BDOS P_TERM
	xor	edx,edx
	int	0x30

; --- Initialized data (included in img_size on disk) ---
banner	db 'Ready',0Dh,0Ah,0

_img_end:

; --- Uninitialized .bss (NOT stored on disk; zeroed at _start) ---
	rb	(-$) and 3		; 4-byte align
workbuf	rb	4096
_bss_end:
```

### 3.2 Calling `INT 0x30` Directly

All TurboDOS-386 and CP/M-386 system services use `INT 0x30`:
- **Entry:** `EAX` = function number (`0`–`241`), `EDX` = scalar argument or flat 32-bit TPA offset (`0x00000000`–`0x001FFFFF`).
- **Exit:** `EAX` = return value (`0x0000FFFF` on invalid pointer or unsupported function); `EBX`, `ECX`, `EDX`, `ESI`, `EDI`, `EBP`, `ESP`, and all segment registers are preserved.
- **Termination:** Always exit with `EAX = 0` (`P_TERM`), `INT 0x30`. Do not `ret` from `_start`.

### 3.3 Hardware x87 FPU in `.386` Mode

On every PC SMP AP, `pcsmp/mon32.asm` enables the hardware x87 FPU before entering V86 or Ring-3 `.386` mode:
- Clears `CR0.EM` (bit 2) and `CR0.TS` (bit 3) so x87 instructions execute natively without `#NM` emulation traps.
- Sets `CR0.MP` (bit 1) and `CR0.NE` (bit 5) for native internal x87 exception reporting.
- Executes `fninit`.

Ring-3 FASM programs can use all x87 instructions (`fninit`, `fld`, `fild`, `fmul`, `fadd`, `fsub`, `fdiv`, `fsqrt`, `fistp`, `fstp`) and FASM IEEE-754 data directives (`dd` 32-bit single, `dq` 64-bit double, `dt` 80-bit extended) directly—see [Example 2](#52-example-2-hardware-x87-fpu-calculation-in-386-mode).

---

## 4. Assembling Relocatable `format ELF` Modules for `TLINK86`

`FASM.386` can emit standard `elf32-i386` relocatable object files (`format ELF`) that link natively on TurboDOS 86 with `TLINK86.386` (`.386` output) or `TLINK86` / `TLINK86.CMD` (16-bit `.CMD`/`.SYS` output).

### 4.1 32-Bit `use32` Modules for `.386` Executables (`TLINK86.386` + `libc386.a`)

When linking `.386` binaries, `tlink86` places ELF sections in five groups starting at TPA offset `0x00000100`:
1. `.text._start` (if present — entry point at `0x00000100`)
2. Executable sections (`SHF_EXECINSTR`, e.g. `section '.text' executable`)
3. Read-only data (non-writeable `SHT_PROGBITS`, e.g. `section '.rodata'`)
4. Writable data (`SHF_WRITE` `SHT_PROGBITS`, e.g. `section '.data' writeable`)
5. Zero-initialized `.bss` (`SHT_NOBITS`, 16-byte aligned, e.g. `section '.bss' writeable` with `rb`/`rd` only)

FASM conventions for linking with `gcc -m32` and `libc386.a`:
- Begin the file with `format ELF` (defaults to `use32`).
- Export symbols with `public name` and import C/library symbols with `extrn name` (**no leading underscore** in ELF32 i386).
- Follow the 32-bit **cdecl** ABI: arguments at `[esp+4]`, `[esp+8]`, ...; return integer/pointer in `EAX` (or float/double in `ST0`); preserve `EBX`, `ESI`, `EDI`, `EBP`; caller cleans stack.
- Note `tlink86` automatically appends `.o` when an input argument has no extension. On TurboDOS `0A}`, use 8.3 filenames:

```text
0A}FASM DOT32.ASM DOT32.O
0A}TLINK86 -m 256 -o DOTDEMO.386 CRT0_386.O MAIN.O DOT32.O LIBC386.A
```

*(Note: when linking with `crt0_386.o` from `libc386`, `crt0_386.o` provides `.text._start`, zeros `__bss_start.._end`, and calls `main` via `__libc_init_and_run`.)*

### 4.2 16-Bit `use16` Modules for `.CMD` / `.SYS` (`TLINK86`)

`tlink86` also accepts `elf32-i386` objects in its 16-bit `.CMD` / `.SYS` linker (`load_elf32`), routing `SHF_EXECINSTR` (or `.text`) into the TurboDOS **`Code`** segment and `.data`/`.rodata`/`.bss` into the **`Data`** segment, alongside standard TurboDOS `.O` objects (`STDSLAVE.O`, `STDMASTR.O`, etc.).

```asm
format ELF
use16

section '.text' executable
public print_msg16

print_msg16:
	mov	edx,msg16		; R_386_32 (32-bit operand; DX = 16-bit offset)
	mov	cl,9			; BDOS C_WRITESTR
	int	0xE0
	ret				; 16-bit near return (for 16-bit CALL callers)

section '.data' writeable
msg16 db 'Hello from FASM use16 ELF!',0Dh,0Ah,'$'
```

> [!IMPORTANT]
> **FASM `format ELF` relocation rule for `use16`:** FASM's ELF formatter emits **32-bit** relocations (`R_386_32`, `R_386_PC32`, `R_386_PLT32`), not `R_386_16` or `R_386_PC16`.
> - Cross-section data references and external calls in `use16` must therefore use 32-bit operands (`mov edx, sym` or `call dword ext_fn`), which execute with the `0x66` operand-size prefix on 80386+ CPUs (`tlink86` resolves `R_386_32` and `R_386_PC32` in 16-bit mode).
> - Match `call`/`ret` widths carefully: a standard 16-bit `.O` caller uses 16-bit `call` + `ret`, whereas `gcc -m16` (`.code16gcc`) uses 32-bit `call dword` (`calll`) + `retd` (`retl`).

Link 16-bit FASM ELF `.o` modules directly with `tlink86` (on host or native `TLINK86.CMD` / `TLINK86.386`):

```bash
tlink86 -o HELLO16.CMD start16.o mod16.o
# Or mix .O and .o inside a .GEN file:
tlink86 OSSLAVES.SYS
```

---

## 5. Worked Examples

### 5.1 Example 1: Minimal Standalone `.386` Program (`hello386.asm`)

[`hello386.asm`](hello386.asm) writes `FASM386_HELLO:OK` via `BDOS_C_WRITE` (`2`) and exits via `BDOS_P_TERM` (`0`):

```asm
; Minimal 32-bit .386 Hello World for TurboDOS 86 (FASM syntax)
; Assemble with: FASM HELLO386.ASM HELLO386.386

	format	binary as '386'
	use32

	db	'M','3','8','6'
	db	1, 32
	dw	0
	dd	0x00000100		; load_off
	dd	_img_end - 0x100	; img_size
	dd	_start			; entry_off
	dd	64			; min_kb
	dd	0, 0

	org	0x00000100

_start:
	mov	esi,msg
      .next:
	lodsb
	or	al,al
	jz	.done
	movzx	edx,al
	mov	eax,2			; BDOS C_WRITE
	int	0x30
	jmp	.next
      .done:
	xor	eax,eax			; BDOS P_TERM
	xor	edx,edx
	int	0x30

msg db 'FASM386_HELLO:OK',0Dh,0Ah,0

_img_end:
```

Assemble and run on a TurboDOS PC SMP AP:

```text
0A}FASM HELLO386.ASM HELLO386.386
0A}HELLO386
FASM386_HELLO:OK
```

### 5.2 Example 2: Hardware x87 FPU Calculation in `.386` Mode

This standalone `.386` program (`FPU386.ASM`) uses hardware x87 instructions (`fninit`, `fld`, `fmul`, `fadd`, `fistp`) to compute `round(3.14159265 * 1000.0)` and prints `PI*1000 = 3142`:

```asm
; FPU386.ASM — Hardware x87 FPU calculation in TurboDOS .386 Ring-3 mode
; Assemble: FASM FPU386.ASM FPU386.386

	format	binary as '386'
	use32

	db	'M','3','8','6'
	db	1, 32
	dw	0
	dd	0x00000100		; load_off
	dd	_img_end - 0x100	; img_size
	dd	_start			; entry_off
	dd	64			; min_kb
	dd	0, 0

	org	0x00000100

_start:
	fninit				; reset x87 FPU (CR0.EM=0, NE=1 set by MON32)
	fld	qword [pi_val]		; ST0 = 3.14159265
	fmul	dword [scale_val]	; ST0 = 3141.59265
	fadd	dword [half_val]	; ST0 = 3142.09265
	fistp	dword [result]		; store 32-bit integer (3142) & pop ST0

	mov	esi,msg_prefix
	call	print_str
	mov	eax,[result]
	call	print_u32
	mov	esi,msg_crlf
	call	print_str

	xor	eax,eax			; BDOS P_TERM
	xor	edx,edx
	int	0x30

print_str:
      .loop:
	lodsb
	or	al,al
	jz	.done
	movzx	edx,al
	mov	eax,2			; BDOS C_WRITE
	int	0x30
	jmp	.loop
      .done:
	ret

print_u32:
	mov	ecx,10
	xor	ebx,ebx
      .div_loop:
	xor	edx,edx
	div	ecx
	push	edx
	inc	ebx
	test	eax,eax
	jnz	.div_loop
      .emit_loop:
	pop	edx
	add	dl,'0'
	mov	eax,2
	int	0x30
	dec	ebx
	jnz	.emit_loop
	ret

pi_val     dq 3.14159265
scale_val  dd 1000.0
half_val   dd 0.5
msg_prefix db 'PI*1000 = ',0
msg_crlf   db 0Dh,0Ah,0

_img_end:

	rb	(-$) and 3
result	dd	?
_bss_end:
```

Assemble and run:

```text
0A}FASM FPU386.ASM FPU386.386
0A}FPU386
PI*1000 = 3142
```

### 5.3 Example 3: Multi-Module `format ELF` Assembly Called from C (`libc386`) and Linked with `TLINK86.386`

**1. Assembly module (`DOT32.ASM`):**

```asm
; DOT32.ASM — 32-bit cdecl dot product for libc386 + TLINK86.386
format ELF
use32

section '.text' executable

public dot_prod

; int dot_prod(const int *a, const int *b, int n)
; cdecl stack on entry: [esp+4]=a, [esp+8]=b, [esp+12]=n
dot_prod:
	push	ebx
	push	esi
	push	edi
	mov	esi,[esp+16]		; a
	mov	edi,[esp+20]		; b
	mov	ecx,[esp+24]		; n
	xor	eax,eax			; sum = 0
	test	ecx,ecx
	jle	.done
      .loop:
	mov	edx,[esi]
	imul	edx,[edi]
	add	eax,edx
	add	esi,4
	add	edi,4
	dec	ecx
	jnz	.loop
      .done:
	pop	edi
	pop	esi
	pop	ebx
	ret
```

**2. C caller (`MAIN.C`, using `libc386`):**

```c
#include <stdio.h>

extern int dot_prod(const int *a, const int *b, int n);

int main(void) {
    static const int a[4] = { 1, 2, 3, 4 };
    static const int b[4] = { 10, 20, 30, 40 };
    int r = dot_prod(a, b, 4);
    printf("dot_prod = %d\n", r);
    return 0;
}
```

**3. Build & link:**

Compile `MAIN.C` with `gcc` against [`tools/libc386/include`](../libc386/include) on the host (or copy prebuilt `CRT0_386.O`, `MAIN.O`, and `LIBC386.A` to TurboDOS), assemble `DOT32.ASM` natively with `FASM.386`, and link natively with `TLINK86.386`:

```bash
# On Linux host: compile C caller to ELF32 .o
gcc -Os -m32 -march=i386 -ffreestanding -nostdinc -nostdlib \
    -fno-pic -fno-pie -fno-builtin -fno-stack-protector \
    -fno-asynchronous-unwind-tables -fno-unwind-tables \
    -Wall -Wextra -std=c99 -Itools/libc386/include -c MAIN.C -o MAIN.O
```

```text
0A}FASM DOT32.ASM DOT32.O
0A}TLINK86 -m 256 -o DOTDEMO.386 CRT0_386.O MAIN.O DOT32.O LIBC386.A
0A}DOTDEMO
dot_prod = 300
```

---

## 6. Port Internals (`SYSTEM.INC` Callback Table) & Troubleshooting

### 6.1 `system.inc` Callback Contract

| Callback | Entry Registers | Exit / Effect | Backing `INT 0x30` Calls |
|---|---|---|---|
| `init_memory` | — | Initializes `stack_limit = TPA_HEAP_TOP`, `additional_memory..additional_memory_end` (`1/4`), `memory_start..memory_end` (`3/4`) | None (pure TPA arithmetic) |
| `exit_program` | `AL` = exit status | Closes handles `1..16`, sets exit code (`EDX = AL`), terminates process | `BDOS_P_CODE` (`108`), `BDOS_P_TERM` (`0`) |
| `get_environment_variable` | `ESI` = name, `EDI` = dst | No-op stub (`ret`); leaves `EDI` unchanged (empty env value) | None |
| `open` | `EDX` = ASCIIZ path | `CF=0, EBX` = handle `1..16` (or `CF=1`). Preserves `ECX, EDX, ESI, EDI, EBP` | `TDOS_GETCWD` (`233`), `TDOS_CHDIR` (`232`), `BDOS_F_OPEN` (`15`), `TDOS_GET_LEN` (`239`), `BDOS_F_SIZE` (`35`) |
| `create` | `EDX` = ASCIIZ path | Deletes existing file, creates new file, probes its length; `CF=0, EBX` = handle (or `CF=1`). Preserves `ECX, EDX, ESI, EDI, EBP` | `TDOS_GETCWD` (`233`), `TDOS_CHDIR` (`232`), `BDOS_F_DELETE` (`19`), `BDOS_F_MAKE` (`22`), `TDOS_GET_LEN` (`239`) |
| `close` | `EBX` = handle | Flushes dirty 128B buffer, commits `SLOT_SIZE_F` if modified, closes FCB; a failure ends the program with status `255`. Preserves `EBX..EBP` | `BDOS_F_DMAOFF` (`26`), `BDOS_F_WRITERAND` (`34`), `TDOS_SET_LEN` (`238`), `BDOS_F_CLOSE` (`16`) |
| `read` | `EBX` = handle, `EDX` = buf, `ECX` = count | `CF=0` if all bytes read, `CF=1` on EOF or short read. Preserves `EBX..EBP` | `BDOS_F_DMAOFF` (`26`), `BDOS_F_READRAND` (`33`), `BDOS_F_WRITERAND` (`34`) |
| `write` | `EBX` = handle, `EDX` = buf, `ECX` = count | `CF=0` ok, `CF=1` error; extends `SLOT_SIZE_F`. Preserves `EBX..EBP` | `BDOS_F_DMAOFF` (`26`), `BDOS_F_READRAND` (`33`), `BDOS_F_WRITERAND` (`34`) |
| `lseek` | `EBX` = handle, `EDX` = offset, `AL` = origin (`0`/`1`/`2`) | `CF=0, EAX` = new cursor (or `CF=1` if negative/invalid). Preserves `EBX..EBP` | None (in-slot `SLOT_POS` / `SLOT_SIZE_F`) |
| `display_string` | `ESI` = ASCIIZ string | Writes string to console via `out_char` | `BDOS_C_WRITE` (`2`) |
| `display_character` | `DL` = character | Writes single character via `out_char` | `BDOS_C_WRITE` (`2`) |
| `display_number` | `EAX` = unsigned 32-bit int | Prints decimal number via `display_character` | `BDOS_C_WRITE` (`2`) |
| `display_user_messages` | — | Flushes `display` messages and ensures trailing newline | `BDOS_C_WRITE` (`2`) |
| `display_block` | `ESI` = ptr, `ECX` = byte len | Emits `ECX` bytes via `out_char` and tracks `displayed_count` / `last_displayed` | `BDOS_C_WRITE` (`2`) |
| `fatal_error` | Stack: `[esp]` = msg ptr | Prints `error: <msg>.`, exits with code `0xFF` (`255`) | `BDOS_C_WRITE` (`2`), `BDOS_P_CODE` (`108`), `BDOS_P_TERM` (`0`) |
| `assembler_error` | Stack: `[esp]` = msg ptr, `current_line` | Prints file/line trace, source line, `processed:` tokens, `error: <msg>.`, exits with code `2` | File callbacks + `BDOS_C_WRITE` (`2`), `BDOS_P_CODE` (`108`), `BDOS_P_TERM` (`0`) |
| `make_timestamp` | — | Returns 64-bit Unix epoch seconds in `EDX:EAX` (preserves `EBX, ECX, ESI, EDI`) | `BDOS_T_GET` (`105`) |

Internal helpers in `system.inc`: `get_tod_seconds`, `out_char`, `prepare_path_fcb`, `restore_cwd`, `check_names`, `io_fatal`, `reinit_fcb_no_chdir`, `get_slot`, `alloc_slot`, `flush_slot`, and `load_sector`.

### 6.2 Troubleshooting

| Symptom / Topic | Cause & Resolution |
|---|---|
| **`error: out of memory.`** | Default heap is `-m 1280` KB; max usable heap in the 2 MB TPA is `TPA_HEAP_TOP - _bss_end` (`0x001E8000 - _bss_end`, ~1.8 MB). Pass `-m 1792` (or `-m 1850`) to claim all available TPA heap below the 96 KB stack guard. |
| **Too many open files / `open` fails** | `MAX_HANDLES = 16`. Deeply nested `include` chains combined with open output/symbol files cannot exceed 16 simultaneously open handles. |
| **8.3 paths & subdirectories** | Every name must fit 8.3 (`8` name chars + `3` ext chars) without `?` or `*`; a longer name is an error. Paths are uppercased and limited to 126 chars total. Subdirectory prefixes (`A:\SUB\FILE.ASM` or `sub/file.asm`) use `TDOS_GETCWD`/`TDOS_CHDIR` on FAT12/FAT16 and `tdfsd` drives; on plain CP/M drives (`TDOS_GETCWD != 0`), a path with a directory fails to open (`source file not found` or `write failed`). |
| **LF vs CRLF & `^Z` padding** | `out_char` converts bare `0x0A` (`\n`) to `0x0D 0x0A` (`\r\n`) without doubling if already preceded by `0x0D`. `assembler_error` stops echoing source lines at `0x0A`, `0x0D`, `0x1A` (`^Z`), or `0x00`. On FAT12/FAT16 and `tdfsd`, output binaries have exact byte lengths via `TDOS_SET_LEN` (`238`); on plain CP/M drives, sizes are multiples of 128 bytes (`F_SIZE * 128`). |
| **`-d name=val` case sensitivity** | TurboDOS `CMDINT38` uppercases the Base Page (`0x0080`) command tail and limits it to `125` characters, so `-d foo=bar` reaches `FASM.386` as `-D FOO=BAR`. |
| **Exit codes (`BDOS_P_CODE` `108`)** | `FASM.386` sets the process return code before `P_TERM`: `0` = success, `1` = invalid/missing CLI arguments (usage printed), `2` = assembly error (`assembler_error`), `255` (`0xFF`) = fatal runtime error (`fatal_error`, e.g., out of memory or file I/O failure). |
