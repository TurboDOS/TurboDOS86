[TurboDOS 1.4 8086 Programmer's Guide](README.md)

# Appendix B: TLINK Linker

TLINK is a specialized linker used for 8086 TurboDOS system generation, and may also be used as a general-purpose linker for object modules produced by the TASM assembler. TLINK links a specified collection of object modules together into a single executable file.

### Operation

The linker is invoked with the following command:

```
TLINK inputfn {outputfn} {-options}
```

The "inputfn" argument identifies the two input files used by the linker: a configuration file "inputfn.GEN" and a parameter file "inputfn.PAR". The "outputfn" argument specifies the name of the executable output file to be created (normally type .CMD or .SYS). If "outputfn" is omitted from the command, then "inputfn" is also used as the name of the executable output file, and should include an explicit file type (.CMD or .SYS).

If the .GEN file is found, it must contain the list of object modules (.O files) to be linked together. If the configuration file is not found, then TLINK operates in an interactive mode. You are prompted by an asterisk * to enter a series of directives from the console. The syntax of each directive (or each line of the .GEN file) is:

```
objfile {,objfile}... {;comment}
```

The object files are assumed to have type .O unless a type is given explicitly. A null directive (or the end of the .GEN file) terminates the prompting sequence and causes processing to proceed.

After obtaining the list of modules from the file or console, TLINK links all of the modules together, a two-pass process that displays the name of each module as it is encountered. When the linking phase is complete, TLINK looks for a parameter file "inputfn.PAR" and processes it if present (described below). Finally, the executable file (.CMD or .SYS) is written out to disk.

NOTE: Each module of the TurboDOS operating system is magnetically serialized with a unique serial number. The serial number consists of two components: an "origin number" which identifies the issuing TurboDOS licensee, and a "unit number" which uniquely identifies each copy of TurboDOS issued by that licensee. When used for TurboDOS operating system generation, TLINK verifies that all modules to be linked are serialized consistently, and serializes the executable file accordingly.

> **Update (TurboDOS 1.44):** The modules of release 1.44 have no serial number, and TLINK links them as they are. It still checks modules that have one, such as an old driver: their origin number must be 0x18, the one of TLINK, and all of their unit numbers must be the same. Otherwise it reports a serial number violation.

> **Update (TurboDOS86):** The TurboDOS86 project has a second linker, TLINK86. It makes .CMD and .SYS files from the same .GEN and .PAR files, and also 32-bit programs. Its options are different. See Appendix A of the [_32-Bit Programmer's Guide_](../32-bit-programmers-guide/386GA-tlink86-linker.md).

### Options

Options are always preceded by a "-" prefix, and may appear before, between, or after the file names. Several options may be concatenated after a single "-" prefix.

| Option | Explanation |
|---|---|
| -8 | Force 8080 model (single group) |
| -B | No 128-byte base page |
| -C | List to console, not to printer |
| -D | Force data group G-Max to 64K |
| -H | No .CMD header |
| -L | Listing only, no output file |
| -M | List link map |
| -R | List inter-module references |
| -S | List sorted symbol table |
| -U | List unsorted symbol table |
| -X | Diagnose undefined references |

> **Update (TurboDOS 1.43 release bulletin):** The -8, -B and -H options are now independent. (Before 1.43, -H implied both -8 and -B.) When TLINK is used for 8086 TurboDOS system generation, -B and -H are enabled automatically and the operating system is linked as a small model by default. To force the 8080 model, include -8 explicitly in the TLINK command.

### Parameter File

TLINK includes a symbolic patch facility that may be used during TurboDOS system generation to override various operating system parameters and to effect necessary software corrections. Symbolic patches must be stored in a .PAR file which may be built using any text editor. The syntax of each .PAR file entry is:

```
location = value {,value}... {;comment}
```

where the "value" arguments are to be stored in consecutive memory locations starting with the address specified by "location".

The "location" argument may be the name of a public symbol, an integer constant, or an expression composed of names and integer constants connected by + or - operators.

Integer constants must begin with a digit to distinguish them from names. Constants of the form "0xdddd" are taken to be hexadecimal. Constants of the form "0dddddd" are taken to be octal. Constants that start with a nonzero digit are taken to be decimal. The "location" expression must be followed by an equal-sign = character.

The "value" arguments may be expressions (as defined above) or quoted ASCII strings, and must be separated by commas. A "value" expression is stored as a 16-bit word if its value exceeds 255 or if it is enclosed in parentheses (...) or brackets [...]; otherwise, it is stored as an 8-bit byte. An expression enclosed in brackets is treated as a IP-relative word (for example, the target address of a JMP or CALL instruction). A quoted ASCII string must be enclosed by quotes "...", and is stored as a sequence of 8-bit bytes. Within a quoted string, ASCII control characters may be specified by using backslant escape sequences (as described in the section on TASM).

**Error Messages**

```
Serial number violation
Not enough memory
No object files specified
Can't open object file
Unexpected EOF in object file
Bad token in object file: <type>
Can't create output file
Can't write output file
Load address out-of-bounds
Duplicate transfer address
Duplicate def: <name>
Undefined name: <name>
Too many externals in module
Name table overflow
```

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
