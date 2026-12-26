[TurboDOS/PC 1.0 Guide](README.md)

# Chapter 5: Networking with tpcnet

> **Update (TurboDOS86):** This chapter is new. It describes the tpcnet programs, which are not part of TurboDOS release 1.43 or TurboDOS/PC 1.08.

The tpcnet programs connect a PC with an ordinary Ethernet card to a TurboDOS network. This section explains what each program does, how to install it, and how to use the remote drives. The examples were made with MS-DOS 3.31 and FreeDOS 1.4.

### Overview of tpcnet

TurboDOS/PC needs a network driver written for the network hardware in your PC. The drivers of 1986 are for ARCnet and other boards of that time. The tpcnet programs use a _packet driver_ instead. This is a small resident program that comes with most Ethernet cards, or is available for them, and that offers every card to MS-DOS programs in the same way.

At the other end of the cable is tdfsd, the TurboDOS file server for Linux. Its manual is the _TDFSD File Server Guide_.

There are four programs:

| Name | Description |
|---|---|
| TPCRDR.COM | A new program that gives MS-DOS or FreeDOS access to remote drives. It does not need TurboDOS/PC. |
| NET.COM | Changes the drives and the printer of TPCRDR while it is loaded, sets the clock, and removes TPCRDR. |
| TURBOPC.DRV | A network driver for the original TurboDOS/PC 1.08 (TURBOPC2 and TURBOPC3). |
| TPCNAME.COM | A helper for TurboDOS/PC. It makes the COPY command of MS-DOS 3.31 work on remote drives. |

You use either TPCRDR, or TurboDOS/PC with TURBOPC.DRV and TPCNAME. You cannot load both on the same PC, but different PCs on one network may use different ones.

### Which One to Use

We recommend TPCRDR, unless you need the sub-directories of TurboDOS/PC or its commands CHANGE, MASTER and REASSIGN. (NET USE can give a remote drive another letter, but it does not change the letters of local drives.)

| | TPCRDR | TurboDOS/PC and TURBOPC.DRV |
|---|---|---|
| Operating system | MS-DOS or PC-DOS 3.1 and later, FreeDOS | MS-DOS or PC-DOS 3.x |
| Programs to load | TPCRDR, and TURBOPRN for printing | TURBOPC2, TURBOPC3, TPCNAME, and TURBOPRN for printing |
| Memory used, without the packet driver | about 15K | about 45K |
| Drive letters | any free letters you choose | the letters after the last local drive |
| Changing the drives after loading | yes, with NET | REASSIGN |
| Removing it from memory | yes, with NET STOP | no |
| Drives on several servers | yes | no: every drive leads to tdfsd, whatever address the driver file gives |
| Sub-directories on tdfsd | real Linux directories, any number | up to 31 for each drive |
| Date and time of files on tdfsd | shown | blank |
| Volume label of tdfsd drives | TDFSD and the drive letter | name of the Linux directory |
| Remote printing | yes, with TURBOPRN | yes, with TURBOPRN |
| Record locking (DOS-function 5C hex) | yes | yes |
| TurboDOS/PC commands | PRINT, PRINTER, DATETIME and TURBOPRN; others not tested | yes, but MASTER does not work with tdfsd |
| C-functions and T-functions for programs | yes, see Chapter 3 | yes, see Chapter 3 |

### What Is New in TPCRDR

TurboDOS/PC places itself in front of MS-DOS and looks at every function call. MS-DOS itself knows nothing about the remote drives, so newer functions and newer versions of MS-DOS fail on them.

TPCRDR uses the _network redirector_ interface that MS-DOS has had since version 3.1. CD-ROM drives are connected in the same way. MS-DOS knows the remote drives as network drives, and passes each file operation on them to TPCRDR. This has several advantages:

- It works with FreeDOS. TurboDOS/PC is not expected to.
- MS-DOS loads programs from remote drives by itself. TURBOPC3 and TPCNAME are not needed.
- Commands such as COPY, XCOPY, COMP and ATTRIB work without special care.
- You choose the drive letters.
- Each letter can lead to another server. This includes the FAT disks of TurboDOS86 PC masters.
- On servers that have real directories, you see those directories, with the date, time and exact length of each file.

### Hardware Required

You need:

