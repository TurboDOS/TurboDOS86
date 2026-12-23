[TurboDOS 1.4 8086 Programmer's Guide](README.md)

# Appendix D: TPC Emulator

The TPC emulator is a transient emulator for IBM Personal Computer DOS version 1.1, and allows many programs written for PC-DOS to be run under TurboDOS. The facility consists of two programs: a file conversion utility READPC.CMD and the emulator itself TPC.CMD.

### File Conversion

The file conversion utility READPC.CMD facilitates copying of program and data files from PC-DOS disks to TurboDOS disks. This conversion must be accomplished before the emulator may be used. The READPC command is syntactically similar to COPY:

```
READPC  srcefile  destfile
```

Wild-cards may be used in the "srcefile" and "destfile" arguments. To ensure that the PC- DOS source disk is not accidentally corrupted by TurboDOS, it is advisable to set the source drive read-only with the SET command before invoking READPC.

### Emulation

The emulator is invoked by the command:

```
TPC  {PCcommand}
```

If the "PCcommand" argument is present, it must consist of the name of a PC-DOS-format program file (type .COM or .EXE) possibly followed by a valid PC-DOS command tail. In this case, TPC executes the specified PC-DOS program under emulation, and returns to the TurboDOS command level when the program terminates.

If no "PCcommand" argument is given, TPC operates in an interactive mode. You are prompted by the character "]" to enter a series of PC-DOS commands consisting of the name of a PC-DOS-format program file (type .COM or .EXE) possibly followed by a valid PC-DOS command tail. In response to each command, TPC executes the specified PC-DOS program under emulation, and prompts for another PC-DOS command when the program terminates. To terminate TPC and return to the TurboDOS command level, you must enter an attention/abort sequence at the TPC prompt.

TPC emulates PC-DOS version 1.1 only; there is no support for hierarchical directories and the other UNIX-like extensions of PC-DOS version 2.0. Nearly all functions of PC-DOS version 1.1 are supported, with the exceptions discussed in the next paragraph.

Interrupts 24, 25 and 26 are not supported and result in program termination with an error message. Extended FCBs are allowed but the attribute byte in the extension is ignored. Function 27 (Return Allocation Table Address) and function 46 (Set/Reset Verify Switch) perform no operation. Function 40 (Random Block Write) does not support the file size truncation option (CX=0).

TPC.CMD contains several patch points. CS:0004 is the prompt character, CS:0005 is the comm channel used in emulating PC-DOS functions 3 and 4, and CS:0006 contains debugging flags. If flag bit 7 is set, TPC displays each emulated PC-DOS function as a decimal number. If bit 6 is also set, TPC then pauses until a RETURN is entered from the keyboard; during this pause, an "R" may be entered to display the CPU registers. If bit 5 is set, TPC executes a TBUG breakpoint just before jumping to the PC-DOS program.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
