# libc386 — Freestanding 32-Bit C99 Runtime for TurboDOS 86 (`.386` Mode)

`libc386` is a minimal, self-contained C99 runtime library targeting TurboDOS 86 PC SMP Application Processors running 32-bit Ring-3 `.386` binaries via `INT 0x30` (`LOD386.A` / `CPM386.CMD`).

## What `libc386` Provides

- **`crt0_386.o`** — Program startup stub (`.text._start` at TPA `0x00000100`). Zeros `.bss` (`__bss_start`..`_end`), calls `__libc_init_and_run` to parse the Base Page command tail into `argc`/`argv` and invoke `main()`, and terminates via `P_TERM` (`INT 0x30`, `EAX=0`).
- **`libc386.a`** — Static C99 runtime archive containing:
  - Free-list heap allocator (`malloc`, `calloc`, `realloc`, `free`)
  - Buffered `stdio` (`fopen`, `fdopen`, `fclose`, `fread`, `fwrite`, `fseek`, `ftell`, `printf`, `snprintf`, `vsnprintf`, etc.)
  - POSIX/CP/M file & directory I/O (`open`, `read`, `write`, `close`, `lseek`, `unlink`, `rename`, `chdir`, `getcwd`, `rmdir`)
  - `stdlib` & `string`/`ctype` (`strtol`/`strtoul`/`strtoll`/`strtoull`, `qsort`, `bsearch`, `exit`, `_exit`, `abort`, `memcpy`, `strcasecmp`, etc.)
  - Non-local jumps (`setjmp`, `longjmp`)
  - 64-bit integer compiler-rt helpers (`__udivmoddi4`, `__udivdi3`, `__umoddi3`, `__divdi3`, `__moddi3`, `__divmoddi4`, `__popcountsi2`, `__popcountdi2`, `__ctzdi2`, `__clzdi2`)
- **`include/`** — 14 self-contained 8.3 C99/POSIX/TurboDOS headers (`ctype.h`, `errno.h`, `fcntl.h`, `limits.h`, `setjmp.h`, `stdarg.h`, `stdbool.h`, `stddef.h`, `stdint.h`, `stdio.h`, `stdlib.h`, `string.h`, `tdos386.h`, `unistd.h`) ready to copy directly to `A:\INC\` on FAT16.
- **`test_libc.c`** — Self-test suite (`TSTLIBC.386`) exercising the allocator, `setjmp`/`longjmp`, `snprintf`, `qsort`/`bsearch`/`strtol`, 64-bit division and bit counting, byte-exact file I/O, and stream/append behaviour.

## Building `libc386` (Host)

```bash
make -C tools/libc386
```

This builds `crt0_386.o`, `libc386.a`, and `test_libc.o` using `gcc -Os -m32 -march=i386 -ffreestanding`.

## Compiling & Linking Applications

### 1. Cross-Linking on the Host with `tlink86`

Compile application C sources freestanding with `-nostdinc -Itools/libc386/include`, then link with `crt0_386.o` first and `libc386.a` after your object files:

```bash
gcc -Os -m32 -march=i386 -ffreestanding -nostdinc -nostdlib \
    -fno-pic -fno-pie -fno-builtin -fno-stack-protector \
    -fno-asynchronous-unwind-tables -fno-unwind-tables \
    -Wall -Wextra -std=c99 -Itools/libc386/include -c app.c -o app.o

tools/tlink86/tlink86 -m 512 -o APP.386 \
    tools/libc386/crt0_386.o app.o tools/libc386/libc386.a
```

To build the self-test executable `TSTLIBC.386`:

```bash
tools/tlink86/tlink86 -m 512 -o tools/libc386/TSTLIBC.386 \
    tools/libc386/crt0_386.o tools/libc386/test_libc.o tools/libc386/libc386.a
```

### 2. Linking Natively Inside TurboDOS 86 with `TLINK86.386`

Copy `crt0_386.o` (`CRT0_386.O`), `libc386.a` (`LIBC386.A`), and `include/*.h` (to `A:\INC\`) onto your TurboDOS 86 drive. Both host `tlink86` and native `TLINK86.386` natively parse `ar` archives (`libc386.a`) and extract only referenced object members:

```text
0A}TLINK86.386 -o APP.386 CRT0_386.O APP.O LIBC386.A
0A}APP
```

*(On PC SMP Application Processors `Alt-F1`–`Alt-F11`, typing `tlink86` without an extension automatically resolves to `TLINK86.386` via `CMDINT38.A`.)*

## Memory & I/O Highlights

- **TPA Map:** Loads at `0x00000100`, zeros `.bss` (`__bss_start`..`_end`), and places a 16-byte-aligned free-list heap from `_end` up to `0x001E8000` (96 KB stack headroom below initial `ESP = 0x001FFFF0`).
- **Byte-Exact Files:** Uses `TDOS_OPEN_LEN` (`236`) / `TDOS_MAKE_LEN` (`237`) / `TDOS_GET_LEN` (`239`) with `F_SIZE` (`35`) fallback on non-FAT drives, read-modify-write for partial 128-byte CP/M records, and `TDOS_SET_LEN` (`238`) before `F_CLOSE` (`16`) on modified files. A length from `TDOS_GET_LEN` / `TDOS_OPEN_LEN` is used only if it ends within the last record counted by `F_SIZE`; otherwise the size is the record length.
- **Errors:** `close()` / `fclose()` report a failed `TDOS_SET_LEN` on drives that keep exact lengths. A failed write keeps the unwritten bytes of a stream buffered for a later flush. `exit(-1)` sets return code `0xFF`, because function 108 reads `0xFFFF` as a query.
- **Paths:** Supports `D:NAME.EXT` and `dir/file` or `\dir\file` prefixes via `TDOS_GETCWD` (`233`) / `TDOS_CHDIR` (`232`), restoring the previous directory after open/create/unlink/rename.

## Documentation

- **[libc386 Programmer's Guide & API Reference](PROGRAMMERS_GUIDE.md)** — Complete memory map, build flags, startup/exit semantics, full header & function reference, file I/O internals, and worked C99 examples.
- **[TurboDOS 86 32-Bit Mode Programmer's Guide & API Reference](../../pcsmp/PROGRAMMERS_GUIDE_386.md)** — Underlying `MON32` architecture, `M386` executable format, and `INT 0x30` BDOS/TurboDOS-386 syscall specification.