1. A PC with an 8086 or any later processor, and MS-DOS 3.1 or later, or FreeDOS.

2. An Ethernet card with a packet driver.

3. A Linux machine that runs tdfsd, connected to the same Ethernet segment. The messages are not TCP/IP. They do not pass through a router.

The programs have been tested as follows:

| System | TPCRDR | TurboDOS/PC and TURBOPC.DRV |
|---|---|---|
| MS-DOS 3.31 | tested | tested |
| FreeDOS 1.4 | tested | not tested, not expected to work |
| MS-DOS or PC-DOS 3.1 to 3.3 | should work, not tested | should work, not tested |
| MS-DOS or PC-DOS 4.0 to 6.22 | should work, not tested | not tested |

These tests were made in QEMU, which emulates a PC. A real PC with an Intel network card has also run TPCRDR.

### Preparing the File Server

The configuration file of tdfsd needs a line for the network interface and one line for each drive:

```
node    = 0x0101
ether   = eth0
sysdir  = /srv/tdos/sys
drive A = /srv/tdos/a
drive B = /srv/tdos/b
drive H = /srv/tdos/home
```

"eth0" is the name of the network interface of the Linux machine. The PC finds the server by itself, so there is no address to enter on the PC. For everything else about the server, see the _TDFSD File Server Guide_.

### Making the Programs

The source is in the repository "tpcnet" of the TurboDOS project on GitHub. You need the assembler NASM. In the directory of the repository, enter:

```
mkdir -p cdrive
NASM=nasm ./build.sh
```

The programs are then in the directory "build". Copy them to the disk from which your PC starts.

### Loading the Packet Driver

Load the packet driver before TPCRDR or TURBOPC2. The command depends on the card:

| Card | Command |
|---|---|
| NE2000 or compatible | NE2000 0x60 5 0x300 |
| Realtek RTL8139 | RTSPKT 0x60 |
| AMD PCnet | PCNTPK INT=0x60 |
| Any card with a PXE boot ROM | UNDIPD 0x60 |

"0x60" is the software interrupt through which the packet driver is called. The tpcnet programs search the interrupts from 60 to 80 hex, so any of these will do. For the NE2000, "5" is the interrupt (IRQ) of the card, and "0x300" is its I/O address. They must agree with the settings of the card.

UNDIPD has no driver for the card itself. It uses the network program that the PXE boot ROM left in memory. It works only if the PC was started over the network and that program was kept.

In QEMU, the NE2000 packet driver must be a changed version named NE2000Q. The README file of tpcnet gives the details for this, for PCI cards, and for starting a PC over the network.

### Starting TPCRDR

First, MS-DOS must have free drive letters. Put this line in the file CONFIG.SYS and restart the PC:

```
LASTDRIVE=Z
```

Then load the packet driver and TPCRDR:

```
A>NE2000 0x60 5 0x300
     :
A>TPCRDR
TPCRDR 1.0 tdfsd drives through the DOS network redirector
Packet driver at INT 60h, address 52:54:00:00:02:01
tdfsd at 02:00:54:44:46:53
F: = A
G: = B
H: = C
I: = D
J: = E
K: = F
L: = G
M: = H
A>
```

The two long numbers are the Ethernet addresses of your PC and of the server. The list shows each drive letter of your PC, and the drive of the server to which it leads. A letter may lead to a drive that the server does not have. Such a drive is empty.

To choose the letters yourself, enter them in the command:

```
A>TPCRDR F:=A H:=H P:=B
```

Now F: leads to drive A of the server, H: to drive H, and P: to drive B. No other letters are used.

For more details, see the TPCRDR command in Chapter 2.

### Loading TPCRDR Automatically

To have the remote drives each time you start the PC, put the commands in the file AUTOEXEC.BAT:

```
@ECHO OFF
PROMPT $P$G
NE2000 0x60 5 0x300
TPCRDR F:=A H:=H
PATH A:\;F:\BIN
```

FreeDOS uses the same commands. Its configuration file is FDCONFIG.SYS or CONFIG.SYS.

### Changing the Drives Later

The NET command connects and disconnects drives while TPCRDR is loaded. You need not restart the PC. For example:

```
A>NET USE P: B
P: = B
A>COPY P:SMITH.DOC
        1 File(s) copied
A>NET USE P: /D
P: is disconnected
```

