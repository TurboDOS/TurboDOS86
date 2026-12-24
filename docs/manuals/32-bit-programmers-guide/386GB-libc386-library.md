[TurboDOS 86 32-Bit Programmer's Guide](README.md)

# Appendix B: LIBC386 Library

LIBC386 is a library for programs in C. It has the most common functions of the C99 standard, and functions for files and directories with the names that Unix uses.

### Files

| File | Contents |
|---|---|
| CRT0_386.O | Start-up module. It must be the first file for the linker. |
| LIBC386.A | The library. It must come after your own files. |
| *.H | 14 header files. The compiler needs them on Linux, in tools/libc386/include. |

"make -C tools/libc386" makes the first two on Linux. Chapter 2 shows how to compile and link a program.

### Starting and Ending

The start-up module clears the variables, divides the command tail into arguments and calls "main". The arguments are separated by blanks. An argument with blanks must be in quotation marks. There may be up to 31. They are in upper case, and argv[0] is always "PROG", because the program cannot find out its own name.

When "main" returns, or calls "exit", all files are written and closed. The functions "_exit" and "abort" do not do that.

### Functions

| Header | Functions |
|---|---|
| stdio.h | fopen fdopen fclose fread fwrite fseek ftell rewind feof ferror clearerr fflush fileno<br>fgetc getc getchar ungetc fgets fputc putc putchar fputs puts<br>printf fprintf sprintf snprintf vprintf vfprintf vsprintf vsnprintf<br>remove rename perror |
| stdlib.h | malloc calloc realloc free<br>atoi atol atoll strtol strtoul strtoll strtoull<br>abs labs llabs qsort bsearch<br>exit _exit abort getenv |
| string.h | memcpy memmove memset memcmp memchr<br>strlen strnlen strcpy strncpy strcat strncat strcmp strncmp strcasecmp strncasecmp<br>strchr strrchr strstr strdup strerror |
| ctype.h | isalpha isdigit isalnum isxdigit isspace isupper islower isprint isgraph ispunct iscntrl isblank isascii toupper tolower |
| unistd.h | read write close lseek unlink chdir getcwd rmdir _exit |
| fcntl.h | open |
| setjmp.h | setjmp longjmp |
| tdos386.h | tdos_bdos, and the numbers and structures of Chapter 4 |

The other headers are errno.h, limits.h, stdarg.h, stdbool.h, stddef.h and stdint.h.

**What Is Missing**

- "printf" does not support floating point (%f, %e, %g). Calculations with "float" and "double" work.
- There is no "scanf", "atexit", "time" or "rand", and there are no functions for mathematics such as "sin".
- "getenv" always returns NULL.
- There is no "mkdir". Use function 234:

```c
tdos_bdos(TDOS_MKDIR, (uint32_t)"SOURCE");
```

### File Names

A file name may have a drive and a directory, with "/" or "\\" between the parts:

```
REPORT.TXT
B:DATA.BIN
A:/SOURCE/MAIN.C
```

Directories work on FAT drives and tdfsd drives only. The library changes the current directory for a moment while it opens such a file, and then changes it back.

**CAUTION:** A name with more than 8 characters, or a type with more than 3, is cut off without a message. "REPORT2026A.TXT" and "REPORT2026B.TXT" are the same file, REPORT20.TXT.

"rename" works only within one directory of one drive.

### File Length

On FAT drives and tdfsd drives, a file has the exact length that the program wrote. On other drives, the length is a multiple of 128 bytes, so a program that reads a file finds extra bytes at the end.

Files are always binary. A new line that you write to a file is a line feed (LF) only. On the console, it is written as CR and LF.

Check the result of "fclose" or "close" after you have written a file. An error on the disk may show up only there.

### Limits

| Item | Limit |
|---|---|
| Open files | 13, besides the console |
| Memory for "malloc" | From the end of the program to 0x1E8000, about 1.9 megabytes |
| Stack | 96K |

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
