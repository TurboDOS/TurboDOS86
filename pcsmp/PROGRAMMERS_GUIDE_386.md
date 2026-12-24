# TurboDOS 86 32-Bit Mode Programmer's Guide & API Reference

**Version 1.43-SMP / CP/M-386 Ring-3 Extension**

This manual describes the 32-bit flat protected-mode execution environment on TurboDOS 86 PC SMP Application Processors (`Alt-F1`–`Alt-F11`), the `.386` executable format, the open-source `tlink86` toolchain, and the complete `INT 0x30` system call interface—formatted in the style of the Software 2000 *TurboDOS Programmer's Guide*.

The TurboDOS manuals describe the same functions and the tools for programmers who only want to use them: see the [32-Bit Programmer's Guide](../docs/manuals/32-bit-programmers-guide/README.md). A change to a function or a tool belongs in both.

---

## Table of Contents

1. [Architecture & Execution Model](#1-architecture--execution-model)
2. [Command Resolution & Multi-Architecture Coexistence](#2-command-resolution--multi-architecture-coexistence)
3. [Executable Format (`M386`), Memory Map & Base Page](#3-executable-format-m386-memory-map--base-page)
4. [Developing & Building `.386` Programs](#4-developing--building-386-programs)
5. [System Call Calling Convention (`INT 0x30`)](#5-system-call-calling-convention-int-0x30)
6. [Standard CP/M & Concurrent DOS 386 Functions (`0`–`228`)](#6-standard-cpm--concurrent-dos-386-functions-0228)
7. [TurboDOS-386 Extended Functions (`230`–`248`)](#7-turbodos-386-extended-functions-230248)
8. [Worked Examples](#8-worked-examples)
9. [Fault Handling, Testing & Diagnostics](#9-fault-handling-testing--diagnostics)

---

## 1. Architecture & Execution Model

On a TurboDOS 86 PC SMP system, CPU 0 (the BSP) runs the 16-bit TurboDOS master (`OSMASTRS.SYS` or `OSMASTFT.SYS`), while each Application Processor (AP `1..11`, consoles `Alt-F1`–`Alt-F11`) runs under **`MON32`** (`pcsmp/mon32.asm`), a lightweight 32-bit Ring-0 monitor located at physical/linear `0x00100000`.

Each AP hosts two execution environments backed by its own hardware page directory (`CR3`):

| Mode | Privilege | Address Space | Purpose |
|---|---|---|---|
| **V86 Slave** (`VM=1`, `IOPL=3`) | Ring 3 (V86) | `0x00000`–`0xEFFFF` (private 958 KB) + `0xF0000`–`0xFFFFF` (IPC alias) | Standard 16-bit TurboDOS 86 slave (`OSSLAVES.SYS`), `.CMD` and `TPC3` `.EXE`/`.COM` programs |
| **32-Bit Flat Mode** (`VM=0`, `IOPL=0`) | Hardware Ring 3 | Private **2 MB flat TPA** (`0x00000000`–`0x001FFFFF` segment-relative; linear `0x00400000`–`0x005FFFFF`) | Native 32-bit `.386` applications (`CS=0x1B`, `DS=ES=FS=GS=SS=0x23`) |

### Key Properties
- **Hardware isolation:** `.386` programs execute at Ring 3 with `IOPL=0` and I/O ports blocked. Any CPU exception (`#DE`, `#UD`, `#GP`, `#PF`, etc.) is caught by `MON32`, reported with vector/EIP/error-code/CR2, and unwound cleanly back to the AP's `0A}` prompt without affecting the BSP or other APs.
- **Hardware x87 FPU support:** `MON32` explicitly enables and initializes the hardware x87 FPU (`CR0.EM=0, TS=0, MP=1, NE=1`, `fninit`) per AP upon startup, ensuring floating-point arithmetic in C, FASM, and Zig runs natively without emulation faults. The FPU state is reset at program start: every `.386` program begins with an empty register stack, status word 0 and control word `0x037F` (all exceptions masked), and keeps its own FPU state across BDOS calls. `MON32` resets the FPU again when the program ends (`BDOS 0` or a fault). x87 errors raised in 8086 code are cleared and ignored.
- **Zero-copy per-AP isolation:** AP `k` (`1..11`) maps its private 2 MB Ring-3 TPA to physical `0x01000000 + (k - 1) * 0x00200000`. Multiple APs run `.386` programs concurrently without address-space conflicts.
- **Resident & transient loaders:**
  - **Resident (`LOD386.A` + `CMDINT38.A` in `OSSLAVES.SYS`):** Launches `.386` programs directly from the `0A}` prompt with zero transient TPA wrapper overhead, dispatching `INT 0x30` directly through `LCLUSR` `CINTRY#`.
  - **Transient (`CPM386.CMD`):** Supports explicit invocation (`CPM386 PROG [args...]`) with the identical `INT 0x30` ABI, useful on slave images that do not link `LOD386`.
- **16-bit 386+ `.CMD` alternative:** Programs compiled with `gcc -m16` (`.code16gcc`) can also be linked as standard `.CMD` files using `tlink86` with a pure-8086 `FLAGS` CPU guard (see `tools/tlink86/crt0_16.s` and `TLINK86.CMD`), allowing 32-bit C code to run on the BSP master or standalone 386 nodes without `MON32`.

---

## 2. Command Resolution & Multi-Architecture Coexistence

In a heterogeneous TurboDOS network (Z80, 8086/80186/80286, 80386 BSP, and 386+ PC SMP APs sharing `A:`–`J:`), **`CMDINT38.A`** enforces strict extension separation so older processors never attempt to load a 32-bit binary:

| Node Capability | Blank Extension (`0A}prog [args]`) Search Order (per drive: logged drive, then `SRHDRV`) | Explicit Extension |
|---|---|---|
| **PC SMP AP (`CHK386# != 0`)** | **`.386` -> `.CMD` -> `.EXE`** | `.386` runs natively via `LOD386`; `.CMD` runs via `P_LOAD`; `.EXE` runs via `TPC3.CMD` |
| **BSP Master / 16-bit node (`CHK386# == 0`)** | **`.CMD` -> `.EXE`** (zero extra opens for `.386`) | `.386` prints `386 execution not supported`; `.CMD` runs via `P_LOAD`; `.EXE` runs via `TPC3.CMD` |
| **Z80 / CP/M-80 node** | **`.COM`** | Unaffected; `.COM` is never auto-launched as MS-DOS by `CMDINT38` |

### Practical Consequences
- **Side-by-side deployment:** Place both `TLINK86.386` and `TLINK86.CMD` on `A:`. Typing `0A}tlink86` automatically runs `TLINK86.386` on any PC SMP AP and `TLINK86.CMD` on the BSP master or 16-bit slaves. Typing `0A}tlink86.cmd` on an AP forces the 16-bit binary.
- **MS-DOS `.EXE` and `.COM`:** `.EXE` (`MZ`) files launch transparently from `0A}` via `TPC3.CMD`. MS-DOS `.COM` files are launched via `TPC3 <name>` or from inside `TPC3`'s `A:\>` DOS shell (leaving `.COM` unambiguous for Z80 nodes and `TZ80`).
- **16-bit `MPMSUP` support:** Both `OSSLAVES.SYS` and `OSMASTRS.SYS`/`OSMASTFT.SYS` link `MPMSUP` (`C-134..142`, `C-153`, `C-159..161`), enabling MP/M and Concurrent DOS `INT 0xE0` calls for 16-bit `.CMD` binaries alongside the 32-bit `.386` environment.

---

## 3. Executable Format (`M386`), Memory Map & Base Page

### 3.1 `.386` File Header (`M386` v1, 32 bytes)

Every `.386` file begins with a 32-byte little-endian header compatible with CP/M-386:

| Offset | Size | Field | Description |
|---:|---:|---|---|
| `0x00` | 4 | `magic` | ASCII `"M386"` (`0x3638334D`) |
| `0x04` | 1 | `version` | Format version (`1`) |
| `0x05` | 1 | `hdr_size` | Header size in bytes (`32`; valid range `32..127`) |
| `0x06` | 2 | `flags` | Reserved (`0`) |
| `0x08` | 4 | `load_off` | TPA load offset (standard: `0x00000100`) |
| `0x0C` | 4 | `img_size` | Initialized image size in bytes (`load_off + img_size < 0x001F0000`) |
| `0x10` | 4 | `entry_off` | Initial `EIP` offset inside TPA (standard: `0x00000100`) |
| `0x14` | 4 | `min_kb` | Minimum TPA required in KB (`<= 2048`) |
| `0x18` | 8 | `reserved` | Zero-filled (`0`) |

Immediately following `hdr_size` bytes is the raw flat 32-bit binary image (`img_size` bytes).

### 3.2 Ring-3 TPA Memory Map (Segment-Relative Offsets)

All Ring-3 segment registers (`CS=0x1B`, `DS=ES=FS=GS=SS=0x23`) have base linear address `0x00400000` and limit `2 MB` (`0x001FFFFF`):

| Offset Range | Size | Contents |
|---|---|---|
| `0x00000000` – `0x000000FF` | 256 B | CP/M-386 Base Page (zeroed, then populated at `0x5C..0xFF`) |
| `0x00000100` – `0x00000100 + img_size - 1` | `img_size` | Loaded code (`.text._start`, `.text*`), `.rodata*`, `.data*` |
| `img_end` – `_end` | `.bss` | Zero-initialized data (first 1 MB of TPA is pre-zeroed before load) |
| `_end` – `0x001EFFFF` | Free | Application heap / static buffers (up to ~1.9 MB) |
| `0x001F0000` – `0x001FFFF0` | 64 KB | Default Ring-3 stack (initial `ESP = 0x001FFFF0`, grows downward) |

### 3.3 Base Page Layout (`0x00000000`–`0x000000FF`)

| Offset | Size | Field | Description |
|---:|---:|---|---|
| `0x00`–`0x5B` | 92 B | Reserved | Zero-filled |
| `0x5C`–`0x6B` | 16 B | `FCB1` | First command-line filename argument parsed by `CMDINT38` |
| `0x6C`–`0x7B` | 16 B | `FCB2` | Second command-line filename argument parsed by `CMDINT38` |
| `0x7C`–`0x7F` | 4 B | Reserved | Zero-filled |
| `0x80` | 1 B | `TAIL_LEN` | Length of command tail (`0..125`) |
| `0x81`–`0xFF` | 127 B | `TAIL` | Uppercased command tail (NUL-terminated; also default DMA buffer at `0x00000080`) |

---

## 4. Developing & Building `.386` Programs

### 4.1 Freestanding C Header (`tdos386.h`)

Include [tools/tlink86/tdos386.h](../tools/tlink86/tdos386.h) for all Concurrent DOS 386 and TurboDOS-386 BDOS constants, structure definitions, and the inline `tdos_bdos(func, info)` wrapper.

Place your program entry point in `.text._start` so `tlink86` places it at TPA offset `0x00000100`:

```c
__attribute__((section(".text._start")))
void _start(void) {
    /* ... */
    tdos_bdos(0, 0); /* Function 0: P_TERM */
}
```

> **Note:** Always terminate via `tdos_bdos(0, 0)` (do not `return` off the initial stack frame).

### 4.2 Compiling & Linking with `gcc` + `tlink86`

No GNU `ld`, linker script, `objcopy`, or `mk386` is needed—`tlink86` links standard `elf32-i386` `.o` files directly into a ready-to-run `.386` binary (and runs self-hosted on a PC SMP AP as `TLINK86.386`):

```bash
# Compile freestanding 32-bit i386 object
gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin \
    -fno-pic -fno-pie -fno-stack-protector -nostdlib \
    -Wall -Wextra -Itools/tlink86 -c hello.c -o hello.o

# Link directly into HELLO.386 (requesting 256 KB min_kb)
tools/tlink86/tlink86 -m 256 -o HELLO.386 hello.o
```

Assembly objects from GNU `as --32`, NASM (`-f elf32`), or FASM (`format ELF`) link identically. `tlink86` automatically lays out `.text._start` -> `.text*` -> `.rodata*` -> `.data*` -> `.bss*`/`COMMON`, synthesizes `__bss_start` and `_end`, resolves `R_386_32`/`R_386_PC32`/`R_386_PLT32`/`R_386_GOT32X`, and prepends the 32-byte `M386` header.

### 4.3 Self-Hosted Linking on TurboDOS 86

On any PC SMP AP (`Alt-F1`–`Alt-F11`), `TLINK86.386` runs natively from `0A}`:

```text
0A}tlink86 -m 256 -o hello.386 hello.o
0A}hello
```

### 4.4 Toolchains & Runtime Libraries

The repository includes complete toolchains and runtime SDKs for developing `.386` applications in C, FASM assembly, and Zig:

- **[`tools/libc386/`](../tools/libc386/PROGRAMMERS_GUIDE.md)** — Freestanding C99 runtime library (`crt0_386.o`, `libc386.a`, 14 self-contained 8.3 headers including `stdio.h`, `stdlib.h`, `string.h`, and `tdos386.h`). Supports static archive linking, heap allocation, and byte-exact file I/O.
- **[`tools/fasm386/`](../tools/fasm386/PROGRAMMERS_GUIDE.md)** — Native self-hosting port of Flat Assembler (`FASM.386`, ~108 KB binary) supporting `format ELF` 32-bit relocatable objects, built-in memory management, and byte-exact I/O caching.
- **[`tools/zig386/`](../tools/zig386/PROGRAMMERS_GUIDE.md)** — Zig 0.13/0.14 cross-compiling SDK (`tdos386.zig`) and `zig build-obj` / `zig cc` pipeline for building high-performance `.386` applications and archives.
- **[`tools/tlink86/`](../tools/tlink86/README.md)** — Open-source zero-libc linker supporting Unix static archives (`.a`), dynamic ELF32 section tables (supporting `-ffunction-sections`), and byte-exact I/O via `TDOS_GET_LEN` (`239`) / `TDOS_SET_LEN` (`238`).

---

## 5. System Call Calling Convention (`INT 0x30`)

All 32-bit OS services are invoked via software interrupt **`INT 0x30`**:

| Register | Direction | Meaning |
|---|---|---|
| `EAX` | Entry | Function number (`0`–`248`) |
| `EDX` | Entry | Scalar parameter (8/16/32-bit value) or **flat 32-bit TPA pointer** to FCB / buffer / request structure |
| `EAX` | Exit | Return value (zero-extended 16-bit result from BDOS/TurboDOS; `0x0000FFFF` on unsupported function or invalid pointer) |

All other general-purpose registers (`EBX`, `ECX`, `EDX`, `ESI`, `EDI`, `EBP`, `ESP`) and segment registers are preserved across `INT 0x30`.

### Inline C Wrapper (`tdos386.h`)

```c
static inline uint32_t tdos_bdos(uint32_t func, uint32_t info) {
    uint32_t ret;
    __asm__ volatile ("int $0x30"
                      : "=a"(ret)
                      : "a"(func), "d"(info)
                      : "memory", "cc");
    return ret;
}
```

### Alignment with Concurrent DOS 386
Where a service matches a standard Digital Research CP/M-86, MP/M-86, CP/M 3, or Concurrent DOS 386 BDOS call (`0`–`46`, `104`, `105`, `108`, `141`, `142`, `150`, `163`), TurboDOS 86 uses the **exact Digital Research function number**. Services unique to TurboDOS (node serial/privilege, full allocation info, FAT12/FAT16 hierarchical directory calls, `TPCSUP` byte-exact file lengths/range locks, `T-41` multi-processor RPC, and Ethernet frames) reside in `230`–`244`.

---

## 6. Standard CP/M & Concurrent DOS 386 Functions (`0`–`228`)

### Quick Reference Table

| Dec | Hex | Name | Backing Call | Entry (`EDX`) | Exit (`EAX`) |
|---:|:---:|---|---|---|---|
| `0` | `00h` | `P_TERM` | Exit to `WARMST` | Ignored | Does not return |
| `1` | `01h` | `C_READ` | `C-1` | `0` | Character in `AL` (echoed) |
| `2` | `02h` | `C_WRITE` | `C-2` | Character in `DL` | `0` |
| `3` | `03h` | `A_READ` | `C-3` | `0` | Auxiliary char in `AL` |
| `4` | `04h` | `A_WRITE` | `C-4` | Character in `DL` | `0` |
| `5` | `05h` | `L_WRITE` | `C-5` | Character in `DL` | `0` |
| `6` | `06h` | `C_RAWIO` | `C-6` | `0xFF` input / `0xFE` status / char | Status or char in `AL` |
| `9` | `09h` | `C_WRITESTR` | `C-2` loop | Ptr to `'$'`-terminated string | `0` |
| `10` | `0Ah` | `C_READSTR` | `C-10` | Ptr to `[maxlen, retlen, chars...]` (max 125) | `0` (`0xFFFF` on bad ptr) |
| `11` | `0Bh` | `C_STAT` | `C-11` | `0` | `0` none / non-zero ready |
| `12` | `0Ch` | `S_BDOSVER` | Static | `0` | `0x2022` (CP/M-386 / 2.2) |
| `13` | `0Dh` | `DRV_ALLRESET` | `C-13` | `0` | `0` |
| `14` | `0Eh` | `DRV_SET` | `C-14` | Drive `0..15` (`A:`–`P:`) | `0` ok / `0xFF` err |
| `15` | `0Fh` | `F_OPEN` | `C-15` | Ptr to 36-byte FCB | `0..3` ok / `0xFF` err (FCB updated) |
| `16` | `10h` | `F_CLOSE` | `C-16` | Ptr to 36-byte FCB | `0..3` ok / `0xFF` err |
| `17` | `11h` | `F_SFIRST` | `C-17` | Ptr to 36-byte FCB (`?` wildcards) | `0..3` dir index / `0xFF` none (128 B copied to DMA) |
| `18` | `12h` | `F_SNEXT` | `C-18` | Ignored | `0..3` dir index / `0xFF` none (128 B copied to DMA) |
| `19` | `13h` | `F_DELETE` | `C-19` | Ptr to 36-byte FCB | `0..3` ok / `0xFF` err |
| `20` | `14h` | `F_READ` | `C-20` | Ptr to 36-byte FCB | `0` ok / non-zero EOF (128 B copied to DMA) |
| `21` | `15h` | `F_WRITE` | `C-21` | Ptr to 36-byte FCB | `0` ok / non-zero err (reads 128 B from DMA) |
| `22` | `16h` | `F_MAKE` | `C-22` | Ptr to 36-byte FCB | `0..3` ok / `0xFF` err |
| `23` | `17h` | `F_RENAME` | `C-23` | Ptr to 36-byte rename FCB (`+0` old, `+16` new) | `0..3` ok / `0xFF` err |
| `24` | `18h` | `DRV_LOGINVEC` | `C-24` | `0` | 16-bit bitmask of logged drives |
| `25` | `19h` | `DRV_GET` | `C-25` | `0` | Current default drive (`0..15`) |
| `26` | `1Ah` | `F_DMAOFF` | Internal | 32-bit TPA DMA address (default `0x00000080`) | `0` |
| `28` | `1Ch` | `DRV_SETRO` | `C-28` | `0` | `0` |
| `29` | `1Dh` | `DRV_ROVEC` | `C-29` | `0` | 16-bit bitmask of R/O drives |
| `30` | `1Eh` | `F_ATTRIB` | `C-30` | Ptr to 36-byte FCB (`F1'`=R/O, `F2'`=SYS, `F3'`=ARC) | `0..3` ok / `0xFF` err |
| `31` | `1Fh` | `DRV_DPB` | `C-31` | Ptr to 16-byte destination buffer | `0` (16-byte DPB copied to buffer) |
| `32` | `20h` | `F_USERNUM` | `C-32` | `0xFF` get, or `0..31` set | Current user number (`0..31`) |
| `33` | `21h` | `F_READRAND` | `C-33` | Ptr to 36-byte FCB (`R0..R2` = record #) | `0` ok / non-zero err (128 B copied to DMA) |
| `34` | `22h` | `F_WRITERAND` | `C-34` | Ptr to 36-byte FCB (`R0..R2` = record #) | `0` ok / non-zero err (reads 128 B from DMA) |
| `35` | `23h` | `F_SIZE` | `C-35` | Ptr to 36-byte FCB | `0` ok (24-bit record count in `FCB[33..35]`) |
| `36` | `24h` | `F_RANDREC` | `C-36` | Ptr to 36-byte FCB | `0` (`FCB[33..35]` updated from seq pos) |
| `37` | `25h` | `DRV_RESET` | `C-37` | 16-bit drive reset mask | `0` |
| `40` | `28h` | `F_WRITEZF` | `C-40` | Ptr to 36-byte FCB (`R0..R2` = record #) | `0` ok / non-zero err |
| `42` | `2Ah` | `F_LOCK` | `C-42` | Ptr to 36-byte FCB (random record #) | `0` ok / error code |
| `43` | `2Bh` | `F_UNLOCK` | `C-43` | Ptr to 36-byte FCB (random record #) | `0` ok / error code |
| `46` | `2Eh` | `DRV_SPACE` | `C-46` | Drive `0..15` | `0` ok (24-bit free 128 B records at `DMA[0..2]`) |
| `104` | `68h` | `T_SET` | `T-9` | Ptr to 5-byte `tdos_time_t` | `0` ok / `0xFFFF` err |
| `105` | `69h` | `T_GET` | `T-10` | Ptr to 5-byte `tdos_time_t` | `0` ok |
| `108` | `6Ch` | `P_CODE` | Internal | `0xFFFF` get, else 16-bit return code | Current code (on get) or `0` (on set) |
| `141` | `8Dh` | `P_DELAY` | `T-2` | Tick count (`0` = yield, ~50 Hz on APs) | `0` |
| `142` | `8Eh` | `P_DISPATCH` | `T-2` (`0`) | Ignored (`0`) | `0` |
| `150` | `96h` | `P_CLI` | `T-18` | Ptr to ASCIIZ CLI command (or `0` to cancel) | `0` ok / error code |
| `163` | `A3h` | `S_OSVER` | Static | `0` | `0x2001` (CP/M-386 0.1) |
| `221` | `DDh` | `BDOS_CON_CLEAR` | `C-9` ANSI | `0` | `0` (emits `ESC[2J ESC[H`) |
| `228` | `E4h` | `BDOS_MEM_LAYOUT` | Static | Ptr to 36-byte `cpm_memlayout` | `0` (`+20`=`0x400000`, `+24`=`0x5F0000`, `+28`=`0x600000`) |

### Detailed Reference — Key Concurrent DOS 386 Calls

#### Function 42 (`2Ah`) — `F_LOCK` (Lock Record)
- **Entry:** `EAX = 42`, `EDX = ptr` to 36-byte opened FCB with random record number in `FCB[33..35]`.
- **Exit:** `EAX = 0` on success; non-zero TurboDOS error/conflict code otherwise.
- **Backing call:** TurboDOS `C-42` (`LKRFCN`).
- **Notes:** Locks the record at `R0..R2` against conflicting updates from other APs or network clients on CP/M/`tdfsd` drives. For FAT16 byte-range locks, see Function `240` (`TDOS_LOCK_RANGE`).

#### Function 43 (`2Bh`) — `F_UNLOCK` (Unlock Record)
- **Entry:** `EAX = 43`, `EDX = ptr` to 36-byte opened FCB with random record number in `FCB[33..35]`.
- **Exit:** `EAX = 0` on success; non-zero on error.
- **Backing call:** TurboDOS `C-43` (`FRRFCN`).

#### Function 46 (`2Eh`) — `DRV_SPACE` (Get Drive Free Space)
- **Entry:** `EAX = 46`, `EDX = drive` (`0` = `A:`, `1` = `B:`, ..., `15` = `P:`).
- **Exit:** `EAX = 0`. Writes a 24-bit little-endian count of free **128-byte records** into bytes `0..2` of the current Ring-3 DMA buffer (set via Function `26`).
- **Backing call:** TurboDOS `C-46` (`DFSFCN` -> `T-19`).
- **Notes:** Multiply the 24-bit record count by `128` for free bytes (or divide by `8` for free KB). For total capacity and block size in addition to free space, see Function `231` (`TDOS_ALLOC_INFO`).

#### Function 104 (`68h`) — `T_SET` (Set System Date and Time)
- **Entry:** `EAX = 104`, `EDX = ptr` to 5-byte packed `tdos_time_t`:
  ```c
  typedef struct {
      uint16_t days; /* +0: CP/M days since 31-Dec-1977 (1 = 1-Jan-1978) */
      uint8_t  hour; /* +2: binary hours 0..23 */
      uint8_t  min;  /* +3: binary minutes 0..59 */
      uint8_t  sec;  /* +4: binary seconds 0..59 */
  } __attribute__((packed)) tdos_time_t;
  ```
- **Exit:** `EAX = 0` on success; `0xFFFF` on invalid pointer.
- **Backing call:** TurboDOS `T-9` (`SDTFCN`), automatically converting `days + 0x2ACE` to TurboDOS's 31-Dec-1947 Julian date epoch.

#### Function 105 (`69h`) — `T_GET` (Get System Date and Time)
- **Entry:** `EAX = 105`, `EDX = ptr` to 5-byte `tdos_time_t`.
- **Exit:** `EAX = 0`. Fills `tdos_time_t` in binary (CP/M 1978 epoch).
- **Backing call:** TurboDOS `T-10` (`RDTFCN`), automatically subtracting `0x2ACE` from `JDATE`.

#### Function 141 (`8Dh`) — `P_DELAY` (Delay Process)
- **Entry:** `EAX = 141`, `EDX = ticks` (16-bit tick count; `0` yields immediately).
- **Exit:** `EAX = 0` after the delay elapses.
- **Backing call:** TurboDOS `T-2` (`DPFCN` / `DELAY`).
- **Notes:** Suspends the AP's local-user process cleanly on `DLYSPH` rather than busy-waiting, allowing `IDLEPC` to halt the virtual CPU and letting network/console tasks run. On PC SMP APs, the LAPIC timer ticks at 50 Hz (~20 ms/tick).

#### Function 142 (`8Eh`) — `P_DISPATCH` (Call Dispatcher / Yield)
- **Entry:** `EAX = 142`, `EDX = 0`.
- **Exit:** `EAX = 0`.
- **Backing call:** TurboDOS `T-2` with `DX = 0`.

#### Function 150 (`96h`) — `P_CLI` (Send Command Line to CLI)
- **Entry:** `EAX = 150`, `EDX = ptr` to NUL-terminated ASCII command string (max 126 characters), or `EDX = 0` to cancel any queued command line.
- **Exit:** `EAX = 0` on success; non-zero error code or `0xFFFF` on bad pointer.
- **Backing call:** TurboDOS `T-18` (`SCLFCN`).
- **Notes:** Queues the command line in `CMDINT38`. When the `.386` program exits normally via Function `0` (`P_TERM`), `CMDINT38` immediately executes the queued command (which may be a `.386`, `.CMD`, or `.EXE` program, or multiple commands separated by `\`). Prefix the string with `\` for quiet execution (suppresses prompt/echo).

---

## 7. TurboDOS-386 Extended Functions (`230`–`248`)

All structures below are defined in [tools/tlink86/tdos386.h](../tools/tlink86/tdos386.h).

---

### Function 230 (`E6h`) — `TDOS_NODE_INFO` (Return OS Version, Serial & Privilege)

- **Backing call:** TurboDOS `T-12` (`ROUFCN`)
- **Entry:** `EAX = 230`, `EDX = ptr` to 8-byte `tdos_nodeinfo_t`:
  ```c
  typedef struct {
      uint16_t origin;  /* +0: TurboDOS origin number */
      uint16_t unit;    /* +2: TurboDOS unit / serial number */
      uint8_t  version; /* +4: OS version (0x14 = TurboDOS 1.4x) */
      uint8_t  priv;    /* +5: privilege flags (0x80 = privileged log-on) */
      uint16_t rsvd;    /* +6: 0 */
  } tdos_nodeinfo_t;
  ```
- **Exit:** `EAX = 0` on success (struct populated).
- **Description:** Returns the node's TurboDOS version, license serial (`origin`/`unit`), and current privilege status.

---

### Function 231 (`E7h`) — `TDOS_ALLOC_INFO` (Return Drive Allocation Info)

- **Backing call:** TurboDOS `T-19` (`RAVFCN`)
- **Entry:** `EAX = 231`, `EDX = ptr` to 8-byte `tdos_allocinfo_t`:
  ```c
  typedef struct {
      uint8_t  drv;        /* +0: IN: 0..15 (A:..P:), or 0xFF = current logged drive;
                                  OUT: resolved drive 0..15 */
      uint8_t  blksiz;     /* +1: OUT: block size code (3=1K, 4=2K, 5=4K, 6=8K, 7=16K) */
      uint8_t  dirblks;    /* +2: OUT: directory blocks */
      uint8_t  rsvd;       /* +3: 0 */
      uint16_t total_blks; /* +4: OUT: total allocation blocks */
      uint16_t free_blks;  /* +6: OUT: free allocation blocks (0xFFFF if unknown) */
  } tdos_allocinfo_t;
  ```
- **Exit:** `EAX = 0` on success; `0xFFFF` on bad pointer.
- **Description:** Queries full allocation metadata for any local CP/M, FAT12/FAT16, or `tdfsd` network drive. Unlike `DRV_SPACE` (`46`), this returns both total and free block counts without disturbing the caller's DMA pointer.

---

### Function 232 (`E8h`) — `TDOS_CHDIR` (Change Working Directory)

- **Backing call:** TurboDOS `T-41` module `"FATDIR  "`, subfunction `0` (`DOCHDR`)
- **Entry:** `EAX = 232`, `EDX = ptr` to NUL-terminated ASCII path (max 127 bytes), with optional `"X:"` drive prefix (e.g., `"\\SUBDIR"`, `".."`, `"O:\\SRC\\TOOLS"`). If no drive prefix is given, the current logged drive is used.
- **Exit:** `EAX = 0` on success; `0x00FF` if the target drive does not support `FATDIR` or the directory does not exist.
- **Description:** Changes the calling AP's independent per-node working directory on a FAT12/FAT16 or `tdfsd` drive. Each AP console and the BSP maintain separate `CWDTAB` entries per drive, so concurrent `CHDIR` calls on different APs do not interfere.

---

### Function 233 (`E9h`) — `TDOS_GETCWD` (Get Working Directory)

- **Backing call:** TurboDOS `T-41` module `"FATDIR  "`, subfunction `1` (`DOGTWD`)
- **Entry:** `EAX = 233`, `EDX = ptr` to 128-byte `tdos_cwd_t`:
  ```c
  typedef struct {
      uint8_t drv;       /* +0: IN: 0 = current drive, 1..16 = A:..P:;
                                OUT: resolved drive 1..16 */
      uint8_t rsvd[3];   /* +1..3: 0 */
      char    path[124]; /* +4: OUT: NUL-terminated path (e.g. "\" or "\SUBDIR") */
  } tdos_cwd_t;
  ```
- **Exit:** `EAX = 0` on success; `0x00FF` on error or non-FAT drive.
- **Description:** Retrieves the calling node's current directory string for the specified drive.

---

### Function 234 (`EAh`) — `TDOS_MKDIR` (Create Directory)

- **Backing call:** TurboDOS `T-41` module `"FATDIR  "`, subfunction `3` (`DOMKD`)
- **Entry:** `EAX = 234`, `EDX = ptr` to NUL-terminated ASCII path (optional `"X:"` drive prefix).
- **Exit:** `EAX = 0` on success; `0x00FF` on error (already exists, invalid path, disk full, or non-FAT drive).
- **Description:** Creates a new subdirectory on a FAT12/FAT16 or `tdfsd` drive.

---

### Function 235 (`EBh`) — `TDOS_RMDIR` (Remove Directory)

- **Backing call:** TurboDOS `T-41` module `"FATDIR  "`, subfunction `4` (`DORMD`)
- **Entry:** `EAX = 235`, `EDX = ptr` to NUL-terminated ASCII path (optional `"X:"` drive prefix).
- **Exit:** `EAX = 0` on success; `0x00FF` on error (not empty, the current directory of a processor, not found, root directory, or non-FAT drive).
- **Description:** Removes an empty subdirectory on a FAT12/FAT16 or `tdfsd` drive.

---

### Function 236 (`ECh`) — `TDOS_OPEN_LEN` (Open File with 32-Bit Byte Length)

- **Backing call:** TurboDOS `T-44` (`TOFFCN` in `TPCSUP.A` / `FATTOF` in `FATMGR.A`)
- **Entry:** `EAX = 236`, `EDX = ptr` to 36-byte FCB:
  - Set `FCB[32]` (`CR`) = `1` for **read-only** open (`CH = 0x01`), or `0` (default) for **shared read/write** open (`CH = 0x05`).
- **Exit:** `EAX = 0` on success (`0x00FF` or error code on failure). On success, the exact **32-bit little-endian byte length** is written into `FCB[32..35]` (`CR, R0, R1, R2`).
- **Notes:** Before beginning sequential reads (`F_READ 20`) after `TDOS_OPEN_LEN`, reset `FCB[32] = 0` (`CR = 0`). On FAT16 drives, partial final records are padded with `0x1A` (`^Z`) past the exact byte length.

---

### Function 237 (`EDh`) — `TDOS_MAKE_LEN` (Create File with 32-Bit Byte Length)

- **Backing call:** TurboDOS `T-45` (`TMFFCN` in `TPCSUP.A` / `FATTMF` in `FATMGR.A`)
- **Entry:** `EAX = 237`, `EDX = ptr` to 36-byte FCB.
- **Exit:** `EAX = 0` on success (file created in shared RW mode with 32-bit byte length initialized to `0`); non-zero on error.
- **Notes:** Pair with `F_WRITE`/`F_WRITERAND` and Function `238` (`TDOS_SET_LEN`) before `F_CLOSE` to persist byte-exact file lengths on FAT12/FAT16 drives without 128-byte CP/M padding.

---

### Function 238 (`EEh`) — `TDOS_SET_LEN` (Set Exact 32-Bit File Length)

- **Backing call:** TurboDOS `T-48` (`SFLFCN` in `TPCSUP.A` / `FATSFL` in `FATMGR.A`)
- **Entry:** `EAX = 238`, `EDX = ptr` to 36-byte **opened** FCB with the desired 32-bit little-endian byte length placed in `FCB[32..35]`.
- **Exit:** `EAX = 0` on success; `0x00FF` on error.
- **Description:** Sets the file's exact byte length in `FATMGR`/`TPCSUP` (committed to the FAT directory entry on `F_CLOSE`). Setting length to `0` truncates and frees the file's cluster chain on FAT drives.

---

### Function 239 (`EFh`) — `TDOS_GET_LEN` (Read Exact 32-Bit File Length)

- **Backing call:** TurboDOS `T-49` (`RFLFCN` in `TPCSUP.A` / `FATRFL` in `FATMGR.A`)
- **Entry:** `EAX = 239`, `EDX = ptr` to 36-byte **opened** FCB.
- **Exit:** `EAX = 0` on success, with the 32-bit little-endian byte length written into `FCB[32..35]`; `0x00FF` on error.

---

### Function 240 (`F0h`) — `TDOS_LOCK_RANGE` (Byte-Range Lock / Unlock)

- **Backing call:** TurboDOS `T-46` (`TLRFCN`, lock) or `T-47` (`TFRFCN`, unlock)
- **Entry:** `EAX = 240`, `EDX = ptr` to 16-byte `tdos_lock_t`:
  ```c
  typedef struct {
      uint32_t fcb_ptr; /* +0:  Ring-3 pointer to opened 36-byte FCB */
      uint32_t offset;  /* +4:  32-bit byte offset */
      uint32_t length;  /* +8:  32-bit byte length (0 = no-op) */
      uint32_t unlock;  /* +12: 0 = lock (T-46), non-zero = unlock (T-47) */
  } tdos_lock_t;
  ```
- **Exit:** `EAX = 0` on success; non-zero conflict/error code otherwise.

---

### Function 241 (`F1h`) — `TDOS_USER_FUNC` (Network-Routable `T-41` User-Defined Function RPC)

- **Backing call:** TurboDOS `T-41` (`EXTFCN` / `USRSUP` / `NETREQ` `USRFCN2`)
- **Entry:** `EAX = 241`, `EDX = ptr` to 20-byte `tdos_usrfn_t`:
  ```c
  typedef struct {
      uint8_t  route_ch; /* +0:  CH routing byte (see table below) */
      uint8_t  func_bl;  /* +1:  BL function # (0 = lookup 8-byte module name in buf) */
      uint8_t  arg_bh;   /* +2:  BH extra parameter */
      uint8_t  rsvd;     /* +3:  0 */
      uint16_t dx;       /* +4:  DX input (or 16-bit target node addr if route_ch == 0xFE) */
      uint16_t ax_out;   /* +6:  OUT: returned AX */
      uint16_t bx_out;   /* +8:  OUT: returned BX */
      uint16_t cx_out;   /* +10: OUT: returned CX */
      uint16_t dx_out;   /* +12: OUT: returned DX */
      uint16_t rsvd2;    /* +14: reserved */
      uint32_t buf_ptr;  /* +16: optional Ring-3 ptr to 128-byte in/out buffer (0 = none) */
  } tdos_usrfn_t;
  ```
- **Exit:** `EAX = ax_out` (`0xFFFF` on bad Ring-3 pointer). `ax_out`, `bx_out`, `cx_out`, `dx_out`, and (if `buf_ptr != 0`) the 128-byte buffer at `buf_ptr` are updated with the remote or local module's response.

#### `route_ch` Routing Modes (`NETREQ.A` `USRFCN2`)

| Constant (`tdos386.h`) | Value | Destination Processor |
|---|---:|---|
| `TDOS_ROUTE_LOCAL` | `0x00` | Local AP slave's own `USRSUP` registry |
| `TDOS_ROUTE_DRV(d)` | `0x10 + d` | Processor owning drive `d` (`0..15` = `A:`–`P:`) |
| `TDOS_ROUTE_PTR(p)` | `0x20 + p` | Processor owning printer `p` (`0..15`) |
| `TDOS_ROUTE_QUE(q)` | `0x30 + q` | Processor owning queue `q` (`0..15`) |
| `TDOS_ROUTE_NODE` | `0xFE` | Explicit 16-bit TurboDOS network node address in `dx` (e.g., `0x0200` BSP, `0x0202` AP2, `0x0101` `tdfsd`) |
| `TDOS_ROUTE_SERVER` | `0xFF` | Default destination server (`DEFDID`, i.e., BSP master) |

#### Module Discovery & Invocation Protocol (`USRSUP.A`)
1. **Discover base function number (`func_bl = 0`):** Put the 8-byte space-padded module name (e.g., `"FATDIR  "`, `"MYMOD   "`) in the 128-byte buffer at `buf_ptr`, set `func_bl = 0` and `route_ch`, and call `TDOS_USER_FUNC`.
   - Returns `AL = base_fn` (`1..255`) if the module is registered on the target processor, or `AL = 0` if absent.
2. **Invoke subfunction `N` (`func_bl = base_fn + N`):** Place any 128-byte request payload in `buf_ptr`, set `arg_bh`/`dx`, and call `TDOS_USER_FUNC`. All four 16-bit registers (`ax_out..dx_out`) and the modified 128-byte buffer return to Ring 3.

---

### Functions 242–244 (`F2h`–`F4h`) — Ethernet Frames (`TDOS_NET_CTL`, `TDOS_NET_RECV`, `TDOS_NET_SEND`)

One program on one AP can use the machine's virtio-net card for IPv4 (`0x0800`) and ARP (`0x0806`) frames, next to the `tdfsd` traffic on the same card and with the same MAC address. `MON32` answers these calls itself, so they return the 32-bit values below and do not pass through TurboDOS.

Every call takes `EDX = ptr` to a 32-byte block, which must lie completely inside the 2 MB TPA, as must the frame it points to.

| Function | Block | Does |
|---|---|---|
| `242` `TDOS_NET_CTL` | `tdos_net_t` | `op` 0 = status, 1 = claim, 2 = release. Fills in the clock, MAC address, owner and counters each time (not after `NET_ENONE` or `NET_EPARM`) |
| `243` `TDOS_NET_RECV` | `tdos_netio_t` | Copies the next frame to `buf` (`len` at least 1514). Returns its length, or 0 for none. With `wait` = 1 it first halts the CPU until a frame, a clock tick (20 ms) or another interrupt |
| `244` `TDOS_NET_SEND` | `tdos_netio_t` | Sends `len` bytes (14 to 1514) from `buf`. The source address is always replaced with the card's, and short frames are padded with zeros to 60 bytes |

| Result | Value | Meaning |
|---|---:|---|
| `NET_ENONE` | -1 | No interface: not a virtio-net card, or a PXE boot |
| `NET_EBUSY` | -2 | Another AP's program has it (`owner` says which) |
| `NET_EOWNER` | -3 | This program has not claimed it |
| `NET_EPARM` | -4 | Bad pointer, length, `op` or frame type |
| `NET_EFULL` | -5 | The last frame is not sent yet: try again |

- **Claim:** frames that arrive while nobody has claimed the interface are dropped. The claim ends with the program, whether it exits, faults or is aborted, and when its AP is reset.
- **Lost frames:** there are 128 receive buffers. A frame that finds all of them full is lost and counted in `dropped`, so a program must keep calling `243`. The counters are 16-bit and run on from one program to the next.
- **While a program waits in `243`**, TurboDOS on its AP does not run. Call function `11` (`C_STAT`) now and then to notice a key.

```c
static tdos_net_t net;
static tdos_netio_t io;
static uint8_t frame[NET_MAXF];

net.op = 1;                                     /* claim */
if ((int)tdos_bdos(TDOS_NET_CTL, (uint32_t)&net) == 0)
    while (!(tdos_bdos(11, 0) & 0xFF)) {        /* until a key */
        io.buf = (uint32_t)frame; io.len = NET_MAXF; io.wait = 1;
        int len = (int)tdos_bdos(TDOS_NET_RECV, (uint32_t)&io);
        if (len > 0) handle(frame, len);
    }
```

`pcsmp/tests/netecho.c` is a complete example.

### Functions 245–247 (`F5h`–`F7h`) — Console of Another AP (`TDOS_CON_CTL`, `TDOS_CON_READ`, `TDOS_CON_WRITE`)

The program that has claimed the network interface (function `242`) can take the console of other APs away from the machine's screen or serial port: it reads what those APs print and types for them. This is meant for a Telnet server. `MON32` answers these calls itself, with the same rules for pointers as functions 242–244.

| Function | Block | Does |
|---|---|---|
| `245` `TDOS_CON_CTL` | `tdos_con_t` | `op` 0 = status, 1 = claim, 2 = release the console of AP `ap`. Fills in `owner`, `ready`, `up` and `self` each time (not after `NET_EPARM`) |
| `246` `TDOS_CON_READ` | `tdos_conio_t` | Moves what AP `ap` has printed to `buf`, at most `len` bytes. Returns how many, 0 = nothing |
| `247` `TDOS_CON_WRITE` | `tdos_conio_t` | Gives AP `ap` up to `len` bytes from `buf` as typed. Returns how many it took, 0 = its buffer is full |

| Result | Value | Meaning |
|---|---:|---|
| `NET_EBUSY` | -2 | Another AP's program has this console |
| `NET_EOWNER` | -3 | This program has not claimed the console, or (claim) the network interface |
| `NET_EPARM` | -4 | Bad pointer, length or `op`, AP not 1 to 11, or a claim of the program's own AP |
| `CON_EDOWN` | -6 | Claim: that AP is not running |
| `CON_EWAIT` | -7 | The machine's own console has not let go yet, or the AP is being reset: try again |

- **Claim:** the console driver on the BSP lets go at its next poll, normally within a clock tick. Until then `ready` is 0 and `246` and `247` return `CON_EWAIT`. Status is open to every program.
- **Lost or held output:** each direction has a buffer of 255 characters. When the program does not read, the AP waits in its next console output and nothing is lost.
- **End:** consoles go back when the program releases them, releases the network interface, exits, faults or is aborted, and when its AP is reset. A reset of the claimed AP does not end the claim.
- **The machine's console** shows `[This console is in use by Telnet]` and `[Telnet has released this console]`. Keys typed there in between are lost.

```c
static tdos_con_t con;
static tdos_conio_t io;

con.op = 1; con.ap = 2;                         /* claim AP 2; net is claimed already */
int r = (int)tdos_bdos(TDOS_CON_CTL, (uint32_t)&con);
while (r == 0 && !con.ready) {                  /* until the driver has let go */
    con.op = 0;
    r = (int)tdos_bdos(TDOS_CON_CTL, (uint32_t)&con);
}
```

`pcsmp/tests/contake.c` is a complete example.

### Function 248 (`F8h`) — Bytes to and from the Host of a Virtual Machine (`TDOS_HOST`)

One program on one AP can exchange bytes with the host that runs the machine, over a serial port of the virtual machine. It is meant for a guest agent, for example that of Proxmox (`agent: type=isa`). `MON32` answers this call itself, with the same rules for pointers as functions 242–244: `EDX = ptr` to a `tdos_host_t` of 32 bytes.

| `op` | Does |
|---|---|
| `0` `HOST_OPEN` | Opens COM port `port` (1 to 4) with 115200 bits/s, 8N1, and empties its FIFOs. Returns 0 |
| `1` `HOST_CLOSE` | Gives the port back. Returns 0 |
| `2` `HOST_READ` | Moves waiting bytes to `buf`, at most `len` and at most `HOST_MAX` (16). Returns how many, 0 = nothing |
| `3` `HOST_WRITE` | Sends up to `len` bytes from `buf`, at most `HOST_MAX`. Returns how many it took, 0 = the last ones are not sent yet: try again |

| Result | Value | Meaning |
|---|---:|---|
| `NET_ENONE` | -1 | Open: the machine is not QEMU, or it has no such port |
| `NET_EBUSY` | -2 | Open: another AP's program has a port open |
| `NET_EOWNER` | -3 | This program has not opened a port |
| `NET_EPARM` | -4 | Bad pointer, length, `op` or port number |

- **Only in QEMU:** at the start `SMPMAIN` looks for QEMU's name (`BOCHS `) in the ACPI tables. Without it, on every real PC and in QEMU with `acpi=off`, every open returns `NET_ENONE` and no COM port is read or written.
- **No waiting:** the call returns at once, and the port gives no interrupts. A program must read often enough and do something else in between, for example call function `243` with `wait` = 1.
- **The console's port:** do not open a port that TurboDOS uses itself, such as `COM1` with the serial console. Nothing checks this.
- **End:** the port is given back when the program closes it, exits, faults or is aborted, and when its AP is reset. Bytes that wait in it are lost at the next open.

```c
static tdos_host_t h;
static uint8_t buf[HOST_MAX];

h.op = HOST_OPEN; h.port = 2;
if ((int)tdos_bdos(TDOS_HOST, (uint32_t)&h) == 0) {
    h.op = HOST_READ; h.buf = (uint32_t)buf; h.len = HOST_MAX;
    int n = (int)tdos_bdos(TDOS_HOST, (uint32_t)&h);        /* 0 = nothing yet */
}
```

`pcsmp/tests/hostecho.c` is a complete example.

---

## 8. Worked Examples

### 8.1 Minimal Hello World & Node Info (C)

```c
#include <stdint.h>
#include "tdos386.h"

static void puts_(const char *s) {
    while (*s) {
        if (*s == '\n') tdos_bdos(2, '\r');
        tdos_bdos(2, (uint8_t)*s++);
    }
}

__attribute__((section(".text._start")))
void _start(void) {
    tdos_nodeinfo_t ni;
    tdos_bdos(TDOS_NODE_INFO, (uint32_t)&ni);
    puts_("Hello from 32-bit Ring-3 TurboDOS 86!\n");
    tdos_bdos(0, 0);
}
```

### 8.2 Writing a Byte-Exact File on FAT16

```c
static uint8_t fcb[36];
static uint8_t dma[128];

void write_exact_hello(void) {
    for (int i = 0; i < 36; i++) fcb[i] = 0;
    const char *n = "HELLO   TXT";
    for (int i = 0; i < 11; i++) fcb[1 + i] = (uint8_t)n[i];

    tdos_bdos(19, (uint32_t)fcb);               /* F_DELETE old file */
    if ((tdos_bdos(TDOS_MAKE_LEN, (uint32_t)fcb) & 0xFFu) != 0) return;

    const char *msg = "Exact 21-byte file!\r\n"; /* 21 bytes */
    for (int i = 0; i < 128; i++) dma[i] = 0;
    for (int i = 0; i < 21; i++) dma[i] = (uint8_t)msg[i];

    tdos_bdos(26, (uint32_t)dma);               /* F_DMAOFF */
    tdos_bdos(21, (uint32_t)fcb);               /* F_WRITE (128B record) */

    *(uint32_t *)&fcb[32] = 21u;                /* exact byte length */
    tdos_bdos(TDOS_SET_LEN, (uint32_t)fcb);     /* T-48 SFLFCN */
    tdos_bdos(16, (uint32_t)fcb);               /* F_CLOSE (commits size=21) */
}
```

### 8.3 Calling a `T-41` User Function on Another Processor

```c
static uint8_t rpc_buf[128];

int call_remote_module(uint16_t target_node, const char name8[8], uint8_t subfn) {
    for (int i = 0; i < 128; i++) rpc_buf[i] = 0;
    for (int i = 0; i < 8; i++) rpc_buf[i] = (uint8_t)name8[i];

    tdos_usrfn_t uf = {
        .route_ch = TDOS_ROUTE_NODE, /* 0xFE: explicit network address in dx */
        .func_bl  = 0,               /* 0 = lookup module by 8-byte name */
        .dx       = target_node,     /* e.g. 0x0200 (BSP) or 0x0202 (AP2) */
        .buf_ptr  = (uint32_t)rpc_buf
    };
    uint8_t base = (uint8_t)(tdos_bdos(TDOS_USER_FUNC, (uint32_t)&uf) & 0xFFu);
    if (base == 0) return -1;        /* module not registered on target */

    uf.func_bl = (uint8_t)(base + subfn);
    uf.dx      = target_node;
    return (int)(tdos_bdos(TDOS_USER_FUNC, (uint32_t)&uf) & 0xFFFFu);
}
```

### 8.4 Minimal NASM / FASM 32-Bit Assembly Program

```nasm
; Assemble: nasm -f elf32 hello.asm -o hello.o
; Link:     tlink86 -m 64 -o HELLO.386 hello.o
bits 32
section .text._start
global _start
_start:
    mov     eax, 9          ; C_WRITESTR ('$' terminated)
    mov     edx, msg
    int     0x30
    xor     eax, eax        ; P_TERM
    xor     edx, edx
    int     0x30

section .rodata
msg: db "Hello from 32-bit NASM!", 13, 10, "$"
```

---

## 9. Fault Handling, Testing & Diagnostics

### 9.1 Hardware Exception Reports
If a `.386` binary triggers a CPU fault (e.g., an address outside the 2 MB TPA, `#GP` vector `0Dh`, or `#PF` vector `0Eh` under QEMU without KVM, which does not check segment limits; divide-by-zero `#DE` vector `00h`, invalid opcode `#UD` vector `06h`, or privileged/I/O instruction `#GP` vector `0Dh`), `MON32` aborts the Ring-3 task and `LOD386`/`CPM386` prints:

```text
CP/M-386 exception 0Eh at EIP=00000142 Err=00000004 CR2=00600000
```

`CR2` is a linear address (TPA offset + `0x00400000`) and is meaningful for vector `0Eh` only. A null pointer does not fault, because TPA offset 0 is the base page.

An x87 exception that a program has unmasked is reported the same way, as vector `10h` (`#MF`), at its next waiting FPU instruction; the FPU is reset, so the next program is not affected. One still pending when the program calls `BDOS 0` is discarded.

Control returns immediately to the AP's `0A}` prompt without corrupting V86 RAM, the BSP master, or any other AP.

### 9.2 Automated Stress Test Suite (`STRES386.386`)
The repository includes a 12-suite API & filesystem stress test in [pcsmp/tests/stress386.c](tests/stress386.c) (built by `pcsmp/tests/build.sh`):

```text
0E}stres386 0           ; 11 suites on CP/M or tdfsd drive
0O}e:stres386 0 fat cli ; 12 suites on FAT16 + P_CLI command chaining
```

For multi-CPU SMP stress testing, launch `STRES386 1`, `STRES386 2`, `STRES386 3` (or with `FAT`) concurrently on `Alt-F1`, `Alt-F2`, and `Alt-F3`—each AP uses isolated filenames (`ST1_*`, `ST2_*`, `ST3_*`) and independent per-node FAT directories (`\ST1D1\SUB2`, etc.).

### 9.3 x87 State Regression Tests
`pcsmp/tests/build.sh` also builds [fpu386.c](tests/fpu386.c) (`FPU386.386`) and [fpuv86.asm](tests/fpuv86.asm) (`FPUV86.COM`):

```text
0A}fpu386      ; run twice: both must print FPU386 PASS
0A}fpu386 mf   ; must end with "exception 10h"; fpu386 must still pass after it
0A}fpuv86      ; 8086 code with pending x87 errors: FPUV86 PASS
```

It also builds [holdfat.c](tests/holdfat.c) (`HOLDFAT.386`), which checks that a file's new length survives when another AP opens it. Log each AP on to the FAT drive as user 0 and make it the default drive:

```
holdfat w      ; AP 1: writes 64 records, prints READY and waits for a key
holdfat p      ; AP 2: must print records=64; then press Enter on AP 1
holdfat c      ; AP 3: must print records=128 good=128
```

[holddel.c](tests/holddel.c) (`HOLDDEL.386`) deletes, renames or replaces a file that another AP has open. With `holddel m` waiting on AP 1, run `holddel y` on AP 2 (it deletes the file and makes another), then press Enter on AP 1: AP 1 must report `werr=64` and a non-zero `read0`, and `holddel r y` must show `records=32 A=0 B=32`. After `holddel n` (rename) instead of `y`, AP 1 must report `werr=0` and `read0=0`. `holddel l` deletes its own open file: it must report `DEL rc=0`, and `fsck.fat -n` on the disk image must then find no lost clusters. The source lists the other cases.

[bigfat.c](tests/bigfat.c) (`BIGFAT.386`) checks the size, directory entry and record numbers of a large file made on the PC, as described in the source. `bigfat big8 dat 65537` must end with `PASS`. FCB functions reach the first 1,048,576 records (128 MB) of a file; beyond that, random access returns error 6 and sequential access stops.

[farfat.c](tests/farfat.c) (`FARFAT.386`) writes one record far past the end of a new file. `farfat 1048576` makes a 128 MB file; if the drive has no room for it, the write must fail and leave `size=1`.