NET without anything else shows what is connected. The lines in AUTOEXEC.BAT may also use it, after TPCRDR.

NET TIME sets the clock of the PC from the server. NET STOP removes TPCRDR from memory, if no file is open and no program that needs it was loaded later. For more details, see the NET command in Chapter 2.

### Working with Remote Drives

Use the remote drives as you use local ones. For example, this creates a directory, copies a file to it, and runs a program from it:

```
A>MD F:\WORK
A>COPY SORT.EXE F:\WORK
        1 File(s) copied
A>F:
F:\>DIR \WORK

 Volume in drive F is TDFSD A
 Directory of  F:\WORK

.            <DIR>     12-24-26   1:10a
..           <DIR>     12-24-26   1:10a
SORT     EXE     1946  12-24-26   1:10a
        3 File(s) 134213632 bytes free

F:\>WORK\SORT < README.TXT
Hello from tdfsd.

F:\>
```

Commands that work on the disk itself, and not on files, are refused, as on any network drive:

```
A>CHKDSK F:
Cannot CHKDSK a Network drive
```

You should know these facts about drives of tdfsd:

**Names.** A Linux file or directory appears if its name fits the form of an MS-DOS name, with up to 8 characters and a type of up to 3. Other names are not shown.

**Dates.** DIR shows the time at which the Linux file was last changed. A file that you copy to a remote drive gets the present time of the server, not the date of the original. A file that you copy from a remote drive to a local disk gets the date 1-01-80.

**Attributes.** ATTRIB can set and clear the read-only and archive attributes. A read-only file cannot be deleted:

```
F:\>ATTRIB +R \WORK\SMITH.DOC
F:\>DEL \WORK\SMITH.DOC
Access denied
```

**Free space.** The server reports at most 128 megabytes, even if the Linux disk has more.

**User numbers.** The files of user 0 are in the root directory and its sub-directories. The files of users 1 to 31 are in the Linux directories named 1 to 31. DIR shows these names, but you cannot enter them from MS-DOS:

```
F:\>CD \5
Invalid directory
```

If a PC and a TurboDOS machine are to share files, keep them under user 0.

### Drives on Several Servers

Each server in the network has an address of four hexadecimal digits. The address of tdfsd is 0101, and TPCRDR uses it unless you say otherwise. To reach a drive of another server, put the address and a colon before the letter of the drive:

```
A>TPCRDR F:=A O:=0120:O P:=0120:P
```

F: leads to drive A of tdfsd, while O: and P: lead to drives O and P of the server 0120. All messages go to tdfsd, which passes them on. For this to work:

- The other server must be connected to the same tdfsd and must have an address there. It must include the TurboDOS modules NETSVC and TPCSUP.
- The configuration of tdfsd must not contain "route = tdfsd-only".

If all drives are on one other server, set the default address with the /N option. These two commands mean the same:

```
A>TPCRDR /N:0120 O:=O P:=P
A>TPCRDR O:=0120:O P:=0120:P
```

What you see on such a drive depends on its format. TPCRDR asks the server when you first use the drive:

| Format | Directories | Dates | Length of files |
|---|---|---|---|
| Drive of tdfsd | real directories of Linux | yes | exact |
| FAT drive of a TurboDOS86 PC master (module FATDIR) | real directories of the disk | yes | exact |
| TurboDOS (CP/M) format | made as by TurboDOS/PC, up to 31 | 1-01-80 | exact |

The system OSMASTRS of TurboDOS86 "pcsmp" is an example of a server with FAT drives.

### Starting TurboDOS/PC

Put TURBOPC.DRV in the same directory as TURBOPC2.COM. It takes the place of the network driver that came with your network board. Do not put LASTDRIVE=Z in CONFIG.SYS, because TurboDOS/PC places the remote drives after the last local letter, and none would be left.

```
A>NE2000 0x60 5 0x300
     :
A>TURBOPC2

TurboDOS/PC 1.08 (24)
Copyright 1986, Software 2000, Inc.

TPCPKT 1.0 packet driver network driver for tdfsd
Packet driver at INT 60h, address 52:54:00:00:02:02
tdfsd at 02:00:54:44:46:53
Local drives:    A-E
Remote drives:   F-M
Remote printers: A
Remote queues:   A

A>TURBOPC3
A>TPCNAME
TPCNAME 1.0: truenames for drives F and up
A>TURBOPRN
A>
```

