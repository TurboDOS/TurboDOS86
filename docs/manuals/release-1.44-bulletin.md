[All manuals](README.md)

# Release Bulletin: TurboDOS 1.44

_December 25, 2026_

TurboDOS 1.44 is the first release since 1.43 of May 1986. It is one release for Z80 systems, 8086 systems and PCs with several processors, and it is available from December 25, 2026.

## Release Summary

**All systems.** The operating system is now built entirely from source. Serial numbers are gone, the last Software 2000 patch is part of the system, and DATE and DIR show the right year after 1999.

**PCs with several processors.** This system is new. One processor is the master, and up to 11 more each run TurboDOS for one user. It reads, writes and starts from FAT disks, with directories and file dates. It also adds 32-bit programs, TCP/IP and DOS programs.

**RomWBW boards.** TurboDOS runs on Z80 and Z180 boards with the RomWBW firmware, with local disks, a banked system and a network connection to tdfsd.

**Companions.** The Linux file server tdfsd and the tpcnet programs for MS-DOS are part of the same release. TurboDOS/PC stays at version 1.08.

| Part of the release | Z80 | 8086 | PC with several processors |
| --- | --- | --- | --- |
| No serial numbers, FILMGR correction | Yes | Yes | Yes |
| Right years in DATE and DIR | Yes | Yes | Yes |
| Drives of a tdfsd server | Yes | Yes | Yes |
| FAT disks, 32-bit programs, FANLED, DOS programs | No | No | Yes |
| TCP/IP, Telnet, FTP, SSH, SFTP | No | No | In a virtual machine |

## Warnings

- **Do not use 1.43 patches with 1.44.** Patch 1.43-01 for FILMGR changes the wrong bytes in the new module. See “Upgrading from 1.43”.
- **Use the modules of one release together.** Do not mix FILMGR, LCLUSR, NONFIL or OSLOAD of 1.43 and 1.44 in one system.
- **Telnet and FTP are not encrypted.** Everyone who logs on, also by SSH or SFTP, can use all drives. These services are off until you turn them on. Use them only in a network that you trust.

## Corrections

**FILMGR.** Opening the special files `$.DIR` or `$.DSK` with C-function 15 and CR = 0FFH now returns 0 for the S1 byte. This is the Software 2000 patch of January 24, 1987 (1.43-01), now in the source for Z80 and 8086.

**DATE and DIR.** Release 1.43 showed 2026 as `<6`, and took a typed 26 as 1926. Both commands now handle years after 1999.

**DOMGR (8086).** A do-file skips the NUL characters that SEND puts at the end of a FIFO record. Before, `DO` on a FIFO ran only the first job.

**NETREQ (8086).** T-function 41 for a drive now goes to the machine that owns the drive.

## Serial Numbers Removed

The symbols for origin and unit are gone from all modules, and the sign-on line no longer ends with a serial number:

```
TurboDOS 1.44, (c) 1986 Software 2000, Inc., 2026 Lodden Services, LLC
```

- The SERIAL command is no longer needed to generate a system.
- TLINK and GEN work unchanged. They accept modules without a serial number.
- Old modules that still have a serial number link only if their origin is 18H and they all have the same unit number. Otherwise TLINK or GEN reports “Serial number violation”. Assemble such a module again without a serial number.
- For an 8086 driver that you have only as an `.O` file, the script [`build/tools/reserial16.py`](../../build/tools/reserial16.py) changes the number: `reserial16.py 18 45E FILE.O`.

## FAT Disks on the PC

The PC system reads and writes FAT disks, the disk format of MS-DOS. TurboDOS and FreeDOS can use the same partition, so files need no conversion between them.

- **Start from a FAT disk.** The system starts from a FAT16 partition of a hard disk or USB drive, without a file server.
- **Drives.** FAT12 and FAT16 partitions become TurboDOS drives, for the master and for every other processor. There are up to four in the system that starts from disk (A to D), and two in the one that starts over the network (O and P). CP/M format partitions still work next to them.
- **Directories.** CD, MKDIR and RMDIR work on FAT drives and on tdfsd drives. Each processor has its own current directory, and the prompt shows it. Commands in the root of drive A are found from any directory.
- **Exact file lengths and dates.** A file keeps its length in bytes, and the date and time of its last change.
- **Attributes.** The read-only, hidden, system and archive attributes of DOS appear as TurboDOS attributes.

