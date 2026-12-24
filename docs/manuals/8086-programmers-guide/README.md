# TurboDOS 1.4 8086 Programmer's Guide

[All manuals](../README.md)

_June 1984_

_Second Edition, with Release 1.44 updates, 2026 by Lodden Services, LLC_

TurboDOS® is a registered trademark of Software 2000, Inc.

## Notices

### Edition Notice

This is the Second Edition, with Release 1.44 updates, 2026 by Lodden Services, LLC. It is a reformatted and updated version of the original Software 2000, Inc. manual, not the original publication. It was converted from the original WordStar files, and the changes from the TurboDOS 1.43 release bulletin (May 1986) were added; those changes are marked "Update (TurboDOS 1.43 release bulletin)". Changes of release 1.44 are marked "Update (TurboDOS 1.44)". The original text remains copyright Software 2000, Inc. The Second Edition formatting and additions are © 2026 Lodden Services, LLC.

### Copyright Notice

Copyright 1984 by Software 2000, Inc. All rights reserved. No part of this publication may be reproduced, transmitted, transcribed, stored in a retrieval system, or translated into any language or computer language, in any form or by any means, electronic, mechanical, magnetic, optical, chemical, manual or otherwise, without the prior written permission of Software 2000, Inc., 1127 Hetrick Avenue, Arroyo Grande, California 93420, U.S.A.

### Trademark Notice

TurboDOS is a registered trademark of Software 2000, Inc., and has been registered in the United States and in most major countries of the free world.

IBM is a trademark of International Business Machines Corporation. CP/M, Concurrent CP/M and MP/M are trademarks of Digital Research.

### Disclaimer

Software 2000, Inc., makes no representations or warranties with respect to the contents of this publication, and specifically disclaims any implied warranties of merchantability or fitness for any particular purpose. Software 2000, Inc., shall under no circumstances be liable for consequential damages or related expenses, even if it has been notified of the possibility of such damages.

Software 2000, Inc., reserves the right to revise this publication from time to time without obligation to notify any person of such revision.

```
First Edition: June 1984
Second Edition: 2026, with Release 1.44 updates
                (Lodden Services, LLC)
```

## About This Guide

### Purpose

We've designed this _8086 Programmer's Guide_ to provide the information you need to know in order to write application software to run on 8086-family microcomputers under the TurboDOS operating system. This document explains the theory of operation of each internal facility of TurboDOS. It also describes in detail each TurboDOS function that may be called by an application program.

### Assumptions

In writing this guide, we've assumed that you are an experienced assembly-language programmer writing application programs for the 8086 TurboDOS environment. We've also assumed you have read the _TurboDOS 1.4 User's Guide_, and are therefore familiar with the commands and external features of TurboDOS.

### Organization

This guide starts with a section that describes the fundamentals of the TurboDOS environment, with emphasis on the organization of memory and the interface and flow of control between application programs and the operating system.

The next two sections explain TurboDOS internals in more detail. One describes the file system, and the other describes serial I/O.

There are two reference sections that explain each TurboDOS function call in detail. One section describes CP/M-compatible functions supported by TurboDOS, while the other describes functions unique to TurboDOS.

Appendices describe the TurboDOS 8086 assembler, linker, debugger, and PC-DOS emulator. The document concludes with a summary of function calls, and an alphabetical index.

### Related Documents

In addition to this guide, you might be interested in four other related documents:

- _TurboDOS 1.4 User's Guide_
- _TurboDOS 1.4 8086 Implementor's Guide_
- _TurboDOS 1.4 Z80 Programmer's Guide_
- _TurboDOS 1.4 Z80 Implementor's Guide_

You should read the _User's Guide_ before you start into this document. It introduces the external features and facilities of TurboDOS, and describes each TurboDOS command in detail.

You'll need the _8086 Implementor's Guide_ if you are adapting TurboDOS to a new hardware configuration. It explains the system generation and OEM distribution procedures, and also describes how to implement hardware- dependent driver modules.

