[TurboDOS 86 32-Bit Programmer's Guide](README.md)

# Appendix A: TLINK86 Linker

TLINK86 links object files to a 32-bit program. It can also do most of the work of the TLINK linker, which makes 8086 programs and TurboDOS systems (see the _8086 Programmer's Guide_).

There are three versions:

| Version | Runs on | Makes |
|---|---|---|
| TLINK86.386 | Processors 1 through 11 | .386, .CMD, .SYS |
| TLINK86.CMD | Any 8086 TurboDOS with an 80386 or later processor | .CMD, .SYS |
| tlink86 | Linux | .386, .CMD, .SYS |

### Operation

The linker is invoked with one of the following commands:

```
TLINK86 {options} outputfn
TLINK86 {options} -O outputfn objfile {objfile}...
```

The type of "outputfn" decides what is made: .386 for a 32-bit program, .CMD for an 8086 program, and anything else for a system file without a header, such as .SYS. If you omit the type, the output has the form of a .CMD file. Always type it.

**CAUTION:** TLINK86.CMD does not make .386 files, and does not say so. On the master, or if you type "TLINK86.CMD", use it for .CMD and .SYS files only.

In the first form, TLINK86 reads the names of the object files from a file with the name of "outputfn" and the type .GEN. The names in it are separated by commas, blanks or new lines. The rest of a line after a semicolon is a comment. In the second form, the names are in the command, separated by blanks.

Under TurboDOS, TLINK86 looks at no more than 14 words after its name, and ignores the rest without a message. Use a .GEN file for a longer list.

### Options

| Option | Explanation |
|---|---|
| -O file | Name of the output file |
| -M kb | Memory needed, in kilobytes, for the header of a .386 file. If it is omitted, TLINK86 uses the size of the program plus 64K. It has no effect on how much the program gets. |
| -I dir | Directory with the object files (Linux only) |
| -W | List undefined names (.CMD and .SYS only) |
| -V | Show each module (.CMD and .SYS only) |

Each option is a word of its own, and may be in upper or lower case. TLINK86.CMD knows only -O, -V and -W. The options of TLINK are different and cannot be used. In particular, -M does not list a link map.

NOTE: Under TurboDOS, TLINK86 uses the current directory. It ignores directories in file names, but a drive is allowed, such as A:LIBC386.A.

### Object Files for 32-Bit Programs

For a .386 file, TLINK86 accepts two kinds of file:

- Object files in the format ELF for the 80386, as made by "gcc -m32", FASM, NASM ("-f elf32") and Zig. If you omit the type, .O is assumed.
- Libraries in the Unix format "ar", such as LIBC386.A. Only the modules that the program needs are taken from a library. The type has to be given.

Object files of TASM can be linked to .CMD and .SYS files only.

The program starts with the section ".text._start", at address 0x100. After it come the other code, the constants, the data, and the variables without an initial value. The program begins at the name "_start". If there is no such name, it begins at address 0x100.

### Names

TLINK86 defines two names, unless a module does: "__bss_start" is the address of the first variable without an initial value, and "_end" is the first address after the program.

If a name is defined more than once:

- Two normal definitions are an error.
- A normal definition replaces a common variable (in C, a variable that several files declare without a value), and both replace a weak definition.
- Common variables of the same name are one variable, with the largest of the sizes.

An undefined name is an error, unless it is weak. Then its value is 0.

### 8086 Programs and Systems

For .CMD and .SYS files, TLINK86 accepts the object files of TASM and packages made with PACKAGE, and 16-bit object files in the format ELF. It reads a .PAR file with symbolic patches as TLINK does. These functions of TLINK are missing: directives from the console, listings, and the check of the serial numbers.

### Limits

| Item | Limit |
|---|---|
| Files in one command or .GEN file | 128 |
| Modules in a .386 file, with those from libraries | 256 |
| Global names in a .386 file | 8192 |

### Error Messages

```
cannot open <file>
.386 requires ELF32 i386 .o: <file>
malformed ELF32 object <file>: <reason>
unsupported ELF32 reloc type <number>
corrupt archive header: <file>
truncated archive: <file>
multiple definition of <name>
undefined symbol: <name>
.386 image too large
too many 386 objects
write failed: <file>
TLINK86: requires an 80386 or higher processor.
```

An "unsupported ELF32 reloc type" usually means that a module was compiled for a different kind of program. Compile it with the options shown in Chapter 2, in particular "-fno-pic".

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
