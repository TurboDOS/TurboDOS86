# Release image: standalone PC with several CPUs

`mkpcsmp.sh` makes a bootable disk with TurboDOS 86 for PCs with several CPUs
(`pcsmp/`), every source and DO files that rebuild all of it on the disk, and
the Z80 version, which rebuilds under TZ80. It needs no tdfsd. Tested in QEMU
only.

```sh
pcsmp/build.sh                         # and FASM, TCPIP, Zig: live-demo/README.md
release/mkpcsmp.sh turbodos-pcsmp.img
release/imgtest.py turbodos-pcsmp.img
```

It uses `LAB`, `DIST86` and `EMU` as `pcsmp/build.sh` and `live-demo/mkdemo.sh`
do, a clone of [RomWBW](https://github.com/TurboDOS/RomWBW) (`ROMWBW`, default
`~/src/RomWBW`) for its `release/mkz80.sh`, and what that script needs
(`Z80SRC`, `DISTZ80`).

[`README.TXT`](README.TXT) goes to `A:` of the image and says what is on each
drive, how to rebuild, and what can't be rebuilt on the disk (32-bit and boot
code, which needs NASM and C on Linux). In short: `K:`, `1:`, `DO REBUILD`,
`DO INSTALL` for the 8086 version, `L:`, `3:`, `DO REBUILD` for the Z80 one.

| File | What it is |
|---|---|
| `mkpcsmp.sh` | the image: the FAT16 partition of the live demo and an hd1k partition with the sources |
| `imgtest.py` | deletes all objects, systems and built programs on a copy, rebuilds both versions at the same time on two APs, installs, starts again, compares |
| `BUILDSMP.DO`, `INSTALL.DO`, `REBUILD.DO` | go to the image. `BUILDOS.DO` is made by the script from the package lists |
| `SYSJOIN.A` | puts SMPMAIN.SYS and a master in one file, as `pcsmp/build.sh` does on Linux |

The systems and programs are built by running the DO files under emu2 and
must equal those of `pcsmp/build.sh`, or the script stops. A module added to
`pcsmp/build.sh` therefore goes into `BUILDSMP.DO` too.

The copies on the image have origin 18 and one unit number (TLINK refuses a
mix; the sources of 1.43 have several). This does nothing once the sources
have no `Origin` and `Unit`.

The released image is [`images/turbodos-1.44-pcsmp.zip`](../images/).
