[All manuals](README.md)

# Synopsis of Changes in the 1.40 Release

_For later changes, see the [Release Bulletin for TurboDOS 1.43 and TurboDOS/PC 1.08](release-1.43-bulletin.md)._


The 1.40 release of TurboDOS introduces a number of major functional enhancements not available in prior versions of the operating system. Here is a synopsis of the most significant changes.

### Full 8086 Support

All TurboDOS features, functions and commands are now available on 8086-family CPUs, as well as on the Z80. All configurations (master, slave, single-user) are now fully supported for both Z80 and 8086 processors.

### PCDOS Emulation

A new PCDOS 1.1 emulator (TPC) and PCDOS-to- TurboDOS diskette conversion utility (READPC) are included as a standard feature of 8086 TurboDOS. Sample driver source code implementing TurboDOS on the IBM Personal Computer is furnished in the 8086 Implementor's Guide and on disk.

### Multi-Sector I/O

C-function 44 (Set Multi-Sector Count) is now implemented. Multi-sector capability has been added to the following C-functions:

```
20  Read Sequential
21  Write Sequential
33  Read Random
34  Write Random
42  Lock Record
43  Unlock Record
```

To optimize the performance of program and overlay loading, Z80 T-function 15 (Load File) and 8086 C-function 59 (Load Program) have been enhanced to take advantage of the new multi-sector read capability.

### User Prefixes

C-function 152 (Parse Filename) has been enhanced to accept user number prefixes on file names (for example, 5B:FILENAME.TYP). All TurboDOS commands have been enhanced to accept user number prefixes in their file name arguments. For example:

```
COPY 5B:THISFILE.DAT 9A:THATFILE.DAT
```

The TurboDOS command interpreter has been enhanced to accept a user number prefix as a built-in command (for example, "5:" or "5B:") to change the current user number (for privileged log-ons).

The transient USER command is eliminated. Also eliminated are the COPY command ;S and ;D options, and the DIR command ;U option.

### Command Echoing

TurboDOS now supresses command echoing to the console for command lines that start with a leading command separator \ character. This is especially useful in connection with the autoload feature, and with T-function 18 (Send Command Line and and C-function 47 (Chain to Program).

### 8086 Disk Buffers

The 8086 buffer manager has been extended to permit an external disk buffer pool to be located anywhere in memory and to be as large as desired (no longer limited to 64K). The location and size of the pool is defined by two new patchable symbols: BUFBAS and BUFLEN.

### Z80 Memory Manager

When executing a program in non-banked TPA, if TurboDOS requires dynamic memory in excess of MEMRES (which would overrun the TPA), the transient program is now terminated with an error message to the console. This eliminates a major cause of system "crashes".

### MP/M Queues and Other Functions

TurboDOS now supports MP/M queue functions. This permits multi-user MP/M applications (such as Digital Research's Access Manager) to run under TurboDOS. TurboDOS emulates MP/M queues through the use of RAM FIFOs. All MP/M queue functions are supported:

```
134  Make Queue
135  Open Queue
136  Delete Queue
137  Read Queue
138  Conditional Read Queue
139  Write Queue
140  Conditional Write Queue
```

Additional MP/M functions now supported:

```
141  Delay
142  Dispatch
143  Terminate
153  Get Console Number
155  Get Date and Time
160  Set List
161  Conditional Attach List
```

These MP/M functions are implemented in optional modules QUEMGR and MPMSUP so they may be omitted if not needed.

### Network Protocol

Network protocol has been enhanced to allow multi-block network messages. A flag bit in the message format byte informs the circuit driver that a continuation message follows. Other flag bits indicate the first and last message of each network session. No change is required to most circuit drivers.

### New Modules and Patch Points

New modules: BNKREQ, MPMSUP, NETFWD, QUEMGR. New patch points: BUFBAS, BUFLEN, MAXMBS, MAXRPS, OSMTOP, RCNMSK, RCNMSK. See documentation for details.

### User-Defined Function

The user-defined function (T-function 41) has been enhanced to permit network routing to an arbitrary network address specified in register DE (DX) if B (CH) is set to -2.

### GSX-86 Support

Various changes have been made to 8086 TurboDOS in order to support the Digital Research graphics package GSX-86. The T-function entrypoint has been changed from to INT 223 (from INT 225 which conflicted with GSX-86). C-function 12 now returns the TurboDOS base paragraph in ES-register (an undocumented feature of CP/M-86 on which GSX-86 depends). Allocation of absolute memory regions (by means of C-functions 54 and 56) are now supported. (NOTE: GSX-80 works fine under Z80 TurboDOS).

### 8086 Assembler

The 8086 Assembler (TASM) has been enhanced to include 80186 instructions, stacked (multi-module) assemblies, prompted assignments, and #REPEAT/#ENDREP directives.

### 8086 Linker

The 8086 Linker (TLINK) has been enhanced to accept instruction-relative operands (such as CALL and JMP target addresses) in .PAR files. Such operands are enclosed in brackets [...] to indicate that they are to be IP-relative.

### Errors Corrected

All known errors in TurboDOS 1.3 (including those for which patches were issued) have been permanently corrected.

### New Documentation

All five TurboDOS manuals have been updated extensively to reflect changes and enhancements, and to correct all known documentation errors in the previous edition.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
