[TurboDOS 1.4 User's Guide](README.md)

# Chapter 4: Processing

This section teaches you about the various processing methods available under TurboDOS, including interactive and batch processing in both single and multi-processor environments.

### Command Processing

A TurboDOS command always identifies a program file residing on disk, and causes that program to be loaded into memory and executed. TurboDOS has no "built-in" commands.

TurboDOS comes with more than 30 standard command programs (described in detail in the next section). You can expand the vocabulary of commands by adding programs you purchase or programs you write yourself. Program files are distinguished by their special type: .COM for Z80 programs, .CMD for 8086 programs.

### Simple Commands

Every TurboDOS command consists of the file name of the program to be executed, possibly followed by an optional "command tail".

The program name may have an explicit file type, but usually doesn't (TurboDOS assumes .COM or .CMD as appropriate). It may also have an explicit drive specification (like "B:") if the program is not on the current drive.

> **Update (TurboDOS86):** On a PC with several processors, TurboDOS86 also runs 32-bit programs (type .386) and MS-DOS programs of type .EXE. If you don't type a file type, it looks for .386 first, then for .CMD and then for .EXE. The master does not run .386 programs. See the [_32-Bit Programmer's Guide_](../32-bit-programmers-guide/386G1-fundamentals.md).

The format of the command tail is determined by the particular command (program) involved. TurboDOS simply passes the command tail (if any) to the program. The command tail cannot exceed 126 characters in length.

### Command Strings

TurboDOS also accepts strings of commands separated by the character \ (backslant). The length of a command string is limited only by the size of the TurboDOS command buffer (normally enough for a command string two lines long).

TurboDOS executes each command of the command string in sequence:

```
0A}DIR_B:\DIR_C:\DIR_D:

...(drive B directory)...

0A}DIR C:

...(drive C directory)...

0A}DIR D:

...(drive D directory)...

0A}
```

and re-displays each command but the first as it is executed (illustrated above). This command re-display is supressed if the command string begins with a backslant:

```
0A}\DIR_B:\DIR_C:\DIR_D:

...(drive B directory)...

...(drive C directory)...

...(drive D directory)...

0A}
```

### Batch Processing

Sometimes you will find yourself performing certain command sequences quite frequently. It's convenient to save such sequences on disk, especially if they're long or complex. You can perform such pre-defined command sequences automatically with the DO command.

### Simple Do-Files

Do-files are text files (usually type .DO). You can prepare do-files with your favorite text editing or word processing program. For example:

```
0A}TYPE_RUNPROG.DO
BASCOM PROG.REL,PROG.PRN=PROG.BAS/S/C
TYPE PROG.PRN ;L
DELETE PROG.PRN
L80 PROG.REL/M/E,PROG.COM/N
DELETE PROG.REL
PROG
0A}
```

To execute the do-file, use the DO command:

```
0A}DO_RUNPROG
0A}BASCOM PROG.REL,PROG.PRN=PROG.BAS/S/C
...(compilation)...
0A}TYPE PROG.PRN ;L
...(listing to printer)...
0A}DELETE PROG.PRN
 0A:PROG    .PRN deleted
0A}L80 PROG.REL/M/E,PROG.COM/N
...(link map)...
0A}DELETE PROG.REL
 0A:PROG    .REL deleted
0A}PROG
...(execution of PROG program)...
0A}
```

Certain commands (such as COPY, RENAME and DELETE) may expect interactive input from the console keyboard. If such a command is executed from within a do-file, then its console input comes from the do-file rather than the keyboard. For example:

```
0A}TYPE_DELPROG.DO
DELETE
PROG.PRN
PROG.REL
PROG.COM
0A}DO_DELPROG
0A}DELETE
* PROG.PRN
 0A:PROG.PRN deleted
* PROG.REL
 0A:PROG.REL deleted
* PROG.COM
 0A:PROG.COM deleted
*
0A}
```

Most programs which expect keyboard input may be run from within a do-file in this fashion.

### Do-File Parameters

You can prepare a do-file with variable parameters which can have different values each time you execute it. When you prepare the do-file, mark the position of parameters in the do-file as {1}, {2}, and so on:

```
0A}TYPE_RUNBAS.DO
BASCOM {1}.REL,{1}.PRN={1}.BAS/S/C
TYPE {1}.PRN ;L
DELETE {1}.PRN
L80 {1}.REL{2}/E,{1}.COM/N
DELETE {1}.REL
{1}
0A}
```