The limits are:

- FAT32 and GPT disks are not supported, and names have the form 8.3.
- All files on a FAT drive belong to user 0.
- TurboDOS programs reach the first 128 megabytes of a file.
- FIFO files need a CP/M format or tdfsd drive.

See “Subdirectories” in Chapter 2 of the [User’s Guide](users-guide/UG2-files-and-disks.md).

## New in the PC System

**Several processors.** The master serves the disks and the network. Each further processor has about 958K of memory of its own for 8086 programs. PCSLIST shows their state, PCSRESET restarts one, and a processor that hangs is restarted without stopping the others.

**File dates.** Files on FAT and tdfsd drives have the date and time of their last change. `DIR ;D` shows them, and C-function 102 returns them to programs. CP/M drives have no dates.

**Command line editing.** The module FANLED calls back the last command and lets you edit it with control keys or the cursor keys.

**32-bit programs.** Programs of type `.386` run from the prompt on every processor but the master. The release has the linker TLINK86, the C library LIBC386, the assembler FASM and a module for Zig. See the [32-Bit Programmer’s Guide](32-bit-programmers-guide/README.md).

**TCP/IP.** The command TCPIP gives the machine one fixed IP address and answers ping. It can serve Telnet for the consoles and FTP for the files. TCPIPS adds SSH and SFTP, with logon by password or Ed25519 key. TCPIPS contains wolfSSL and wolfSSH and is under the GNU General Public License, version 3.

**Virtual machines.** TCPIP is also the QEMU guest agent, so that Proxmox can show the address and shut TurboDOS down cleanly. An Ansible collection manages files and users over SFTP and runs commands over SSH.

**DOS programs.** TPC3 runs MS-DOS programs and has a DOS prompt. A processor can also run FreeDOS 1.4 while the others run TurboDOS. See [Chapter 6 of the TurboDOS/PC Guide](turbodos-pc-guide/PCG6-freedos-on-an-ap.md).

**Comm channels and background jobs.** Programs reach COM1 to COM4 with T-functions 34 to 40. A processor can work through a queue of jobs that users fill with BATCH.

## TurboDOS for RomWBW Boards

