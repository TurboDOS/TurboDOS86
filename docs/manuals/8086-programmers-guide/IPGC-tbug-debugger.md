[TurboDOS 1.4 8086 Programmer's Guide](README.md)

# Appendix C: TBUG Debugger

TBUG is an interactive debuging facility that provides various facilities under 8086 TurboDOS useful to programmers who have the need to debug or patch programs.

### Operation

The debugger is invoked with one of the following commands:

```
TBUG
TBUG filename
TBUG "filename commandtail"
```

The first form simply invokes the debugger. The second form also causes the specified program file to be loaded into memory (see the L-directive below); the named file must have a .CMD header. The third form loads the specified program and parses the given command tail (see the Z-directive below); in this form the enclosing quotes are required.

TBUG operates in an interactive mode. You are prompted by an asterisk * to enter a series of directives from the console. The Q-directive (Quit) terminates TBUG.

Following is a summary of TBUG directives:

```
A - display memory in ASCII
C - calculate hexadecimal sum/difference
D - display memory in hexadecimal
E - examine/alter memory contents
F - fill memory block with constant value
G - start execution, set breakpoints
H - display "help" menu of directives
I - input from specified input port
L - load program from .CMD  file
M - move a memory block
```

**Operation**

```
O - output to specified output port
P - put ASCII text into memory
Q - quit TBUG and return to TurboDOS
S - save program to .CMD file
T - trace in single-instruction mode
U - un-assemble code into TASM mnemonics
V - verify if two memory blocks are equal
W - breakpoint on specified OS calls
X - examine/modify machine registers
Z - parse command line into base page
```

### Directive Syntax

Each TBUG directive starts with a letter which specifies the action to be taken, and ends with a carriage return. The directive letter may be followed by one or more arguments (addresses, address ranges, values, file names, etc.) separated by commas or spaces.

### Memory Addresses

Most TBUG directives require one or more memory addresses as arguments. Addresses may be entered in three alternative formats:

```
BBBB:OOOO   base paragraph + offset
RR:OOOO     segment register + offset
OOOO        offset only
```

The first format consists of a hexadecimal segment base paragraph address BBBB plus a hexadecimal offset byte address OOOO. In the second format, the segment base is specified by naming one of the 8086-family segment registers CS, DS, ES or SS. In the third format, the segment base is not specified; TBUG assumes the base is CS for the G, T and U directives, and DS for other directives.

### Address Ranges

Some TBUG directives accept a memory address range as an argument. Address ranges may be entered in two alternative formats:

```
startaddr,endaddr
startaddr,Llength
```

The first format specifies the range as a starting address and ending address, separated by a comma (or a space). The starting address may contain a segment base prefix (paragraph address or segment register name), but the ending address must not (it is assumed to have the same segment base as the starting address).

The second format specifies the range as a starting address and a length (in hexadecimal bytes). The length must be prefixed with the letter "L" to indicate that it is a length rather than an ending address.

### Directives

### A-Directive

The A-directive displays the contents of a block of memory in ASCII. The directive formats are:

```
A
A  address
A  range
```

The first format displays 128 bytes of memory starting from the last address previously displayed. The second format displays 128 bytes of memory starting from the given address. The third format displays the given address range.

### C-Directive

The C-directive displays the sum and difference of two hexadecimal arguments. The directive format is:

```
C  value1  value2
```

in response to which TBUG displays the hexadecimal sum and difference of the two arguments.

### D-Directive

The D-directive displays the contents of a block of memory in hexadecimal. The directive formats are:

```
D
D  address
D  range
```

The first format displays 128 bytes of memory starting from the last address previously displayed. The second format displays 128 bytes of memory starting from the given address. The third format displays the given address range.

### E-Directive

The E-directive is used to examine and modify the contents of memory. The directive format is:

```
E  address
```

TBUG displays the hexadecimal byte at the given address followed by an equals sign = and awaits keyboard input.

If a hexadecimal value is entered, it is stored at that memory location. If an equals sign = is entered, the memory location is left unchanged. In either case, TBUG continues to display successive memory addresses and values until a null response (RETURN only) is entered.

### F-Directive

The F-directive fills a block of memory with zeroes, or with a specified hexadecimal byte value. The directive formats are:

```
F  range
F  range  value
```

The first form fills every location in the given address range with zero. The second form fills every location in the range with the given byte value.

### G-Directive

The G-directive starts executing the loaded program, and optionally sets one or more breakpoint addresses. The directive formats are:

```
G
G  =address
G  breakpoint...
G  =address  breakpoint...
```

The first format transfers to the starting address corresponding to the current values of the CS and IP registers. The second format transfers to the given starting address, setting the CS and IP registers accordingly.

The last two formats are similar to the first two, except that up to ten breakpoint addresses are specified. If the program encounters any of the breakpoints, execution is interrupted just prior to the instruction at the breakpoint address, the address is displayed, all outstanding breakpoints are cancelled, and TBUG prompts for another directive.

### H-Directive

The H-directive displays a help menu that lists all TBUG directives, each with its argument format and a brief description.

### I-Directive

The I-directive inputs a byte from an input port. The directive format is:

```
I  port
```

where "port" is a hexadecimal input port address. A byte is input from the specified port and displayed in hexadecimal.

### L-Directive

The L-directive loads a program into memory from disk. The directive format is:

```
L  filename  {commandtail}
```

If "filename" does not specify an explicit type, the default type .CMD is assumed. In any case, the file must start with a .CMD header. TBUG discards any previously loaded program, loads the specified .CMD file into memory, and initializes the base page, segment registers and IP register. If a command tail is present, it is parsed and processed as described under "Z-Directive" below.

### M-Directive

The M-directive moves a block of memory to another location. The directive format is:

```
M  range  address
```

The block of memory specified by "range" is moved to the starting address specified by "address".

### O-Directive

The O-directive outputs a specified byte value to a specified output port. The directive format is:

```
O  port  value
```

where "port" is a hexadecimal output port address and "value" is a hexadecimal byte value. The given value is output to the given port.

### P-Directive

The P-directive permits ASCII text to be entered from the console into memory. The directive format is:

```
P  address
```

In response to this directive, TBUG accepts console input and stores each ASCII character into a successive memory location, starting at the given address. Entering an EOT character (CTRL-D) terminates the directive.

### Q-Directive

The Q-directive is used to quit TBUG and return to TurboDOS.

### S-Directive

The S-directive saves the currently loaded program onto disk. The directive format is:

```
S  filename
```

If "filename" does not specify an explicit type, the default type .CMD is assumed. The currently loaded program is saved on disk in .CMD format under the specified file name.

Note that whenever TBUG loads a program into memory, it retains information about the segment structure of the loaded program. The S-directive uses this information to determine the program segment structure to be written to disk.

### T-Directive

The T-directive traces program execution in single-instruction mode. The directive formats are:

```
T
T  =address
T  length
T  =address  length
```

The first format traces the instruction corresponding to the current values of the CS and IP registers. The second format traces the instruction at the given starting address, setting the CS and IP registers accordingly. The last two formats are similar to the first two, except that "length" specifies the hexadecimal number of instructions to be traced.

### U-Directive

The U-directive displays the contents of memory "un-assembled" into TASM mnemonics. The directive formats are:

```
U
U  =address
U  length
U  =address  length
```

The first format displays the next 16 machine instructions, starting from the last address previously displayed. The second format displays the next 16 machine instructions, starting from the specified address. The last two formats are similar to the first two, except that "length" specifies the hexadecimal number of instructions to be displayed.

### V-Directive

The V-directive verifies whether or not two blocks of memory are identical. The directive format is:

```
V  range  address
```

The block of memory specified by "range" is compared to the block of equal length starting at "address". Any discrepancies are diagnosed.

### W-Directive

The W-directive executes the loaded program in monitored mode, breaking on specified C- and T-function calls. The format is:

```
W  fcn...
```

where up to ten "fcn" arguments may be specified to trap specific TurboDOS function calls. Each "fcn" argument may take one of the following forms:

```
nn      (trap C-function nn hex)
Tnn     (trap T-function nn hex)
*       (trap all C-functions)
T*      (trap all T-functions)
```

Program execution starts at the location specified by the current CS and IP register values, and continues until one of the trapped functions is invoked by the program. Program termination is always trapped.

### X-Directive

The X-directive is used to display and alter the contents of machine registers. The directive formats are:

```
X
X  regname
```

The fist format displays the contents of all machine registers. The second format displays the contents of the specified register, and permits it to be altered by entering a hexadecimal value. Only word-length register names are accepted: AX, BX, CX, DX, SI, DI, BP, SP, IP, CS, DS, ES and SS.

### Z-Directive

The Z-directive sets up the default FCB and default record buffer in the base page of the currently loaded program according to the given command-tail parameters. The command format is:

```
Z  command-tail
```

The command tail length and text are moved to the base page record buffer, and up to two filenames are parsed from the command tail and placed into the base page FCB.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
