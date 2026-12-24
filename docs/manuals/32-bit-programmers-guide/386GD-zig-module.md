[TurboDOS 86 32-Bit Programmer's Guide](README.md)

# Appendix D: TDOS386 Module for Zig

The file tdos386.zig in tools/zig386 is a module for programs in Zig. It has the start-up code, the numbers and structures of the functions, and simple ways to use the console, files and directories. It works with version 0.13 and 0.14 of the Zig compiler. Chapter 2 shows how to compile and link a program.

### Starting and Ending

A program needs this block, which adds the start-up code and calls "main":

```zig
const tdos = @import("tdos386.zig");

comptime {
    tdos.exportStart(main);
}
```

"main" has no arguments, and returns "void", "noreturn" or "!void". If it returns an error, the name of the error is displayed. "tdos.exit()" ends the program from any place.

### Functions

| Name | Explanation |
|---|---|
| bdos(func, info) | Calls TurboDOS. Returns EAX. |
| putChar, writeStr, consoleWriter | Write to the console. A new line is written as CR and LF. |
| cmdTail, ArgIterator | The command tail, and its arguments one by one |
| heapSlice | The free memory of the program, about 1.9 megabytes |
| getNodeInfo, getAllocInfo | Functions 230 and 231 |
| getTime, setTime | Date and time |
| delay, yield | Wait for a number of ticks, or let other processes run |
| getCurrentDrive | The current drive (0 = A) |
| chdir, getcwd, mkdir, rmdir | Directories |
| File | Files (see below) |
| lookupUserModule, userFunc, userFuncRouted | User-defined functions on this and other processors (function 241) |

The constants for the functions have the names of tdos386.h, such as TDOS_CHDIR. The module does not cover functions 242 through 247. You can call them with "bdos".

### Memory

Give the free memory to an allocator of the Zig library:

```zig
var fba = std.heap.FixedBufferAllocator.init(tdos.heapSlice());
const alloc = fba.allocator();
```

### Files

"File" reads and writes files with any number of bytes, and keeps the exact length on FAT drives and tdfsd drives:

```zig
var out = try tdos.File.create("DATA.TXT");
try out.writeAll("some text\r\n");
try out.close();

var in = try tdos.File.open("DATA.TXT");
var buf: [128]u8 = undefined;
const n = try in.read(&buf);
try in.close();
```

The functions are create, open, openReadOnly, read, write, writeAll, seek, tell, size, lockRange, close and delete. A name may have a drive, but no directory. Use "chdir" first to reach a file in another directory. Always check the result of "close" after you have written a file.

### What to Avoid

- Dividing or shifting 64-bit numbers, and printing floating point numbers. The functions that Zig needs for these are not in the module, and TLINK86 reports undefined symbols.
- Large variables inside a function. The stack is small. Take memory from an allocator instead.
- Linking this start-up code and that of LIBC386 in one program. If you use LIBC386 with parts in Zig, leave out "exportStart".

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