> **Update (TurboDOS86):** The [_TurboDOS 86 32-Bit Programmer's Guide_](../32-bit-programmers-guide/README.md) describes 32-bit programs (type .386) for PCs with several processors, and the tools TLINK86, LIBC386, FASM and the TDOS386 module for Zig.

You'll need the Z80 guides if you are programming or configuring a TurboDOS system that uses Z80 microprocessors.

## Contents

### [Fundamentals](IPG1-fundamentals.md)

- Memory Organization
- Execution Models
  - 8080 Model
  - Small Model
  - Compact Model
- Command Files
- Program Interface
  - C-Functions
  - T-Functions
  - Termination
- Command Processing
  - Command Prompt
  - Command Format
  - Tail Parsing
  - Command Strings
  - Batch Processing
  - Automatic Loading
- Base Page Layout
- System Start-Up
- Summary

### [File System](IPG2-file-system.md)

- Disk Capacity
- Disk Organization
- Directory Formats
- File Organization
- File Operations
- Naming Files
- Special File Names
- File Control Block
- File Attributes
- User Numbers
- File Sharing
  - File Locks
  - Record Locks
  - Compatibility Modes
- FIFO Files
- Queue Emulation
- Buffer Management
- Media Changes
- Error Handling

### Serial I/O

- Console I/O
  - Basic Console I/O
  - Raw Console I/O
  - String Console I/O
  - Console Identification
  - Attention Requests
- Comm Channel I/O
- Printer Output
  - Basic Printing
  - Control Functions

### [C-Functions](IPG4-c-functions.md)

- Introduction
- C-Function 0: System Reset
- C-Function 1: Console Input
- C-Function 2: Console Output
- C-Function 3: Raw Console Input
- C-Function 4: Raw Console Output
- C-Function 5: List Output
- C-Function 6: Direct Console I/O
- C-Function 7: Get I/O Byte
- C-Function 8: Set I/O Byte
- C-Function 9: Print String
- C-Function 10: Read Console Buffer
- C-Function 11: Get Console Status
- C-Function 12: Return Version
- C-Function 13: Reset Disk System
- C-Function 14: Select Disk
- C-Function 15: Open File
- C-Function 16: Close File
- C-Function 17: Search for First
- C-Function 18: Search for Next
- C-Function 19: Delete File
- C-Function 20: Read Sequential
- C-Function 21: Write Sequential
- C-Function 22: Make File
- C-Function 23: Rename File
- C-Function 24: Return Login Vector
- C-Function 25: Return Current Disk
- C-Function 26: Set DMA Offset
- C-Function 27: Get ALV Address
- C-Function 28: Write Protect Disk
- C-Function 29: Get Read-Only Vector

- C-Function 30: Set File Attributes
- C-Function 31: Get DPB Address
- C-Function 32: Get/Set User Number
- C-Function 33: Read Random
- C-Function 34: Write Random
- C-Function 35: Compute File Size
- C-Function 36: Set Random Record
- C-Function 37: Reset Drive
- C-Function 40: Write Random Zero Fill
- C-Function 42: Lock Record
- C-Function 43: Unlock Record
- C-Function 44: Set Multi-Sector Count
- C-Function 46: Get Disk Free Space
- C-Function 47: Chain to Program
- C-Function 50: Direct BIOS Call
- C-Function 51: Set DMA Base
- C-Function 52: Return DMA Address
- C-Function 53: Alloc Max Memory
- C-Function 54: Alloc Abs Max Memory
- C-Function 55: Allocate Memory
- C-Function 56: Alloc Abs Memory
- C-Function 57: Free Memory
- C-Function 58: Free All Memory
- C-Function 59: Program Load
- C-Function 102: Read File Date Stamps
- C-Function 104: Set Date and Time
- C-Function 105: Get Date and Time
- C-Function 107: Return Serial Number
- C-Function 108: Get/Set Return Code
- C-Function 110: Get/Set Delimiter
- C-Function 111: Print Block
- C-Function 112: List Block
- C-Function 134: Make Queue
- C-Function 135: Open Queue
- C-Function 136: Delete Queue
- C-Function 137: Read Queue
- C-Function 138: Cond'l Read Queue
- C-Function 139: Write Queue
- C-Function 140: Cond'l Write Queue
- C-Function 141: Delay
- C-Function 142: Dispatch
- C-Function 143: Terminate
- C-Function 152: Parse Filename
- C-Function 153: Get Console Number

- C-Function 155: Get Date and Time
- C-Function 159: Detach List Device
- C-Function 160: Set List
- C-Function 161: Cond'l Attach List

### [T-Functions](IPG5-t-functions.md)

- Introduction
- T-Function 0: Reset Operating System
- T-Function 1: Create Process
- T-Function 2: Delay Process
- T-Function 3: Allocate Memory
- T-Function 4: Deallocate Memory
- T-Function 5: Send I/P Message
- T-Function 6: Receive I/P Message
- T-Function 7: Set Error Address
- T-Function 8: Set Abort Address
- T-Function 9: Set Date and Time
- T-Function 10: Get Date and Time
- T-Function 11: Rebuild Disk Map
- T-Function 12: Return Serial Number
- T-Function 13: Set Compatibility
- T-Function 14: Log-On/Log-Off
- T-Function 15: Load File
- T-Function 16: Activate Do-File
- T-Function 17: Dis/Enable Autoload
- T-Function 18: Send Command Line
- T-Function 19: Return Alloc Info
- T-Function 20: Return Physical Info
- T-Function 21: Get/Set Drive Status
- T-Function 22: Physical Disk Access
- T-Function 23: Set Buffer Parameters
- T-Function 24: Get Buffer Parameters
- T-Function 25: Lock/Unlock Drive
- T-Function 26: Flush/Free Buffers
- T-Function 27: Get/Set Print Mode
- T-Function 28: Signal End-of-Print
- T-Function 29: Get/Set De-Spool Mode
- T-Function 30: Queue a Print File
- T-Function 31: Flush List Buffer
- T-Function 32: Network List Out
- T-Function 33: Remote Console I/O
- T-Function 34: Get Comm Status
- T-Function 35: Comm Channel Input
- T-Function 36: Comm Channel Output

- T-Function 37: Set Comm Baud Rate
- T-Function 38: Get Comm Baud Rate
- T-Function 39: Set Modem Controls
- T-Function 40: Get Modem Status
- T-Function 41: User-Defined Function
  - FATDIR Module
- T-Function 42: Reorg Disk Directory

### Appendices

- TASM Assembler
- TLINK Linker
- TBUG Debugger
- TPC Emulator
- C-Function Summary
- T-Function Summary
- Application Notes
- Index

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Software 2000, Inc., 1127 Hetrick Avenue, Arroyo Grande, CA 93420, U.S.A._
