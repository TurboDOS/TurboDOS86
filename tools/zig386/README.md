# TurboDOS 86 Zig `.386` Cross-Compiling SDK (`tools/zig386`)

Freestanding Zig (`0.13` / `0.14`) SDK and `zig cc` guide for targeting TurboDOS 86 32-bit `.386` protected mode (`MON32` Ring-3 flat 2 MB TPA, `INT 0x30` ABI) with [`tlink86`](../tlink86/README.md).

For the full API reference, memory map, worked examples, and troubleshooting, see **[PROGRAMMERS_GUIDE.md](PROGRAMMERS_GUIDE.md)** and the **[TurboDOS 86 32-Bit Mode Programmer's Guide](../../pcsmp/PROGRAMMERS_GUIDE_386.md)**.

## Files

| File | Description |
|---|---|
| `tdos386.zig` | Freestanding `INT 0x30` SDK: BDOS/CDOS-386 (`0..228`) & TurboDOS (`230..241`) constants, `extern struct` types, `exportStart()`, `ConsoleWriter`, `ArgIterator`, `heapSlice()` (`FixedBufferAllocator`), byte-exact `File` wrapper, and `T-41` RPC helpers. |
| `hello.zig` | Demo `.386` application verifying `S_BDOSVER`, `S_OSVER`, `TDOS_NODE_INFO`, CLI arguments, `FixedBufferAllocator`, and byte-exact `ZIGTEST.TXT` file I/O (`ZIG386_DEMO:PASS`). |
| `build.sh` | Cross-compiles `hello.zig` with `zig build-obj` and links `HELLO.386` via `../tlink86/tlink86`. |
| `tdos386_test.zig` | Host tests of `Fcb` and `File` against a mock `INT 0x30`: `zig test -target x86-linux tdos386_test.zig` (on an x86 or x86-64 Linux host). |
| `PROGRAMMERS_GUIDE.md` | Complete Zig & `zig cc` `.386` Programmer's Guide and `tdos386.zig` API reference. |

## Getting Zig 0.13 or 0.14

Other versions are not supported. Either:

- unpack a 0.13.0 or 0.14.0 archive from <https://ziglang.org/download/> and set `ZIG=/path/to/zig`, or
- install the `ziglang` package from PyPI, which contains the compiler, and set `ZIG="python3 -m ziglang"`:

```bash
python3 -m venv ~/zig-venv && ~/zig-venv/bin/pip install ziglang==0.14.0
ZIG="$HOME/zig-venv/bin/python3 -m ziglang" bash tools/zig386/build.sh
```

## Quick Start (Zig → `.386`)

```bash
# 1. Build host tlink86 (once)
make -C tools/tlink86

# 2. Cross-compile hello.zig -> hello.o -> HELLO.386
ZIG=zig bash tools/zig386/build.sh
```

Under the hood, `build.sh` runs:

```bash
zig build-obj -target x86-freestanding -mcpu=i386 -OReleaseSmall \
    -fno-PIC -fno-PIE -fno-stack-check -fstrip \
    hello.zig -femit-bin=hello.o

../tlink86/tlink86 -o HELLO.386 hello.o
```

You can also copy `hello.o` onto TurboDOS and link it natively on a PC SMP AP:

```text
0A}TLINK86 -o HELLO.386 HELLO.O
0A}HELLO foo bar
```

## File Behaviour

- `Fcb.init` (and so `File.create`, `open` and `delete`) returns `error.InvalidFilename` for a name over 8.3 or one with `?` or `*`.
- `File.read` and `File.write` return `error.ReadError` if a record cannot be read. A record never written reads as zeros.
- `File.close` returns `error.CloseFailed` if `F_CLOSE` fails, or if the exact length cannot be committed on a drive that keeps exact lengths. Call it and check the result after writing.

## Using `zig cc` for C99 `.386` Programs

`zig cc` works as a zero-dependency cross-compiler drop-in for `gcc -m32`, either freestanding with [`../tlink86/tdos386.h`](../tlink86/tdos386.h) or full C99 with [`../libc386/`](../libc386/PROGRAMMERS_GUIDE.md):

```bash
zig cc -target x86-freestanding -mcpu=i386 -Os -ffreestanding -nostdinc -nostdlib \
    -fno-pic -fno-pie -fno-builtin -fno-stack-protector \
    -Itools/libc386/include -c app.c -o app.o

tools/tlink86/tlink86 -o APP.386 tools/libc386/crt0_386.o app.o tools/libc386/libc386.a
```

## Running on TurboDOS 86 SMP

Copy `HELLO.386` to `A:` (or any FAT16 / `tdfsd` drive) and run it directly from an AP console (`Alt-F1`–`Alt-F11`):

```text
0A}HELLO foo bar
TurboDOS 86 Zig .386 SDK Demo
BDOS ver: 0x2022, OS ver: 0x2001
Node: origin=0x0000 unit=0x0000 ver=0x14 priv=0x80
Args: [0]="FOO" [1]="BAR"
TPA heap: 1990864 bytes free
ZIG386_DEMO:PASS
```

*(On slave images without resident `LOD386.A`, run `0A}CPM386 HELLO foo bar`.)*