F: leads to drive A of the server, G: to drive B, and so on, for 8 drives. You need TURBOPRN only for printing.

TURBOPC.DRV has no settings in its command line. To use other drives, printers or addresses, change the network parameter block in the file. See "The tpcnet Network Driver" in Chapter 4.

### Printing

This works in the same way with TurboDOS/PC and with TPCRDR. Load TURBOPRN after either of them.

Load TURBOPRN, then select spooled printing on a remote drive:

```
A>PRINT DRIVE=F QUEUE=A
Printing is to SPOOLER on DRIVE F to QUEUE A
A>TYPE F:README.TXT > PRN
```

tdfsd places the finished print job in its spool directory, or sends it to a Linux printer if the configuration says so.

MS-DOS has a command named PRINT, too. Rename one of them, as explained in Chapter 2.

To print without the spooler, select a printer instead:

```
A>PRINT PRINTER=A
Printing is to PRINTER A
A>TYPE F:README.TXT > PRN
A>PRINT PRINTER=A
```

The print job ends when a program ends. TYPE and COPY are part of COMMAND.COM and do not end it, so give the PRINT command again after them, as shown. If the server is down while you print, that output is lost.

With TPCRDR, NET USE LPT1: does the same as PRINT, and NET shows where the output goes:

```
A>NET USE LPT1: QUEUE=A
LPT1: = spooled on F: for queue A
A>NET USE LPT1: /D
LPT1: = local printer
```

If TURBOPRN is not loaded, the output goes to the local printer.

NOTE: With TurboDOS/PC, direct printing needs a TURBOPC.DRV built from the tpcnet sources of December 24, 2026 or later. With an older one, the PC stops responding after the first print job.

### Sub-Directories and Mixed Networks

TPCRDR and TurboDOS/PC make sub-directories in different ways:

- TurboDOS/PC assigns each sub-directory to a user number, as described in Chapter 1.
- On drives of tdfsd and on FAT drives, TPCRDR makes real directories.

On a drive of tdfsd, neither program can use the sub-directories of the other. A sub-directory that TurboDOS/PC made appears to TPCRDR as an empty read-only file. A directory that TPCRDR made does not appear to TurboDOS/PC at all. The TurboDOS commands CD, MKDIR and RMDIR of TurboDOS86 use the same real directories as TPCRDR.

Files in the root directory are the same for all.

If you change a PC from TurboDOS/PC to TPCRDR, move the files first. Copy them out of each sub-directory with TurboDOS/PC, and then into new directories with TPCRDR.

### If the Server Does Not Answer

If tdfsd is not running when you load TPCRDR, the program waits about 3 seconds and then says:

```
TPCRDR: tdfsd is not answering yet
F: = A
```

TPCRDR is installed nevertheless. The drives begin to work as soon as the server does.

If the server stops later, TPCRDR waits for it a short time. Then MS-DOS asks, as for a drive that is not ready:

```
Not ready error reading drive F
Abort, Retry, Fail?
```

Start the server and type R. The command goes on where it stopped, also with a file it had open. Locks and print jobs are lost when the server restarts.

WARNING: TurboDOS/PC does not ask. If the server stops while COPY reads a remote file, the copy is too short, but COPY says "1 File(s) copied".

If the server never answers, check that:

- the cable is connected, and the PC and the server are on the same Ethernet segment;
- the interrupt and the I/O address in the packet driver command agree with the card;
- the "ether" line of the tdfsd configuration names the correct interface;
- each PC has its own Ethernet address. Copies of a virtual machine often have the same one.

### Known Limitations

1. A lock (DOS-function 5C hex) keeps out the locks of other PCs, but not their reads and writes. Every program that uses the file must lock what it uses. TPCRDR and TurboDOS/PC lock whole records of 128 bytes, and observe each other's locks.

2. TPCRDR allows 24 remote files to be open at the same time in each PC.

3. TPCRDR has no long file names, and it is not meant to run under Windows.

4. Each request is answered before the next one is sent, and files are transferred in records of 128 bytes. Large files take time: in the tests of tpcnet, copying 80K took about 3 seconds.

5. LOADHIGH has not been tested.

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
