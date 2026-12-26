[TurboDOS/PC 1.0 Guide](README.md)

# Chapter 2: Command Reference

This section describes each TurboDOS/PC command in detail. For ease of reference, the commands are presented in alphabetical order.

### Presentation

This section uses the following notation:

. Keywords are shown in capital letters,

```
and must be entered as shown.   (You can
use either upper- or lower-case.)
```

. Parameters are shown in lower-case, and are described in the following text.

. Items shown in braces {} are optional.

```
If you want to include such an  optional
item,  do not type the braces,  but only
the information inside.
```

. An ellipsis ... indicates that the pre

```
ceding  item  may  be repeated  as  many
times as you like.
```

. Spaces and punctuation characters must

```
be  entered as shown (except for  braces
{} and elipses ...).
```

### CHANGE Command

You must use CHANGE before removing a disk from any remote drive.

**Syntax**

```
CHANGE {drivelist} {;N}
```

### Explanation

The command tail consists of a list of drive letters corresponding to the remote disks that you want to change, or an asterisk * if you want to change all remote disks. If you omit the drive list, CHANGE will prompt you for it. Before shutting down a file-server, it is a good idea to enter the command "CHANGE *".

If any of the drives you request are in use by another user, your request will be denied. Otherwise, you will be prompted to change the requested disk(s), and to enter RETURN when you are done. Until you have pressed RETURN, no other user will be allowed to access the disk(s) that you are changing.

**Options**

| Option | Explanation |
|---|---|
| ;N | Pause for RETURN is bypassed. |

**Examples**

```
A>CHANGE_CDE
Change drive(s) CDE
Enter <CR> when change complete [RETURN]
A>CHANGE_*_;N
Change drive(s) ABCDEFGHIJKLMNOP
A>
```

**Error Messages**

```
Invalid drive(s) requested
Following drive(s) in use: d...
Unable to free drive(s): d...
```

### MASTER Command

The MASTER command lets you temporarily attach your PC as a file-server console.

**Syntax**

```
MASTER
```

### Explanation

If you need to run a program in the file- server (the TurboDOS BACKUP, BOOT, FORMAT or VERIFY commands, for example), you can use the MASTER command to attach your PC as a file-server console temporarily. To detach from the file-server (and resume normal PC operation), key in the abort character (normally CTRL-A, but may be patched at CS+4 to another character).

Do not attempt to run MASTER from more than one console at a time. If you do, console output from the master will be randomly distributed across two or more consoles, and be undecipherable. If this should occur by mistake, simply detach all but one of the consoles.

The MASTER command can be used only if the file-server's TurboDOS operating system is configured with a special remote console driver module CONREM. Refer to the _TurboDOS Implementor's Guide_ for details.

**Example**

```
A>MASTER
Console attached to master processor
0A}FORMAT_B:
       :
       :
0A}[CTRL-A]
Console detached from master processor
A>
```

**Error Messages**

```
Console already attached to master
Remote console driver not present
```

### NET Command

The NET command shows and changes the drives and the printer that TPCRDR connects, sets the clock of the PC, and removes TPCRDR from memory.

> **Update (TurboDOS86):** This command is part of tpcnet. It is not in TurboDOS/PC 1.08. See Chapter 5.

**Syntax**

```
NET
NET USE x: {node:}y
NET USE x: /D
NET USE LPT1: {QUEUE=}p
NET USE LPT1: /D
NET TIME
NET STOP
```

### Explanation

NET works only with TPCRDR or CKTRDR, which must be loaded first. NET itself does not stay in memory.

| Command | Function |
|---|---|
| NET | Shows the default server and whether it answers, the network address of the PC, the drives and the printer. NET USE does the same. |
| NET USE x: y | Connects the drive letter "x" of your PC to drive "y" of the default server. "x" is a free letter, or one that TPCRDR has already. "y" is a letter in the range A through P. |
| NET USE x: node:y | The same for the server with this network address, which has one to four hexadecimal digits. |
| NET USE x: /D | Disconnects the drive. The letter is free again. |
| NET USE LPT1: p | Print output goes directly to printer "p" of the default server, a letter in the range A through P. |
| NET USE LPT1: QUEUE=q | Print output is spooled to disk, and then queued on queue "q". You may type Q= for QUEUE=. |
| NET USE LPT1: /D | Print output goes to the local printer of the PC. |
| NET TIME | Sets the date and time of the PC from the default server. |
| NET STOP | Disconnects all drives, removes TPCRDR and frees its memory. |

