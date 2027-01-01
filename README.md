# TurboDOS 8086 (1.45) source

This repository holds the disassembled TurboDOS 8086 operating-system modules as TASM source files (`*.A`), with the source defects found during verification fixed. It also holds the PACKAGE lists for the standard packages and the scripts that rebuild the modules and check them against the shipped distribution.

## Release 1.45: ready to run

[`images/turbodos-1.45-pcsmp.zip`](images/turbodos-1.45-pcsmp.zip) is a bootable disk with TurboDOS 86 1.45 for PCs with several processors. It needs no server. One processor is the master and up to 11 more each run TurboDOS for one user. All commands are on it, and all sources with command files that rebuild the system on the disk itself.

```
unzip images/turbodos-1.45-pcsmp.zip && cd turbodos-pcsmp
qemu-system-i386 -machine pc -smp 4 -m 64 -net none -drive file=turbodos-pcsmp.img,format=raw,if=ide
```

Alt-F1 is the first user, Alt-F12 the master. `README.TXT` in the zip says what is on each drive and how to rebuild. The image has been tested in QEMU, not on a real PC. How it is made: [release/README.md](release/README.md).

For Z80 computers there is a disk with the RomWBW version, which runs in the SIMH simulator, in [TurboDOS_Z80](https://github.com/TurboDOS/TurboDOS_Z80). The drivers for RomWBW boards such as the RC2014 and the SC126 are in [RomWBW](https://github.com/TurboDOS/RomWBW).

The image also contains FreeDOS, SYSLINUX, the flat assembler and lwIP, which have their own licences.

## Verification status

Every documented OS module was checked: the 38 in STDMASTR, the other standard-package and optional modules, and the DSKTBL and LSTTBL table variants. Each one assembles cleanly with TurboDOS `TASM.CMD`. Its code, data, symbols and fixups match the shipped `.O` file of release 1.43, except for the modules that changed since on purpose:

| Module | Change since 1.43 |
|---|---|
| `DOMGR` | Do-files skip NUL characters, so that every job of a `DO BATCH` queue runs, not only the first |
| `DRVTBL` | New, optional: drives, user areas and search drive of a session (see [below](#drives-of-a-session)) |
| `FILMGR` | Opening `$.DIR` or `$.DSK` with CR = 0xFF returns 0 for the S1 byte (the Software 2000 patch 1.43-01, now in the source) |
| `LCLUSR` | New sign-on line, `TurboDOS 1.45, (c) 1986 Software 2000, Inc., 2026 Lodden Services, LLC`, without the serial number |
| `NETREQ` | T-function 41 goes to the machine that owns the drive |
| `NETREQ`, `FILCOM`, `DSKMGR`, `DSPOOL`, `DOMGR` | They ask `DRVTBL` for the drives and user areas of the session, if it is in the system. Without it they work as before, but T-functions 25 and 26 for a drive that isn't there return an error |
| `NONFIL` | T-function 12 returns 0 for the origin number, and the release in the place of the unit number: 0x0145 for 1.45. The version byte stays 0x14 |
| `OSLOAD` | The copyright line of the loader no longer ends with the serial number |
| all | The serial number (`Origin` and `Unit`) is gone |

The device-driver sources are included as they are and have not been verified yet.

`build/build-stdmastr.sh` and `build/build-modules.sh` also have an `exact` stage. That stage changes only the source layout, never the bytes produced. With it, all six standard packages of the last 1.43 state (tag `v1.43-last`) come out **byte-identical** to the shipped files: STDLOADR, STDSINGL, STDSPOOL, STDMASTR, STDSLAVE and STDSLAVX. See [build/REPORT.md](build/REPORT.md) for the details, the list of defects, and notes on the `.O` format.

## Layout

| Path | Contents |
|---|---|
| `*.A` | module sources; lines changed by the verification fixes are tagged `[fixed]` |
| `docs/manuals/` | the TurboDOS 1.4 manuals in Markdown (User's, Programmer's and Implementor's Guides for 8086 and Z80, TurboDOS/PC Guide, 1.43 release bulletin); start at its README.md |
| `docs/pdf/` | the same manuals as PDF files, made with `docs/tools/` |
| `docs/plans/` | the roadmap (`ROADMAP.md`) and its plans |
| `pkg/STD*.PKG` | PACKAGE lists for the six standard packages, in the shipped module order. The slave packages use `DSKTBLS` and `LSTTBLS`. |
| `build/` | rebuild and compare scripts, Python tools for `.O` files, and the report |
| `pcsmp/` | PC SMP/V86 multi-CPU TurboDOS 86 for real PCs and QEMU (PXE UNDI & standalone FAT16/SYSLINUX, PC screen or serial consoles, `FATMGR`, `TPC3` MS-DOS 3.30 emulator, and native 32-bit Ring-3 `.386` mode) — see [pcsmp/README.md](pcsmp/README.md), [pcsmp/PROGRAMMERS_GUIDE_386.md](pcsmp/PROGRAMMERS_GUIDE_386.md), and [pcsmp/TPC3.md](pcsmp/TPC3.md) |
| `release/` | standalone release image: the PC system with every 8086 and Z80 source and DO files that rebuild both on the disk ([README](release/README.md)) |
| `tools/tlink86/` | Open-source TurboDOS 86 linker (`tlink86` host, native `TLINK86.CMD` with 8086 CPU guard, self-hosted `TLINK86.386` supporting static `.a` archives, dynamic ELF32 section tables, and byte-exact I/O) — see [tools/tlink86/README.md](tools/tlink86/README.md) |
| `tools/libc386/` | Freestanding C99 runtime library (`crt0_386.o`, `libc386.a`, 14 8.3 headers) — see [LibC386 Programmer's Guide](tools/libc386/PROGRAMMERS_GUIDE.md) |
| `tools/fasm386/` | Native self-hosting Flat Assembler 1.73.32 (`FASM.386`) — see [FASM.386 Programmer's Guide](tools/fasm386/PROGRAMMERS_GUIDE.md) |
| `tools/zig386/` | Zig 0.13/0.14 cross-compiling SDK (`tdos386.zig`, `zig build-obj` / `zig cc`) — see [Zig386 Programmer's Guide](tools/zig386/PROGRAMMERS_GUIDE.md) |
| `cmds/` | `DIR` and `MOUNT` in C, one source for the 8086, the Z80 and TurboDOS-Zig — see [its README](cmds/README.md) |
| `tools/sshd/` | SSH server for [TurboDOS-Zig](https://github.com/TurboDOS/TurboDOS-Zig) on RV64, RV32 and x86-64, with wolfSSH — see [its README](tools/sshd/README.md) |
| `tools/ansible/` | Ansible collection `turbodos.tdos`: files, settings and users of TurboDOS machines over SFTP — see [its README](tools/ansible/ansible_collections/turbodos/tdos/README.md) |

## Building the distribution from source

`build/build-dist.sh OUTDIR` assembles every OS module and builds the six standard packages, in a few seconds. It needs the `emu2-cpm86` emulator (`EMU`) and a folder with `TASM.CMD`, `TLINK.CMD` and `PACKAGE.CMD` (`TOOLS`), but none of the `.O` files of 1986. It also builds `DATE.CMD` from `pcsmp/DATE.A`, and `DIR.CMD` and `MOUNT.CMD` from the C sources in [`cmds/`](cmds/README.md), which needs Open Watcom (`WATCOM`) and nasm. Without them it says so, makes `DIR.CMD` from `pcsmp/DIR.A`, and leaves out `MOUNT.CMD`. `DATE.CMD` and `DIR.CMD` replace the 1.43 commands on every 8086 system. `pcsmp/build.sh` runs it by itself. For [tdfsd](https://github.com/TurboDOS/tdfsd), give OUTDIR to `scripts/sysgen.sh` as its tools directory.

The modules have no serial number, and TLINK accepts them like that. An old driver that you only have as a `.O` file must have origin 18h and the same unit number as other old files: `build/tools/reserial16.py 18 45E FILE.O` sets both. The script does not build the board drivers (`BOARD_MODULE.A`), which are not verified.

A system with this `FILMGR` must not have patch 1.43-01 (the lines `OPNFIL+0X4A = [PATCH]` and `PATCH = ...`) in its `.PAR` file: the correction is in the source.

## Drives of a session

`DSKAST` is the drive table of the machine. Nothing stops a program from changing it, and a local drive that a program marks as offline there loses what is still in the disk buffers. With the module `DRVTBL`, the session has a table of its own, a list of the user areas that a normal user may change to, and a search drive. `DSKAST` stays the table of the machine: the disks, the server and the spooler use it.

```
USRSUP                  in the .GEN file
DRVTBL
```

- **Who may change them:** privileged users, and any program while nobody is logged on. So `LOGON` can set the limits of a user before T-function 14, and the user can't undo them. A log-off puts everything back. The `LOGON` of today doesn't use it. The command is `MOUNT` ([`cmds/`](cmds/README.md)), which asks for a privileged user, and `DIR` shows where a drive is.
- **The session starts with the drives of the machine.** It can have a local drive offline, but `DRVTBL` refuses that for `DSKAST`, and it refuses another drive in the place of a local one.
- **A user area** that isn't the user's own can be allowed: C-function 32 and the prompt (`3:`) then go there and back.
- **Files:** a drive with a do-file or a print job that is open can't be changed. A program that changes a drive while it has files open on it goes on with the files of the same name on the new drive. A log-off closes do-files and ends the print job first, if it takes away their drive. A file can only be queued for printing from a drive that is the same one for the machine.

The calls (T-function 41) are at the top of `DRVTBL.A`. They go back to the System Manager of Lodden Technology (1985). `DRVTBL.MAC` in [TurboDOS_Z80](https://github.com/TurboDOS/TurboDOS_Z80), where a machine can have several sessions, and the TurboDOS-Zig kernel have the same. The module and the changes take about 900 bytes. The slaves of [tdfsd](https://github.com/TurboDOS/tdfsd) have it, and its `tests/qemu_gate9.py` tests it. The PC system in `pcsmp/` does not.

## Comparing with the shipped files

You need the `emu2-cpm86` emulator, TurboDOS `TASM.CMD` and `PACKAGE.CMD`, and the shipped `.O` files to compare against. These are not part of this repository. Point the scripts at them with environment variables: `EMU`, `TOOLS` (the folder with TASM.CMD and PACKAGE.CMD), and `SHIP`/`SHIPDIR` (the shipped .O files).

```bash
build/build-stdmastr.sh "$PWD/build/stdmastr"
build/build-modules.sh "$PWD/build/others" "CONREM CPMSUP DSPSGL LDRMSG MPMSUP MSGFMT NETFWD NETLOD NETREQ OSLOAD PATCH QUEMGR RTCNUL SGLUSR SUBMIT OSBOOT USRSUP CMDHDR TPCSUP"
build/build-modules.sh "$PWD/build/tables" "DSKTBLS LSTTBLS DSKTBLML LSTTBLM"
build/build-packages.sh
```

To build a package by hand, assemble each module (`TASM module`), then run `PACKAGE STDMASTR` with `pkg/STDMASTR.PKG` in the same directory as the `.O` files.
