[TurboDOS 1.4 8086 Programmer's Guide](README.md)

# Chapter 1: Fundamentals

This section introduces you to the TurboDOS environment. Emphasis is given to the organization of memory, and to the interface and flow of control between application programs and the operating system. Subsequent sections describe the file system and other facilities in detail.

### Memory Organization

The resident portion of TurboDOS may be anywhere in the one-megabyte address space supported by an 8086-family CPU. Usually, it is loaded at location 0040:0000 hex, immediately above the lower 1K reserved by the 8086 architecture for interrupt vectors. Immediately following the TurboDOS resident is an area of memory reserved for disk buffers and other dynamic working storage. The remaining memory space available for use by commands and application programs is known as the "Transient Program Area" (TPA).

```
           _______________________
          |_                     _|
          |_                     _|
          |_                     _|
          |_      Transient      _|
          |_       Program       _|
          |_        Area         _|
          |_                     _|
          :_                     _:
          |_______________________|
          |                       |
          |     Disk Buffers      |
          |_______________________|       _
          |     Dynamic Space     |       |
           _______________________
          |                       |      64K
          |       TurboDOS        |      max
0040:0000 |                       |       |
           _______________________        _
0000:0000 |   Interrupt Vectors   | 1K
           _______________________
```

Under 8086 TurboDOS, several transient programs may be loaded into the TPA at one time (although only one may be in execution).

### Execution Models

Transient programs are stored in files of type .CMD, preceded by a header record which defines the segmentation and memory allocation requirements of the program. Transient programs may be written as a single group with intermixed code and data ("8080 Model"), with separate code and data groups ("Small Model"), or with up to eight separate groups: code, data, extra, stack, and up to four auxilliary groups ("Compact Model").

### 8080 Model

If the .CMD header defines only a code group, then it is assumed that the code and data portions of the program are intermixed. TurboDOS allocates a TPA segment sufficient to contain the code group. The first 256 bytes of the code group is assumed to be a Base Page reserved for communications between the operating system and the program.

```
          _______________________
         |                       |
         |                       |
         |       Intermixed      |
         |     Code and Data     |
         |                       |
CS:0100  |_______________________|<--IP
DS:0000  |       Base Page       |<--CS,DS,ES
          _______________________

          _______________________
         |   96-Byte Stack Area  |<--SP
         :                       :
         |   TurboDOS Resident   |
40:0000  |_______________________|<--SS
```

For this "8080 Model", TurboDOS initializes the CS, DS, and ES segment registers to address the single code group. The IP register is set to 0x0100 so that execution starts immediately following the Base Page. The SS and SP registers initially point to a 96-byte stack area provided within TurboDOS.

### Small Model

If the .CMD header defines both a code group and a data group, then it is assumed that the code and data portions of the program are separate and independent. In this case, TurboDOS allocates separate TPA segments for the code group and the data group. The two allocated segments are not necessarily contiguous. The Base Page is assumed to occupy the first 256 bytes of the data group.

```
          _______________________
         |                       |
         |                       |
         |         Code          |
         |                       |
CS:0000  |_______________________|<--CS,IP

          _______________________
         |                       |
         |                       |
         |         Data          |
         |                       |
DS:0100  |_______________________|
DS:0000  |       Base Page       |<--DS,ES
          _______________________

          _______________________
         |   96-Byte Stack Area  |<--SP
         :                       :
         |   TurboDOS Resident   |
40:0000  |_______________________|<--SS
```

For this "Small Model", TurboDOS initializes the CS register to the base of the code group, and initializes the DS and ES registers to address the base of the data group. The IP register is set to zero. The SS and SP registers initially point to a 96-byte stack area provided within TurboDOS.

### Compact Model

If the .CMD header defines a code group, a data group, and one or more additional groups (extra, stack, or auxilliary), then TurboDOS allocates separate TPA segments (not necessarily contiguous) for each of the groups. The Base Page is assumed to occupy the first 256 bytes of the data group.

```
          _______________________
         |                       |
         |         Code          |
CS:0000  |_______________________|<--CS,IP
          _______________________
         |                       |
         |         Data          |
DS:0100  |_______________________|
DS:0000  |       Base Page       |<--DS
          _______________________
          _______________________
         |                       |
         |      Extra Data       |
ES:0000  |_______________________|<--ES
          _______________________
         |                       |
         |   Stack/Aux Group(s)  |
         |_______________________|<--Base Pg.
          _______________________
         |   96-Byte Stack Area  |<--SP
         :                       :
         |   TurboDOS Resident   |
40:0000  |_______________________|<--SS
```

For this "Compact Model", TurboDOS initializes the CS and DS registers to the base of the code and data groups, respectively. ES is set to the base of the extra group if present, otherwise to the data group. The IP register is set to zero. The SS and SP registers initially point to a 96-byte stack area provided within TurboDOS. The stack and auxilliary groups may be located via pointers in the Base Page.

### Command Files

A transient command file (type .CMD) always starts with a 128-byte header record that defines the segment structure and allocation requirements of the transient program. The header record contains from one to eight "group descriptors", each nine bytes long. The balance of the 128 bytes is zero-filled.

<---------------- 128 Bytes ---------------->

| GD1 | GD2 | ... | GDn | <---- zeroes ---> |
|---|---|---|---|---|

Each 9-byte group descriptor has this format:

| G-Type (byte) | G-Size (word) | G-Abs (wrd) | G-Min (word) | G-Max (word) |
|---|---|---|---|---|

The G-Type field designates the group type:

| G-Type | Group Type |
|---|---|
| 1 or 9 | Code Group |
| 2 | Data Group |
| 3 | Extra Group |
| 4 | Stack Group |
| 5 | Aux-1 Group |
| 6 | Aux-2 Group |
| 7 | Aux-3 Group |
| 8 | Aux-4 Group |

The G-Size field specifies the number of paragraphs of loadable memory-image data to be read from the .CMD file for this group.

The G-Abs field specifies an absolute base paragraph address for this group. The G-Min and G-Max fields specify the minimum and maximum number of paragraphs to be allocated for this group. Each of these three fields is ignored if zero.

Following the header record, the command file contains the loadable portion of each group in memory-image format, in the same order as the group descriptors in the header record.

### Program Interface

TurboDOS supports 119 different functions that may be invoked by an application program. Functions are provided for file management, memory management, console input/output, printing and spooling, and various other TurboDOS facilities. The last half of this guide is largely devoted to describing each of these functions in detail.

Functions supported by TurboDOS fall into two categories: CP/M-compatible functions, and TurboDOS-unique functions. We will refer to them as "C-functions" and "T-functions", respectively. TurboDOS supports 76 C-functions and 43 T-Functions.

> **Update (TurboDOS86):** C-functions 102 (Read File Date Stamps) and 159 (Detach List Device), and T-functions 44 through 49, are not in these numbers. 159 and 44 through 49 came with release 1.43, and 102 with TurboDOS86. With them, there are 78 C-functions and 49 T-functions.

### C-Functions

To invoke a C-function, a program executes an interrupt instruction INT 224 (or INT 0xE0) with a function number in the CL-register. TurboDOS supports all CP/M-86 BDOS functions:

| No. | Function |
|---|---|
| 0 | System Reset |
| 1 | Console Input |
| 2 | Console Output |
| 3 | Raw Console Input \* |
| 4 | Raw Console Output \* |
| 5 | List Output |
| 6 | Direct Console I/O |
| 7 | Get I/O Byte |
| 8 | Set I/O Byte |
| 9 | Print String |
| 10 | Read Cons. Buffer |
| 11 | Get Console Status |
| 12 | Return Version |
| 13 | Reset Disk System |
| 14 | Select Disk |
| 15 | Open File |
| 16 | Close File |
| 17 | Search for First |
| 18 | Search for Next |
| 19 | Delete File |
| 20 | Read Sequential |
| 21 | Write Sequential |
| 22 | Make File |
| 23 | Rename File |
| 24 | Return Login Vector |
| 25 | Return Current Disk |
| 26 | Set DMA Address |
| 27 | Get ALV Address \* |
| 28 | Write Protect Disk |
| 29 | Get R/O Vector |
| 30 | Set File Attributes |
| 31 | Get DPB Address |
| 32 | Get/Set User Number |
| 33 | Read Random |
| 34 | Write Random |
| 35 | Compute File Size |
| 36 | Set Random Record |
| 37 | Reset Drive |
| 38-39 | (reserved) |
| 40 | Write Random 0-Fill \* |
| 50 | Direct BIOS Call |
| 51 | Set DMA Base |
| 52 | Get DMA Base |
| 53 | Alloc Max Memory |
| 54 | Alloc Abs Max Mem |
| 55 | Allocate Memory |
| 56 | Allocate Abs Memory |
| 57 | Free Memory |
| 58 | Free All Memory |
| 59 | Program Load |

These C-functions are compatible with the corresponding CP/M-86 functions except for the four functions marked with an asterisk. C-functions 3 and 4 are compatible with MP/M- 86 rather than CP/M-86. C-function 40 is synonymous with 34. C-function 27 performs no operation, but affects only the STAT utility of CP/M-86 which is not used with TurboDOS.

TurboDOS also supports certain functions of MP/M-86 and Concurrent CP/M-86:

| No. | Function |
|---|---|
| 42 | Lock Record |
| 43 | Unlock Record |
| 44 | Set Multi-Sector |
| 46 | Get Free Space |
| 47 | Chain to Program |
| 102 | Read File Dates |
| 104 | Set Date/Time |
| 105 | Get Date/Time |
| 107 | Return Serial No. |
| 108 | Get/Set Rtn Code |
| 110 | Get/Set Delimiter |
| 111 | Print Block |
| 112 | List Block |
| 134 | Make Queue |
| 135 | Open Queue |
| 136 | Delete Queue |
| 137 | Read Queue |
| 138 | Cond. Read Queue |
| 139 | Write Queue |
| 140 | Cond. Write Queue |
| 141 | Delay |
| 142 | Dispatch |
| 143 | Terminate Process |
| 152 | Parse Filename |
| 153 | Get Console No. |
| 155 | Get Date/Time |
| 159 | Detach List Dev. |
| 160 | Set List |
| 161 | Cond. Attach List |

However, the following rarely-used functions are _not_ implemented in 8086 TurboDOS:

| No. | Function |
|---|---|
| 41 | Test and Write |
| 45 | Set Error Mode |
| 48 | Flush Buffers |
| 49 | Get/Set SCB |
| 60 | Call RSX |
| 98 | Free Blocks |
| 99 | Truncate File |
| 100 | Set Dir. Label |
| 101 | Get Dir. Label |
| 103 | Write File XFCB |
| 106 | Set Def. Passw'd |
| 109 | Get/Set Cons Mode |

> **Update (TurboDOS86):** C-function 102 was in this list up to release 1.43. The TurboDOS86 systems for PCs support it now, for the file dates but not for passwords. See C-function 102 in Chapter 4.

### T-Functions

To invoke a T-function, a program executes an interrupt instruction INT 223 (or INT 0xDF) with a function number in the CL-register. A different entrypoint interrupt is used to avoid conflict with C-function numbers. TurboDOS supports the following T-functions:

| No. | Function |
|---|---|
| 0 | Reset O/S |
| 1 | Create Process |
| 2 | Delay Process |
| 3 | Allocate Memory |
| 4 | Deallocate Memory |
| 5 | Send Message |
| 6 | Receive Message |
| 7 | Set Error Address |
| 8 | Set Abort Address |
| 9 | Set Date/Time |
| 10 | Get Date/Time |
| 11 | Rebuild Disk Map |
| 12 | Get TurboDOS S/N |
| 13 | Set Compat. Flags |
| 14 | Log-On/Log-Off |
| 15 | Load File |
| 16 | Activate Do-File |
| 17 | Autoload On/Off |
| 18 | Send Command Line |
| 19 | Get Alloc Info |
| 20 | Get Phys Disk Info |
| 21 | Get/Set Drv Status |
| 22 | Phys Disk Access |
| 23 | Set Buffer Parms |
| 24 | Get Buffer Parms |
| 25 | Lock/Unlock Drive |
| 26 | Flush/Free Buffers |
| 27 | Get/Set Print Mode |
| 28 | Sig End-of-Print |
| 29 | Get/Set Despl Mode |
| 30 | Queue a Print File |
| 31 | Flush List Buffer |
| 32 | Network List Out |
| 33 | Remote Console I/O |
| 34 | Get Comm Status |
| 35 | Comm Input |
| 36 | Comm Output |
| 37 | Set Comm Baud Rate |
| 38 | Get Comm Baud Rate |
| 39 | Set Modem Controls |
| 40 | Get Modem Status |
| 41 | User-Defined Func. |
| 42 | Reorg Disk Directory |

### Termination

A program may terminate by invoking C-function 0 (System Reset), or alternatively by executing a far-return instruction "RETF" (provided the original values of the SS and SP registers are intact). Both methods are entirely equivalent, and cause TurboDOS to terminate the program in TPA and prompt for the next command. A program may also terminate by invoking C-function 47 (Chain to Program), which allows the program to specify the next command to be executed after the program terminates.

### Command Processing

A TurboDOS command always identifies a program file residing on disk, and causes that program to be loaded into memory (TPA) and executed. TurboDOS has no "built-in" commands.

TurboDOS comes with more than 30 standard command programs (described in detail in the _User's Guide_). You can expand the vocabulary of commands simply by storing additional programs on disk. Programs are usually kept in .CMD files.

### Command Prompt

TurboDOS displays a command prompt on the console whenever it is ready to accept a command. The command prompt is composed of the current user number, the current drive letter, and the } prompt symbol.

### Command Format

Each TurboDOS command consists of the file name of the program to be executed, possibly followed by an optional command tail of up to 126 characters. A command may be entered in upper- or lower-case letters, but is converted to upper-case by TurboDOS.

The program name may have an explicit file type, but usually doesn't (TurboDOS assumes .CMD). It may also have a user/drive prefix (like "10:", "B:", or "5C:") to indicate that the program is under a particular user number or on a particular drive. You will get an error message if the program file cannot be found on disk, or if the available TPA is not big enough to hold the program.

A special kind of command is used to change the current user number and/or drive. It consists of a user/drive prefix (like "10:", "B:", or "5C:") with no program name.

### Tail Parsing

The format of a command tail is determined by the particular program involved. TurboDOS passes the command tail to the program by saving the length of the tail (in characters) at location DS:0080 of the Base Page, and saving the text of the tail (up to 126 characters) starting at location DS:0081. TurboDOS also stores a null (zero byte) immediately following the last character of the command tail. The tail includes all characters following the program name, including leading spaces. If no tail is given in the command, the length stored at DS:0080 is zero.

If the command tail consists of one or two filenames of the form:

```
{uud:}filename{.typ}
```

then TurboDOS parses each into File Control Block (FCB) format. The first parsed FCB is saved at location DS:005C of the Base Page, and the second parsed FCB is saved at location DS:006C. Parsing is done following the procedure described for C-function 152 (Parse Filename).

### Command Strings

TurboDOS also accepts strings of commands separated by the character \ (backslant). A command string may not exceed the size of the command buffer, which is normally big enough to accomodate two lines of text.

TurboDOS executes each command of the command string in sequence. Normally, TurboDOS re- displays each command but the first as it is executed. However, the re-display is suppressed if the command string starts with a leading \ character.

### Batch Processing

TurboDOS supports a batch processing mode in which execution is controlled by a pre- defined sequence of commands stored in a "do- file" on disk. A do-file is a text file (usually type .DO), each line of which contains a valid TurboDOS command or command string. A do-file may be activated with a DO command, or by invoking T-function 16 (Activate Do-File). A do-file may contain any number of embedded DO commands, and nesting is supported to any reasonable depth.

### Automatic Loading

TurboDOS provides a facility for loading any program or executing any command sequence automatically at initial start-up (cold start) or whenever a program terminates (warm start). Autoload at cold-start takes place only if a file named COLDSTRT.AUT is present on the start-up disk. Autoload at warm-start takes place only if a file named WARMSTRT.AUT is present on the current disk. The AUTOLOAD command is the usual way to create these .AUT files.

Alternatively, a program (.CMD file) may be autoloaded by renaming it as COLDSTRT.AUT or WARMSTRT.AUT. In this case, however, the autoloaded program must not rely on the contents of the Base Page FCB (at DS:005C) and buffer (at DS:0080), because they will be left uninitialized after the autoload.

### Base Page Layout

The Base Page is the 256-byte memory region from DS:0000 to DS:00FF. The Base Page is initialized by TurboDOS whenever a transient program is loaded, and is used for communication between TurboDOS and the transient program. The organization of the Base Page is shown below:

| Hex Addr | Description |
|---|---|
| 0000-0002 | Length of code group in bytes. Stored as a 24-bit number, least-significant byte first. |
| 0003-0004 | Base paragraph address of code group. |
| 0005 | 8080 Model flag, set to 1 if 8080 Model, 0 otherwise. |
| 0006-0008 | Length of data group in bytes, 24 bits, LSB first. |
| 0009-000A | Base paragraph address of data group. |
| 000B | (Unused, reserved.) |
| 000C-000E | Length of extra group in bytes, 24 bits, LSB first. |
| 000F-0010 | Base paragraph address of extra group. |
| 0011 | (Unused, reserved.) |
| 0012-0014 | Length of stack group in bytes, 24 bits, LSB first. |
| 0015-0016 | Base paragraph address of stack group. |

**Base Page Layout**

| Hex Addr | Description |
|---|---|
| 0017 | (Unused, reserved.) |
| 0018-001A | Length of aux-1 group in bytes, 24 bits, LSB first. |
| 001B-001C | Base paragraph address of aux-1 group. |
| 001D | (Unused, reserved.) |
| 001E-0020 | Length of aux-2 group in bytes, 24 bits, LSB first. |
| 0021-0022 | Base paragraph address of aux-2 group. |
| 0023 | (Unused, reserved.) |
| 0024-0026 | Length of aux-3 group in bytes, 24 bits, LSB first. |
| 0027-0028 | Base paragraph address of aux-3 group. |
| 0029 | (Unused, reserved.) |
| 002A-002C | Length of aux-4 group in bytes, 24 bits, LSB first. |
| 002D-002E | Base paragraph address of aux-4 group. |
| 002F-005B | (Unused, reserved.) |
| 005C-006B | Default FCB part 1. The first filename argument in a command tail is parsed into this 16-byte area. |

**Base Page Layout**

| Hex Addr | Description |
|---|---|
| 006C-007B | Default FCB part 2. The second filename argument in a command tail is parsed into this 16-byte area, and must be moved to another location before making use of the default FCB. |
| 007C | Default FCB current record. |
| 007D-007F | Default FCB random record. |
| 0080-00FF | Default 128-byte buffer.<br>This area receives the command tail length in 0x0080, and the command tail text (up to 126 characters plus a null terminator) in locations 0x0081-0x00FF. |

### System Start-Up

To get TurboDOS started, it is necessary to read a copy of the operating system from disk into memory, a process known as "cold start". The exact cold-start procedure depends on the particular hardware involved.

Most TurboDOS implementations use this three- step cold-start procedure:

1. When the computer is turned on or reset, it executes the TurboDOS bootstrap from read-only memory (ROM). (In some implementations, the bootstrap may be loaded from reserved tracks on disk.) The bootstrap scans all disk drives from A to P, searching the directory of each ready drive for a file named OSLOAD.CMD which contains the TurboDOS loader. When this file is found, the bootstrap loads it into the TPA and executes it.

2. The TurboDOS loader scans all disk drives from A to P, searching for a file named OSMASTER.SYS which contains the master operating system. When this file is found, the loader proceeds to load the operating system into memory, then transfers control to it. The drive from which the OSMASTER.SYS file was loaded becomes the "system disk".

3. The master downloads a slave bootstrap routine into each slave processor. The master then locates a file named OSSLAVE.SYS on the system disk which contains the slave operating system, and downloads it into each slave processor.

During network operation, it is helpful if the system disk is always on-line. If a fixed disk is available, it should be used as the system disk.

### Summary

This section has introduced the fundamentals of the TurboDOS environment. You have learned how memory is organized, how programs may be segmented into various execution models, and how .CMD files are formatted. You understand the TurboDOS program interface, including C-functions, T-functions, and direct BIOS calls. You know how TurboDOS parses and processes commands, command strings, and do-files, and how it communicates with programs via the Base Page.

Next, we examine the TurboDOS file system in considerable detail.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
