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
| 8086 | Open Watcom v2, and nasm | 5,456 bytes | 3,200 |
| Z80 | SDCC 4.2 or later (`apt install sdcc`) | 5,995 | 2,995 |
| TurboDOS-Zig | `zig cc`, the compiler of the kernel | about 11,000 | about 8,000 |

Open Watcom has no Debian package. Unpack a [snapshot for Linux](https://github.com/open-watcom/open-watcom-v2/releases) into a folder and name it in `WATCOM` (default `~/src/watcom`). The build needs `binl64/wcc`, `binl64/wlink`, `h/` and `lib286/` from it.

Without Open Watcom `build/build-dist.sh` and `pcsmp/build.sh` still work, and say so: `DIR.CMD` is then the older one, `pcsmp/DIR.A`, and there is no `MOUNT.CMD`. The release image and the live demo need the compiler. TurboDOS can't compile C itself, so there `DIR.CMD` is the one that Linux made, with its source beside it.

## Writing for small processors

- Static data, no `printf`, few `u32`. The size of the whole command counts.
- The static data starts at zero on all systems, but the Z80 start file copies no initial values: give a variable its value in the code. Constants are fine.
- All names of files and the 128-byte record are in capitals and 8.3.
- T-function 21 doesn't exist for programs of TurboDOS-Zig, so `ready()` only knows there whether the other machine answers.