The release includes TurboDOS for Z80 and Z180 boards that run [RomWBW](https://github.com/wwarthen/RomWBW), such as the RC2014 and the SC126. The drivers do their input and output through the RomWBW firmware, so one set of modules serves the different boards.

- **Two systems.** The banked system leaves about 61K for programs. The non-banked system leaves about 31K and suits boards without a free memory bank.
- **Local disks.** TurboDOS uses the hd1k and hd512 disk slices of RomWBW, and its ROM and RAM disks.
- **Network.** A board can use the drives and printer of a tdfsd server next to its own disks. The connection is a serial line or, on the SC126, Ethernet with a W5500 module.
- **Clock.** Date and time are set from the clock of the board at start-up.
- **Sources on the disk.** A bootable disk image holds all sources, and command files that rebuild the system on the image itself. It starts without CP/M. So far it has run in the SIMH simulator only.

The drivers and instructions are at [github.com/TurboDOS/RomWBW](https://github.com/TurboDOS/RomWBW).

## Companions

**tdfsd.** Linux directories become TurboDOS drives, with file sharing, locks, printing and FIFO files. It serves Z80 boards, 8086 slaves, PCs and MS-DOS machines at the same time. See the [TDFSD File Server Guide](tdfsd-guide/README.md).

**tpcnet.** TPCRDR gives MS-DOS 3.31 and FreeDOS 1.4 the drives of tdfsd over a packet driver. A new network driver lets TurboDOS/PC 1.08 do the same.

**Min-eZ.** Drivers for the Min-eZ board (eZ80F91) are included with the Z80 sources.

## Changed Functions

| Function | Change | Systems |
| --- | --- | --- |
| C-function 102, Read File Date Stamps | New | PC with several processors |
| T-function 12, Return Serial Number | Origin and unit are always 0. The version byte stays 14H | All |
| T-function 41, User-Defined Function | Goes to the machine that owns the drive | 8086 |
| T-functions 34 to 40, comm channels | COM1 to COM4 are supported | PC with several processors |

## Upgrading from 1.43

1. Remove patch 1.43-01 from your `.PAR` files. On the Z80 these are the lines `OPNFIL+3D = PATCH` and `PATCH = ...`. On the 8086 they are `OPNFIL+0X4A = [PATCH]` and `PATCH = ...`.

   The files for RomWBW and Min-eZ in this release are already changed. This step is for your own files.
2. Replace all modules or packages of 1.43 with those of 1.44.
3. Generate the system again with GEN or TLINK. Your own drivers need no change for 1.44.
4. Replace the boot images, and the slave systems that your master sends out.
5. Copy the new DATE and DIR commands to your system drive.

## Known Problems and Limits

- LOGON and LOGOFF are unchanged. They were not corrected for years after 1999.
- COPY does not keep the date of a file. A file sent by FTP or SFTP gets the date of the upload.
- TCP/IP needs a virtio network card and a start from a FAT disk. There is no DHCP, only a fixed address.
- FAT drives are FAT12 or FAT16 only, with the limits listed under “FAT Disks on the PC”.
- If a program writes far past the end of a file on a FAT drive, the part it skipped can show old disk contents.
- FreeDOS on a processor starts with the date January 1, 1980. A program that uses an I/O port or divides by zero restarts that processor.
- TPCRDR has no printing, and accepts record locks without locking anything.
- When two Z80 masters on serial links to tdfsd use each other’s drives at the same moment, one of them can get an empty DIR or “Unable to create destination file”. Release 1.43 does the same. The cause is not known yet.

## What Was Tested

| System | Tested on | Not tested |
| --- | --- | --- |
| Z80 1.44 | SIMH: RomWBW, banked and non-banked | Real boards with 1.44, Z180 with W5500, Min-eZ |
| 8086 1.44 slaves | QEMU with tdfsd: serial line, NE2000 and virtio-net | Real hardware with 1.44, a start with OSLOAD, the board drivers of 1986 |
| PC system 1.44 | QEMU with 4 processors, started from a FAT disk: resets, directories, copying and stress | A real PC with 1.44, KVM |
| 1.43 and 1.44 in one network | PC system in QEMU, a master of one release with processors of the other, both ways. Z80 in SIMH, two machines using each other’s drives through tdfsd | Real hardware, 8086 machines with Z80 drives |

In a mixed network, a 1.43 part keeps its 1.43 behavior: it still reports a serial number, and a 1.43 master without patch 1.43-01 does not open `$.DIR` and `$.DSK` with CR = 0FFH.

Both the PC system and the Z80 system have been booted on real hardware, a ThinkPad laptop and an SC126 board. Those builds still had version 1.43.

The RomWBW drivers ran on a real SC126 in December 2026, with TurboDOS 1.43: banked and non-banked, with local disks and Ethernet.

A test build of the PC system, still with version 1.43, ran on a ThinkPad laptop in December 2026. It was started over the network, and the processors, consoles and drives worked. The PC system also runs in a Proxmox virtual machine. Starting from a FAT disk and using a real COM port have not been tested on a real PC.

## Where to Get It

The sources, manuals and this bulletin are at [github.com/TurboDOS](https://github.com/TurboDOS). Ready-made bootable disks, with all sources on them, are there for the [PC system](https://github.com/TurboDOS/TurboDOS86/releases/download/v1.44/turbodos-1.44-pcsmp.zip) and for [RomWBW in SIMH](https://github.com/TurboDOS/TurboDOS_Z80/releases/download/v1.44/turbodos-1.44-z80-simh.zip).

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication. TurboDOS is a registered trademark of Software 2000, Inc._
