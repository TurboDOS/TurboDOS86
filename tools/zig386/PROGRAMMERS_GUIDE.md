# TurboDOS 86 Zig & `zig cc` `.386` Programmer's Guide

**Target Environment:** TurboDOS 86 PC SMP Application Processors (`LOD386.A` / `CPM386.CMD`, `MON32` Ring-3 flat 32-bit mode)  
**SDK Compatibility:** Zig `0.13` and `0.14` (`-target x86-freestanding -mcpu=i386`)  
**Related Manuals:** [TurboDOS 86 32-Bit Mode Programmer's Guide (`INT 0x30` ABI)](../../pcsmp/PROGRAMMERS_GUIDE_386.md) | [Quick Start (`README.md`)](README.md) | [`libc386` C99 Runtime](../libc386/README.md) | [`tlink86` Linker](../tlink86/README.md)

---

## Table of Contents

1. [Overview & Toolchain Architecture](#1-overview--toolchain-architecture)
2. [Compiler Flags & Build Patterns](#2-compiler-flags--build-patterns)
3. [Startup, Memory & Allocators](#3-startup-memory--allocators)
4. [Complete `tdos386.zig` API Reference](#4-complete-tdos386zig-api-reference)
5. [Worked Examples](#5-worked-examples)
6. [Gotchas & Troubleshooting](#6-gotchas--troubleshooting)

---

## 1. Overview & Toolchain Architecture

TurboDOS 86 PC SMP Application Processors (`Alt-F1`–`Alt-F11`) run under `MON32` (`pcsmp/mon32.asm`), which executes `.386` executables in a hardware-isolated, flat 2 MB Ring-3 Transient Program Area (TPA, segment-relative `0x00000000`–`0x001FFFFF`, `CS=0x1B`, `DS=ES=FS=GS=SS=0x23`). All OS requests go through software interrupt `INT 0x30` with `EAX = func` and `EDX = info`.

### Why Zig Cross-Compiles Cleanly to `.386`

Zig includes LLVM and `lld`/clang built in as a single self-contained cross-compiler binary, requiring no external cross-gcc or binutils installation:

```text
  myapp.zig (+ tdos386.zig)
        │  zig build-obj -target x86-freestanding -mcpu=i386 ...
        ▼
  myapp.o (standard ELF32 relocatable object, EM_386)
        │  tlink86 -o MYAPP.386 myapp.o   (host or native TLINK86.386)
        ▼
  MYAPP.386 (32-byte M386 header + flat binary loaded at TPA 0x00000100)
```

- **No GNU `ld`, linker script, or `objcopy`:** `tlink86` reads standard `elf32-i386` `.o` objects and static `.a` archives directly, lays out sections starting at `0x00000100`, resolves relocations, synthesizes `__bss_start` and `_end`, and prepends the 32-byte `M386` header.
- **Zero OS dependencies at compile time:** Because `-target x86-freestanding` emits pure freestanding `i386` object code, Zig's `std` library primitives (`std.mem`, `std.io.GenericWriter`, `std.heap.FixedBufferAllocator`, `std.fmt`, etc.) work out of the box without libc or host OS headers.

See [README.md](README.md#getting-zig-013-or-014) for how to get Zig 0.13 or 0.14 (ziglang.org or the PyPI `ziglang` package) and how to pass it to `build.sh` as `ZIG`.

### Zig 0.13 vs. 0.14 Compatibility

Between Zig 0.13 and Zig 0.14, `std.builtin.CallingConvention` renamed the C calling convention tag from `.C` to `.c`. [`tdos386.zig`](tdos386.zig) detects the active tag at comptime:

```zig
const has_lower_c = blk: {
    for (std.meta.fields(std.builtin.CallingConvention)) |f| {
        if (std.mem.eql(u8, f.name, "c")) break :blk true;
    }
    break :blk false;
};

pub const c_callconv: std.builtin.CallingConvention = if (has_lower_c) .c else .C;
```

Use `callconv(tdos.c_callconv)` on any exported C-ABI symbols if you need cross-compatibility across both Zig 0.13 and 0.14.

### `tlink86` Dynamic Section & Archive Support

`tools/tlink86/tlink86.c` implements a dedicated 32-bit ELF32 linker (`link_cpm386`) tailored for `.386` binaries:

- **Dynamic per-object section tables:** `o->sec_vma` and `o->sec_grp` are dynamically allocated according to each object's `e_shnum` (`o->shnum`), so large Zig compilation units with many sections are handled without a fixed per-object section cap.
- **Object & symbol capacity:** Up to `MAX_386_OBJS` (`256`) object files (including pulled-in archive members) and `MAX_SYMS32` (`8192`) global/weak symbols per link.
- **Static archive (`.a`) resolution:** Understands standard `!<arch>\n` archives (skipping `/ `, `// `, `/SYM64/`, and CP/M 128-byte trailing NUL padding) and performs iterative fixed-point archive member resolution for undefined symbols—allowing `zig cc` programs to link directly against `tools/libc386/libc386.a`.
- **Supported ELF32 relocations:** `R_386_NONE` (`0`), `R_386_32` (`1`), `R_386_PC32` (`2`), `R_386_PLT32` (`4`), plus `R_386_GOT32X` (`43`) relaxation (`call *sym@GOT` -> `67 E8 rel32` and `jmp *sym@GOT` -> `E9 rel32 90`).
- **Section layout order:** `.text._start` (placed at `0x00000100`) -> `.text*` (`SHF_EXECINSTR`) -> `.rodata*` (read-only `SHF_ALLOC`) -> `.data*` (`SHF_WRITE`) -> 16-byte aligned `__bss_start` -> `.bss*` (`SHT_NOBITS`) -> `SHN_COMMON` -> 16-byte aligned `_end`.

### `MON32` Hardware x87 FPU Support

During per-AP initialization in `pcsmp/mon32.asm`, `MON32` explicitly enables the hardware x87 FPU before entering V86/Ring-3 execution:

- Clears `CR0.EM` (bit 2) and `CR0.TS` (bit 3).
- Sets `CR0.MP` (bit 1) and `CR0.NE` (bit 5).
- Executes `fninit`.

Hardware x87 floating-point instructions emitted by `-mcpu=i386` therefore execute directly in Ring 3 without `#NM` faults (see [Section 6](#6-gotchas--troubleshooting) for software runtime caveats on float formatting).

---

## 2. Compiler Flags & Build Patterns

### Required `zig build-obj` Flags

Compile Zig entry files with:

```bash
zig build-obj -target x86-freestanding -mcpu=i386 -OReleaseSmall \
    -fno-PIC -fno-PIE -fno-stack-check -fstrip \
    myapp.zig -femit-bin=myapp.o
```

| Flag | Why It Is Required |
|---|---|
| `-target x86-freestanding` | Targets 32-bit x86 ELF32 with no host OS runtime assumptions. |
| `-mcpu=i386` | Restricts instruction selection to baseline 80386 instructions (no SSE/MMX/CMOV assumptions). |
| `-OReleaseSmall` | Minimizes binary size and strips debug/safety/panic bloat that would inflate the `.386` image and pull in unsupported runtime symbols. |
| `-fno-PIC -fno-PIE` | Forces static non-PIC addressing (`R_386_32`, `R_386_PC32`, `R_386_PLT32`) rather than GOT/PIC data relocations. |
| `-fno-stack-check` | Prevents LLVM from emitting OS-specific stack probe helper calls (e.g. `__stack_chk_fail` / `___chkstk_ms`). |
| `-fstrip` | Drops DWARF debug info sections, keeping `.o` objects compact and fast to link (important when copying `.o` files to FAT16/CP/M drives or linking via `TLINK86.386` inside a 2 MB TPA). |

### Multi-File Zig Modules

The simplest and idiomatic Zig pattern is a **single compilation unit**: put `tdos386.zig` and your own `.zig` files in the same directory (or pass `--dep` / `-M` module mappings) and `@import` them from your root file:

```zig
const std = @import("std");
const tdos = @import("tdos386.zig");
const parser = @import("parser.zig");

comptime {
    tdos.exportStart(main);
}
```

Compiling just the root file with `zig build-obj` emits a single `.o` file containing all `@import`ed Zig modules, ready for `tlink86 -o MYAPP.386 myapp.o`.

If you link **multiple `.o` files** (for example, combining Zig `.o` objects with C `.o` objects from `zig cc` or assembly `.o` objects from NASM/GNU `as`):

- **Exactly one** object must define `_start` in `.text._start` (either via `tdos.exportStart(main)` in Zig or `crt0_386.o` in C).
- Auxiliary Zig `.o` modules omit `tdos.exportStart(...)` and export C-ABI functions with `export fn myHelper(...) callconv(tdos.c_callconv) ...`.
- Watch out for duplicate symbol definitions of `memcpy`, `memset`, and `memmove` if both `tdos.exportStart` and `libc386.a` (`string.c`) are linked together—for mixed Zig + `libc386` builds, let `crt0_386.o` + `libc386.a` own `_start` and `memcpy`/`memset`/`memmove`, and omit `tdos.exportStart` from the Zig module.

### Compiling C99 with `zig cc` and `libc386.a`

`zig cc` can target `.386` in two ways:

1. **Minimal freestanding C (no libc, using `../tlink86/tdos386.h`):**

   ```bash
   zig cc -target x86-freestanding -mcpu=i386 -Os -ffreestanding \
       -fno-builtin -fno-pic -fno-pie -fno-stack-protector -nostdlib \
       -I../tlink86 -c myapp.c -o myapp.o

   ../tlink86/tlink86 -o MYAPP.386 myapp.o
   ```

2. **Full C99 + POSIX/stdio runtime using `tools/libc386`:**

   Build `libc386.a` and `crt0_386.o` first (with `make -C ../libc386`, or compile `../libc386/src/*.c` with `zig cc`), then compile and link your C99 source:

   ```bash
   zig cc -target x86-freestanding -mcpu=i386 -Os -ffreestanding \
       -nostdinc -nostdlib -fno-pic -fno-pie -fno-builtin \
       -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables \
       -std=c99 -I../libc386/include -c app.c -o app.o

   ../tlink86/tlink86 -m 512 -o APP.386 \
       ../libc386/crt0_386.o app.o ../libc386/libc386.a
   ```

### Linking on Host vs. Linking Natively Inside TurboDOS (`TLINK86.386`)

- **Host linking (`tools/tlink86/tlink86`):** Fastest workflow during development.
  ```bash
  ../tlink86/tlink86 -o HELLO.386 hello.o
  ```
- **Self-hosted linking on a TurboDOS AP (`TLINK86.386`):** Copy your cross-compiled `.o` file(s) (using 8.3 uppercase filenames, e.g., `HELLO.O`, `LIBC386.A`, `CRT0386.O`) onto a TurboDOS drive and invoke `TLINK86`:
  ```text
  0A}TLINK86 -o HELLO.386 HELLO.O
  0A}HELLO
  ```
  Pass `-v` to `tlink86` for verbose section/symbol diagnostics or `-m <kb>` to override the `min_kb` field in the `M386` header.

---

## 3. Startup, Memory & Allocators

### TPA Memory Map

Every `.386` binary runs inside a private 2 MB segment-relative address space:

| Address Range | Size | Purpose |
|---|---:|---|
| `0x00000000` – `0x000000FF` | 256 B | CP/M-386 Base Page (`0x5C` `FCB1`, `0x6C` `FCB2`, `0x80` `TAIL_LEN`, `0x81..` `TAIL`; also default BDOS DMA) |
| `0x00000100` – `img_end - 1` | `img_size` | `.text._start`, `.text*`, `.rodata*`, `.data*` |
| `__bss_start` – `_end - 1` | `.bss` | Zero-initialized data (16-byte aligned boundaries synthesized by `tlink86`) |
| `_end` – `0x001E7FFF` | up to ~1.9 MB | Free application heap exposed by `tdos.heapSlice()` (`HEAP_TOP = 0x001E8000`) |
| `0x001E8000` – `0x001EFFFF` | 32 KB | Safety headroom guard below the default stack |
| `0x001F0000` – `0x001FFFF0` | 64 KB | Ring-3 stack (`ESP` initialized to `0x001FFFF0`, grows downward) |

### Startup Sequence (`exportStart` & `zeroBss()`)

Adding the top-level comptime block:

```zig
comptime {
    tdos.exportStart(main);
}
```

generates and forces retention of:

1. **`_start()` in `.text._start`:** Placed at `0x00000100` (`entry_off`) by `tlink86`.
2. **`zeroBss()`:** Clears `[__bss_start .. _end)` byte-by-byte with volatile writes. (Although `LOD386`/`CPM386` pre-zeros the first 1 MB of TPA, calling `zeroBss()` guarantees `.bss` is clean even if your image grows past 1 MB or is re-entered.)
3. **Dispatch to `mainFn()`:** Supports three signatures:
   - `fn () void` — runs `mainFn()`, then calls `tdos.exit()`.
   - `fn () noreturn` — runs `mainFn()` directly (your function must call `tdos.exit()`).
   - `fn () anyerror!void` (any error-union returning `void`) — catches errors, prints `"Unhandled error: <name>\n"` to the console, and calls `tdos.exit()`.
4. **Clean termination via `exit()`:** Never `return` from `_start` off the bottom of the stack; `exportStart` always ends by looping on `bdos(P_TERM, 0)` (`INT 0x30`, `EAX = 0`).

### Heap Allocation (`heapSlice()` + `FixedBufferAllocator`)

`tdos.heapSlice()` computes the contiguous slice `[_end .. 0x001E8000)` (returning an empty slice `0..0` if `&_end >= 0x001E8000`). Because `HEAP_TOP` stops at `0x001E8000`, your heap never collides with the 64 KB Ring-3 stack (`0x001F0000..0x001FFFF0`) and preserves an extra 32 KB stack headroom buffer (`0x001E8000..0x001EFFFF`).

Wire it directly to Zig's `std.heap.FixedBufferAllocator`:

```zig
const heap = tdos.heapSlice();
var fba = std.heap.FixedBufferAllocator.init(heap);
const alloc = fba.allocator();

const buf = try alloc.alloc(u8, 4096);
defer alloc.free(buf);
```

### Freestanding `memcpy`, `memset`, `memmove`

Because `zig build-obj` links without `compiler_rt` or `libc`, LLVM may lower slice copies, `@memset`, or struct assignments into external calls to `memcpy`, `memset`, and `memmove`. `exportStart` exports volatile-safe C-ABI implementations of all three functions automatically so `std` containers and slice operations link cleanly with `tlink86`.

---

## 4. Complete `tdos386.zig` API Reference

### 4.1 Calling Convention & Low-Level `INT 0x30` Primitives

| Symbol | Signature / Value | Description |
|---|---|---|
| `c_callconv` | `std.builtin.CallingConvention` | Resolves to `.c` on Zig 0.14+ and `.C` on Zig 0.13. |
| `bdos` | `pub inline fn bdos(func: u8, info: u32) u32` | Executes `int $0x30` with `EAX = func`, `EDX = info`; returns `EAX` (clobbers `"memory"`, `"cc"`). |
| `exit` | `pub fn exit() noreturn` | Calls `bdos(P_TERM, 0)` (`INT 0x30`, `EAX = 0`) in an endless loop so execution never falls off `_start`. |

### 4.2 Standard CP/M & Concurrent DOS 386 Constants (`0..228`)

All constants below are `pub const ...: u8`:

| Constant | Value | Meaning (`EDX` / `EAX`) |
|---|---:|---|
| `P_TERM` | `0` | Exit to `WARMST` (does not return) |
| `C_READ` | `1` | Read console character (echoed) -> `AL` |
| `C_WRITE` | `2` | Write console character in `DL` |
| `A_READ` | `3` | Read auxiliary character -> `AL` |
| `A_WRITE` | `4` | Write auxiliary character in `DL` |
| `L_WRITE` | `5` | Write list/printer character in `DL` |
| `C_RAWIO` | `6` | Direct console I/O (`0xFF`=in, `0xFE`=stat, else out) |
| `C_WRITESTR` | `9` | Write `'$'`-terminated string at `EDX` |
| `C_READSTR` | `10` | Buffered console read into `[maxlen, retlen, ...]` |
| `C_STAT` | `11` | Console status (`0`=none, non-zero=ready) |
| `S_BDOSVER` | `12` | BDOS version (`0x2022` = CP/M-386 / 2.2) |
| `DRV_ALLRESET` | `13` | Reset all disk drives |
| `DRV_SET` | `14` | Select drive `0..15` (`A:`..`P:`) |
| `F_OPEN` | `15` | Open file via 36-byte `Fcb` at `EDX` |
| `F_CLOSE` | `16` | Close file via 36-byte `Fcb` at `EDX` |
| `F_SFIRST` | `17` | Search for first matching directory entry |
| `F_SNEXT` | `18` | Search for next matching directory entry |
| `F_DELETE` | `19` | Delete file(s) matching `Fcb` at `EDX` |
| `F_READ` | `20` | Sequential read 128-byte record to DMA |
| `F_WRITE` | `21` | Sequential write 128-byte record from DMA |
| `F_MAKE` | `22` | Create file via 36-byte `Fcb` at `EDX` |
| `F_RENAME` | `23` | Rename file (`+0` old FCB, `+16` new FCB) |
| `DRV_LOGINVEC` | `24` | Return 16-bit login vector |
| `DRV_GET` | `25` | Return current default drive (`0..15`) |
| `F_DMAOFF` | `26` | Set 32-bit TPA DMA address (default `0x0080`) |
| `DRV_SETRO` | `28` | Set current drive read-only |
| `DRV_ROVEC` | `29` | Return 16-bit read-only drive vector |
| `F_ATTRIB` | `30` | Set file attributes (`F1'`=R/O, `F2'`=SYS, `F3'`=ARC) |
| `DRV_DPB` | `31` | Copy 16-byte DPB to buffer at `EDX` |
| `F_USERNUM` | `32` | Get (`0xFF`) or set (`0..31`) user number |
| `F_READRAND` | `33` | Random read 128-byte record (`r0..r2`) to DMA |
| `F_WRITERAND` | `34` | Random write 128-byte record (`r0..r2`) from DMA |
| `F_SIZE` | `35` | Compute file size in 128-byte records (`r0..r2`) |
| `F_RANDREC` | `36` | Set random record field from sequential position |
| `DRV_RESET` | `37` | Reset drives in 16-bit mask |
| `F_WRITEZF` | `40` | Write random with zero fill |
| `F_LOCK` | `42` | `C-42`: Lock record at FCB `r0..r2` |
| `F_UNLOCK` | `43` | `C-43`: Unlock record at FCB `r0..r2` |
| `DRV_SPACE` | `46` | `C-46`: 24-bit free 128B records -> `DMA[0..2]` |
| `T_SET` | `104` | `T-9`: Set system date/time (`*CdosDateTime`) |
| `T_GET` | `105` | `T-10`: Get system date/time (`*CdosDateTime`) |
| `P_CODE` | `108` | Get (`0xFFFF`) or set program return code |
| `P_DELAY` | `141` | `T-2`: Delay in ticks (~50 Hz on APs; `0`=yield) |
| `P_DISPATCH` | `142` | `T-2`: Voluntary dispatcher yield |
| `P_CLI` | `150` | `T-18`: Queue ASCIIZ command line (or `0` to cancel) |
| `S_OSVER` | `163` | OS version word (`0x2001` = CP/M-386) |
| `CON_CLEAR` | `221` | Clear console screen (ANSI) |
| `MEM_LAYOUT` | `228` | Fill 36-byte `cpm_memlayout` structure |

**C-header-style aliases** matching `tdos386.h` are also exported (`u8`): `BDOS_F_LOCK` (`F_LOCK`), `BDOS_F_UNLOCK` (`F_UNLOCK`), `BDOS_DRV_SPACE` (`DRV_SPACE`), `BDOS_T_SET` (`T_SET`), `BDOS_T_GET` (`T_GET`), `BDOS_P_CODE` (`P_CODE`), `BDOS_P_DELAY` (`P_DELAY`), `BDOS_P_DISPATCH` (`P_DISPATCH`), `BDOS_P_CLI` (`P_CLI`), `BDOS_S_OSVER` (`S_OSVER`), `BDOS_CON_CLEAR` (`CON_CLEAR`), `BDOS_MEM_LAYOUT` (`MEM_LAYOUT`).

### 4.3 TurboDOS-386 Extended Constants (`230..241`) & Routing Helpers

| Constant / Function | Value / Signature | Meaning |
|---|---|---|
| `TDOS_NODE_INFO` | `230` | `T-12`: `EDX = *TdosNodeInfo` -> `0` ok / `0xFFFF` err |
| `TDOS_ALLOC_INFO` | `231` | `T-19`: `EDX = *TdosAllocInfo` -> `0` ok / `0xFFFF` err |
| `TDOS_CHDIR` | `232` | `T-41` `FATDIR` `BL=0`: `EDX = [*:0]const u8` -> `0` ok |
| `TDOS_GETCWD` | `233` | `T-41` `FATDIR` `BL=1`: `EDX = *TdosCwd` -> `0` ok |
| `TDOS_MKDIR` | `234` | `T-41` `FATDIR` `BL=3`: `EDX = [*:0]const u8` -> `0` ok |
| `TDOS_RMDIR` | `235` | `T-41` `FATDIR` `BL=4`: `EDX = [*:0]const u8` -> `0` ok |
| `TDOS_OPEN_LEN` | `236` | `T-44`: Open file; `cr=1` RO else RW; out `cr..r2` = 32-bit byte len |
| `TDOS_MAKE_LEN` | `237` | `T-45`: Create file with 32-bit byte length = `0` |
| `TDOS_SET_LEN` | `238` | `T-48`: Set 32-bit byte length from `FCB[32..35]` |
| `TDOS_GET_LEN` | `239` | `T-49`: Read 32-bit byte length into `FCB[32..35]` |
| `TDOS_LOCK_RANGE` | `240` | `T-46/47`: `EDX = *TdosLockRange` -> `AL` (`0` ok) |
| `TDOS_USER_FUNC` | `241` | `T-41`: `EDX = *TdosRpcReq` (local or remote RPC) |
| `TDOS_ROUTE_LOCAL` | `0x00` | `TdosRpcReq.route_ch`: local AP |
| `TDOS_ROUTE_NODE` | `0xFE` | `TdosRpcReq.route_ch`: explicit 16-bit node address in `dx` |
| `TDOS_ROUTE_SERVER` | `0xFF` | `TdosRpcReq.route_ch`: default destination server (`DEFDID`) |
| `routeDrive` | `pub inline fn routeDrive(drv: u4) u8` | Returns `0x10 \| @as(u8, drv)` (owner of drive `0..15`) |
| `routePrinter` | `pub inline fn routePrinter(ptr: u4) u8` | Returns `0x20 \| @as(u8, ptr)` (owner of printer `0..15`) |
| `routeQueue` | `pub inline fn routeQueue(que: u4) u8` | Returns `0x30 \| @as(u8, que)` (owner of queue `0..15`) |

### 4.4 `extern struct` ABI Types (with Verified Sizes)

All ABI structures are checked at `comptime` in `tdos386.zig` via `@sizeOf` and `@offsetOf`.

#### `Fcb` — 36 bytes (`@sizeOf(Fcb) == 36`)

Standard CP/M / TurboDOS File Control Block:

| Offset | Field | Type | Default | Description |
|---:|---|---|---|---|
| `+0` | `dr` | `u8` | `0` | Drive (`0`=default, `1..16`=`A:`..`P:`) |
| `+1` | `name` | `[8]u8` | `' '` * 8 | Space-padded uppercase filename |
| `+9` | `ext` | `[3]u8` | `' '` * 3 | Space-padded uppercase extension |
| `+12` | `ex` | `u8` | `0` | Extent |
| `+13` | `s1` | `u8` | `0` | Reserved |
| `+14` | `s2` | `u8` | `0` | Extent high |
| `+15` | `rc` | `u8` | `0` | Record count |
| `+16` | `d` | `[16]u8` | `0` * 16 | Allocation map |
| `+32` | `cr` | `u8` | `0` | Current record / byte 0 of 32-bit byte length |
| `+33` | `r0` | `u8` | `0` | Random record low / byte 1 of 32-bit byte length |
| `+34` | `r1` | `u8` | `0` | Random record mid / byte 2 of 32-bit byte length |
| `+35` | `r2` | `u8` | `0` | Random record high / byte 3 of 32-bit byte length |

**Methods on `Fcb`:**
- `pub fn init(path: []const u8) error{InvalidFilename}!Fcb` — Parses an optional `X:` (`A:`–`P:`) drive prefix and 8.3 filename (uppercasing ASCII letters, space-padding `name` and `ext`). Returns `error.InvalidFilename` on invalid drives, empty names, names over 8.3, the wildcards `?` and `*`, multiple dots, or `/` / `\`.
- `pub fn setRandomRecord(self: *Fcb, rec: u32) void` — Writes 24-bit record number into `r0..r2`.
- `pub fn getRandomRecord(self: *const Fcb) u32` — Reads 24-bit record number from `r0..r2`.
- `pub fn setByteLen(self: *Fcb, len: u32) void` — Writes 32-bit byte length into `cr, r0, r1, r2`.
- `pub fn getByteLen(self: *const Fcb) u32` — Reads 32-bit byte length from `cr, r0, r1, r2`.

#### `CdosDateTime` — 5 bytes (`@sizeOf(CdosDateTime) == 5`)

Used by `T_GET` (`105`) / `T_SET` (`104`) (`getTime()` / `setTime()`):

| Offset | Field | Type | Default | Description |
|---:|---|---|---|---|
| `+0` | `days` | `u16 align(1)` | `0` | CP/M days since 31-Dec-1977 (`1` = 1-Jan-1978) |
| `+2` | `hour` | `u8` | `0` | Binary hours `0..23` |
| `+3` | `min` | `u8` | `0` | Binary minutes `0..59` |
| `+4` | `sec` | `u8` | `0` | Binary seconds `0..59` |

#### `TdosNodeInfo` — 8 bytes (`@sizeOf(TdosNodeInfo) == 8`)

Used by `TDOS_NODE_INFO` (`230`) / `getNodeInfo()`:

| Offset | Field | Type | Default | Description |
|---:|---|---|---|---|
| `+0` | `origin` | `u16` | `0` | TurboDOS origin number, 0 since 1.44 |
| `+2` | `unit` | `u16` | `0` | TurboDOS unit number, 0 since 1.44 |
| `+4` | `version` | `u8` | `0` | OS version (e.g. `0x14` = 1.4x) |
| `+5` | `priv` | `u8` | `0` | Privilege flags (`0x80` = privileged) |
| `+6` | `rsvd` | `u16` | `0` | Reserved |

#### `TdosAllocInfo` — 8 bytes (`@sizeOf(TdosAllocInfo) == 8`)

Used by `TDOS_ALLOC_INFO` (`231`) / `getAllocInfo(drv)`:

| Offset | Field | Type | Default | Description |
|---:|---|---|---|---|
| `+0` | `drv` | `u8` | `0xFF` | In: `0..15` (`0xFF`=current), Out: resolved `0..15` |
| `+1` | `blksiz` | `u8` | `0` | Block size code |
| `+2` | `dirblks` | `u8` | `0` | Directory blocks |
| `+3` | `rsvd` | `u8` | `0` | Reserved |
| `+4` | `total_blks` | `u16` | `0` | Total allocation blocks |
| `+6` | `free_blks` | `u16` | `0` | Free allocation blocks (`0xFFFF` if unknown) |

#### `TdosCwd` — 128 bytes (`@sizeOf(TdosCwd) == 128`)

Used by `TDOS_GETCWD` (`233`) / `getcwd(drv)`:

| Offset | Field | Type | Default | Description |
|---:|---|---|---|---|
| `+0` | `drv` | `u8` | `0` | In: `0`=default / `1..16`=`A..P`, Out: `1..16`=`A..P` |
| `+1` | `rsvd` | `[3]u8` | `.{ 0, 0, 0 }` | Reserved |
| `+4` | `path` | `[124]u8` | `0` * 124 | NUL-terminated path string |

#### `TdosLockRange` — 16 bytes (`@sizeOf(TdosLockRange) == 16`)

Used by `TDOS_LOCK_RANGE` (`240`) / `File.lockRange(...)`:

| Offset | Field | Type | Default | Description |
|---:|---|---|---|---|
| `+0` | `fcb_ptr` | `u32` | `0` | Ring-3 pointer to opened 36-byte `Fcb` |
| `+4` | `offset` | `u32` | `0` | 32-bit byte offset |
| `+8` | `length` | `u32` | `0` | 32-bit byte length |
| `+12` | `unlock` | `u32` | `0` | `0` = lock (`T-46`), non-zero = unlock (`T-47`) |

#### `TdosRpcReq` — 20 bytes (`@sizeOf(TdosRpcReq) == 20`)

Used by `TDOS_USER_FUNC` (`241`) / `userFunc*`:

| Offset | Field | Type | Default | Description |
|---:|---|---|---|---|
| `+0` | `route_ch` | `u8` | `0` | `CH` routing byte (`TDOS_ROUTE_*`) |
| `+1` | `func_bl` | `u8` | `0` | `BL` function # (`0` = lookup 8-byte module name in `buf`) |
| `+2` | `arg_bh` | `u8` | `0` | `BH` extra user argument |
| `+3` | `rsvd` | `u8` | `0` | Reserved |
| `+4` | `dx` | `u16` | `0` | `DX` input (or 16-bit node addr if `route_ch == 0xFE`) |
| `+6` | `ax_out` | `u16` | `0` | Returned `AX` |
| `+8` | `bx_out` | `u16` | `0` | Returned `BX` |
| `+10` | `cx_out` | `u16` | `0` | Returned `CX` |
| `+12` | `dx_out` | `u16` | `0` | Returned `DX` |
| `+14` | `rsvd2` | `u16` | `0` | Reserved |
| `+16` | `buf_ptr` | `u32` | `0` | Optional Ring-3 ptr to 128-byte buffer (`0`=none) |

### 4.5 Console Output

- `pub fn putChar(c: u8) void` — Writes a single byte via `C_WRITE` (`2`), expanding `\n` to `\r\n`.
- `pub fn writeStr(s: []const u8) void` — Writes every byte of `s` via `putChar`.
- `pub const ConsoleWriteError = error{};`
- `pub const ConsoleWriter = std.io.GenericWriter(void, ConsoleWriteError, consoleWriteFn);`
- `pub fn consoleWriter() ConsoleWriter` — Returns a `std.io.GenericWriter` for `out.print(...)` / `out.writeAll(...)`.

### 4.6 Base Page Command Tail & Argument Parsing

- `pub fn cmdTail() []const u8` — Reads `0x00000080` (`TAIL_LEN`, clamped to `<= 125`) and returns the raw slice starting at `0x00000081`.
  > **Warning:** `0x0080..0x00FF` is also the default BDOS DMA buffer until `F_DMAOFF` is changed. Always read or copy `cmdTail()` before calling raw BDOS functions (`F_SFIRST`, `F_READ`, `DRV_SPACE`, etc.) that write to the default DMA. (`File` avoids this by setting `F_DMAOFF` to its own 128-byte `dma` field.)
- `pub const ArgIterator = struct { buf: []const u8, pos: usize = 0, ... }`
  - `pub fn init() ArgIterator` — Initializes from `cmdTail()`.
  - `pub fn fromSlice(tail: []const u8) ArgIterator` — Initializes from an arbitrary slice.
  - `pub fn next(self: *ArgIterator) ?[]const u8` — Splits on ASCII `' '` and `'\t'`, returning the next argument slice or `null`.

### 4.7 Linker BSS / Heap Helpers & Startup Mixin

- `pub extern var __bss_start: u8;` — Start of `.bss` synthesized by `tlink86`.
- `pub extern var _end: u8;` — End of `.bss` / `SHN_COMMON` synthesized by `tlink86`.
- `pub const HEAP_TOP: usize = 0x001E8000;` — Upper bound of free heap below the stack headroom.
- `pub fn zeroBss() void` — Volatile-zeros `[__bss_start .. _end)`.
- `pub fn heapSlice() []u8` — Returns `[_end .. 0x001E8000)` (or empty slice if `&_end >= HEAP_TOP`).
- `pub fn exportStart(comptime mainFn: anytype) void` — Exports `_start` in `.text._start` plus freestanding `memcpy`, `memset`, `memmove`; calls `zeroBss()`, runs `mainFn()`, and calls `exit()`.

### 4.8 High-Level System Queries & Directory Helpers

| Signature | Backing Call | Behavior |
|---|---|---|
| `pub fn getBdosVersion() u16` | `S_BDOSVER` (`12`) | Returns BDOS version word (`0x2022`). |
| `pub fn getOsVersion() u16` | `S_OSVER` (`163`) | Returns OS version word (`0x2001`). |
| `pub fn getCurrentDrive() u8` | `DRV_GET` (`25`) | Returns current default drive (`0..15` = `A:`..`P:`). |
| `pub fn getNodeInfo() ?TdosNodeInfo` | `TDOS_NODE_INFO` (`230`) | Returns `TdosNodeInfo` or `null` if low 16 bits != 0. |
| `pub fn getAllocInfo(drv: u8) ?TdosAllocInfo` | `TDOS_ALLOC_INFO` (`231`) | Queries drive `drv` (`0..15`, or `0xFF` for current). |
| `pub fn getTime() ?CdosDateTime` | `T_GET` (`105`) | Returns binary date/time or `null` on error. |
| `pub fn setTime(dt: *const CdosDateTime) bool` | `T_SET` (`104`) | Sets system date/time; returns `true` on success. |
| `pub fn delay(ticks: u16) void` | `P_DELAY` (`141`) | Suspends AP task for `ticks` (~20 ms/tick at 50 Hz; `0` = yield). |
| `pub fn yield() void` | `P_DISPATCH` (`142`) | Voluntarily yields to the TurboDOS dispatcher. |
| `pub fn chdir(path_z: [*:0]const u8) bool` | `TDOS_CHDIR` (`232`) | Changes FAT12/FAT16 working directory; returns `true` on `0`. |
| `pub fn mkdir(path_z: [*:0]const u8) bool` | `TDOS_MKDIR` (`234`) | Creates FAT12/FAT16 subdirectory; returns `true` on `0`. |
| `pub fn rmdir(path_z: [*:0]const u8) bool` | `TDOS_RMDIR` (`235`) | Removes empty FAT12/FAT16 subdirectory; returns `true` on `0`. |
| `pub fn getcwd(drv: u8) ?TdosCwd` | `TDOS_GETCWD` (`233`) | Returns working directory (`drv`: `0`=default, `1..16`=`A..P`). |

### 4.9 Byte-Exact File API (`FileError` and `File`)

```zig
pub const FileError = error{
    InvalidFilename,
    CreateFailed,
    OpenFailed,
    NotOpen,
    ReadOnly,
    ReadError,
    WriteError,
    CloseFailed,
    DeleteFailed,
};
```

`File` embeds its own `fcb: Fcb` and 128-byte `dma: [128]u8`, tracks `pos: u32`, `byte_len: u32`, `is_open: bool`, `writable: bool`, `dirty_len: bool`, and `exact_len_supported: bool`, and transparently handles FAT byte-exact lengths (`TDOS_MAKE_LEN`, `TDOS_OPEN_LEN`, `TDOS_GET_LEN`, `TDOS_SET_LEN`) with fallback to standard CP/M (`F_MAKE`, `F_OPEN`, `F_SIZE`).

| Method | Signature | Description |
|---|---|---|
| `create` | `pub fn create(path: []const u8) FileError!File` | Deletes any existing file (`F_DELETE`), creates new RW file via `TDOS_MAKE_LEN` (fallback `F_MAKE`) with length `0`. |
| `open` | `pub fn open(path: []const u8) FileError!File` | Opens existing file in read/write mode via `TDOS_OPEN_LEN` (fallback `F_OPEN` + `refreshSize()`). |
| `openReadOnly` | `pub fn openReadOnly(path: []const u8) FileError!File` | Opens existing file in read-only mode (`fcb.cr = 1` for `TDOS_OPEN_LEN`). |
| `size` | `pub fn size(self: *File) FileError!u32` | Returns `byte_len` if `dirty_len`, else takes the record count from `F_SIZE` (`recs *\| 128`) and refines it with `TDOS_GET_LEN` when that answer ends in the last record (other drives can return uninitialized bytes). `error.ReadError` if `F_SIZE` fails. |
| `seek` | `pub fn seek(self: *File, offset: u32) FileError!void` | Sets current 32-bit byte offset `pos`. |
| `tell` | `pub fn tell(self: *const File) u32` | Returns current byte offset `pos`. |
| `read` | `pub fn read(self: *File, buf: []u8) FileError!usize` | Reads up to `buf.len` bytes clamped to `byte_len - pos` using `F_DMAOFF` + `F_READRAND`. A never-written record (result `1` or `4`) reads as zeros; any other failure is `error.ReadError`. |
| `write` | `pub fn write(self: *File, data: []const u8) FileError!usize` | Writes `data` at `pos` via `F_WRITERAND`, performing read-modify-write for unaligned offsets or partial 128-byte records and updating `byte_len`/`dirty_len`. If the record to be modified cannot be read, returns `error.ReadError` and does not write it. |
| `writeAll` | `pub fn writeAll(self: *File, data: []const u8) FileError!void` | Loops `write()` until all bytes in `data` are written. |
| `lockRange` | `pub fn lockRange(self: *File, offset: u32, length: u32, unlock: bool) bool` | Calls `TDOS_LOCK_RANGE` (`240`) on `self.fcb`; returns `true` on success. |
| `close` | `pub fn close(self: *File) FileError!void` | If `writable and dirty_len`, commits `byte_len` via `TDOS_SET_LEN` (`238`), then closes via `F_CLOSE` (`16`). `error.CloseFailed` if `F_CLOSE` fails, or the commit fails on a drive with exact lengths. |
| `delete` | `pub fn delete(path: []const u8) FileError!void` | Deletes an 8.3 file via `F_DELETE` (`19`). |

### 4.10 `T-41` User-Defined Function RPC (`241`)

| Function | Signature | Description |
|---|---|---|
| `userFuncRaw` | `pub fn userFuncRaw(req: *TdosRpcReq) u16` | Invokes `TDOS_USER_FUNC` (`241`) directly with a caller-populated `TdosRpcReq`, returning truncated 16-bit `EAX`. |
| `userFunc` | `pub fn userFunc(dest_node: u16, tfunc: u8, arg_bh: u8, buf: ?*[128]u8) TdosRpcReq` | Automatically selects `TDOS_ROUTE_LOCAL` (`0`), `TDOS_ROUTE_SERVER` (`0xFFFF`), or `TDOS_ROUTE_NODE` (otherwise, setting `dx = dest_node`), runs `userFuncRouted`, and returns the populated `TdosRpcReq`. |
| `userFuncRouted` | `pub fn userFuncRouted(route_ch: u8, tfunc: u8, arg_bh: u8, dx_in: u16, buf: ?*[128]u8) TdosRpcReq` | Invokes `TDOS_USER_FUNC` with explicit `route_ch` (e.g., `routeDrive(d)`, `routePrinter(p)`, `routeQueue(q)`) and `dx_in`. |
| `lookupUserModule` | `pub fn lookupUserModule(dest_node: u16, name8: *const [8]u8) u8` | Looks up an 8-byte space-padded `USRSUP` module name (`func_bl = 0`) on `dest_node`, returning its base function number (`1..255`) or `0` if absent / `0xFFFF`. |

---

## 5. Worked Examples

### Example 1: Console Formatting, OS/Node Introspection & CLI Argument Parsing (`hello.zig`)

Excerpted from [`hello.zig`](hello.zig):

```zig
const std = @import("std");
const tdos = @import("tdos386.zig");

comptime {
    tdos.exportStart(main);
}

fn main() void {
    const out = tdos.consoleWriter();

    out.print("TurboDOS 86 Zig .386 SDK Demo\n", .{}) catch {};

    const bdos_ver = tdos.getBdosVersion();
    const os_ver = tdos.getOsVersion();
    out.print("BDOS ver: 0x{X:0>4}, OS ver: 0x{X:0>4}\n", .{ bdos_ver, os_ver }) catch {};

    if (tdos.getNodeInfo()) |ni| {
        out.print("Node: origin=0x{X:0>4} unit=0x{X:0>4} ver=0x{X:0>2} priv=0x{X:0>2}\n", .{
            ni.origin,
            ni.unit,
            ni.version,
            ni.priv,
        }) catch {};
    }

    // Read command-line arguments from Base Page 0x0080
    out.print("Args:", .{}) catch {};
    var args = tdos.ArgIterator.init();
    var argc: usize = 0;
    while (args.next()) |arg| : (argc += 1) {
        out.print(" [{d}]=\"{s}\"", .{ argc, arg }) catch {};
    }
    if (argc == 0) {
        out.print(" (none)", .{}) catch {};
    }
    out.print("\n", .{}) catch {};
}
```

### Example 2: Byte-Exact File I/O with `FixedBufferAllocator` and `File`

From [`hello.zig`](hello.zig): allocates a read buffer from `tdos.heapSlice()`, writes an odd-length 37-byte file, reopens it, verifies `size()` and exact contents, and deletes it:

```zig
const heap = tdos.heapSlice();
var fba = std.heap.FixedBufferAllocator.init(heap);
const alloc = fba.allocator();

const payload = "Zig-386 exact 37-byte file payload!\r\n";
const read_buf = try alloc.alloc(u8, 128);
defer alloc.free(read_buf);

const test_name = "ZIGTEST.TXT";

{
    var wf = try tdos.File.create(test_name);
    errdefer wf.close() catch {};
    try wf.writeAll(payload);
    try wf.close();
}

{
    var rf = try tdos.File.open(test_name);
    errdefer rf.close() catch {};
    const file_size = try rf.size();
    const n = try rf.read(read_buf);
    try rf.close();

    if (file_size != payload.len or n != payload.len or
        !std.mem.eql(u8, read_buf[0..n], payload))
    {
        return error.VerificationFailed;
    }
}

try tdos.File.delete(test_name);
```

### Example 3: Cross-Node `T-41` RPC Call via `userFunc` / `TDOS_ROUTE_SERVER`

Discover an 8-byte space-padded `USRSUP` module on the default server (`0xFFFF` -> `TDOS_ROUTE_SERVER`) or an explicit node (e.g., `0x0200` BSP / `0x0202` AP2), then invoke a subfunction with a 128-byte payload buffer:

```zig
const std = @import("std");
const tdos = @import("tdos386.zig");

comptime {
    tdos.exportStart(main);
}

fn main() void {
    const out = tdos.consoleWriter();
    const target_node: u16 = 0xFFFF; // TDOS_ROUTE_SERVER (default server / BSP)

    const base_fn = tdos.lookupUserModule(target_node, "FATDIR  ");
    if (base_fn == 0) {
        out.print("Module FATDIR not registered on server\n", .{}) catch {};
        return;
    }

    // Call subfunction 1 (FATDIR BL=1: get working directory for drive 0=current)
    var buf: [128]u8 = [_]u8{0} ** 128;
    const res = tdos.userFunc(target_node, base_fn + 1, 0, &buf);
    out.print("T-41 FATDIR base={d} -> ax=0x{X:0>4} bx=0x{X:0>4}\n", .{
        base_fn,
        res.ax_out,
        res.bx_out,
    }) catch {};
}
```

To route by drive/printer/queue instead of node ID, call `tdos.userFuncRouted(tdos.routeDrive(drv), func_bl, arg_bh, dx_in, &buf)`.

### Example 4: Compiling C99 with `zig cc` Against `tools/libc386/libc386.a`

`zig cc` compiles standard C99 code cleanly against `tools/libc386` headers and static archive:

```c
/* demo_c99.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tdos386.h>

int main(int argc, char **argv) {
    tdos_nodeinfo_t ni;
    tdos_bdos(TDOS_NODE_INFO, (uint32_t)&ni);
    printf("Hello from zig cc + libc386! unit=0x%04X argc=%d\n", ni.unit, argc);
    for (int i = 0; i < argc; i++) {
        printf("  argv[%d] = %s\n", i, argv[i]);
    }

    char *buf = malloc(256);
    if (!buf) return 1;
    snprintf(buf, 256, "C99 exact 24-byte text!\n");

    FILE *fp = fopen("ZCCTEST.TXT", "wb");
    if (!fp) { free(buf); return 1; }
    fwrite(buf, 1, strlen(buf), fp);
    fclose(fp);
    free(buf);
    return 0;
}
```

Build and link using `zig cc` + `tlink86`:

```bash
make -C ../libc386

zig cc -target x86-freestanding -mcpu=i386 -Os -ffreestanding \
    -nostdinc -nostdlib -fno-pic -fno-pie -fno-builtin \
    -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables \
    -std=c99 -I../libc386/include -c demo_c99.c -o demo_c99.o

../tlink86/tlink86 -m 512 -o ZCCDEMO.386 \
    ../libc386/crt0_386.o demo_c99.o ../libc386/libc386.a
```

---

## 6. Gotchas & Troubleshooting

### Stack Probes (`-fno-stack-check`)
Without `-fno-stack-check`, LLVM inserts stack-probe calls (such as `___chkstk_ms`) when a function allocates large stack frames (`> 4 KB`), causing unresolved symbol errors in `tlink86`. Always pass `-fno-stack-check` in `zig build-obj` (and `-fno-stack-protector` in `zig cc`), and allocate large buffers on the heap via `tdos.heapSlice()` / `FixedBufferAllocator` rather than on the 64 KB Ring-3 stack.

### PIC / GOT Relocations (`-fno-PIC -fno-PIE`)
`.386` images are flat, non-relocatable binaries loaded at fixed TPA offset `0x00000100` with no dynamic linker or GOT table. While `tlink86` relaxes `R_386_GOT32X` direct `call`/`jmp` instructions (`FF 15` / `FF 25`), data-access GOT/PIC relocations (e.g., `R_386_GOTPC`, `R_386_GOTOFF`, `R_386_GOT32`) are unsupported and fail with `tlink86: unsupported ELF32 reloc type ...`. Always pass `-fno-PIC -fno-PIE` (or `-fno-pic -fno-pie` for `zig cc`).

### `min_kb` Sizing in the `M386` Header
By default, `tlink86` computes `min_kb = (end_vma + 65536 + 1023) >> 10` (static image + BSS + 64 KB stack). If your program uses `tdos.heapSlice()` or `libc386`'s `malloc()`, pass `-m <kb>` (up to `2048`) to `tlink86` if you want the loader to enforce a larger minimum TPA size, though PC SMP APs always provide the full 2 MB TPA (`0x00000000`–`0x001FFFFF`).

### 8.3 Uppercase Filenames & Subdirectories
`Fcb.init` accepts an optional `X:` (`A:`–`P:`) drive prefix and an 8.3 filename, uppercases characters, and rejects `/` or `\`. To access files inside FAT12/FAT16 subdirectories, call `tdos.chdir("SUBDIR")` (`TDOS_CHDIR` = `232`) before opening or creating files with `File`, or use `tools/libc386` which handles `dir/file` prefixes automatically via `TDOS_GETCWD`/`TDOS_CHDIR`.

### Base Page `0x0080` DMA Overlap
CP/M-386 initializes the default BDOS DMA pointer to `0x00000080`, which overlaps the command tail (`cmdTail()`). Always parse `ArgIterator.init()` (or copy `cmdTail()`) before issuing raw `bdos()` calls that read/write the default DMA. `tdos.File` safely avoids clobbering `0x0080` because `read()` and `write()` point `F_DMAOFF` (`26`) at `File.dma`.

### x87 Floating-Point Code & 64-Bit Integer Arithmetic
- **Hardware x87 works:** `MON32` configures `CR0` (`MP | NE`, clearing `EM | TS`) and runs `fninit` on every AP, so x87 `f32`/`f64` instructions execute natively.
- **Software runtime helpers do not link automatically:** `exportStart` only exports `memcpy`, `memset`, and `memmove`—it does **not** include `compiler_rt`. Avoid 64-bit division/modulo (`u64`/`i64` `/`, `%`, which emit `__udivdi3`/`__divdi3`/`__umoddi3`/`__moddi3`) and floating-point `std.fmt` formatting (`{d}` on `f32`/`f64`) in pure freestanding `zig build-obj` binaries unless you separately compile/link the corresponding `compiler_rt` routines (for C code, `tools/libc386/src/div64.c` provides 64-bit division/modulo).

### Why Self-Hosting the Zig Compiler Inside TurboDOS Is Out of Scope
`TLINK86.386` runs natively inside TurboDOS on an AP because it is a ~17 KB C99 linker operating inside the 2 MB TPA. By contrast, the Zig compiler itself embeds LLVM, Clang, and multi-target libraries requiring tens to hundreds of megabytes of RAM and host OS virtual memory. Cross-compiling on your build host with `zig build-obj` (producing compact `-fstrip` `.o` objects) and linking either on the host with `tlink86` or natively on an AP with `TLINK86.386` is the intended workflow.
