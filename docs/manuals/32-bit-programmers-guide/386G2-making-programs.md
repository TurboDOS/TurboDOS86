[TurboDOS 86 32-Bit Programmer's Guide](README.md)

# Chapter 2: Making Programs

This section shows how to make a small program with each of the tools. The appendices describe the tools in detail.

### Choosing a Tool

| Tool | Use it for | Runs on |
|---|---|---|
| FASM | Assembly language | TurboDOS, Linux |
| TLINK86 | Linking object files to a program | TurboDOS, Linux |
| LIBC386 | Programs in C | compile on Linux, link on TurboDOS or Linux |
| TDOS386 module | Programs in Zig | compile on Linux, link on TurboDOS or Linux |

There is no C or Zig compiler that runs under TurboDOS. You compile on a Linux computer. Then you either link there and copy the finished program to a TurboDOS drive, or copy the object files and link them under TurboDOS.

The commands for Linux in this section are meant for the main directory of the TurboDOS86 repository. They need "gcc" with 32-bit support. First build the linker and the library, once:

```
make -C tools/tlink86
make -C tools/libc386
```

### A Program in C

The file greet.c:

```c
#include <stdio.h>

int main(int argc, char **argv)
{
    int i;

    printf("Hello from 32-bit TurboDOS\n");
    for (i = 1; i < argc; i++)
        printf("argument %d is %s\n", i, argv[i]);
    return 0;
}
```

Compile it on Linux, and link it with the start-up module first and the library last:

```
gcc -Os -m32 -march=i386 -std=c99 -ffreestanding -nostdinc -nostdlib \
    -fno-pic -fno-pie -fno-builtin -fno-stack-protector \
    -fno-asynchronous-unwind-tables -fno-unwind-tables \
    -Itools/libc386/include -c greet.c -o greet.o

tools/tlink86/tlink86 -o GREET.386 \
    tools/libc386/crt0_386.o greet.o tools/libc386/libc386.a
```

Copy GREET.386 to a TurboDOS drive and run it on processor 1:

```
0A}GREET one two
Hello from 32-bit TurboDOS
argument 1 is ONE
argument 2 is TWO
```

The arguments arrive in upper case, because TurboDOS converts the command line.

To link under TurboDOS instead, copy greet.o, crt0_386.o and libc386.a to the current drive and directory:

```
0A}TLINK86 -O GREET.386 CRT0_386.O GREET.O LIBC386.A
tlink86: GREET.386 (24160 bytes, img=0x5E40, bss=480, min_kb=89)
```

### A Program in Assembly Language

FASM can make a finished program without a linker. The source then has to contain the header of the program file. The file GREETA.ASM:

```
	format	binary as '386'
	use32

	db	'M386',1,32		;magic, version, header size
	dw	0			;flags
	dd	100h			;load offset
	dd	img_end-100h		;image size
	dd	start			;entry offset
	dd	64			;minimum TPA in KB
	dd	0,0			;reserved

	org	100h
start:	mov	eax,9			;function 9, Print String
	mov	edx,msg
	int	30h
	xor	eax,eax			;function 0, Terminate
	int	30h

msg	db	'Hello from FASM',13,10,'$'
img_end:
```

Assemble it and run it under TurboDOS:

```
0A}FASM GREETA.ASM
flat assembler  version 1.73.32 (TurboDOS 386)
  (1280 kilobytes memory)
2 passes, 66 bytes.
0A}GREETA
Hello from FASM
```

### C and Assembly Language Together

FASM can also make an object file for TLINK86. The file DOT32.ASM has a function for a program in C:

```
	format	ELF

section '.text' executable

	public	dotprod

;int dotprod(const int *a, const int *b, int n)
dotprod:
	push	esi
	push	edi
	mov	esi,[esp+12]		;a
	mov	edi,[esp+16]		;b
	mov	ecx,[esp+20]		;n
	xor	eax,eax
	jecxz	done
next:	mov	edx,[esi]
	imul	edx,[edi]
	add	eax,edx
	add	esi,4
	add	edi,4
	loop	next
done:	pop	edi
	pop	esi
	ret
```

The file dotmain.c calls it:

```c
#include <stdio.h>

int dotprod(const int *a, const int *b, int n);

int main(void)
{
    static const int a[4] = { 1, 2, 3, 4 };
    static const int b[4] = { 10, 20, 30, 40 };

    printf("dot product = %d\n", dotprod(a, b, 4));
    return 0;
}
```

Compile dotmain.c on Linux as shown above, copy the object file, and do the rest under TurboDOS:

```
0A}FASM DOT32.ASM
0A}TLINK86 -O DOTDEMO.386 CRT0_386.O DOTMAIN.O DOT32.O LIBC386.A
0A}DOTDEMO
dot product = 300
```

A function that is called from C finds its arguments on the stack, the first one at [ESP+4]. It returns its result in EAX, and must keep the values of EBX, ESI, EDI and EBP. Names have no underscore in front.

### A Program in Zig

The Zig compiler must be version 0.13 or 0.14. Put a copy of tools/zig386/tdos386.zig next to your program. The file greetz.zig:

```zig
const tdos = @import("tdos386.zig");

comptime {
    tdos.exportStart(main);
}

fn main() void {
    const out = tdos.consoleWriter();
    var args = tdos.ArgIterator.init();

    out.print("Hello from Zig\n", .{}) catch {};
    while (args.next()) |arg|
        out.print("argument {s}\n", .{arg}) catch {};
}
```

Compile and link it on Linux:

```
zig build-obj -target x86-freestanding -mcpu=i386 -OReleaseSmall \
    -fno-PIC -fno-PIE -fno-stack-check -fstrip \
    greetz.zig -femit-bin=greetz.o

tools/tlink86/tlink86 -o GREETZ.386 greetz.o
```

Run it under TurboDOS:

```
0A}GREETZ one two
Hello from Zig
argument ONE
argument TWO
```

The Zig compiler can compile programs in C, too. Use "zig cc -target x86-freestanding -mcpu=i386" in place of "gcc -m32 -march=i386", with the same other options.

### C without a Library

A small program in C can do without LIBC386. It needs only the file tools/tlink86/tdos386.h, which has the numbers and structures of the functions, and "tdos_bdos" to call them. The file nodeinfo.c:

```c
#include "tdos386.h"

static void print(const char *s)
{
    while (*s)
        tdos_bdos(2, (unsigned char)*s++);
}

__attribute__((section(".text._start")))
void _start(void)
{
    static tdos_nodeinfo_t info;

    tdos_bdos(TDOS_NODE_INFO, (uint32_t)&info);
    if (info.priv & 0x80)
        print("privileged\r\n");
    else
        print("not privileged\r\n");
    tdos_bdos(0, 0);
}
```

The program starts at "_start", which must be in the section ".text._start", and ends with function 0. Compile it with "-Itools/tlink86" in place of "-Itools/libc386/include" and without "-nostdinc", and link the object file alone:

```
tools/tlink86/tlink86 -o NODEINFO.386 nodeinfo.o
```

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
