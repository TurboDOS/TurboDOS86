[All manuals](README.md)

# Release Bulletin: TurboDOS 1.45

_December 2026_

TurboDOS 1.45 follows 1.44 of December 25, 2026. It adds two small eZ80 boards, brings command line editing to the Z80, and corrects errors in the network drivers and in the programs for MS-DOS. It is one release for Z80 systems, 8086 systems and PCs with several processors. What 1.44 changed is in the [bulletin of 1.44](release-1.44-bulletin.md).

## Release Summary

**Two eZ80 boards.** TurboDOS runs on the AgonLight2 and on the Min-eZ, with local disks, a network connection to tdfsd, and up to two users at the board. Each board has a zip with a system that is ready to run.

**Command line editing on the Z80.** The line editor FANLED, so far only in the PC system, is now in the Z80 packages, too.

**Consoles from Linux.** The program tdattach uses the console of a TurboDOS machine from a Linux terminal, over the network connection to tdfsd.

**MS-DOS and FreeDOS.** TPCRDR prints, locks records, survives a restart of the server, and has a NET command.

**Network corrections.** All circuit drivers and tdfsd have corrections for restarts and for two requests at the same moment. Replace the drivers and tdfsd together.

| Part of the release | Z80 | 8086 | PC with several processors |
| --- | --- | --- | --- |
| Corrected circuit drivers | Yes | Yes | Yes |
| FANLED, command line editing | New | No | Since 1.44 |
| Console from Linux (ATTACH, tdattach) | Optional | Optional | No |
| Several user sessions on one processor | AgonLight2 and Min-eZ | No | No |

## Warnings

- **Use the modules of one release together.** On the Z80, CMDINT, LCLUSR, CONTBL, DSPCHR and FANLED of 1.45 belong together.
- **Do not use 1.43 patches with 1.45.** This is unchanged since 1.44: patch 1.43-01 changes the wrong bytes in FILMGR.
- **ATTACH has no password.** Everyone who reaches the network of tdfsd can use an attached console. Use it only in a network that you trust.

## New Boards

**AgonLight2 and Agon Light (eZ80F92).** TurboDOS starts from MOS and uses disk images on the SD card and a RAM disk. The network connection is a serial line or Ethernet with an Olimex MOD-ENC28J60 module. Systems with two sessions switch between the users with Alt-F1 and Alt-F2, and the largest gives each session 63K for programs. The new command MOSXFER copies files between TurboDOS and the FAT32 card.

**Min-eZ V1.1M (eZ80F91).** TurboDOS starts from the board's CP/M with TDLOAD and has the same drive letters. The systems are TDSGL for one user, TDBPI with the network, TDMUL with two sessions on the two serial ports, and TDATT with four sessions for people who attach over the network. The systems MINEZSGL, MINEZNET and MINEZBNK of 1.44 are gone. The drivers need a BIOS that puts the external memory at 20,0000H, as V1.4 does.

