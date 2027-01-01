# `libc386` Programmer's Guide & API Reference

**Freestanding 32-Bit C99 Runtime Library for TurboDOS 86 (`.386` Mode)**

This manual documents the `libc386` runtime library (`crt0_386.o`, `libc386.a`, and the 14 headers in `include/`), its memory layout inside the 2 MB Ring-3 TPA, compiler and linker usage (both host `tlink86` and self-hosted `TLINK86.386`), POSIX/CP/M file I/O semantics, and the complete C99/TurboDOS API surface. For the underlying hardware monitor and `INT 0x30` kernel ABI, see the [TurboDOS 86 32-Bit Mode Programmer's Guide](../../pcsmp/PROGRAMMERS_GUIDE_386.md).

---

## Table of Contents

1. [Architecture & Memory Map](#1-architecture--memory-map)
2. [Building & Linking C99 Programs](#2-building--linking-c99-programs)
3. [Startup, Arguments & Exit Codes](#3-startup-arguments--exit-codes)
4. [Header & API Reference](#4-header--api-reference)
5. [File I/O Semantics](#5-file-io-semantics)
6. [Worked Examples](#6-worked-examples)
7. [Constraints, Limits & Testing](#7-constraints-limits--testing)

---

## 1. Architecture & Memory Map

`libc386` targets TurboDOS 86 PC SMP Application Processors (AP `1..11`, consoles `Alt-F1`–`Alt-F11`) running 32-bit Ring-3 `.386` executables under **`MON32`** (`pcsmp/mon32.asm`) via either the resident loader (`LOD386.A`) or transient loader (`CPM386.CMD`).

### 1.1 Ring-3 TPA Layout

All user segments (`CS=0x1B`, `DS=ES=FS=GS=SS=0x23`) share a flat 32-bit address space of **2 MB** (`0x00000000`–`0x001FFFFF`, mapped to linear `0x00400000`–`0x005FFFFF`):

| Segment Offset Range | Size / Limit | Contents |
|---|---|---|
| `0x00000000` – `0x000000FF` | 256 B | CP/M-386 Base Page (`0x5C` FCB1, `0x6C` FCB2, `0x80` tail length + command tail / default DMA) |
| `0x00000100` – `img_end - 1` | `img_size` | `.text._start` (placed first at `0x100`), `.text*`, `.rodata*`, `.data*` |
| `__bss_start` – `_end - 1` | BSS | Zero-initialized by `crt0_386.s` before `__libc_init_and_run` |
| `align16(_end)` – `0x001E7FFF` | Dynamic | Free-list heap managed by `malloc.c` (`HEAP_LIMIT = 0x001E8000U`) |
| `0x001E8000` – `0x001FFFF0` | ~96 KB | Stack headroom below initial Ring-3 `ESP = 0x001FFFF0` (grows downward) |

### 1.2 Heap Allocator (`src/malloc.c`)

- **Initialization:** On the first call to `malloc()`, the heap initializes as a single free block spanning from `((uintptr_t)_end + 15U) & ~(uintptr_t)15U` up to `HEAP_LIMIT` (`0x001E8000U`).
- **Block header (`block_hdr_t`, 16 bytes):** Stores `uint32_t size`, `uint32_t free`, and doubly-linked `next`/`prev` pointers.
- **Alignment & Splitting:** Requested sizes are rounded up to 16-byte multiples (with `malloc(0)` allocating at least 1 byte). Blocks are allocated first-fit and split whenever the leftover space is at least `sizeof(block_hdr_t) + 16U` (32 bytes).
- **Coalescing & `realloc()`:** `free()` validates that the pointer lies within `[g_heap_start + sizeof(block_hdr_t), HEAP_LIMIT)` and immediately coalesces adjacent free blocks (`next` and `prev`). `realloc()` shrinks in place, expands into an adjacent free `next` block when possible, or falls back to `malloc()` + `memcpy()` + `free()`.
- **Out-of-memory:** Sets `errno = ENOMEM` and returns `NULL`.

### 1.3 Hardware x87 FPU

During AP initialization, `MON32` (`pcsmp/mon32.asm`) enables the hardware x87 FPU (`CR0`: clears `EM` bit 2 and `TS` bit 3, sets `MP` bit 1 and `NE` bit 5, and executes `fninit`). Standard C `float`/`double` arithmetic executes directly in hardware at Ring 3 without emulation traps.

> **Note:** `libc386`'s `printf()` / `vsnprintf()` implementation supports integer, string, character, and pointer conversions only (no `%f`, `%e`, or `%g`).

---

## 2. Building & Linking C99 Programs

### 2.1 Building the Library (Host)

```bash
make -C tools/libc386
```

This builds `crt0_386.o`, `libc386.a`, and `test_libc.o` in `tools/libc386/`.

### 2.2 Compiler Flags (`gcc` and `zig cc`)

`tlink86` links flat Ring-3 `elf32-i386` object files directly without GNU `ld`, dynamic relocations, PIC/GOT tables, stack canaries, or DWARF `.eh_frame` unwind tables. Use the exact flags from `tools/libc386/Makefile`:

```bash
gcc -Os -m32 -march=i386 -ffreestanding -nostdinc -nostdlib \
    -fno-pic -fno-pie -fno-builtin -fno-stack-protector \
    -fno-asynchronous-unwind-tables -fno-unwind-tables \
    -Wall -Wextra -std=c99 -Itools/libc386/include \
    -c app.c -o app.o
```

| Flag | Purpose |
|---|---|
| `-m32 -march=i386` | Emit 32-bit `elf32-i386` instructions compatible with all 386+ CPUs |
| `-ffreestanding -nostdinc -nostdlib` | Isolate from host headers and host `libc`/`libgcc` |
| `-fno-pic -fno-pie` | Emit direct flat addresses instead of GOT/PIC stubs |
| `-fno-builtin` | Prevent GCC from substituting unexpected host intrinsics |
| `-fno-stack-protector` | Avoid `__stack_chk_fail` references |
| `-fno-asynchronous-unwind-tables -fno-unwind-tables` | Omit `.eh_frame` tables |
| `-std=c99 -Itools/libc386/include` | Select C99 mode and `libc386` headers |

#### Alternative: `zig cc`

If `zig` is installed on the host, `zig cc` can cross-compile freestanding `elf32-i386` objects using the same `libc386` headers:

```bash
zig cc -target x86-freestanding -mcpu=i386 -Os -ffreestanding \
    -nostdinc -nostdlib -fno-pic -fno-pie -fno-builtin \
    -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables \
    -std=c99 -Itools/libc386/include -c app.c -o app.o
```

### 2.3 Linking with Host `tlink86` vs. Native `TLINK86.386`

Both host `tlink86` and self-hosted `TLINK86.386` understand GNU `ar` (`!<arch>\n`) archives directly (skipping `/`, `//`, `/SYM64/`, and CP/M 128-byte NUL padding) and run iterative dependency resolution so only the archive members referenced by your program are linked into the `.386` image.

**Important:** Always list `crt0_386.o` **first** so `_start` (in `.text._start`) is placed at TPA offset `0x00000100`, and list `libc386.a` **after** all application `.o` files.

#### Cross-linking on the host

```bash
tools/tlink86/tlink86 -m 512 -o APP.386 \
    tools/libc386/crt0_386.o app.o tools/libc386/libc386.a
```

#### Self-hosted linking inside TurboDOS 86

On any PC SMP AP (`Alt-F1`–`Alt-F11`), `TLINK86.386` links natively from the `0A}` prompt (typing `tlink86` invokes `TLINK86.386` automatically via `CMDINT38.A`):

```text
0A}TLINK86.386 -o APP.386 CRT0_386.O APP.O LIBC386.A
0A}APP
```

> **About `-m <min_kb>`:** `-m` sets `min_kb` in the 32-byte `M386` header (`<= 2048`). If omitted, `tlink86` computes `((_end + 65536 + 1023) >> 10)`. Both `LOD386.A` and `CPM386.A` verify `min_kb <= 2048` and allocate the full 2 MB Ring-3 TPA. Passing `-m 512` (or `-m 1024`) documents minimum memory expectations clearly while keeping compatibility.

### 2.4 Deploying Headers & Library Files to `A:\INC\`

All 14 headers in `tools/libc386/include/` and the linkable binaries (`crt0_386.o`, `libc386.a`) use strict DOS/FAT 8.3 filenames, so they can be copied directly onto a TurboDOS 86 FAT16 volume:

- Headers: copy `tools/libc386/include/*.h` to `A:\INC\`
- Runtime objects: copy `tools/libc386/crt0_386.o` and `tools/libc386/libc386.a` to `A:\LIB\` (or the working drive)

---

## 3. Startup, Arguments & Exit Codes

### 3.1 Startup (`src/crt0_386.s`)

`crt0_386.s` defines `_start` in `.text._start`:

1. Clears the direction flag (`cld`).
2. Zeros `[__bss_start .. _end)` byte-by-byte with `rep stosb` (if `_end > __bss_start`).
3. Calls `__libc_init_and_run()`.
4. As a safety fallback if `__libc_init_and_run` ever returns, loops executing `INT 0x30` with `EAX = 0`, `EDX = 0` (`P_TERM`).

### 3.2 Base Page `0x0080` Tokenization (`src/stdlib.c`)

When `CMDINT38` (or `CPM386.CMD`) launches a `.386` binary, the CP/M-386 Base Page at `0x00000080` holds:
- `0x00000080`: 1-byte tail length (`0..125`)
- `0x00000081..0x000000FF`: uppercased command tail

`__libc_init_and_run()` copies up to `125` bytes from `0x00000080` into an internal 128-byte buffer (`g_cmdline`), NUL-terminates it, and tokenizes it into `g_argv`:
- `g_argv[0]` is always `"PROG"` (CP/M does not pass the invoked command name in the Base Page).
- Whitespace (`' '` and `'\t'`) separates arguments.
- Double-quoted strings (`"..."`) are preserved as single arguments with quotes stripped.
- Up to `MAX_ARGV` (`32`) arguments are parsed (`g_argv[argc] = NULL`).
- Calls `main(argc, g_argv)` and passes its return value to `exit()`.

### 3.3 Exit Handling & `BDOS_P_CODE` (`108`)

| Function | Cleanup Performed | Return Code Behavior |
|---|---|---|
| `return rc;` from `main` | Calls `exit(rc)` | Flushes/closes streams & FDs, sets `BDOS_P_CODE`, exits |
| `exit(int status)` | Calls `__libc_atexit_stdio()` (flushes all streams and `fclose()`s `3..FOPEN_MAX-1`), then `__libc_atexit_io()` (calls `close()` on open FDs `3..MAX_FDS-1`, committing `TDOS_SET_LEN` + `F_CLOSE`), then calls `_exit(status)` | Sets 16-bit code via `BDOS_P_CODE` (`108`), then `P_TERM` (`0`). Low 16 bits of `0xFFFF` (e.g. `exit(-1)`) are reported as `0xFF` |
| `_exit(int status)` | None (immediate termination; open dirty files are **not** flushed or closed) | `tdos_bdos(BDOS_P_CODE, status & 0xFFFF)` then `tdos_bdos(0, 0)`; `0xFFFF` becomes `0xFF`, because function `108` treats `0xFFFF` as "get the code" |
| `abort(void)` | Calls `_exit(134)` | Sets `BDOS_P_CODE = 134`, then `P_TERM` (`0`) |

---

## 4. Header & API Reference

### 4.1 Summary of the 14 Headers in `include/`

| Header (8.3) | Purpose |
|---|---|
| [`ctype.h`](include/ctype.h) | ASCII character classification and case conversion |
| [`errno.h`](include/errno.h) | Global `errno` variable and POSIX error constants |
| [`fcntl.h`](include/fcntl.h) | `open()` declaration and `O_*` open mode flags |
| [`limits.h`](include/limits.h) | Integer width limits (`CHAR_BIT`..`ULLONG_MAX`) and `PATH_MAX` |
| [`setjmp.h`](include/setjmp.h) | `jmp_buf`, `setjmp()`, and `longjmp()` |
| [`stdarg.h`](include/stdarg.h) | Variadic argument macros (`va_list`, `va_start`, `va_arg`, `va_end`, `va_copy`) |
| [`stdbool.h`](include/stdbool.h) | C99 `bool`, `true`, `false`, `__bool_true_false_are_defined` |
| [`stddef.h`](include/stddef.h) | `NULL`, `size_t`, `ptrdiff_t`, `wchar_t`, `offsetof` |
| [`stdint.h`](include/stdint.h) | Fixed-width, least, fast, pointer, and max integer types and limits |
| [`stdio.h`](include/stdio.h) | Buffered `FILE` streams, `fopen`/`fread`/`fwrite`/`fseek`, `printf`/`snprintf` |
| [`stdlib.h`](include/stdlib.h) | Heap allocator, string-to-integer, `qsort`/`bsearch`, `abs`/`labs`/`llabs`, `exit`/`abort` |
| [`string.h`](include/string.h) | Memory and string operations (`memcpy`, `memmove`, `strcasecmp`, `strdup`, `strerror`, etc.) |
| [`tdos386.h`](include/tdos386.h) | Direct `INT 0x30` syscall numbers, structs, routing macros, and `tdos_bdos()` |
| [`unistd.h`](include/unistd.h) | Low-level FD I/O (`read`, `write`, `close`, `lseek`, `unlink`), `_exit`, directory calls |

---

### 4.2 `stdio.h`

**Constants & Types:**
- `EOF` (`-1`), `BUFSIZ` (`512`), `FOPEN_MAX` (`16`), `FILENAME_MAX` (`128`)
- `SEEK_SET` (`0`), `SEEK_CUR` (`1`), `SEEK_END` (`2`)
- `_IOFBF` (`0`), `_IOLBF` (`1`), `_IONBF` (`2`)
- `typedef struct _FILE FILE;`
- Standard streams:
  - `extern FILE * const stdin;` (`fd 0`, read, unbuffered `_IO_UNBUF`)
  - `extern FILE * const stdout;` (`fd 1`, write, line-buffered `_IO_LINEBUF` with 512-byte buffer)
  - `extern FILE * const stderr;` (`fd 2`, write, unbuffered `_IO_UNBUF`)

**Functions:**
```c
FILE  *fopen(const char *path, const char *mode);
FILE  *fdopen(int fd, const char *mode);
int    fclose(FILE *stream);
size_t fread(void *ptr, size_t size, size_t nmemb, FILE *stream);
size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream);
int    fseek(FILE *stream, long offset, int whence);
long   ftell(FILE *stream);
void   rewind(FILE *stream);
int    feof(FILE *stream);
int    ferror(FILE *stream);
void   clearerr(FILE *stream);
int    fflush(FILE *stream);
int    fileno(FILE *stream);

int    fgetc(FILE *stream);
int    getc(FILE *stream);
int    getchar(void);
int    ungetc(int c, FILE *stream);
char  *fgets(char *s, int size, FILE *stream);

int    fputc(int c, FILE *stream);
int    putc(int c, FILE *stream);
int    putchar(int c);
int    fputs(const char *s, FILE *stream);
int    puts(const char *s);

int    vsnprintf(char *str, size_t size, const char *format, va_list ap);
int    snprintf(char *str, size_t size, const char *format, ...);
int    vsprintf(char *str, const char *format, va_list ap);
int    sprintf(char *str, const char *format, ...);
int    vfprintf(FILE *stream, const char *format, va_list ap);
int    fprintf(FILE *stream, const char *format, ...);
int    vprintf(const char *format, va_list ap);
int    printf(const char *format, ...);

int    remove(const char *path);
int    rename(const char *oldpath, const char *newpath);
void   perror(const char *s);
```

**Supported `printf`/`vsnprintf` Formatting (`src/stdio.c`):**
- **Flags:** `-` (left-justify), `+`, `' '` (space), `#` (alternate form `0`/`0x`/`0X`), `0` (zero-pad)
- **Width & Precision:** Decimal integers or `*` (`int` argument)
- **Length modifiers:** `hh`, `h`, `l`, `ll`, `z`
- **Conversion specifiers:** `d`, `i`, `u`, `o`, `x`, `X`, `p`, `c`, `s`, `%`
- **Notes:** `vsnprintf()` returns the full untruncated character count (C99 semantics) and NUL-terminates when `size > 0`. `vfprintf()` uses a 256-byte stack buffer and dynamically `malloc()`s if output exceeds 255 characters. `ungetc()` pushes back into the read buffer or a 1-byte unget slot. With `#`, a zero value gets no `0x` prefix, and octal output always starts with one `0`.
- **Stream behaviour:**
  - Reading from `stdin` flushes `stdout` first, so prompts appear.
  - If writing a buffer fails, `fflush()` returns `EOF`, sets the error flag and keeps only the unwritten bytes for a later retry. The `fputc()` that triggered the failed flush returns `EOF` and its byte is not kept. `fclose()` returns `EOF` and discards what it cannot write.
  - A failed `fseek()` leaves the position and read buffer unchanged.
  - `ftell()` counts a byte pushed back with `ungetc()`; for buffered data on an append stream it counts from the end of the file. `"a"` streams start at the end of the file, `"a+"` streams read from offset 0.

---

### 4.3 `stdlib.h`

**Constants:** `EXIT_SUCCESS` (`0`), `EXIT_FAILURE` (`1`), `RAND_MAX` (`32767`).

**Functions:**
```c
void *malloc(size_t size);
void *calloc(size_t nmemb, size_t size);
void *realloc(void *ptr, size_t size);
void  free(void *ptr);

int                atoi(const char *nptr);
long               atol(const char *nptr);
long long          atoll(const char *nptr);
long               strtol(const char *nptr, char **endptr, int base);
unsigned long      strtoul(const char *nptr, char **endptr, int base);
long long          strtoll(const char *nptr, char **endptr, int base);
unsigned long long strtoull(const char *nptr, char **endptr, int base);

int       abs(int j);
long      labs(long j);
long long llabs(long long j);

void  qsort(void *base, size_t nmemb, size_t size,
            int (*compar)(const void *, const void *));
void *bsearch(const void *key, const void *base, size_t nmemb, size_t size,
              int (*compar)(const void *, const void *));

void  exit(int status) __attribute__((noreturn));
void  _exit(int status) __attribute__((noreturn));
void  abort(void) __attribute__((noreturn));
char *getenv(const char *name);
```

- `qsort()` uses median-of-three quicksort with insertion sort for small partitions (`<= 16` elements) and recurses on the smaller partition for `O(log N)` stack depth.
- `strtol`/`strtoul`/`strtoll`/`strtoull` support `base == 0` or `2..36`, set `errno = EINVAL` on invalid base, and set `errno = ERANGE` on overflow.
- `getenv()` always returns `NULL` (no environment block in CP/M-386).

---

### 4.4 `string.h`

```c
void *memcpy(void *dst, const void *src, size_t n);
void *memmove(void *dst, const void *src, size_t n);
void *memset(void *s, int c, size_t n);
int   memcmp(const void *s1, const void *s2, size_t n);
void *memchr(const void *s, int c, size_t n);

size_t strlen(const char *s);
size_t strnlen(const char *s, size_t maxlen);
char  *strcpy(char *dst, const char *src);
char  *strncpy(char *dst, const char *src, size_t n);
char  *strcat(char *dst, const char *src);
char  *strncat(char *dst, const char *src, size_t n);
int    strcmp(const char *s1, const char *s2);
int    strncmp(const char *s1, const char *s2, size_t n);
int    strcasecmp(const char *s1, const char *s2);
int    strncasecmp(const char *s1, const char *s2, size_t n);
char  *strchr(const char *s, int c);
char  *strrchr(const char *s, int c);
char  *strstr(const char *haystack, const char *needle);
char  *strdup(const char *s);
char  *strerror(int errnum);
```

---

### 4.5 `ctype.h`

All functions operate on 7-bit ASCII (`src/ctype.c`):

```c
int isalpha(int c);   int isdigit(int c);   int isalnum(int c);
int isxdigit(int c);  int isspace(int c);   int isupper(int c);
int islower(int c);   int isprint(int c);   int isgraph(int c);
int ispunct(int c);   int iscntrl(int c);   int isblank(int c);
int isascii(int c);   int toupper(int c);   int tolower(int c);
```

---

### 4.6 `fcntl.h` & `unistd.h`

**`fcntl.h`:**
- Access modes: `O_RDONLY` (`0x0000`), `O_WRONLY` (`0x0001`), `O_RDWR` (`0x0002`), `O_ACCMODE` (`0x0003`)
- Creation/status flags: `O_CREAT` (`0x0040`), `O_EXCL` (`0x0080`), `O_TRUNC` (`0x0200`), `O_APPEND` (`0x0400`)
- Compatibility no-ops: `O_BINARY` (`0x0000`), `O_TEXT` (`0x0000`)
- Function: `int open(const char *path, int flags, ...);` (accepts optional `mode` argument when `O_CREAT` is set; permissions are ignored on FAT/CP/M). The file offset starts at 0, also with `O_APPEND`; every `write()` of an `O_APPEND` descriptor goes to the end of the file

**`unistd.h`:**
- Descriptor constants: `STDIN_FILENO` (`0`), `STDOUT_FILENO` (`1`), `STDERR_FILENO` (`2`), `SEEK_SET` (`0`), `SEEK_CUR` (`1`), `SEEK_END` (`2`)
- Types: `typedef int ssize_t;`, `typedef long off_t;`
- Functions:
```c
ssize_t read(int fd, void *buf, size_t count);
ssize_t write(int fd, const void *buf, size_t count);
int     close(int fd);
off_t   lseek(int fd, off_t offset, int whence);
int     unlink(const char *path);
void    _exit(int status) __attribute__((noreturn));
int     chdir(const char *path);
char   *getcwd(char *buf, size_t size);
int     rmdir(const char *path);
```

---

### 4.7 `setjmp.h`

```c
/* Saved registers: ebx, esi, edi, ebp, esp, eip */
typedef unsigned int jmp_buf[6];

int  setjmp(jmp_buf env);
void longjmp(jmp_buf env, int val) __attribute__((noreturn));
```

Implemented in `src/setjmp.s`. Saves callee-saved registers (`EBX`, `ESI`, `EDI`, `EBP`), caller `ESP`, and return `EIP`. `setjmp()` returns `0` on direct invocation; `longjmp(env, val)` restores state and returns `val` (or `1` if `val == 0`). Local automatic variables modified after `setjmp()` and read after `longjmp()` must be qualified `volatile` per C99.

---

### 4.8 `errno.h`

Declares `extern int errno;` (initialized to `0` in `src/stdlib.c`) and defines:

| Constant | Value | `strerror()` Text | Constant | Value | `strerror()` Text |
|---|---:|---|---|---:|---|
| `EPERM` | `1` | `"Operation not permitted"` | `ENODEV` | `19` | `"Unknown error"` |
| `ENOENT` | `2` | `"No such file or directory"` | `ENOTDIR` | `20` | `"Not a directory"` |
| `ESRCH` | `3` | `"Unknown error"` | `EISDIR` | `21` | `"Is a directory"` |
| `EINTR` | `4` | `"Unknown error"` | `EINVAL` | `22` | `"Invalid argument"` |
| `EIO` | `5` | `"Input/output error"` | `ENFILE` | `23` | `"Unknown error"` |
| `ENXIO` | `6` | `"Unknown error"` | `EMFILE` | `24` | `"Too many open files"` |
| `E2BIG` | `7` | `"Unknown error"` | `ENOTTY` | `25` | `"Unknown error"` |
| `ENOEXEC` | `8` | `"Unknown error"` | `EFBIG` | `27` | `"Unknown error"` |
| `EBADF` | `9` | `"Bad file descriptor"` | `ENOSPC` | `28` | `"No space left on device"` |
| `ECHILD` | `10` | `"Unknown error"` | `ESPIPE` | `29` | `"Illegal seek"` |
| `EAGAIN` | `11` | `"Unknown error"` | `EROFS` | `30` | `"Unknown error"` |
| `ENOMEM` | `12` | `"Out of memory"` | `EMLINK` | `31` | `"Unknown error"` |
| `EACCES` | `13` | `"Permission denied"` | `EPIPE` | `32` | `"Unknown error"` |
| `EFAULT` | `14` | `"Unknown error"` | `EDOM` | `33` | `"Unknown error"` |
| `EBUSY` | `16` | `"Unknown error"` | `ERANGE` | `34` | `"Result out of range"` |
| `EEXIST` | `17` | `"File exists"` | `ENAMETOOLONG` | `36` | `"File name too long"` |
| `EXDEV` | `18` | `"Cross-device link"` | `ENOSYS` | `38` | `"Function not implemented"` |
| | | | `ENOTEMPTY` | `39` | `"Unknown error"` |

---

### 4.9 `stdint.h`, `stddef.h`, `stdbool.h`, `stdarg.h`, `limits.h`

- **`stdint.h`:** Exact-width (`int8_t`..`uint64_t`), pointer-width (`intptr_t`, `uintptr_t` — 32-bit), max-width (`intmax_t`, `uintmax_t` — 64-bit), `int_least{8,16,32,64}_t` / `uint_least*`, `int_fast{8,16,32,64}_t` / `uint_fast*`, all corresponding `*_MIN`/`*_MAX` macros (`SIZE_MAX = UINT32_MAX`), and `INT*_C`/`UINT*_C`/`INTMAX_C`/`UINTMAX_C`.
- **`stddef.h`:** `NULL`, `size_t` (`unsigned int`), `ptrdiff_t` (`int`), `wchar_t` (`int`), `offsetof(type, member)`.
- **`stdbool.h`:** `bool` (`_Bool`), `true` (`1`), `false` (`0`), `__bool_true_false_are_defined` (`1`).
- **`stdarg.h`:** `va_list`, `va_start`, `va_arg`, `va_end`, `va_copy` (uses `__builtin_va_*` under GCC/Clang and includes a 4-byte-aligned i386 cdecl stack fallback).
- **`limits.h`:** `CHAR_BIT` (`8`), `MB_LEN_MAX` (`1`), `SCHAR_MIN`/`MAX`, `UCHAR_MAX`, `CHAR_MIN`/`MAX` (respects `__CHAR_UNSIGNED__`), `SHRT_MIN`/`MAX`, `USHRT_MAX`, `INT_MIN`/`MAX`, `UINT_MAX`, `LONG_MIN`/`MAX`, `ULONG_MAX`, `LLONG_MIN`/`MAX`, `ULLONG_MAX`, and `PATH_MAX` (`260`).

---

### 4.10 `tdos386.h` (Direct `INT 0x30` Kernel Access)

`tdos386.h` exposes the inline syscall wrapper and all Concurrent DOS 386 / TurboDOS-386 constants and structures:

```c
static inline uint32_t tdos_bdos(uint32_t func, uint32_t info);
```

- **Standard CDOS 386 constants:** `BDOS_F_USERNUM` (`32`), `BDOS_F_LOCK` (`42`), `BDOS_F_UNLOCK` (`43`), `BDOS_DRV_SPACE` (`46`), `BDOS_T_SET` (`104`), `BDOS_T_GET` (`105`), `BDOS_P_CODE` (`108`), `BDOS_P_DELAY` (`141`), `BDOS_P_DISPATCH` (`142`), `BDOS_P_CLI` (`150`), `BDOS_S_OSVER` (`163`), `BDOS_CON_CLEAR` (`221`), `BDOS_MEM_LAYOUT` (`228`).
- **TurboDOS-386 extended constants:** `TDOS_NODE_INFO` (`230`), `TDOS_ALLOC_INFO` (`231`), `TDOS_CHDIR` (`232`), `TDOS_GETCWD` (`233`), `TDOS_MKDIR` (`234`), `TDOS_RMDIR` (`235`), `TDOS_OPEN_LEN` (`236`), `TDOS_MAKE_LEN` (`237`), `TDOS_SET_LEN` (`238`), `TDOS_GET_LEN` (`239`), `TDOS_LOCK_RANGE` (`240`), `TDOS_USER_FUNC` (`241`).
- **`T-41` routing macros (`tdos_usrfn_t.route_ch`):** `TDOS_ROUTE_LOCAL` (`0x00`), `TDOS_ROUTE_DRV(d)` (`0x10 | (d & 0x0F)`), `TDOS_ROUTE_PTR(p)` (`0x20 | (p & 0x0F)`), `TDOS_ROUTE_QUE(q)` (`0x30 | (q & 0x0F)`), `TDOS_ROUTE_NODE` (`0xFE`), `TDOS_ROUTE_SERVER` (`0xFF`).
- **Structures:** `tdos_time_t`, `tdos_nodeinfo_t`, `tdos_allocinfo_t`, `tdos_cwd_t`, `tdos_lock_t`, `tdos_usrfn_t`.

---

### 4.11 64-Bit Compiler-RT Helpers (`src/div64.c`)

Because `-nostdlib` omits `libgcc`, `libc386.a` provides the 32-bit x86 ABI helpers that GCC/Clang emit for `int64_t` and `uint64_t` `/` and `%` and for the bit-counting builtins:

```c
uint64_t __udivmoddi4(uint64_t a, uint64_t b, uint64_t *rem);
uint64_t __udivdi3(uint64_t a, uint64_t b);
uint64_t __umoddi3(uint64_t a, uint64_t b);
int64_t  __divdi3(int64_t a, int64_t b);
int64_t  __moddi3(int64_t a, int64_t b);
int64_t  __divmoddi4(int64_t a, int64_t b, int64_t *rem);  /* gcc 13: / and % together */
int      __popcountsi2(uint32_t x);
int      __popcountdi2(uint64_t x);
int      __ctzdi2(uint64_t x);
int      __clzdi2(uint64_t x);
```

- Fast-paths 32-bit division when `(a >> 32) == 0 && (b >> 32) == 0`.
- Returns `0` (and sets `*rem = 0` in `__udivmoddi4`) if `b == 0`.

---

## 5. File I/O Semantics

### 5.1 16-Slot Descriptor Table (`src/io.c`)

`libc386` maintains a fixed `MAX_FDS = 16` table (`g_fds[0..15]`) and a matching `FOPEN_MAX = 16` `FILE` table (`_iob[0..15]`):

| FD Range | Backing Device | Behavior |
|---|---|---|
| `0` (`stdin`) | Console `C_READ` (`1`) | Reads characters until `count`, `\n`, `\r` (echoes `\n` via `C_WRITE` and stores `'\n'`), `0x1A` (`^Z`), or `0x04` (`^D`). `lseek()` fails with `ESPIPE`. |
| `1` (`stdout`), `2` (`stderr`) | Console `C_WRITE` (`2`) | Translates each `'\n'` to `'\r'` + `'\n'` on `write()`. `lseek()` fails with `ESPIPE`. |
| `3..15` | 36-byte CP/M FCB | Random-record file I/O using a static 128-byte DMA buffer (`g_dma`) configured via `F_DMAOFF` (`26`). |

### 5.2 Byte-Exact Lengths & Partial-Record RMW

Unlike raw CP/M files (which are padded to 128-byte record boundaries), `libc386` preserves exact byte lengths on FAT12/FAT16 and `tdfsd` drives via `TPCSUP`/`FATMGR` extensions, with automatic fallback on classic CP/M drives:

1. **Opening (`open()`):**
   - Existing files call `TDOS_OPEN_LEN` (`236`) with `FCB[32] = 1` (read-only) or `0` (shared RW); if unsupported (`0xFFFF`), falls back to `F_OPEN` (`15`).
   - The byte length is taken from `TDOS_GET_LEN` (`239`), else from `TDOS_OPEN_LEN`, but only if it ends within the last 128-byte record counted by `F_SIZE` (`35`); without a recorded length `T-49` can return uninitialised bytes. Otherwise the size is `F_SIZE * 128`. (`FATMGR` reports only the low 16 bits of the record count for files of 8 MB and more, so for those the low 16 bits are compared.)
   - New or `O_TRUNC` files call `F_DELETE` (`19`, when `O_TRUNC` is active) and `TDOS_MAKE_LEN` (`237`), falling back to `F_MAKE` (`22`). `O_CREAT | O_EXCL` probes with `F_OPEN` (`15`) and fails with `EEXIST` if the file exists.
2. **Reading & Writing (`read()`, `write()`):**
   - Translates current byte offset `slot->pos` to 128-byte record `rec = slot->pos >> 7` and intra-record offset `off = slot->pos & 127U`, invoking `F_READRAND` (`33`) / `F_WRITERAND` (`34`).
   - **Partial-record Read-Modify-Write:** When writing less than a full 128-byte record (or at a non-zero `off`) inside an existing record (`(rec << 7) < slot->size`), `write_record_rmw()` reads the existing record first via `F_READRAND`, zero-pads any bytes past `slot->size`, patches the new bytes at `off`, and writes the 128-byte record back via `F_WRITERAND`. A read result of `1` or `4` (unwritten data or extent) counts as zeros; any other read error makes `write()` fail with `EIO` and leaves the record as it was.
   - **Sparse Seeks:** Seeking past `slot->size` (`lseek()`) and writing zero-fills the intervening gap (`zero_fill_gap()`).
3. **Closing (`close()`, `exit()`):**
   - If the file was modified (`slot->dirty`), writes the 32-bit `slot->size` into `FCB[32..35]` and invokes `TDOS_SET_LEN` (`238`) before calling `F_CLOSE` (`16`).
   - If `TDOS_SET_LEN` fails on a drive that answered `TDOS_GET_LEN` when the file was opened, `close()` still closes the file and frees the descriptor but returns `-1` with `errno = EIO`. On drives without exact lengths the failure is ignored.
   - Note that `exit()` (and returning from `main()`) flushes `stdio` buffers and closes all open FDs `3..15` automatically.

### 5.3 Drive & Subdirectory Path Handling

`parse_path()` accepts paths in any of the following forms:
- Plain 8.3 name: `"REPORT.TXT"` (uses current logged drive and CWD)
- Drive-prefixed name: `"E:DATA.BIN"` (`A:`–`P:`, case-insensitive)
- Subdirectory path (forward or back slashes): `"SUB/OUT.DAT"`, `"/LOGS/ERR.LOG"`, `"O:\\SRC\\APP.C"`

Rules & behavior:
- **8.3 formatting:** The basename is uppercased and truncated to 8 characters; the extension is uppercased and truncated to 3 characters. Wildcards (`*`, `?`) and extra dots in the extension are rejected with `EINVAL`.
- **Transparent directory switching:** When a directory prefix is present, `io.c` saves the target drive's current working directory via `TDOS_GETCWD` (`233`), calls `TDOS_CHDIR` (`232`) to enter the directory, performs the FCB call (`open`, `unlink`, or `rename`), and restores the saved working directory via `TDOS_CHDIR` (`232`).
- **User numbers:** On a drive of tdfsd only user 0 has directories. Under user numbers 1 through 31, `open`, `unlink` and `rename` fail with `ENOENT` for a path into a directory. `"/NAME.EXT"` and `"NAME.EXT"` are then files of the user number.
- **`rename()`:** Requires `oldpath` and `newpath` to reside on the same drive and directory; otherwise fails with `EXDEV`. A name without a drive letter means the default drive (`DRV_GET`, `25`).
- **`chdir()`, `getcwd()`, `rmdir()`:** Wrap `TDOS_CHDIR` (`232`), `TDOS_GETCWD` (`233`) (returning `"D:<path>"`), and `TDOS_RMDIR` (`235`). For directory creation, call `tdos_bdos(TDOS_MKDIR, (uint32_t)path)` from `<tdos386.h>`.

---

## 6. Worked Examples

### 6.1 CLI Arguments & Buffered `stdio` File Copy

```c
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "Usage: COPYFILE <src> <dst>\n");
        return EXIT_FAILURE;
    }

    FILE *in = fopen(argv[1], "rb");
    if (!in) {
        perror(argv[1]);
        return EXIT_FAILURE;
    }

    FILE *out = fopen(argv[2], "wb");
    if (!out) {
        perror(argv[2]);
        fclose(in);
        return EXIT_FAILURE;
    }

    unsigned char buf[4096];
    size_t n, total = 0;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            perror(argv[2]);
            fclose(in);
            fclose(out);
            return EXIT_FAILURE;
        }
        total += n;
    }

    int err = ferror(in);
    if (err) perror(argv[1]);
    fclose(in);
    if (fclose(out) != 0) {
        perror(argv[2]);
        return EXIT_FAILURE;
    }

    printf("Copied %zu bytes from %s to %s\n", total, argv[1], argv[2]);
    return err ? EXIT_FAILURE : EXIT_SUCCESS;
}
```

### 6.2 `malloc` / `qsort` / `setjmp` Error Recovery

```c
#include <stdio.h>
#include <stdlib.h>
#include <setjmp.h>

static jmp_buf g_err_jmp;

static int cmp_i32(const void *a, const void *b) {
    int va = *(const int *)a;
    int vb = *(const int *)b;
    return (va > vb) - (va < vb);
}

static void parse_or_abort(const char *s, int *out) {
    char *end = NULL;
    long v = strtol(s, &end, 0);
    if (end == s || *end != '\0') {
        longjmp(g_err_jmp, 2);
    }
    *out = (int)v;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("Usage: SORTNUMS <n1> [n2 ...]\n");
        return 1;
    }

    int count = argc - 1;
    int * volatile vals = (int *)malloc((size_t)count * sizeof(int));
    if (!vals) {
        perror("malloc");
        return 1;
    }

    int rc = setjmp(g_err_jmp);
    if (rc != 0) {
        fprintf(stderr, "Parse error (code %d); freeing buffer\n", rc);
        free(vals);
        return 1;
    }

    for (int i = 0; i < count; i++) {
        parse_or_abort(argv[i + 1], &vals[i]);
    }

    qsort(vals, (size_t)count, sizeof(int), cmp_i32);
    for (int i = 0; i < count; i++) {
        printf("%d%c", vals[i], (i + 1 == count) ? '\n' : ' ');
    }

    free(vals);
    return 0;
}
```

### 6.3 Mixing `libc386` with Direct `tdos_bdos()` and `T-41` RPC

```c
#include <stdio.h>
#include <string.h>
#include <tdos386.h>

int main(void) {
    tdos_nodeinfo_t ni;
    memset(&ni, 0, sizeof(ni));
    if (tdos_bdos(TDOS_NODE_INFO, (uint32_t)&ni) == 0) {
        printf("Node origin=%u unit=%u ver=0x%02X priv=0x%02X\n",
               ni.origin, ni.unit, ni.version, ni.priv);
    }

    /* Query current drive allocation info */
    tdos_allocinfo_t ai;
    memset(&ai, 0, sizeof(ai));
    ai.drv = 0xFF; /* current logged drive */
    if (tdos_bdos(TDOS_ALLOC_INFO, (uint32_t)&ai) == 0) {
        printf("Drive %c: total_blks=%u free_blks=%u\n",
               'A' + ai.drv, ai.total_blks, ai.free_blks);
    }

    /* Discover the FATDIR T-41 module on the local AP */
    uint8_t rpc_buf[128];
    memset(rpc_buf, 0, sizeof(rpc_buf));
    memcpy(rpc_buf, "FATDIR  ", 8);

    tdos_usrfn_t uf;
    memset(&uf, 0, sizeof(uf));
    uf.route_ch = TDOS_ROUTE_LOCAL;
    uf.func_bl  = 0; /* 0 = module lookup */
    uf.buf_ptr  = (uint32_t)rpc_buf;

    uint32_t base = tdos_bdos(TDOS_USER_FUNC, (uint32_t)&uf) & 0xFFU;
    printf("FATDIR base_fn = %u\n", (unsigned int)base);
    return 0;
}
```

---

## 7. Constraints, Limits & Testing

### 7.1 Runtime Limits & Unsupported Features

| Resource / Feature | Limit / Behavior |
|---|---|
| Total Ring-3 TPA | 2 MB (`0x00000000`–`0x001FFFFF`) |
| Heap ceiling (`HEAP_LIMIT`) | `0x001E8000` (~96 KB stack headroom below `ESP = 0x001FFFF0`) |
| Open file descriptors (`MAX_FDS`) | 16 total (`0..2` console, `3..15` files); `FOPEN_MAX = 16` |
| `stdio` stream buffer (`BUFSIZ`) | 512 bytes static per `FILE` (`stdout` line-buffered, `stdin`/`stderr` unbuffered) |
| Filenames & paths | Strict 8.3 filenames; directory path buffer in `io.c` is 128 bytes (`FILENAME_MAX = 128`) |
| Command tail & `argv` | Max 125-byte command tail (uppercased by `CMDINT38`), `MAX_ARGV = 32`, `argv[0] = "PROG"` |
| Non-FAT CP/M drives | `TDOS_GET_LEN`/`TDOS_SET_LEN` unsupported; file sizes fall back to `F_SIZE * 128` bytes |
| Unimplemented C library features | No `scanf`/`sscanf`, no `%f`/`%e`/`%g` in `printf`, no `atexit()` public registration, `getenv()` returns `NULL`, no signals/threads/`fork`/`exec` |

### 7.2 Running the Self-Test Suite (`TSTLIBC.386`)

Build `test_libc.o` and link `TSTLIBC.386`:

```bash
make -C tools/libc386
tools/tlink86/tlink86 -m 512 -o tools/libc386/TSTLIBC.386 \
    tools/libc386/crt0_386.o tools/libc386/test_libc.o tools/libc386/libc386.a
```

Copy `TSTLIBC.386` to a TurboDOS 86 drive (e.g., `E:` or `O:` FAT16) and run it from any PC SMP Application Processor (`Alt-F1`–`Alt-F11`):

```text
0E}tstlibc
LIBC386_TEST:PASS
```

`TSTLIBC.386` verifies:
1. `malloc`/`calloc`/`realloc`/`free` 16-byte alignment, data preservation, and block coalescing.
2. `setjmp`/`longjmp` value propagation (including `longjmp(jb, 0)` returning `1`).
3. `snprintf` signed/unsigned/hex/octal formatting, width/precision, `ll`/`z`/`p` modifiers, and truncation counts.
4. `qsort`, `bsearch`, `strtol` base auto-detection, and `strtoul` `ERANGE` overflow detection.
5. 64-bit unsigned and signed division/modulo (`__udivdi3`, `__umoddi3`, `__divdi3`, `__moddi3`, `__divmoddi4`) and bit counting (`__popcountdi2`, `__ctzdi2`, `__clzdi2`).
6. Byte-exact 200-byte file creation (`w+b`), random-access overwrite straddling the 128-byte record boundary (offset `125`), `fseek(..., SEEK_END)`/`ftell() == 200`, content verification, EOF detection, and `remove()`.
7. `printf` `#` flag with zero values.
8. `ftell()` after `ungetc()`, a failed `fseek()`, append streams and `O_APPEND` descriptors, and `rename()` across drives (`EXDEV`).
