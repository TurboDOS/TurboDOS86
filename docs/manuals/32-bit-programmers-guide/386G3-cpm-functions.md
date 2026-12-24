[TurboDOS 86 32-Bit Programmer's Guide](README.md)

# Chapter 3: CP/M Functions

This section describes the functions that have the numbers of CP/M and Concurrent DOS 386. Most of them are the C-functions of the same number, which the _8086 Programmer's Guide_ describes in detail. An address is always a 32-bit address in register EDX.

### Function Summary

| Number | Function | EDX | Result in EAX |
|---|---|---|---|
| 0 | Terminate | - | does not return |
| 1 | Console Input | - | character |
| 2 | Console Output | character | - |
| 3 | Raw Console Input | - | character |
| 4 | Raw Console Output | character | - |
| 5 | List Output | character | - |
| 6 | Direct Console I/O | 0xFF (input), 0xFE (status) or character | character or status |
| 9 | Print String | &string, ends with "$" | 0 |
| 10 | Read Console Buffer | &buffer | 0 |
| 11 | Get Console Status | - | not zero if a character is ready |
| 12 | Return Version | - | 0x2022 |
| 13 | Reset Disk System | - | - |
| 14 | Select Disk | drive (0 = A) | - |
| 15 | Open File | &FCB | 0xFF if not successful |
| 16 | Close File | &FCB | 0xFF if not successful |
| 17 | Search for First | &FCB | 0-3, or 0xFF if not found |
| 18 | Search for Next | - | 0-3, or 0xFF if not found |
| 19 | Delete File | &FCB | 0xFF if not successful |
| 20 | Read Sequential | &FCB | 0 if successful |
| 21 | Write Sequential | &FCB | 0 if successful |
| 22 | Make File | &FCB | 0xFF if not successful |
| 23 | Rename File | &FCB, new name at offset 16 | 0xFF if not successful |
| 24 | Return Login Vector | - | bit vector |
| 25 | Return Current Disk | - | drive (0 = A) |
| 26 | Set DMA Address | &buffer of 128 bytes | 0 |
| 28 | Write Protect Disk | - | - |
| 29 | Get Read-Only Vector | - | bit vector |
| 30 | Set File Attributes | &FCB | 0xFF if not successful |
| 31 | Get Disk Parameters | &buffer of 16 bytes | 0 |
| 32 | Get/Set User Number | 0xFF (get) or user number | user number |
| 33 | Read Random | &FCB | 0 if successful |
| 34 | Write Random | &FCB | 0 if successful |
| 35 | Compute File Size | &FCB | 0xFF if not found |
| 36 | Set Random Record | &FCB | - |
| 37 | Reset Drive | bit vector | - |
| 40 | Write Random Zero Fill | &FCB | 0 if successful |
| 42 | Lock Record | &FCB | 0 if successful |
| 43 | Unlock Record | &FCB | 0 if successful |
| 46 | Get Disk Free Space | drive (0 = A) | 0 |
| 104 | Set Date and Time | &packet of 5 bytes | 0 |
| 105 | Get Date and Time | &packet of 5 bytes | 0 |
| 108 | Get/Set Return Code | 0xFFFF (get) or code | code, or 0 |
| 141 | Delay | ticks | 0 |
| 142 | Dispatch | - | 0 |
| 150 | Send Command Line | &string, or 0 | 0 if successful |
| 163 | Return System Version | - | 0x2001 |
| 221 | Clear Screen | - | 0 |
| 228 | Return Memory Layout | &buffer of 36 bytes | 0 |

The "&" means the address of the item. All other numbers up to 229 return 0xFFFF. In particular, there are no functions for memory allocation, because a program has all of its memory from the start, and no functions for queues or for loading a program.

### Differences from the C-Functions

**Print String (9):** The string always ends with a "$". There is no function to change this.

**Read Console Buffer (10):** The first byte of the buffer is the greatest length, not over 125. TurboDOS changes a greater number to 125.

**Search for First, Search for Next (17, 18):** If a file is found, 128 bytes with the directory entry are copied to the DMA buffer.

**Set DMA Address (26):** The address has 32 bits. The buffer is 128 bytes long and may be anywhere in the memory of the program. It starts at 0x80.

**Get Disk Parameters (31):** The disk parameter block is copied to your buffer. The C-function returns its address, which a 32-bit program could not use.

**Get Disk Free Space (46):** The number of free records of 128 bytes is returned in the first 3 bytes of the DMA buffer. See also function 231.

**Set Date and Time, Get Date and Time (104, 105):** The packet has 5 bytes, and the time is in binary, not in BCD:

| Offset | Description |
|---|---|
| 0-1 | Days since 31 December 1977 (1 is 1 January 1978) |
| 2 | Hours, 0 through 23 |
| 3 | Minutes |
| 4 | Seconds |

**Get/Set Return Code (108):** The code is 0 when a program starts. It has no meaning outside of the program (see "Termination" in Chapter 1). The code 0xFFFF cannot be set.

**Delay (141):** There are 50 ticks in a second. A delay of 0 lets other processes run and returns at once. Use this function to wait, not a loop: while a program computes without calling TurboDOS, nothing else on its processor can run.

**Send Command Line (150):** The string ends with a zero byte and has at most 126 characters. TurboDOS executes it when the program ends. An address of 0 cancels a command line that was sent before. This is T-function 18.

**Return Memory Layout (228):** The buffer is filled with zeros, except for three 32-bit numbers: 0x400000 at offset 20, 0x5F0000 at offset 24 and 0x600000 at offset 28. These are the start of the program's memory, the start of the stack, and the end of the memory, as the processor numbers them. Subtract 0x400000 to get addresses in the program.

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