The drivers and instructions are in the directories [Agon](https://github.com/TurboDOS/TurboDOS_Z80/tree/main/Agon) and [Min-Ez](https://github.com/TurboDOS/TurboDOS_Z80/tree/main/Min-Ez) of TurboDOS_Z80.

## New for the Z80

**FANLED.** Up-arrow or CTRL-R calls back the last command, and the cursor keys move within the line. FANLED takes the place of INPLN in all standard packages but STDSLMIN.

**Several sessions.** The dispatcher and the modules with the state of the local user have public labels and an optional call, SESSWP, so that a board driver can give one processor several users. Without such a driver nothing changes.

## Console from Linux

ATTACH, first published in 1985, lets another machine use a console with T-function 41. Version 2 limits the input, frees the console when a client dies, and knows its owner. The program tdattach in tdfsd is the Linux side. ATTACH is optional and in no standard package. See [attach.md](https://github.com/TurboDOS/tdfsd/blob/main/docs/attach.md) of tdfsd.

## MS-DOS and FreeDOS

**TPCRDR** locks records with the other machines, sends print output to the printers of the network, and offers the TurboDOS functions of TurboDOS/PC to programs. When the server is gone, DOS asks Abort, Retry, Fail, and the drives work again when it is back.

**NET.** The new command NET changes the drives and the printer after TPCRDR is loaded, sets the clock, and removes TPCRDR.

**CKTRDR**, for FreeDOS on a processor of a PC, is now made from TPCRDR and has all of this. See [Chapter 5](turbodos-pc-guide/PCG5-tpcnet.md) and [Chapter 6](turbodos-pc-guide/PCG6-freedos-on-an-ap.md) of the TurboDOS/PC Guide.

## Corrections

**Circuit drivers, all systems.** A driver that greeted tdfsd again after a pause looked like a restarted machine, and tdfsd dropped its open files and locks. The drivers now send their whole start identification.

**Circuit drivers, Z80.** When two processes sent a message at the same moment, one message was lost and the machine could wait forever.

**CONWBW (RomWBW).** Characters that arrive together, such as pasted text or a cursor key, lost every second one.

**tdfsd.** A COPY during a restart of tdfsd could get wrong records without an error, and restarts could use up all file handles for DOS machines. On Ethernet, lost frames are sent again after 80 milliseconds and not after 500.

**Spooled printing on the PC.** Systems that start from a FAT disk now spool to drive F of tdfsd, where tdfsd can print it.

## Upgrading from 1.44

1. Replace tdfsd.
2. Generate your systems again with the drivers and modules of 1.45. For the Z80, use the new packages.
3. Replace the boot images, and the slave systems that your master sends out.
4. On DOS machines, replace TPCRDR.COM and add NET.COM.

From 1.43, follow “Upgrading from 1.43” in the [bulletin of 1.44](release-1.44-bulletin.md) first.

## Known Problems and Limits

The limits of 1.44 still hold, but TPCRDR now prints and locks. Also:

- Locks from DOS cover whole records of 128 bytes, and a restart of tdfsd drops them.
- When two Z80 masters on serial links to tdfsd used each other’s drives at the same moment, 1.44 could give an empty DIR or “Unable to create destination file”. The corrected drivers of 1.45 did not do this in 240 rounds of a new test in SIMH. That test does not bring the fault out with the older drivers either, so we can’t say for certain that it is gone.
- The Ethernet connector of the Min-eZ has a driver that has not run on a board.

## What Was Tested

The tests in the table ran on release candidates, in simulators and emulators.

After the release, on December 28, 2026, 1.45 was installed on real systems. It started on an AgonLight2 (AGBIG) and on a Min-eZ (TDATT), and both connected to tdfsd and listed a directory there. The PC system started in a Proxmox virtual machine, where SSH, SFTP, FreeDOS on a processor and the five drives we opened worked. tdfsd runs on a Raspberry Pi. The other systems of the two boards ran there only in builds from just before the release: all of the AgonLight2, and some of the Min-eZ.

| System | Tested on | Not tested |
| --- | --- | --- |
| Z80 modules | All 63 assemble. 50 are the same as in 1.43, and 13 are changed on purpose | |
| RomWBW | SIMH: the disk rebuilds itself, and two masters use each other’s drives through tdfsd | Real boards, Z180 with W5500 |
| Min-eZ | Board simulator: all systems, sessions, network and ATTACH. SIMH: the package rebuilds itself | The other systems on a real board with 1.45, Ethernet |
| AgonLight2 | Agon emulator: all systems, sessions, network, printing and MOSXFER. SIMH: the package rebuilds itself | The other systems on a real board with 1.45 |
| 8086 slaves | QEMU with tdfsd: serial line, NE2000 and virtio-net | Real hardware |
| PC system and live demo | QEMU with several processors, started from disk and CD: commands, Telnet, SSH, SFTP, tdfsd and FreeDOS. The disk rebuilds itself | A real PC, the network start |
| MS-DOS 3.31 and FreeDOS 1.4 | QEMU: files, locks, printing, NET and restarts of tdfsd, over the network and on a processor of a PC | Real DOS machines |

## Where to Get It

The sources, manuals and this bulletin are at [github.com/TurboDOS](https://github.com/TurboDOS). Ready-made bootable disks and zips, with all sources on them, are on the release pages of [TurboDOS86](https://github.com/TurboDOS/TurboDOS86/releases) for the PC, and of [TurboDOS_Z80](https://github.com/TurboDOS/TurboDOS_Z80/releases) for RomWBW in SIMH, the Min-eZ and the AgonLight2.

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication. TurboDOS is a registered trademark of Software 2000, Inc._
