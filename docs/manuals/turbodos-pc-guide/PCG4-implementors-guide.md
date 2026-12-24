[TurboDOS/PC 1.0 Guide](README.md)

# Chapter 4: Implementor's Guide

This section is intended for OEMs and other implementors, and provides information about how to implement TurobDOS/PC on specific hardware. In particular, it explains how to implement hardware-dependent network drivers, print filters, and bootstrap ROMs. It also describes the contents of the TurboDOS/PC distribution disks in detail. This section is followed by an Appendix containing sample source listings.

### Network Driver

TurboDOS/PC requires a network driver module appropriate to the particular networking interface hardware being used. The network driver is packaged as a binary load-image file. The default name for this file is TURBOPC.DRV (although a different name may be used if it is specified in the command tail of the TURBOPC command). TurboDOS/PC loads the contents of this network driver file into memory during its initialization phase.

Source code for a sample network driver is included in the Appendix to this document, and also in a file on the distribution disk.

### Driver Calling Conventions

The network driver is always loaded so that it starts on a paragraph boundary. The driver is invoked by means of a "far call" to the entrypoint at offset zero (in other words, CS = driver segment and IP = 0), and should return using a "far return". On entry, TurboDOS/PC passes an operation code to the driver in register CL:

| CL= | Function |
|---|---|
| 0xFF | Initialize driver, return info |
| 0 | Receive message into buffer @ DS:DX |
| 1 | Send message from buffer @ DS:DX |

If CL=0xFF, the driver has an opportunity to perform any initialization that may be necessary. (This function is called only once during the initialization phase.) On return, register AX must contain the overall length of the driver module (in bytes), and register BX must contain the offset of the network parameter block (described below).

If CL=0, the driver is asked to receive the next incoming network message into the RAM message buffer whose address is passed in registers DS:DX. The maximum allowable message size (i.e. the buffer length) is passed in the first byte of the buffer. The driver should wait for an incoming message to arrive. If a message is received successfully, the driver must return AL=0. If an unrecoverable malfunction is detected, the driver must return AL=0xFF.

If CL=1, the driver is asked to send a network message from the message buffer whose address is passed in registers DS:DX. The actual length of the message is passed as the first byte of the buffer. If the message is sent successfully, the driver must return AL=0. If an unrecoverable malfunction is detected, the driver must return AL=0xFF.

For both receive and send functions, the message buffer address is passed to the driver in registers DS:DX. Note that DS is _not_ set to the driver segment on entry.

### Network Parameter Block

The driver module must include a network parameter block, and must return its address in register BX at the end of driver initialization. The structure of the network parameter block is:

| Offset | Contents |
|---|---|
| 0 | User number of root directory |
| 1 | MKDIR/RMDIR flag (0=not allowed) |
| 2 | TurboDOS compatibility flags |
| 3 | Print mode (0=dir/1=spool/2=lcl) |
| 4 | Queue/printer assignment |
| 5 | Spool drive |
| 6 | End-of-print character (0=none) |
| 7-8 | Network address of this PC |
| 9-10 | Network address of default dest. |
| 11 | Number of local drives (FF=auto) |
| 12 | Number of remote drives |
| 13-14 | Pointer to drive assignment tbl |
| 15 | Number of remote printers |
| 16-17 | Pointer to print assignment tbl |
| 18 | Number of remote print queues |
| 19-20 | Pointer to queue assignment tbl |

The MKDIR/RMDIR flag (offset 1) specifies whether or not the user is allowed to create and delete sub-directories on remote drives.

If the number of local drives (offset 11) is set to 0xFF, TurboDOS/PC uses the number of valid drives returned by MS-DOS function 14. (NOTE: PC-DOS version 3.00 always returns the number of valid drives as 5 unless you use "LASTDRIVE=d" in the CONFIG.SYS file. Other versions of MS-DOS may have similar anomalies.)

The drive assignment table consists of a three-byte entry for each remote drive. The first byte of each entry specifies a drive id (0=A, 1=B, etc.), and the following word specifies the network address of the server to which the drive belongs.

The printer and queue assignment tables have identical formats, except that the first byte of each entry specifies a printer or queue id.

### Message Structure

The structure of each network message is:

| Offset | Contents |
|---|---|
| 0 | length of message (184 maximum) |
| 1-2 | network address of destination |
| 3 | process id of source or dest. |
| 4-5 | network address of source |
| 6-7 | network address of originator |
| 8 | process id of originator |
| 9 | forwarding level |
| 10 | message format code (see below) |
| 11+ | variable-length message body |

The message format code field of the message header contains bit-encoded flags that define the format and context of each message:

| Bit | Meaning |
|---|---|
| 0 | first message of session |
| 1 | last message of session |
| 2 | continuation message follows |
| 3 | request includes FCB data |
| 4 | request includes record data |
| 5 | reply includes FCB data |
| 6 | reply includes record data |
| 7 | this is a reply message |

### The tpcnet Network Driver

> **Update (TurboDOS86):** This part describes the TURBOPC.DRV of tpcnet, which is not in TurboDOS/PC 1.08. See Chapter 5.

The TURBOPC.DRV of tpcnet is a network driver as described above. Its source file is "src/tpcpkt.asm" (in NASM syntax), and it calls itself TPCPKT. It sends each message to tdfsd in an Ethernet frame of type 0x88B5, by way of the packet driver. The protocol is described in the file "docs/link-protocol.md" of tdfsd.

A fixed header follows the entrypoint. You may change these bytes in the file:

| Offset | Contents |
|---|---|
| 0x02 | "TPCPKT" |
| 0x08 | Version of the header (1) |
| 0x0A-0x0B | Offset of the network parameter block |
| 0x0C | Interrupt of the packet driver (0 = search 0x60 to 0x80) |
| 0x0D | Version of the link protocol (1) |
| 0x0E-0x13 | Ethernet address of tdfsd (0 = find it) |
| 0x14 | Flags: bit 0 = the PC answers only during its own requests |

The network parameter block has these values:

| Offset | Contents | Value |
|---|---|---|
| 0 | User number of root directory | 0 |
| 1 | MKDIR/RMDIR flag | 0xFF (allowed) |
| 2 | TurboDOS compatibility flags | 0xB8 |
| 3 | Print mode | 2 (local) |
| 4 | Queue/printer assignment | 0 (A) |
| 5 | Spool drive | 1 (B) |
| 6 | End-of-print character | 0 (none) |
| 7-8 | Network address of this PC | 0x0100 |
| 9-10 | Network address of default dest. | 0x0101 |
| 11 | Number of local drives | 0xFF (auto) |
| 12 | Number of remote drives | 8 (A to H of 0x0101) |
| 15 | Number of remote printers | 1 (A of 0x0101) |
| 18 | Number of remote print queues | 1 (A of 0x0101) |

The assignment tables have room for 16 drives, 4 printers and 4 queues. All PCs may keep the address 0x0100, because tdfsd tells them apart by their Ethernet addresses.

WARNING: Do not use the CFGTPC program on this file. It is made for a different network driver.

TPCRDR.COM has a similar header. The offsets are those in the file:

| Offset | Contents |
|---|---|
| 0x03 | "TPCRDR" |
| 0x09 | Version of the header (1) |
| 0x0A | Interrupt of the packet driver (0 = search 0x60 to 0x80) |
| 0x0B | Version of the link protocol (3) |
| 0x0C-0x11 | Ethernet address of tdfsd (0 = find it) |
| 0x12 | Flags: bit 0 as above, bit 1 = ask tdfsd for a network address |
| 0x13-0x14 | Network address of this PC, until tdfsd assigns one |
| 0x15-0x16 | Network address of the default server (0x0101) |
| 0x17 | User number of the root directory, on drives without FATDIR |

### Print Filter

Many MS-DOS applications produce print output by means of direct calls on BIOS, bypassing the operating system. (WordStar, Lotus 1-2-3 and even Microsoft BASIC work this way.) In order to support remote printing in a useful fashion, therefore, TurboDOS/PC must intercept print requests at the BIOS level.

Rather than build such BIOS dependencies into TurboDOS/PC, a separate "print filter" is used to intercept print requests and pass them to TurboDOS/PC for remote redirection. The TURBOPRN command is a standard print filter for the IBM Personal Computer and BIOS-compatible work-alikes. TURBOPRN is furnished both in object and source form, allowing easy implementor modification.

The print filter is a transient program that terminates but stays resident. Its primary job is to intercept print output requests (INT 0x17 in the case of the IBM PC) and pass them to TurboDOS/PC via C-function 5. The filter should check the current print mode (via T-function 27) so that it can allow print output requests to proceed normally if the print mode is local.

