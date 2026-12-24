# TurboDOS 86 32-Bit Programmer's Guide

[All manuals](../README.md)

_December 2026_

_First Edition, 2026 by Lodden Services, LLC_

## Notices

### Edition Notice

This guide is new. It describes additions of the TurboDOS86 project, which are not part of TurboDOS release 1.43, and it is not based on a Software 2000, Inc. manual. It has the same form as the other TurboDOS manuals so that they can be used together.

### Trademark Notice

TurboDOS is a registered trademark of Software 2000, Inc. CP/M, CP/M-386, Concurrent DOS and MP/M are trademarks of Digital Research.

## About This Guide

### Purpose

We've designed this _32-Bit Programmer's Guide_ to provide the information you need to write 32-bit programs for TurboDOS on a PC with several processors. It explains how these programs run, describes each function they may call, and shows how to use the tools: the TLINK86 linker, the LIBC386 library for C, the FASM assembler, and the TDOS386 module for Zig.

### Assumptions

In writing this guide, we've assumed that you know how to program in C, assembly language or Zig, and that you have read the _TurboDOS 1.4 User's Guide_. The functions for files work as the C-functions of the same number do. The _TurboDOS 1.4 8086 Programmer's Guide_ explains those, and the file control block, in detail.

### Organization

This guide starts with a section that describes the fundamentals: what you need, how a program is started, its memory, and how it calls TurboDOS.

The next section shows how to make a program with each of the tools, step by step.

There are two reference sections that explain the function calls. One section describes the functions with CP/M numbers, while the other describes the functions that are unique to TurboDOS.

Appendices describe each tool.

### Related Documents

- _TurboDOS 1.4 User's Guide_
- _TurboDOS 1.4 8086 Programmer's Guide_
- _TurboDOS 1.4 8086 Implementor's Guide_

The source of the tools is in the directory "tools" of the TurboDOS86 repository, and the system for several processors is in "pcsmp". The files PROGRAMMERS_GUIDE.md there describe how each tool works inside.

## Contents

### [Fundamentals](386G1-fundamentals.md)

- What You Need
- Starting a Program
- Memory
- Base Page
- Program Interface
- Floating Point
- Program Errors
- Program Files

### [Making Programs](386G2-making-programs.md)

- Choosing a Tool
- A Program in C
- A Program in Assembly Language
- C and Assembly Language Together
- A Program in Zig
- C without a Library

### [CP/M Functions](386G3-cpm-functions.md)

- Function Summary
- Differences from the C-Functions

### [TurboDOS Functions](386G4-turbodos-functions.md)

- Function 230: Return Node Information
- Function 231: Return Allocation Information
- Function 232: Change Directory
- Function 233: Return Current Directory
- Function 234: Make Directory
- Function 235: Remove Directory
- Function 236: Open File, Return Length
- Function 237: Make File with Length
- Function 238: Set File Length
- Function 239: Return File Length
- Function 240: Lock/Unlock Region
- Function 241: User-Defined Function
- Function 242: Control Network Interface
- Function 243: Receive Network Frame
- Function 244: Send Network Frame
- Function 245: Control Remote Console
- Function 246: Read Remote Console
- Function 247: Write Remote Console
- Function 248: Exchange Bytes with Host

### Appendices

- [TLINK86 Linker](386GA-tlink86-linker.md)
- [LIBC386 Library](386GB-libc386-library.md)
- [FASM Assembler](386GC-fasm-assembler.md)
- [TDOS386 Module for Zig](386GD-zig-module.md)

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
