[TurboDOS 86 32-Bit Programmer's Guide](README.md)

# Appendix C: FASM Assembler

FASM.386 is the flat assembler, version 1.73.32, by Tomasz Grysztar. It assembles programs for the 80386 and later processors. This appendix describes the use under TurboDOS. The language itself is described in the _flat assembler Programmer's Manual_, which you find at https://flatassembler.net.

NOTE: The source language of FASM is different from that of TASM, and FASM does not make object files in the format of TASM.

### Operation

The assembler is invoked with the following command, on processors 1 through 11:

```
FASM sourcefn {outputfn} {options}
```

The "sourcefn" argument identifies the source file. The type has to be given.

The "outputfn" argument specifies the output file. If you omit it, the output has the name of the source file, and the type depends on the "format" directive in the source: .386 for "format binary as '386'", .O for "format ELF", and .BIN for "format binary".

File names may have a drive and a directory, and so may the names in "include" directives.

### Options

| Option | Explanation |
|---|---|
| -M kb | Memory for the assembler, in kilobytes. The default is 1280. The most it can get is about 1800. |
| -P number | Greatest number of passes. The default is 100. |
| -D name=value | Defines a name for the source |
| -S file | Writes information about the symbols to a file, for debugging |

NOTE: TurboDOS converts the command to upper case. A name that you define with -D is therefore in upper case in the source, too. FASM treats upper and lower case letters in names as different.

### Output Formats

| Directive | Output |
|---|---|
| format binary as '386' | A finished program. The source has to contain the header of the program file. See "A Program in Assembly Language" in Chapter 2. |
| format ELF | An object file for TLINK86. See "C and Assembly Language Together" in Chapter 2. |

In a source with "format ELF", use these directives:

| Directive | Explanation |
|---|---|
| section '.text' executable | Code |
| section '.rodata' | Constants |
| section '.data' writeable | Data |
| section '.bss' writeable | Variables without an initial value (RB, RW, RD) |
| public name | Makes a name available to other modules |
| extrn name | Uses a name of another module |

To make a whole program from object files without LIBC386, put the first code in the section '.text._start' and make its name "_start" public:

```
	format	ELF

section '.text._start' executable

	public	_start

_start:	mov	eax,9
	mov	edx,msg
	int	30h
	xor	eax,eax
	int	30h

section '.data' writeable

msg	db	'Hello from an object file',13,10,'$'
```

### Error Messages

FASM shows the file and line of an error in the source, and what is wrong. These messages have to do with TurboDOS:

| Message | Explanation |
|---|---|
| source file not found | The file does not exist, the name does not have the form of up to 8 characters and a type of up to 3, or the drive has no directories |
| out of memory | Try the option -M 1792 |
| write failed | The output file cannot be made. The disk may be full. |
| disk I/O failed | An error occurred while a file was read |
| cannot close file, it may be incomplete | An error occurred at the end of writing |

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