A second function of the print filter is to flush the TurboDOS/PC print buffer (via T- function 31) whenever there has been no print output for awhile. TURBOPRN uses the timer interrupt (INT 0x1C in the IBM PC) to do this. If no timer is available, the same function might be performed by trapping console input and status calls and using them to trigger flushing of the print buffer.

For more details, consult the source code of TURBOPRN in the Appendix.

### Bootstrap ROM

TurboDOS/PC is normally loaded from a local disk immediately following the normal MS-DOS boot procedure. However, some implementors may wish to load MS-DOS and TurboDOS/PC over the network instead. Diskless workstations are an obvious case where this is desirable.

Source code for a sample bootstrap ROM is furnished in the Appendix and on the TurboDOS/PC distribution disk. The sample ROM code is very dependent upon both the MS-DOS BIOS and the networking interface hardware being used. Therefore, modifications will most likely be needed for machines that differ from the IBM PC in any significant way.

Here is the basic strategy used by the sample ROM to implement network downloading for the IBM PC:

1. A normal DOS system diskette must be prepared. It must contain a boot sector, the DOS system files (IBMBIO.COM, IBMDOS.COM, and COMMAND.COM), and the TurboDOS/PC files (TURBOPC2.COM and TURBOPC.DRV).

2. This system diskette is converted to a disk-image boot file using a special utility program BOOTFILE.COM (provided), and stored on the remote disk where the boot ROM expects to find it.

3. The boot ROM is given control by the ROM BIOS during BIOS initialization. It alters INT 0x18 (ROM BASIC entrypoint) and/or INT 0x19 (floppy disk bootstrap entrypoint). When the BIOS is done with its initialization phase, it executes INT 0x19 (if a diskette is available) or INT 0x18 (otherwise). Since these interrupt vectors have been altered, the boot ROM gets control at this point.

4. The boot ROM sends a network request to open the download boot file. It then alters INT 0x13 (BIOS physical disk I/O entrypoint) to point to a substitute disk I/O routine in the boot ROM that converts physical disk I/O requests into corresponding network rquests accessing the download boot file. The original contents of the INT 0x13 vector is saved in an unused RAM location so that the original function of INT 0x13 may be restored afterwards by the transient program LOCAL.COM (provided).

5. Using the altered INT 0x13, the boot ROM reads the normal DOS boot sector into memory at 0000:7C00 and jumps to it (just as the ROM BIOS would have done).

6. Booting of DOS now proceeds in the normal fashion except that all physical disk I/O operations are redirected over the network.

For more details, consult the source code of BOOTFILE, BOOTROM, and LOCAL in the Appendix.

### Distribution Disks

TurboDOS/PC is distributed on three PC-DOS format 5.25-inch diskettes. These are formatted as one-sided with eight sectors per track (160K total) so that they may be read on any PC under any IBM-compatible version of MS-DOS. You can copy the files to a higher- density diskette format or to fixed disk.

The first distribution diskette contains the executable TurboDOS/PC command files:

| File Name | Description |
|---|---|
| CHANGE.COM | CHANGE command |
| MASTER.COM | MASTER command |
| PRINT.COM | PRINT command |
| PRINTER.COM | PRINTER command |
| REASSIGN.COM | REASSIGN command |
| RESET.COM | RESET command |
| TURBOPC1.COM | TurboDOS/PC for MS-DOS 1.xx |
| TURBOPC2.COM | TurboDOS/PC for MS-DOS 2&3 |
| TURBOPC3.COM | Exec filter for MS-DOS 3.0x |
| TURBOPRN.COM | Print filter for IBM PC |

The second distribution diskette contains the source code to the sample network driver module, print filter, and boot ROM:

| File Name | Description |
|---|---|
| BOOTARC.A | Sample boot ROM for ARCnet |
| BOOTFILE.A | BOOTFILE utility source |
| BOOTFILE.COM | BOOTFILE utility object |
| BOOTROM.A | Sample boot ROM skeleton |
| LOCAL.A | LOCAL utility source |
| LOCAL.COM | LOCAL utility object |
| TURBOARC.A | Sample ARCnet netwrk driver |
| TURBOPRN.A | Sample print filter source |

Finally, the third distribution diskette contains this document in WordStar format.

---

_Copyright 1985 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