NET does not change or disconnect the current drive, a drive on which a file is open, or the drive to which print output is spooled.

NET USE LPT1: selects the same print routing as the PRINT command, and also needs TURBOPRN. To choose the drive for spooling, use PRINT DRIVE=d.

NET STOP is refused while a file is open on a remote drive, while the current drive is remote, or if TURBOPRN is loaded. It is also refused if a program that was loaded after TPCRDR has taken over one of its interrupts, as SHARE does. CKTRDR cannot be removed.

If a command is refused, NET ends with ERRORLEVEL 1.

**Examples**

```
A>NET_USE_H:_B
H: = B
A>NET_USE_O:_0120:O
O: = 0120:O
A>NET
Server 0101 answers, address 02:00:54:44:46:53
This PC is node 0106
F: = A
H: = B
O: = 0120:O
LPT1: = local printer
A>NET_USE_H:_/D
H: is disconnected
A>NET_TIME
The clock is set to 2026-12-26 14:05:33
A>NET_STOP
TPCRDR is removed
A>
```

**Error Messages**

```
NET: wrong command
NET: TPCRDR is not loaded, or it is older than NET
NET: TPCRDR is of another version
NET: the letter is past LASTDRIVE (set LASTDRIVE=Z in CONFIG.SYS)
NET: the letter is already in use
NET: this is not a drive of TPCRDR
NET: this is the current drive. Change to another one first
NET: a file is open on this drive
NET: printing is spooled to this drive. First enter NET USE LPT1: /D
NET: TURBOPRN is loaded and needs TPCRDR
NET: another resident program was loaded after TPCRDR
Warning: the server has no such drive, or it is not ready
Warning: the server does not answer
```

After a warning, the drive is connected nevertheless. It works as soon as the server does.

NOTE: Microsoft and other companies also have programs named NET. If your PC has one of them, rename one of the two.

### PRINT Command

The PRINT command lets you control routing of your print output.

**Syntax**

```
PRINT {option}...
```

### Explanation

The PRINT command may include one or more of the options described below. A PRINT command with no option arguments causes your current print routing to be displayed on the console. Each user controls his own print routing independently.

**Options**

| Option | Explanation |
|---|---|
| DRIVE=d | Drive "d" is used for spooling, |
| D=d | where "d" is the drive letter of a remote disk drive. |
| FILE | Print output is spooled to disk, |
| F | but not automatically queued for printing. |
| LOCAL | Print output is routed to the |
| L | local printer attached to the PC. |
| OFF |  |
| O | Print output is discarded. |
| PRINTER=p |  |
| P=p | Print output is routed direct to printer "p" without spooling to disk, where "p" is a printer letter in the range A through P. |
| QUEUE=q | Print output is spooled to disk, |
| Q=q | and then automatically queued on queue "q" for printing, where<br>"q" is a queue letter in the range A through P. |

**Examples**

```
A>PRINT_DRIVE=C_QUEUE=A
Printing is to SPOOLER on DRIVE C
            to QUEUE A
A>PRINT_P=B
Printing is to PRINTER B
A>PRINT_L
Printing is to LOCAL
A>PRINT_O
Printing is to OFFLINE
A>
```

**Error Messages**

```
Invalid request
```

WARNING: Some versions of MS-DOS included a background print utility called PRINT.COM. To resolve the conflict with the TurboDOS/PC command that has the same name, one of the two commands must be renamed.

### PRINTER Command

The PRINTER command lets you control de- spooling on any selected printer.

**Syntax**

```
PRINTER p {option}...
```

### Explanation

The "p" argument is a printer letter in the range A through P, and identifies the printer to be controlled. The PRINTER command may include one or more of the options described below. A PRINT command with no option arguments causes the current status of printer "p" to be displayed on the console. Any remote printer may be controlled from any PC.