When you execute the do file, specify the argument values in the command tail of the DO command. The first argument replaces each occurrence of {1} in the do-file, the second argument replaces each {2}, and so forth:

```
0A}DO_RUNBAS_PROG_/M
0A}BASCOM PROG.REL,PROG.PRN=PROG.BAS/S/C
...(compilation)...
0A}TYPE PROG.PRN ;L
...(listing to printer)...
0A}DELETE PROG.PRN
 0A:PROG    .PRN deleted
0A}L80 PROG.REL/M/E,PROG.COM/N
...(link map)...
0A}DELETE PROG.REL
 0A:PROG    .REL deleted
0A}PROG
...(execution of PROG program)...
0A}DELETE RUNBAS.DO$
 0A:RUNBAS  .DO$ deleted
0A}
```

When arguments are present, the DO command makes a temporary copy of your do-file in which arguments are substituted for parameters as required. The temporary file is executed, and then deleted when execution is done.

Note: if the do-file contains parameter marks (such as {1}), then the DO command _must_ have at least one argument to activate the substitution process. A null argument such as "" or '' will suffice.

### Nested Do-Files

Do-files may contain embedded DO commands:

```
0A}TYPE_RUN.DO
DO COMPILE {1}
DO LINK {1} {2}
{1}
0A}TYPE_COMPILE.DO
BASCOM {1}.REL,{1}.PRN={1}.BAS/S/C
TYPE {1}.PRN ;L
DELETE {1}.PRN
0A}TYPE_LINK.DO
L80 {1}.REL{2}/E,{1}.COM/N
DELETE {1}.REL
0A}
```

Do-files may nested in this fashion to any reasonable depth.

If the last command in a do-file is a DO command which reinvokes the same do-file, then TurboDOS will repeatedly execute the do- file over and over again. In this case, it is important to omit the final RETURN and LINEFEED from the do-file; otherwise, TurboDOS will treat the DO command as recursive, and will eventually terminate execution when nesting becomes too deep.

### Automatic Loading

TurboDOS provides a simple means for automatically loading any program or executing any sequence of commands at initial start-up (cold start), or whenever a program terminates (warm start). You could use this feature to cause automatic execution of an application function menu program or the LOGON command, for example.

Autoload at cold-start takes place only if a file named COLDSTRT.AUT is present on the start-up disk. Autoload at warm-start takes place only if a file named WARMSTRT.AUT is present on the current disk.

### Program Autoload

To cause a program or command to be loaded automatically, simply make a copy of the .COM or .CMD file under the name COLDSTRT.AUT or WARMSTRT.AUT as appropriate. For instance, for automatic LOGON operation, copy LOGON.COM (or .CMD) to WARMSTRT.AUT under user 31.

### Command Autoload

To cause a command or string of commands to be executed automatically, use the AUTOLOAD command to capture the desired command string in a file called AUTOLOAD.AUT. Then rename this file to COLDSTRT.AUT or WARMSTRT.AUT as appropriate. For example, to automatically set the system date and then execute a BASIC program called MENU at each cold-start:

```
0A}AUTOLOAD_DATE_SET|BASIC_MENU
Autoload file created.
0A}RENAME_AUTOLOAD.AUT_COLDSTRT.AUT
 0A:AUTOLOAD.AUT renamed 0A:COLDSTRT.AUT
0A}
```

Note that a newly-created .AUT file does not take effect until the next cold-start.

### Networking

As you know already, a multi-user TurboDOS system is actually a network of interconnected microcomputers working together. A separate microcomputer supports each user's video console, and one or more additional microcomputers may be used to manage disks, printers, communications channels, and other shared devices of the system.

In general, you do not need to be concerned about the networking aspects of TurboDOS. When you read from drive C or print to printer B, for example, you do not need to think about whether that disk drive is connected to your processor or to another processor in the network. TurboDOS automatically routes your requests to the proper destination without any explicit action on your part.

However, there are a few cases in which you need to be conscious of the true multi-processor nature of the system.

### Local Commands

A few TurboDOS commands require direct access to disk drive and controller hardware, and consequently may be executed only in the processor to which the disk is attached. These commands are:

```
BACKUP - Copy entire disk track-by-track
BOOT   - Read/write reserved tracks
FORMAT - Erase and initialize entire disk
VERIFY - Scan entire disk for bad spots
```

If you try to execute any of these commands in another processor, you will get the error message "Not ready error, Drive X".

### Remote Console

