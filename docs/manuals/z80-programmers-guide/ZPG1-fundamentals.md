[TurboDOS 1.4 Z80 Programmer's Guide](README.md)

# Chapter 1: Fundamentals

This section introduces you to the TurboDOS environment. Emphasis is given to the organization of memory, and to the interface and flow of control between application programs and the operating system. Subsequent sections describe the file system and other facilities in detail.

### Memory Organization

The resident portion of TurboDOS typically occupies between 12K and 24K of memory, depending on configuration. An additional 2K to 8K (or more) may be devoted to disk buffers, and another 1K or so to print queues, file interlocks, and various other items of dynamic working storage. A 256-byte "Base Page" is reserved at the bottom of memory for communications between TurboDOS and application programs.

The remaining memory space available for use by commands and application programs is known as the "Transient Program Area" (TPA).

Z80 TurboDOS supports two alternative memory organization schemes, depending on whether or not bank-switched memory is available.

### Non-Banked Memory

A non-banked Z80 configuration is limited by hardware constraints to a maximum of 64K of memory. TurboDOS resides in the topmost portion of memory, and allocates its disk buffers and other dynamic space requirements immediately below itself. The TPA occupies the lower portion of memory, as shown in the diagram on the next page.

```
       _______________________
FFFFH |                       |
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
      |   (Memory Reserve)    | <1K
       _______________________
      |_                     _|
      |_                     _|
      |_                     _|
      |_     Transient       _| 32K-50K
      |_    Program Area     _|
      :_                     _:
      |_                     _|
0100H |_______________________|
0000H |      Base Page        |
       _______________________
```

While a transient program is running in the TPA, TurboDOS may need to acquire additional dynamic space. Consequently, a small "memory reserve" area (typcially 1K or less) is provided to protect the TPA from encroachment as dynamic space grows. If this reserve is exhausted and TurboDOS requires still more dynamic space, then the transient program is aborted with the message "Program terminated due to insufficient memory".

In non-banked systems, the TPA is limited by the size of TurboDOS, its disk buffers, and other dynamic space. If more TPA is needed, the size of the disk buffer area may be decreased using the BUFFERS command or a system call. However, this is effective only when the system is completely quiescent (no files open, no print jobs queued, etc.) so that there is no dynamic space allocated below the disk buffers.

### Banked Memory

A banked Z80 configuration permits more than 64K of memory by providing two memory banks, only one of which may be active at a time. TurboDOS resides in bank 0 along with its disk buffers and other dynamic space, while a 63K Transient Program Area occupies bank 1.

An area of common (non-switched) memory must be provided at the top of memory. Ideally, it should be 1K, permitting each memory bank to be 63K. However, hardware design often dictates that the common area be larger, often as big as 16K. A large common area reduces the memory available for TurboDOS, disk buffers and dynamic space, but does not reduce the 63K TPA size:

```
                 (Common)
           ______________________
    FFFFH |                      |
          |  TurboDOS Bank Mgr.  | 1K
          |______________________|        _
    FBFFH |_                    _|        |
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
|_________________| 0100H |_________________|
|    Base Page    | 0000H |    Base Page    |
 _________________         _________________
      (Bank 0)                 (Bank 1)
```

### Program Interface

TurboDOS supports 110 distinct functions that may be invoked by an application program. Functions are provided for file management, console input/output, printing and spooling, and various other TurboDOS facilities. The last half of this guide is largely devoted to describing each of these functions in detail.

Functions supported by TurboDOS fall into two categories: CP/M-compatible functions, and TurboDOS-unique functions. We will refer to them as "C-functions" and "T-functions", respectively. TurboDOS supports 66 C-functions and 44 T-Functions.

### C-Functions

To invoke a C-function, a program executes a CALL to location 0005H in the Base Page with a function number in the C-register. TurboDOS supports all BDOS functions of CP/M 2.2:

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

These TurboDOS C-functions are compatible with the corresponding functions in CP/M 2.2 except for the four functions marked with an asterisk. C-functions 3 and 4 are compatible with MP/M II rather than CP/M. C-function 40 is synonymous with 34. C-function 27 performs no operation in TurboDOS, but this function affects only the STAT utility of CP/M (not normally used with TurboDOS).

In addition to BDOS functions 0-40 supported by CP/M 2.2, a number of additional functions have been implemented in CP/M 3 and MP/M II. TurboDOS provides compatible C-functions for certain of these functions:

| No. | Function |
|---|---|
| 42 | Lock Record |
| 43 | Unlock Record |
| 44 | Set Multi-Sector |
| 46 | Get Free Space |
| 47 | Chain to Program |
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

However, the following rarely-used CP/M 3 functions are _not_ implemented, and perform no function in TurboDOS:

| No. | Function |
|---|---|
| 41 | Test and Write |
| 45 | Set Error Mode |
| 48 | Flush Buffers |
| 49 | Get/Set SCB |
| 50 | Direct BIOS Call |
| 59 | Load Overlay |
| 60 | Call RSX |
| 98 | Free Blocks |
| 99 | Truncate File |
| 100 | Set Dir. Label |
| 101 | Get Dir. Label |
| 102 | Read Passw'd Mode |
| 103 | Write File XFCB |
| 106 | Set Def. Passw'd |
| 109 | Get/Set Cons Mode |

### T-Functions

To invoke a T-function, a program executes a CALL to location 0050H in the Base Page with a function number in the C-register. A different entrypoint address is used to avoid conflict with C-function number assignments. TurboDOS supports the following T-functions:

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
| 41 | User-Defined Funct'n |
| 42 | Reorg Disk Directory |
| 43 | Select Memory Bank |

### Termination

A program may terminate by jumping to location 0000H in the Base Page, or by invoking C-function 0 (System Reset). Both methods are entirely equivalent, and cause TurboDOS to terminate the program in TPA and prompt for the next command. A program may also terminate by invoking C-function 47 (Chain to Program), which allows the program to specify the next command to be executed after the program terminates.

### BIOS Branch Table

For compatibility with CP/M, TurboDOS provides a full simulated "BIOS Branch Table" to support applications that make direct BIOS calls. The branch table is compatible with CP/M 2.2, and it always begins on a page boundary (multiple of 0100H) as in CP/M.

| Offset | Function |
|---|---|
| base+0 | cold start |
| base+3 | warm start |
| base+6 | console status to A-reg |
| base+9 | console input to A-reg |
| base+12 | console output from C-reg |
| base+15 | printer output from C-reg |
| base+18 | raw console output from C-reg |
| base+21 | raw console input to A-reg |
| base+24 | home drive to track zero |
| base+27 | select drive from C-reg |
| base+30 | set track from BC-reg |
| base+33 | set sector from BC-reg |
| base+36 | set DMA address from BC-reg |
| base+39 | read disk sector |
| base+42 | write disk sector |
| base+45 | list status to A-reg |
| base+48 | sector translate from BC to HL |

Base Page location 0000H contains a JMP instruction to the second (warm start) entrypoint of the branch table. Thus, a program can always determine the base address of the branch table by obtaining the address found at Base Page location 0001H and subtracting 3 from it.

### Command Processing

A TurboDOS command always identifies a program file residing on disk, and causes that program to be loaded into memory (TPA) and executed. TurboDOS has no "built-in" commands.

TurboDOS comes with more than 30 standard command programs (described in detail in the _User's Guide_). You can expand the vocabulary of commands simply by storing additional programs on disk. Programs are usually kept in .COM files.

### Command Prompt

TurboDOS displays a command prompt on the console whenever it is ready to accept a command. The command prompt is composed of the current user number, the current drive letter, and the } prompt symbol.

### Command Format

Each TurboDOS command consists of the file name of the program to be executed, possibly followed by an optional command tail of up to 126 characters. A command may be entered in upper- or lower-case letters, but is converted to upper-case by TurboDOS.

The program name may have an explicit file type, but usually doesn't (TurboDOS assumes .COM). It may also have a user/drive prefix (like "10:", "B:", or "5C:") to indicate that the program is under a particular user number or on a particular drive. You will get an error message if the program file cannot be found on disk, or if the available TPA is not big enough to hold the program.

A special kind of command is used to change the current user number and/or drive. It consists of a user/drive prefix (like "10:", "B:", or "5C:") with no program name.

### Tail Parsing

The format of a command tail is determined by the particular program involved. TurboDOS passes the command tail to the program by saving the length of the tail (in characters) at location 0080H of the Base Page, and saving the text of the tail (up to 126 characters) starting at location 0081H. TurboDOS also stores a null (zero byte) immediately following the last character of the command tail. The tail includes all characters following the program name, including leading spaces. If no tail is given in the command, the length stored at 0080H is zero.

If the command tail consists of one or two filenames of the form:

```
{uud:}filename{.typ}
```

then TurboDOS parses each into File Control Block (FCB) format. The first parsed FCB is saved at location 005CH of the Base Page, and the second parsed FCB is saved at location 006CH. Parsing is done following the procedure described for C-function 152 (Parse Filename).

### Command Strings

TurboDOS also accepts strings of commands separated by the character \ (backslant). A command string may not exceed the size of the command buffer, which is normally big enough to accomodate two lines of text.

TurboDOS executes each command of the command string in sequence. Normally, TurboDOS re- displays each command but the first as it is executed. However, the re-display is suppressed if the command string starts with a leading \ character.

### Batch Processing

TurboDOS supports a batch processing mode in which execution is controlled by a pre- defined sequence of commands stored in a "do- file" on disk. A do-file is a text file (usually type .DO), each line of which contains a valid TurboDOS command or command string. A do-file may be activated with a DO command, or by invoking T-function 16 (Activate Do-File). A do-file may contain any number of embedded DO commands, and nesting is supported to any reasonable depth.

### Automatic Loading

TurboDOS provides a facility for loading any program or executing any command sequence automatically at initial start-up (cold start) or whenever a program terminates (warm start). Autoload at cold-start takes place only if a file named COLDSTRT.AUT is present on the start-up disk. Autoload at warm-start takes place only if a file named WARMSTRT.AUT is present on the current disk. The AUTOLOAD command is the usual way to create these .AUT files.

Alternatively, a program (.COM file) may be autoloaded by renaming it as COLDSTRT.AUT or WARMSTRT.AUT. In this case, however, the autoloaded program must not rely on the contents of the Base Page FCB (at 005CH) and buffer (at 0080H), because they will be left uninitialized by after the autoload.

### Base Page Layout

The Base Page is the 256-byte memory region from 0000H to 00FFH, and is used primarily for communication between TurboDOS and programs running in the TPA. The organization of the Base Page is shown below:

| Locations | Description |
|---|---|
| 0000H-0002H | Contains a JMP instruction to the warm-start entrypoint in the BIOS branch table. A program usually terminates by executing a<br>JMP 0000H. The address at location 0001H can be used to locate the BIOS branch table. |
| 0003H | I/O byte, may be used to control device assignments in some implementations. |
| 0004H | Least-significant 4 bits contains current drive.<br>Most-significant 4 bits contains current user number (modulo 15). |
| 0005H-0007H | Contains a JMP instruction to the TurboDOS C-function entrypoint. A program may invoke a C-function by executing a CALL 0005H with a<br>C-function number in the<br>C-register. The address at location 0006H is highest useable address in the TPA plus one, and may be used by a program to find out how much memory it can use. |

**Base Page Layout**

| Locations | Description |
|---|---|
| 0008H-003FH | Reserved for interrupt vectors (RST 1 through 7). |
| 0040H-004FH | (Unused, reserved) |
| 0050H-0052H | Contains a JMP instruction to the TurboDOS T-function entrypoint. A program may invoke a T-function by executing a CALL 0050H with a<br>T-function number in the<br>C-register. |
| 0053H-005BH | (Unused, reserved) |
| 005CH-006BH | Default FCB part 1. The first filename argument in a command tail is parsed into this 16-byte area. |
| 006CH-007BH | Default FCB part 2. The second filename argument in a command tail is parsed into this 16-byte area, and must be moved to another location before making use of the default FCB. |
| 007CH | Default FCB current record. |
| 007DH-007FH | Default FCB random record. |
| 0080H-00FFH | Default 128-byte buffer.<br>This area receives the command tail length in 0080H, and the command tail text (up to 126 characters plus a null terminator) in locations 0081H-00FFH. |

### System Start-Up

To get TurboDOS started, it is necessary to read a copy of the operating system from disk into memory, a process known as "cold start". The exact cold-start procedure depends on the particular hardware involved.

Most TurboDOS implementations use this three- step cold-start procedure:

1. When the computer is turned on or reset, it executes the TurboDOS bootstrap from read-only memory (ROM). (In some implementations, the bootstrap may be loaded from reserved tracks on disk.) The bootstrap scans all disk drives from A to P, searching the directory of each ready drive for a file named OSLOAD.COM which contains the TurboDOS loader. When this file is found, the bootstrap loads it into the TPA and executes it.

2. The TurboDOS loader scans all disk drives from A to P, searching for a file named OSMASTER.SYS which contains the master operating system. When this file is found, the loader proceeds to load the operating system into the upper portion of memory, then transfers control to it. The drive from which the OSMASTER.SYS file was loaded becomes the "system disk".

3. The master downloads a slave bootstrap routine into each slave processor. The master then locates a file named OSSLAVE.SYS on the system disk which contains the slave operating system, and downloads it into each slave processor.

During network operation, it is helpful if the system disk is always on-line. If a fixed disk is available, it should be used as the system disk.

### Summary

This section has introduced the fundamentals of the TurboDOS environment. You have learned how memory is organized in both non- banked and banked systems. You understand the TurboDOS program interface, including C- functions, T-functions, and direct BIOS calls. You know how TurboDOS parses and processes commands, command strings, and do- files, and how it communicates with programs via the Base Page.

Next, we examine the TurboDOS file system in considerable detail.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