**Options**

| Option | Explanation |
|---|---|
| BEGIN |  |
| B | Stop de-spooling to printer, and reposition current print job to start at the beginning again when de-spooling is resumed. |
| GO | Resume de-spooling to printer |
| G | after STOP or BEGIN. |
| OFFLINE | Take printer offline at the end |
| O | of current print job. No further de-spooled printing will be done, but printer is available for direct printing. |
| QUEUE=q | De-spool to printer from print |
| Q=q | queue "q", where "q" is a queue letter in the range A through P.<br>If printer is currently printing from another queue, the new assignment takes effect at the end of the current print job. |

**Options**

| Option | Explanation |
|---|---|
| STOP | Stop de-spooling to printer, |
| S | pending subsequent GO or TERMI-<br>NATE. |
| TERMINATE |  |
| T | Terminate the current print job, and continue with the next job in the queue. The terminated print file is not deleted. |

**Examples**

```
A>PRINTER_B_QUEUE=A
Printer B Assigned to QUEUE A
A>PRINTER_B_STOP
Printer B Assigned to QUEUE A (Stopped)
A>
```

**Error Messages**

```
Invalid request
```

### REASSIGN Command

The REASSIGN command lets you temporarily reassign the correspondence between logical drive letters and physical drives.

**Syntax**

```
REASSIGN  {x1=y1 x2=y2 ... xN=yN}
```

### Explanation

The REASSIGN command may include one or more arguments of the form "x=y", where x and y are drive letters in the range A-Z. The first letter (x) represents a logical drive that will be mapped to the physical drive given by the second letter (y). An argument of the form "x=y=z" is equivalent to the pair "x=y y=z". A REASSIGN command with no arguments restores the original meaning to all drive letters (A=A, B=B, C=C, etc.).

The REASSIGN command is useful when an application has been designed to perform disk operations on specific drives and you want to redirect these operations to other drives. This command should be used only when necessary. It may not work properly with certain programs error messages.

The REASSIGN command should always be used instead of the ASSIGN command provided with MS-DOS. REASSIGN fixes some problems present in the original ASSIGN command. In addition, the REASSIGN command maps TurboDOS C-functions and T-functions.

**Examples**

```
A>REASSIGN_A=D_B=E_D=A_E=B
A>REASSIGN_A=D=A_B=E=B
A>REASSIGN
A>
```

**Error Messages**

```
Invalid drive specified
```

### RESET Command

The RESET command closes all files that may have been left open by MS-DOS.

**Syntax**

```
RESET
```

### Explanation

MS-DOS internal commands (the ones built into COMMAND.COM) have the habit of leaving files open. Sometimes this may make it difficult to change disks or shut down a file-server. In this situation, RESET may be used to close all files. If no files were open, RESET does nothing.

**Example**

```
A>RESET
A>
```

### TPCNAME Command

The TPCNAME command lets the COPY command of MS-DOS 3.31 work on the remote drives of TurboDOS/PC.

> **Update (TurboDOS86):** This command is part of tpcnet. It is not in TurboDOS/PC 1.08. See Chapter 5.

**Syntax**

```
TPCNAME
```

### Explanation

COPY asks MS-DOS for the full names of both files to see whether they are the same file. MS-DOS does not know the remote drives of TurboDOS/PC, and COPY stops with the message "File cannot be copied onto itself". TPCNAME answers this question for the remote drives.

Use the TPCNAME command after TURBOPC2. It stays in memory. Do not use it with TPCRDR, which does not need it.

**Example**

```
A>TPCNAME
TPCNAME 1.0: truenames for drives F and up
A>
```

### TPCRDR Command

The TPCRDR command connects drive letters of MS-DOS or FreeDOS to remote drives, without TurboDOS/PC.

> **Update (TurboDOS86):** This command is part of tpcnet. It is not in TurboDOS/PC 1.08. See Chapter 5.

**Syntax**

```
TPCRDR {/N:node} {x:={node:}y}...
```

### Explanation