In many TurboDOS systems, disks and other shared peripherals are attached to a "master" or "server" processor which is separate from the processors to which user consoles are attached. If you need to run a program in the master processor (e.g., FORMAT), you would ordinarily have to hook up a console device to the master. However, TurboDOS has a special command which lets you temporarily assign your console to the master without making hardware changes (a special console driver must be installed in the master):

```
5C}MASTER
Console attached to master processor
0A}FORMAT_B:
      :
      :
0A}<Attention/Abort>
Console detached from master processor
5C}
```

The MASTER command attaches your console to the master processor. To detach, key in the Attention/Abort sequence.

### Memory Management

Microcomputers use random-access memory (RAM) to hold both programs and data. TurboDOS itself occupies a certain amount of memory, and it needs additional memory for disk buffers, print queues, file interlocks, and various other things. All the memory space that is left over is called the "Transient Program Area" (TPA), and is available for use by commands and application programs.

Because memory is often a critical resource, it is important for you to understand how it is managed by TurboDOS. This varies depending upon the hardware involved.

### Non-Banked Z80

A non-banked Z80 configuration is limited by hardware constraints to a maximum of 64K of memory. TurboDOS resides in the topmost portion of memory, and allocates its disk buffers and other dynamic space requirements immediately below itself. The TPA occupies the lower portion of memory:

```
 _______________________
|                       |
|                       |
|       TurboDOS        | 12K-24K
|                       |
|_______________________|
|                       |
|     Disk Buffers      | 2K-8K
|_______________________|
|                       |
|     Dynamic Space     | 1K
|_______________________|
|_                     _|
|_                     _|
|_                     _|
|_                     _|
|_     Transient       _| 32K-50K
|_    Program Area     _|
|_                     _|
:_                     _:
|_                     _|
|_______________________|
```

If you need additional TPA for a particular program, you can reduce the size of the disk buffer pool by using the BUFFERS command. However, you must make sure the system is quiescent (no programs running, no files open, no print jobs queued, etc.) so that there is no dynamic space allocated below the disk buffers. Then you can reduce the disk buffers and increase your TPA accordingly.

### Banked Z80

A banked Z80 configuration permits more than 64K of memory by providing two memory banks (called "bank 0" and "bank 1"), only one of which may be active at a time. TurboDOS resides in bank 0 along with its disk buffers and other dynamic space, while the TPA occupies bank 1.

In order to allow the necessary inter-bank communications to take place, an area of common (non-switched) memory must be provided at the top of memory. Ideally, this common area should be 1K, permitting each memory bank to be 63K. However, hardware design often dictates that the common area be larger than this, often as big as 16K. A large common area reduces the memory available for TurboDOS, but does not reduce the TPA size:

```
                 (Common)
           ______________________
          |                      |
          |  TurboDOS Bank Mgr.  | 1K
          |______________________|        _
          |_                    _|        |
          |_ Transient Program  _|       63K
          |_  Area (Continued)  _|      Total
          |______________________|       TPA
                                          |
 _________________         _________________
|                 |       |_               _|
|                 |       |_               _|
|    TurboDOS     |       |_               _|
|                 |       |_               _|
|_________________|       |_               _|
|                 |       |_               _|
|  Disk Buffers   |       |_   Transient   _|
|_________________|       |_    Program    _|
|                 |       |_      Area     _|
|  Dynamic Space  |       |_               _|
|_________________|       |_               _|
|                 |       |_               _|
:    (Unused)     :       :_               _:
|_________________|       |_________________|
      (Bank 0)                 (Bank 1)
```

Certain TurboDOS commands (BACKUP, BOOT, FORMAT, and VERIFY) will not run in a banked TPA. So that you can use these commands, TurboDOS provides a BANK command which lets you change between the banked and non-banked configurations at will.

### 8086-Family

In an 8086-family processor, TurboDOS occupies lower memory, with the TPA above:

```
 _______________________
|_                     _|
|_                     _|
|_                     _|
|_                     _|
|_      Transient      _|
|_       Program       _|
|_        Area         _|
|_                     _|
|_                     _|
:_                     _:
|_______________________|
|   Disk Buffers and    |
|     Dynamic Space     |
 _______________________
|                       |
|       TurboDOS        |
|_______________________|
```

Since 8086-family processors can address up to a megabyte of memory directly, memory management is generally not a problem, and bank-switching is unnecessary.

### Summary

In this section, you've learned how TurboDOS commands work, and various ways commands may be executed (command strings, do-files, autoload). You also understand the effects of networking and memory management on your processing.

Now we are ready to examine each TurboDOS command in detail.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
