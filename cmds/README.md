# Commands in C

`DIR` and `MOUNT` are one C source each for three systems: TurboDOS-86, TurboDOS for the Z80 (Z180, eZ80) and TurboDOS-Zig. The User's Guide, chapter 5, describes them.

| File | What it is |
|---|---|
| `dir.c`, `mount.c` | the commands |
| `tdos.h` | what they share: console output, the command tail, the file system and the place of a drive. Its head lists what a system must supply |
| `sys.h`, `crt.asm` | the supply for TurboDOS-86: the types, and the start and the system calls for nasm |
| `cmdhdr.py` | makes a `.CMD` of one group from the linker's output |
| `build.sh OUTDIR` | builds `DIR.CMD` and `MOUNT.CMD` |
| `copies.sh` | compares or copies the shared files |

**The first two rows are the master.** [TurboDOS_Z80](https://github.com/TurboDOS/TurboDOS_Z80) has copies in `cmds/` and [TurboDOS-Zig](https://github.com/TurboDOS/TurboDOS-Zig) in `src/user/cmds/`, each with its own `sys.h` and start file. A change is made here, goes there with `cmds/copies.sh --copy FOLDER...`, and is built and tested on all three systems.

## Compilers

| System | Compiler | DIR | MOUNT |
|---|---|---|---|
| 8086 | Open Watcom v2, and nasm | 5,504 bytes | 3,200 |
| Z80 | SDCC 4.2 or later (`apt install sdcc`) | 6,041 | 2,992 |
| TurboDOS-Zig | `zig cc`, the compiler of the kernel | about 36,000 | about 8,000 |

`dir.c` has some lines under `#ifdef LONGDIR`. Only TurboDOS-Zig defines it, which has long file names on FAT drives and one line per file. Its parts are in its own `longdir.h` and `longdir.zig`. `DIR.CMD` and `DIR.COM` are the same bytes without them.

Open Watcom has no Debian package. This takes the parts that the build needs (`binl64`, `h`, `lib286`) from the project's latest snapshot for Linux, a download of 160 MB:

```sh
sudo apt install nasm
mkdir -p ~/src/watcom
curl -fL https://github.com/open-watcom/open-watcom-v2/releases/download/Last-CI-build/ow-snapshot.tar.xz |
    tar xJ -C ~/src/watcom ./binl64 ./h ./lib286 ./license.txt
cmds/build.sh --have && echo ready
```

Set `WATCOM` if the folder is not `~/src/watcom`. The snapshot changes with time; the sizes above are from the one of 2026-12-31.

Without Open Watcom `build/build-dist.sh` and `pcsmp/build.sh` still work, and say so: `DIR.CMD` is then the older one, `pcsmp/DIR.A`, and there is no `MOUNT.CMD`. The release image and the live demo need the compiler. TurboDOS can't compile C itself, so there `DIR.CMD` is the one that Linux made, with its source beside it.

## Writing for small processors

- Static data, no `printf`, few `u32`. The size of the whole command counts.
- The static data starts at zero on all systems, but the Z80 start file copies no initial values: give a variable its value in the code. Constants are fine.
- All names of files and the 128-byte record are in capitals and 8.3.
- T-function 21 doesn't exist for programs of TurboDOS-Zig, so `ready()` only knows there whether the other machine answers.
