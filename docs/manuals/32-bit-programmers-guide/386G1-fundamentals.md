[TurboDOS 86 32-Bit Programmer's Guide](README.md)

# Chapter 1: Fundamentals

This section describes how 32-bit programs run under TurboDOS, and how they use its services.

### What You Need

32-bit programs run on the TurboDOS86 system for PCs with several processors ("pcsmp"). On such a PC, the first processor runs the TurboDOS master. Each of the others, up to 11, runs a TurboDOS slave with a console of its own, which you reach with the keys Alt-F1 through Alt-F11. This guide calls them processor 1 through 11. The TurboDOS86 documents also call them application processors, or APs.

32-bit programs run on processors 1 through 11 only. They do not run on the master, on other 8086 slaves, or on Z80 computers.

Each processor has a private area of 2 megabytes for its 32-bit program, so several processors can run 32-bit programs at the same time. A 32-bit program cannot reach the memory of TurboDOS or of other programs, and cannot use I/O ports. If it tries to, TurboDOS ends the program, and nothing else is affected.

### Starting a Program

The program file has the type .386. You start it like any other command:

```
0A}GREET one two
```

If you don't type a file type, TurboDOS looks for these types, in this order:

| Where | Types |
|---|---|
| Processors 1 through 11 | .386, .CMD, .EXE |
| Master | .CMD, .EXE |

It looks for all of them on the current drive first, and then on the search drive, if the system has one. As a result, a drive may hold two versions of a program with the same name. For example, with TLINK86.386 and TLINK86.CMD on the drive, the command TLINK86 runs the first on processors 1 through 11 and the second on the master. To choose one yourself, type the file type.

**The CPM386 Command**

The CPM386 command also starts a 32-bit program:

```
CPM386 program {arguments}
```

You need it only on a system whose slaves were generated without the module LOD386. Programs run the same way with it. CPM386 looks for the program on the current drive and then on drive A.

**Error Messages**

TurboDOS shows the first of these when you type the type .386 on a processor that cannot run it. The others begin with LOD386 or CPM386, depending on how the program was started.

```
386 execution not supported
CPM386 requires a PC SMP AP (switch to Alt-F1..Alt-F11).
LOD386: invalid .386 header (expected M386 v1).
LOD386: program exceeds 2 MB TPA.
LOD386: read error.
CPM386: file not found.
```

### Memory

A program sees 2 megabytes of memory, from address 0 through 0x1FFFFF. Code and data are in the same memory, and all segment registers are set up for it. A program never has to change them.

| Address | Contents |
|---|---|
| 0x000000-0x0000FF | Base page |
| 0x000100 | Program: code, then constants, then data |
| after the data | Variables without an initial value |
| after the variables | Free memory |
| 0x1F0000-0x1FFFEF | Stack |

The stack pointer starts at 0x1FFFF0 and the stack grows downward. Nothing stops it at 0x1F0000: a program that needs a stack of more than 64K has to leave the space free. LIBC386, FASM and the Zig module leave 96K.

TurboDOS sets the first megabyte to zero before it loads a program. The second megabyte may hold what an earlier program left there. A program should therefore clear its own variables when it starts. LIBC386 and the Zig module do that for you.

NOTE: Address 0 is in the base page, so a program that uses a null pointer by mistake is not stopped. It reads or changes the base page.

### Base Page

The base page has the same command fields as that of an 8086 program:

| Address | Contents |
|---|---|
| 0x00-0x5B | Zero |
| 0x5C-0x6B | First argument, parsed as a file name |
| 0x6C-0x7B | Second argument, parsed as a file name |
| 0x7C-0x7F | Zero |
| 0x80 | Length of the command tail, 0 through 125 |
| 0x81-0xFF | Command tail, in upper case, followed by zeros |

The addresses from 0x80 through 0xFF are also the DMA buffer until the program sets another one with function 26. Use or copy the command tail before you call a function that writes to the DMA buffer.

### Program Interface

A program calls TurboDOS with the instruction INT 30H:

| Register | Contents |
|---|---|
| EAX | function number |
| EDX | argument: a value, or the address of a structure |

The result is returned in EAX. All other registers keep their values. Chapters 3 and 4 describe the functions.

NOTE: The result of a function from 0 through 241 has 16 bits. For functions that return a value in register AL, such as the file functions, test only the lowest 8 bits.

A number that is not in this guide returns 0xFFFF. An address that is outside of the program's memory returns 0xFFFF from most functions, and 0xFF from functions 232 through 240. Don't rely on this check: some functions, such as 105 and 230, return 0 all the same.

**Termination**

A program ends with function 0. It must not end with a return instruction.

A program may set a return code with function 108. TurboDOS keeps the code only while the program runs. The program can read it back, but neither the next command nor a batch file can see it.

To start another command after it ends, a program calls function 150 with the command line.

### Floating Point

Programs can use the instructions of the numeric coprocessor (x87). Each program starts with an empty register stack and with all exceptions masked, and keeps its registers when it calls TurboDOS.

### Program Errors

If a program makes an error that the processor detects, TurboDOS ends the program and shows a message:

```
CP/M-386 exception 0Eh at EIP=00000111 Err=00000004 CR2=00600000
```

| Field | Explanation |
|---|---|
| exception | Kind of error, as a hexadecimal number (see below) |
| EIP | Address of the instruction |
| Err | Error code of the processor |
| CR2 | For exception 0E only: the address that the program tried to use, plus 0x400000 |

In the example, the program read from address 0x200000, just after the end of its memory. The common exceptions are:

| Number | Meaning |
|---|---|
| 00 | Division by zero |
| 06 | Invalid instruction |
| 0D | Instruction that is not allowed, such as an I/O instruction, or an address outside of the 2 megabytes |
| 0E | Address outside of the 2 megabytes, on some emulators |
| 10 | Floating point error that the program has unmasked |

### Program Files

You need this only if you write a program without a linker, or examine a file. A .386 file has a header of 32 bytes, followed by the contents of the memory from the load address on. All numbers have their lowest byte first.

| Offset | Length | Contents |
|---|---|---|
| 0 | 4 | The letters "M386" |
| 4 | 1 | Version: 1 |
| 5 | 1 | Length of the header: 32 |
| 6 | 2 | Zero |
| 8 | 4 | Load address, normally 0x100 |
| 12 | 4 | Length of the program in the file |
| 16 | 4 | Address of the first instruction, normally 0x100 |
| 20 | 4 | Memory needed, in kilobytes, not over 2048 |
| 24 | 8 | Zero |

The program must end below address 0x1F0000. TurboDOS checks the memory needed against 2048 and does not use it otherwise. Every program gets the full 2 megabytes.

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