Each argument of the form "x:=y" connects the drive letter "x" of your PC to drive "y" of the server. "x" may be any letter that is not in use and not beyond the LASTDRIVE of CONFIG.SYS. "y" is a letter in the range A through P. You may type a colon after "y". Separate the arguments with spaces.

"node" is the network address of a server, with one to four hexadecimal digits. If you give it in an argument, it applies to that drive only.

If you omit all drives, TPCRDR connects F: to M: to the drives A to H of the server.

A packet driver must be loaded first. TPCRDR stays in memory until you enter NET STOP or restart the PC. The NET command also changes the drives afterwards. TPCRDR cannot be loaded twice, and not together with TurboDOS/PC.

A letter that cannot be used is reported and left out. The other letters are connected. If no letter remains, TPCRDR is not installed.

**Options**

| Option | Explanation |
|---|---|
| /N:node | Use the server with this address for all drives that do not name one. Without this option, the address is 0101, which is the usual address of tdfsd. |

**Examples**

```
A>TPCRDR F:=A Q:=H
TPCRDR 1.0 tdfsd drives through the DOS network redirector
Packet driver at INT 60h, address 52:54:00:00:02:01
tdfsd at 02:00:54:44:46:53
F: = A
Q: = H
A>
```

```
A>TPCRDR F:=A O:=0120:O
A>TPCRDR /N:0120 O:=O P:=P
```

**Error Messages**

```
TPCRDR: needs DOS 3.1 or later
Usage: TPCRDR [X:=Y ...]  DOS drive X = tdfsd drive Y
x: is past LASTDRIVE (set LASTDRIVE=Z in CONFIG.SYS)
x: is already in use
TPCRDR: no drives to attach, not installed
TPCRDR: no packet driver found
TPCRDR: packet driver refused EtherType 88B5
TPCRDR: cannot read the Ethernet address
TPCRDR: tdfsd is not answering yet
```

"Usage" means that an argument is wrong. "Packet driver refused EtherType 88B5" usually means that TPCRDR or TurboDOS/PC is already loaded. After "tdfsd is not answering yet", TPCRDR is installed, and the drives work as soon as the server does.

### TURBOPC Command

The TURBOPC command installs TurboDOS/PC and allows you to access remote disk drives and do remote printing over the network.

**Syntax**

```
TURBOPC1 {filename}
TURBOPC2 {filename}
TURBOPC3
```

### Explanation

This is actually a series of three commands, and which ones you should use depends upon which version of MS-DOS or PC-DOS is used on your PC.

If your PC uses MS-DOS/PC-DOS version 1.xx, then you should use the command TURBOPC1 to install TurboDOS/PC. If your PC uses MS- DOS/PC-DOS version 2.xx, then you should use the command TURBOPC2. If your PC uses MS- DOS/PC-DOS version 3.0x, then you should use two commands to install TurboDOS/PC: first TURBOPC2, then TURBOPC3.

Both TURBOPC1 and TURBOPC2 allow you to give the filename of a network driver file. If none is given, they expect to find the driver under the default filename "TURBOPC.DRV".

> **Update (TurboDOS86):** To use an Ethernet card with a packet driver, take the file TURBOPC.DRV of tpcnet, and load the packet driver before TURBOPC2. See Chapter 5.

**Example**

```
A>TURBOPC2
A>
```

**Error Messages**

```
Already installed
Insufficient memory
<filename> not present
<filename> load error
```

### TURBOPRN Command

The TURBOPRN command installs the TurboDOS/PC "print filter" which is required if you want to use remote printing.

**Syntax**

```
TURBOPRN
```

### Explanation

You should use the TURBOPRN command immediately after you install TurboDOS/PC if you plan to use remote printing. Its function is to intercept all print output requests to the PC's ROM BIOS and to redirect them to TurboDOS/PC if you have selected a print routing other than "local". If you forget to install TURBOPRN, all printing will be local regardless of the print routing you select.

For PC's other than IBM, this command may have a different name.

> **Update (TurboDOS86):** TURBOPRN, PRINT, PRINTER and DATETIME also work after TPCRDR. See Chapter 5.

**Example**

```
A>TURBOPRN
A>
```

---

_Copyright 1985 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
