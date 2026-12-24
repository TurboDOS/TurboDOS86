[TurboDOS 1.4 8086 Programmer's Guide](README.md)

# Chapter 4: C-Functions

This section describes the CP/M-compatible functions ("C-functions") supported by TurboDOS. The C-functions are presented in numerical order, with calling parameters, return value, and a detailed explanation for each.

To invoke a C-function, a program executes an interrupt instruction INT 224 (or INT 0xE0) with a function number in register CL. Byte- length arguments are passed in register DL, and word-length arguments in register DX. In the case of a memory location argument, the segment base is passed in DS and the offset in DX.

C-functions return byte-length values in register AL (duplicated in BL), or word- length values in register BX (duplicated in AX). A few functions return memory location values in ES (base) and BX (offset).

If a C-function call is made with register CL set to an unsupported function number, TurboDOS returns immediately with registers BX and AX zeroed.

C-function calls generally destroy registers AX-BX-CX-DX-SI-DI-BP-ES but preserve SP-IP and CS-DS-SS.

### C-Function 0

**System Reset**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 0 |

### Explanation

The System Reset function terminates the calling program ("warm-start"). Program termination also may be accomplished by executing a far return instruction RETF (provided the original values of registers SS and SP have been preserved) and has exactly the same effect.

Program termination ends any active print job, and restores the current user number and current drive that were in effect when the program was originally loaded into TPA. In a multi-user TurboDOS system, program termination closes any open files, and releases any locked records or devices.

### C-Function 1

**Console Input**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 1 |

**Returned Value**

| Register | Value |
|---|---|
| AL | input character |

### Explanation

The Console Input function obtains the next character from the console keyboard, and returns it in register AL. If no character is available, the calling program is suspended until a character is typed.

Graphic characters and certain control characters (carriage-return, line-feed, and backspace) are echoed to the console screen. Horizontal tabs are expanded into multiple spaces, based upon tab stops at every eighth column.

### C-Function 2

**Console Output**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 2 |
| DL | output character |

### Explanation

The Console Output function displays the character passed in register DL on the console screen. Horizontal tabs are expanded into multiple spaces, based upon tab stops at every eighth column.

### C-Function 3

**Raw Console Input**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 3 |

**Returned Value**

| Register | Value |
|---|---|
| AL | input character |

### Explanation

The Raw Console Input function obtains the next character from the console keyboard, and returns it in register AL. If no character is available, the calling program is suspended until a character is typed. Input characters are not echoed to the console screen.

This function is compatible with MP/M-86. (In CP/M-86, this function is Input from Reader Device. In Concurrent CP/M, this function is Auxiliary Input.)

### C-Function 4

**Raw Console Output**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 4 |
| DL | output character |

### Explanation

The Raw Console Output function displays the character passed in register DL on the console screen. Horizontal tabs are not expanded.

This function is compatible with MP/M-86. (In CP/M-86, this function is Output to Punch Device. In Concurrent CP/M, this function is Auxiliary Output.)

### C-Function 5

**List Output**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 5 |
| DL | output character |

### Explanation

The List Output function sends the character passed in register DL to be printed according to the current print routing. Horizontal tabs are not expanded.

### C-Function 6

**Direct Console I/O**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 6 |
| DL | -1 (for combined status/input)<br>-2 (for status)<br>-3 (for raw input)<br>output character (for raw output) |

**Returned Value**

| Register | Value |
|---|---|
| AL | input character or status |

### Explanation

The Direct Console I/O function performs one of four possible sub-functions, depending upon the argument passed in register DL.

If DL = -1 (0xFF), then any available console input character is returned in register AL, without echo to the screen. If no character is available, the function returns AL = 0.

If DL = -2 (0xFE), then this function returns console status (A = 0 if no console input is available, or AL = -1 otherwise). Equivalent to C-function 11 (Get Console Status).

If DL = -3 (0xFD), then this function obtains the next console input character and returns it in register AL, without echo to the screen. If no character is available, the calling program is suspended until a character is typed. Equivalent to C-function 3 (Raw Console Input).

For other values of DL, this function displays the character on the console screen. Horizontal tabs are not expanded. Equivalent to C-function 4 (Raw Console Output).

### C-Function 6

Note that the 8086 TurboDOS implementation of this function is compatible with MP/M-86, Concurrent CP/M, CP/M-80, and Z80 TurboDOS. It differs somewhat from the implementation in CP/M-86, however.

### C-Function 7

**Get I/O Byte**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 7 |

**Returned Value**

| Register | Value |
|---|---|
| AL | contents of I/O byte |

### Explanation

This function simply returns the value of the memory location identified by the public name IOBYTE# (used in some implementations to control serial I/O device assignment).

NOTE: This function is supported and IOBYTE# is defined only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 8

**Set I/O Byte**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 7 |
| DL | new value of I/O byte |

### Explanation

This function simply sets the value of the memory location identified by the public name IOBYTE# (used in some implementations to control serial I/O device assignment).

NOTE: This function is supported and IOBYTE# is defined only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 9

**Print String**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 9 |
| DS:DX | string address |

### Explanation

The Print String function displays a string of characters on the console screen. The string may be of any length, and is terminated by a reserved delimiter. The delimiter is normally the dollar-sign $ character, but may be changed by means of C-function 110 (Get/Set Output Delimiter). Horizontal tabs are expanded into multiple spaces, based upon tab stops at every eighth column.

### C-Function 10

**Read Console Buffer**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 10 |
| DS:DX | buffer address |

### Explanation

The Read Console Buffer function reads an entire line of edited input from the console. The input buffer whose address is passed in registers DS:DX has the following structure:

| Offset | Direction | Description |
|---|---|---|
| 0 | passed | max input size (N) |
| 1 | returned | actual input (0-N) |
| 2 to N+1 | returned | input characters |

The first byte of the buffer must be preset to the maximum number of characters allowed in the input line.

Console input is accepted until terminated by a carriage-return. Input errors may be corrected by typing BACKSPACE or DELETE to erase one character at a time, or CTRL-U or CTRL-X to erase the entire line. Characters in excess of the maximum are not accepted, and diagnosed with a "beep". Input characters are echoed to the console screen. Unlike CP/M, this function does not expand tabs in TurboDOS.

> **Update (TurboDOS86):** With the line editor FANLED of TurboDOS86, the user can also move the cursor within the line and insert or delete characters there. CTRL-X erases only what is before the cursor. The control characters and the escape sequences of the cursor keys that FANLED uses are not returned to the program, unless the user types CTRL-Q first. The function is called in the same way, and returns the same.

Upon return, the second byte of the buffer contains the actual number of input characters in the buffer. The input line is returned starting at the third byte of the buffer. The terminating carriage-return is neither stored in the buffer nor included in the count. Unused buffer positions following the last input character are uninitialized.

### C-Function 11

**Get Console Status**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 11 |

**Returned Value**

| Register | Value |
|---|---|
| AL | -1 if console input is available<br>0 if console input is not available |

### Explanation

The Get Console Status function checks to see whether or not a console input character is available. If console input is available, it returns AL = -1, otherwise it returns AL = 0.

### C-Function 12

**Return Version**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 12 |

**Returned Values**

| Register | Value |
|---|---|
| BH | 0x00 (meaning: CP/M, not MP/M) |
| BL | 0x31 (meaning: BDOS version 3.1) |
| DX | network address |
| ES | TurboDOS base address (paragraph) |

### Explanation

The Return Version function provides information on the latest compatible version of CP/M. (The BDOS version number returned in register BL may be changed by patching the symbol CPMVER during system generation.)

This function also returns a network address in register DX. This address is obtained from the first entry of the circuit assignment table (CKTAST). It may be used wherever a unique processor or console identification is required.

Finally, the function returns the base paragraph address of the resident TurboDOS operating system in register ES.

### C-Function 13

**Reset Disk System**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 13 |

### Explanation

In TurboDOS, the only effect of the Reset Disk System function is to reset the current DMA offset to 0x0080. (See C-function 26, Set DMA Offset.)

### C-Function 14

**Select Disk**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 14 |
| DL | selected disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

### Explanation

The Select Disk function causes the disk drive specified in register DL to be selected as the current (default) disk drive. The current drive is used in subsequent file operations whenever the FCB drive field is set to zero.

### C-Function 15

**Open File**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 15 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if file not found |

### Explanation

The Open File function opens the file specified by the FCB drive, name, type, and extent fields (bytes 0 through 12). Normally, the extent field (byte 12) should be set to zero. The specified file must exist under the current user number or must be a global file under user 0.

The open mode is determined by compatibility flag bit 7 (permissive) and by the FCB interface attributes f5 and f6, as shown in the following table:

permissive flag = 0 permissive flag = 1

| f6 f5 | open mode |  | f6 f5 | open mode |
|---|---|---|---|---|
|  |  |  |  |  |
| 0 0 | exclusive |  | 0 0 | permissive |
| 0 1 | shared |  | 0 1 | shared |
| 1 0 | read-only |  | 1 0 | read-only |
| 1 1 | read-only |  | 1 1 | exclusive |
| ____________________ |  |  | ____________________ |  |

If the FCB current record field (byte 32) is set to -1, this function returns the byte count of the last record of the file in the current record field. The calling program should zero the current record field before doing sequential reads or writes.

### C-Function 16

**Close File**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 16 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if file not found |

### Explanation

The Close File function closes a file previously opened by an Open File (15) or Make File (22) C-function. The directory is updated if necessary to reflect any new blocks allocated to the file, and any locked records are unlocked.

If FCB interface attribute f5 is set, this function performs a "partial close" operation which updates the directory but leaves the file open.

### C-Function 17

**Search for First**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 17 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | entry number (0-3) if successful<br>-1 if file not found |

### Explanation

The Search for First function scans the directory for the first entry which matches the FCB drive, name, type, and extent fields (bytes 0 through 12) and the current user number. An ASCII question mark (0x3F) in any FCB byte 1 through 12 is treated as a wild- card which matches any character in the corresponding byte position of the directory entry.

If the search is successful, this function returns a directory record (containing four 32-byte directory entries) at the current DMA address, and a value in register AL (0-3) that indicates which of the four entries was found to match the FCB. If the search is not successful, the function returns -1 (0xFF) in register AL.

If the Search for First function succeeds in finding an entry which matches the given FCB, then C-function 18 (Search for Next) may be called repeatedly to locate all remaining matches in the directory.

A special situation occurs if the FCB drive field (byte 0) is set to a question mark (0x3F). In this case, the remainder of the FCB is ignored, the directory of the current drive is searched, and the Search for First function returns the very first directory entry (usually the volume label). The Search for Next function will then return each successive directory entry in sequence, regardless of user number. Even deleted entries are returned in this case.

### C-Function 18

**Search for Next**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 18 |

**Returned Value**

| Register | Value |
|---|---|
| AL | entry number (0-3) if successful<br>-1 if file not found |

### Explanation

The Search for Next function continues the search initiated by C-function 17 (Search for First). If the search is successful, this function returns a directory record (containing four 32-byte directory entries) at the current DMA address, and with a value in register AL (0-3) that indicates which of the four entries was found to match the FCB. If the search is not successful, the function returns -1 (0xFF) in register AL.

### C-Function 19

**Delete File**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 19 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if no file was deleted |

### Explanation

The Delete File function deletes the file specified by the FCB drive, name, and type fields (bytes 0 through 11) and the current user number. ASCII question marks (0x3F) may be used as wild-cards anywhere in the FCB name and type fields, in which case this function deletes all matching files.

A program may delete a file that it has open, in which case a close is performed implicitly before the file is deleted. However, a program is not permitted to delete a file that another process has open, nor a file that has the read-only or FIFO attributes.

If FCB interface attribute f5 is set, this function performs no operation and returns AL=0 to indicate successful completion. (This is for compatibility with M/PM and Concurrent CP/M, where the f5 attribute causes only XFCBs to be deleted.)

### C-Function 20

**Read Sequential**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 20 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>1 if at end-of-file<br>128 if FCB current record invalid |

### Explanation

The Read Sequential function reads the next one or more 128-byte records from a file into memory starting at the current DMA address. The number of records to be read (up to 128) is determined by C-function 44 (Set Multi- Sector Count). The default is one record.

The given FCB must have been previously opened by an Open (15) or Make (22) C-function, and the FCB current record field (byte 32) initialized to zero.

This function uses the FCB extent and current record fields to determine the record to be read, then increments the current record field in preparation for the next sequential operation. If the current record field overflows, the next extent is opened and the current record field is reset to zero.

If the file being read is a FIFO, records are read from the beginning and removed from the FIFO. Reading an empty FIFO either suspends or returns end-of-file (AL=1) depending upon the mode byte in the FIFO header. However, if FCB interface attribute f5 is set, reading an empty FIFO always returns end-of-file.

### C-Function 21

**Write Sequential**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 21 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>1 if file too large (>134 Mb)<br>2 if disk full or file read-only<br>8 if attempt to write locked record<br>128 if FCB current record invalid<br>-1 if no directory space |

### Explanation

The Write Sequential function writes the next one or more 128-byte records of a file from memory starting at the current DMA address. The number of records to be written (up to 128) is determined by C-function 44 (Set Multi-Sector Count). The default is one.

The given FCB must have been previously opened by an Open (15) or Make (22) C-function, and the FCB current record field (byte 32) initialized to zero. This function uses the FCB extent and current record fields to determine the record to be write, then increments the current record field in preparation for the next sequential operation. If the current record field overflows, the next extent is opened (or created if it does not exist) and the current record is zeroed.

If the file being written is a FIFO, records are appended to the end. Writing a full FIFO either suspends or returns disk-full (AL=2) depending on the FIFO header mode byte. However, if FCB interface attribute f5 is set, writing a full FIFO always returns disk-full.

### C-Function 22

**Make File**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 22 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if directory full, file exists,<br>or FCB invalid |

### Explanation

The Make File function creates a new (empty) file specified by the FCB drive, name, type, and extent fields (bytes 0 through 12). Normally, the extent field (byte 12) should be set to zero. The directory entry for the new file is placed under the current user number. All file attributes are initialized to zero. A request to make a file that already exists is denied.

The newly-created file is left in an open state. If the FCB interface attribute f5 is set, then the file is left open in shared mode. Otherwise, the file is left open in either exclusive or permissive mode, depending on compatibility flag bit 7 (permissive).

The calling program should zero the FCB current record field (byte 32) before doing sequential reads or writes on the file.

### C-Function 23

**Rename File**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 23 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if file not found, file in-use,<br>or file name invalid |

### Explanation

The Rename File function renames the file specified by the FCB drive, name, and type fields (bytes 0 through 11) and the current user number. The file is given the new name and type specified in bytes 17 through 27 of the FCB. Wild-card characters (ASCII question marks) are not allowed in either the old or new name. All remaining bytes of the FCB are disregarded by this function.

A program may rename a file that it has open, in which case a close is performed implicitly before the file is renamed. However, a program is not permitted to rename a file that another process has open, nor a file that has the read-only attribute.

### C-Function 24

**Return Login Vector**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 24 |

**Returned Value**

| Register | Value |
|---|---|
| BX | login vector |

### Explanation

The Return Login Vector function tests the ready status of all disk drives. It returns a 16-bit vector in register BX containing a one-bit for each drive that is ready for access, and a zero-bit for each drive that is not ready or not defined. The least significant bit corresponds to drive A, and the most significant bit to drive P.

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 25

**Return Current Disk**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 25 |

**Returned Value**

| Register | Value |
|---|---|
| AL | current disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

### Explanation

The Return Current Disk function returns the identity of the current (default) disk drive in register AL.

### C-Function 26

**Set DMA Offset**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 26 |
| DX | DMA offset address |

### Explanation

The Set DMA Offset function causes the offset address specified in register DX to be used as the record buffer address for subsequent file read and write operations. The DMA offset is relative to the current DMA base (see C-function 51).

Whenever a program is loaded into the TPA, the DMA base is initialized to the data segment base of the program. The DMA offset is initialized to 0x0080, the address of the default record buffer in the Base Page. C- function 13 (Reset Disk System) also sets the DMA offset to 0x0080.

### C-Function 27

**Get ALV Address**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 27 |

**Returned Value**

| Register | Value |
|---|---|
| BX | 0 |

### Explanation

This function performs no operation in TurboDOS. (Under CP/M, it returns the address of the memory-resident allocation vector for the current disk.)

### C-Function 28

**Write Protect Disk**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 28 |

### Explanation

The Write Protect Disk function marks the current (default) disk drive as read-only, preventing any program from writing to the disk. C-function 37 (Reset Drive) must be used to enable writes to the disk once again.

Unlike CP/M, TurboDOS does not re-enable writing after warm-start, C-function 0 (System Reset), or C-function 13 (Reset Disk System). Consequently, write-protection of a disk drive is not nearly so temporary as it is in CP/M.

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 29

**Get Read-Only Vector**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 29 |

**Returned Value**

| Register | Value |
|---|---|
| BX | read-only vector |

### Explanation

The Get Read-Only Vector function returns a 16-bit vector in register BX containing a one-bit for each disk drive that is write- protected, and a zero-bit for each drive that is not. The least significant bit corresponds to drive A, and the most significant bit to drive P.

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 30

**Set File Attributes**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 30 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if file not found or in-use |

### Explanation

The Set File Attributes function searches the directory for the file specified by the FCB drive, name, and type fields (bytes 0 through 11) and the current user number, and updates the file attributes in the directory from those in the FCB. (File attributes are stored in the high-order bit of FCB bytes 1-4 and 9-11.)

In addition, if FCB interface attribute f6 is set, this function updates the last record byte count of the file. The count is obtained from the current record field (byte 32) of the FCB, and stored in the spec1 field (byte 13) of each directory entry.

A program may set attributes on a file that it has open, in which case a close is performed implicitly before the attributes are set. However, a program is not permitted to set attributes on a file that another process has open.

### C-Function 31

**Get DPB Address**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 31 |

**Returned Value**

| Register | Value |
|---|---|
| ES:BX | DPB address |

### Explanation

The Get DPB Address function causes TurboDOS to construct a CP/M-style Disk Parameter Block (DPB) for the current drive, and to return its memory address in ES:BX.

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 32

**Get/Set User Number**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 32 |
| DL | -1 to get user number<br>0-31 to set user number |

**Returned Value**

| Register | Value |
|---|---|
| AL | user number 0-31 (if get) |

### Explanation

The Get/Set User Number function can be used either to set or to return the current user number. If the value -1 (0xFF) is passed in register DL, this function returns the current user number in register AL. If some other value is passed in register DL and if the caller is a privileged log-on, this function sets the current user number to the specified value (modulo 32). A request to set the current user number from a non-privileged log-on is ignored.

### C-Function 33

**Read Random**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 33 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>1 if reading unwritten data<br>3 if error changing extents<br>4 if reading unwritten extent<br>6 if random record number invalid |

### Explanation

The Read Random function reads one or more consecutive 128-byte records from a file into memory starting at the current DMA address. The number of records to be read (up to 128) is determined by C-function 44 (Set Multi- Sector Count). The default is one record.

The first record to be read is specified by a 20-bit random record number obtained from the FCB random record field (bytes 33 through 35). The given FCB must have been previously opened by an Open (15) or Make (22) C-function.

This function sets the FCB extent and current record fields to correspond with the record that was read. Unlike C-function 20 (Read Sequential), however, it does not increment the current record field after reading. Thus, if the Read Random function is followed by a Read Sequential or Write Sequential, the same record is re-accessed.

### C-Function 34

**Write Random**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 34 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>2 if disk full or write-protected<br>3 if error changing extents<br>5 if no directory space<br>6 if random record number invalid<br>8 if writing locked record |

### Explanation

The Write Random function writes one or more consecutive 128-byte records of a file from memory starting at the current DMA address. The number of records to be written (up to 128) is determined by C-function 44 (Set Multi-Sector Count). The default is one record.

The first record to be written is specified by a 20-bit random record number obtained from the FCB random record field (bytes 33 through 35). The given FCB must have been previously opened by an Open (15) or Make (22) C-function.

This function sets the FCB extent and current record fields to correspond with the record that was written. Unlike C-function 21 (Write Sequential), however, it does not increment the current record field after writing. Thus, if the Write Random function is followed by a Read Sequential or Write Sequential, the same record is re-accessed.

### C-Function 35

**Compute File Size**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 35 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if file not found |

### Explanation

The Compute File Size function searches the directory for the file specified by the FCB drive, name, and type fields (bytes 0 through 11). If the file is found, this function sets the FCB random record field (bytes 33 through 35) to a value one greater than the record number of the last record in the file. Thus, a succeeding Write Random function (34) will append an additional record at the end of the file.

In TurboDOS, the Compute File Size function returns the correct result whether the file is open or closed.

### C-Function 36

**Set Random Record**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 36 |
| DS:DX | FCB address |

### Explanation

The Set Random Record function returns the current file position of an open file in the random record field (bytes 33-35) of the FCB. (The file position is determined from the values of the FCB extent, spec2, and current record fields.) Since the Read Sequential (20) and Write Sequential (21) functions do not update the random record field of the FCB, this function is useful when switching from sequential to random access.

### C-Function 37

**Reset Drive**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 37 |
| DX | reset vector |

### Explanation

The Reset Drive function write-enables the disk drives specified by the 16-bit reset vector passed in register DX. The reset vector contains a one-bit for each disk drive that is to be write-enabled, and a zero-bit for each drive that is not. The least significant bit corresponds to drive A, and the most significant bit to drive P.

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 40

**Write Random with Zero Fill**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 40 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>2 if disk full or write-protected<br>3 if error changing extents<br>5 if no directory space<br>6 if random record number invalid<br>8 if writing locked record |

### Explanation

The Write Random with Zero Fill function is implemented in TurboDOS as a synonym for Write Random (C-function 34).

### C-Function 42

**Lock Record**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 42 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>1 if positioning to unwritten data<br>3 if error changing extents<br>4 if positioning to missing extent<br>6 if random record number invalid<br>8 if locked by another process |

### Explanation

The Lock Record function attempts to obtain a lock on one or more consecutive records, starting with the 20-bit random record number obtained from FCB random record field (bytes 33 through 35). The number of records locked (up to 128) is determined by C-function 44 (Set Multi-Sector Count). The default is one record. The given FCB must have been previously opened in shared mode. If the file is not open in shared mode, this function performs no operation and returns AL=0.

The file is positioned to the specified record, unless compatibility flag bit 3 (logical) is set or the file is a FIFO. If the record is already locked by another process, this function either suspends or returns an error (AL=8) depending on the setting of compatibility flag bit 6 (suspend).

If the FCB random record field is set to the 24-bit value 0xFFFFFF, then this function attempts to obtain an all-inclusive lock (on all records of the file at once). In this case, no positioning is performed.

### C-Function 43

**Unlock Record**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 43 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>1 if positioning to unwritten data<br>3 if error changing extents<br>4 if positioning to missing extent<br>6 if random record number invalid |

### Explanation

The Unlock Record function unlocks one or more consecutive records, starting with the 20-bit random record number obtained from FCB random record field (bytes 33 through 35). The number of records unlocked (up to 128) is determined by C-function 44 (Set Multi-Sector Count). The default is one record. Attempting to unlock a record which was not previously locked does not return an error. The given FCB must have been previously opened in shared mode. If the file is not open in shared mode, this function performs no operation and returns a successful result.

The file is positioned to the specified record, unless compatibility flag bit 3 (logical) is set or the file is a FIFO.

If the FCB random record field is set to the 24-bit value 0xFFFFFF, then this function releases any all-inclusive lock on the file, but does not affect any individual record locks. In this case, no positioning is performed.

### C-Function 44

**Set Multi-Sector Count**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 44 |
| DL | number of records (1-128) |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 |

### Explanation

The Set Multi-Sector Count function enables a program to read or write up to 128 records at a time during subsequent file operations. This function affects subsequent calls to the following C-functions:

| C-Function | Description |
|---|---|
| 20 | Read Sequential |
| 21 | Write Sequential |
| 33 | Read Random |
| 34 | Write Random |
| 42 | Lock Record |
| 43 | Unlock Record |

and establishes the number of consecutive 128-byte records to be read, written, locked or unlocked. Once set, the specified record count remains in effect until changed by another Set Multi-Sector Count C-function. The initial default value is one record.

### C-Function 46

**Get Disk Free Space**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 46 |
| DL | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 |

### Explanation

The Get Disk Free Space function determines the amount of free space on the specified disk drive. It returns a 24-bit binary value (the number of free 128-byte records) as a three byte quantity stored at the current DMA address, least significant byte first.

### C-Function 47

**Chain to Program**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 47 |
| DL | 0 to revert to original disk/user<br>-1 to retain current disk/user |

### Explanation

The Chain to Program function provides a means of chaining from one program to another. The calling program must place a valid TurboDOS command line, terminated by a null byte, in the Base Page record buffer starting at location 0x0080. This function terminates the calling program, and then executes the command line. The commands are echoed to the console as they are executed, unless the command line starts with a command separator (backslant) character.

If DL = 0, the current disk and current user number reverts to what it was when the calling program was originally loaded into the TPA (the normal warm-start procedure). If DL = -1, however, the current disk and current user number at the time of call is retained.

### C-Function 50

**Direct BIOS Call**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 50 |
| DS:DX | BIOS Parameter Block address |

**Returned Value**

| Register | Value |
|---|---|
| BX | BIOS return value |

### Explanation

The Direct BIOS Call function simulates a direct call to a CP/M BIOS routine. This function is called with the address of a BIOS Parameter Block in DS:DX. The BIOS Parameter Block is five bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0 | BIOS function number |
| 1-2 | CX-register entry value |
| 3-4 | DX-register entry value |

Under TurboDOS, such BIOS functions calls are emulated by converting them to an equivalent C-function call. Consequently, there is no performance advantage in using the Direct BIOS Call function, and its use is not encouraged.

The table on the next page describes the various simulated BIOS functions which may be invoked via the Direct BIOS Call function.

**Explanation**

| BIOS Fcn# | Description | Equiv C-Fcn |
|---|---|---|
| 0 | Cold start | - |
| 1 | Warm start | 0 |
| 2 | Console status to AL | 11 |
| 3 | Raw console input to AL | 3 |
| 4 | Raw console output from CL | 4 |
| 5 | List output from CL | 5 |
| 6 | Raw console output from CL | 4 |
| 7 | Raw console input to AL | 3 |
| 8 | Set track to zero | - |
| 9 | Select disk drive from CL | 14 |
| 10 | Set track number from CX | - |
| 11 | Set sector number from CX | - |
| 12 | Set DMA offset from CX | 26 |
| 13 | Read disk sector ($.DSK) | 33 |
| 14 | Write disk sector ($.DSK) | 34 |
| 15 | List status to AL (always -1) | - |
| 16 | Sector translate CX into BX | - |
| 17 | Set DMA base from CX | 51 |
| 18 | MEMTBL offset to BX | - |
| 19 | Get IOBYTE to AL | 7 |
| 20 | Set IOBYTE from CL | 8 |

### C-Function 51

**Set DMA Base**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 51 |
| DX | DMA base (paragraph address) |

### Explanation

The Set DMA Base function causes the paragraph address specified in register DX to be used in conjunction with the current DMA offset as the record buffer address for subsequent read and write operations. (See C- function 26, Set DMA Offset.)

Whenever a program is loaded into the TPA, the DMA base is initialized to the initial data segment base.

### C-Function 52

**Return DMA Address**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 52 |

**Returned Value**

| Register | Value |
|---|---|
| BX | current DMA offset |
| ES | current DMA base |

### Explanation

The Return DMA Address function returns the current DMA base (paragraph address) in ES and the current DMA offset (byte address) in BX.

### C-Function 53

**Allocate Maximum Memory**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 53 |
| DS:DX | MCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if no memory was available |

### Explanation

The location of a Memory Control Block (MCB) is passed in DS:DX. The MCB is five bytes long and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | MCB-Base (paragraph address) |
| 2-3 | MCB-Length (in paragraphs) |
| 4 | MCB-Ext (byte value) |

The Allocate Maximum Memory function allocates the largest available memory region of size less than or equal to the number of paragraphs specified by MCB-Length. If successful, the base address and length of the allocated region are returned in MCB-Base and MCB-Length, and MCB-Ext is set to 1.

### C-Function 54

**Allocate Absolute Maximum Memory**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 54 |
| DS:DX | MCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if no memory was available |

### Explanation

The location of a Memory Control Block (MCB) is passed in DS:DX. The MCB is five bytes long and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | MCB-Base (paragraph address) |
| 2-3 | MCB-Length (in paragraphs) |
| 4 | MCB-Ext (byte value) |

The Allocate Absolute Maximum Memory function allocates the largest available memory region starting at the absolute paragraph address specified by MCB-Base and of size less than or equal to the number of paragraphs specified by MCB-Length. If successful, the length of the allocated region is returned in MCB-Length.

### C-Function 55

**Allocate Memory**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 55 |
| DS:DX | MCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if memory was not available |

### Explanation

The location of a Memory Control Block (MCB) is passed in DS:DX. The MCB is five bytes long and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | MCB-Base (paragraph address) |
| 2-3 | MCB-Length (in paragraphs) |
| 4 | MCB-Ext (byte value) |

The Allocate Memory function attempts to allocate a memory region of the size specified by MCB-Length. If successful, the base address of the allocated region is returned in MCB-Base.

### C-Function 56

**Allocate Absolute Memory**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 56 |
| DS:DX | MCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if memory was not available |

### Explanation

The location of a Memory Control Block (MCB) is passed in DS:DX. The MCB is five bytes long and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | MCB-Base (paragraph address) |
| 2-3 | MCB-Length (in paragraphs) |
| 4 | MCB-Ext (byte value) |

The Allocate Absolute Memory function attempts to allocate a memory region starting at the absolute paragraph address specified by MCB-BASE and of the size specified by MCB- Length.

### C-Function 57

**Free Memory**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 57 |
| DS:DX | MCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if invalid request |

### Explanation

The location of a Memory Control Block (MCB) is passed in DS:DX. The MCB is five bytes long and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | MCB-Base (paragraph address) |
| 2-3 | MCB-Length (in paragraphs) |
| 4 | MCB-Ext (byte value) |

The Free Memory function is used to deallocate memory regions previously allocated by the calling program. If MCB-Ext is passed as -1, then all memory allocated by the calling program and its descendants is deallocated. If MCB-Ext is passed as 0, then just the region defined by MCB-Base and MCB-Length is deallocated. In the latter case, the specified region must be space previouly allocated by the calling program.

### C-Function 58

**Free All Memory**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 58 |

### Explanation

The Free All Memory function deallocates all previously allocated memory regions, regardless of who allocated them.

TurboDOS automatically performs this function at each program termination (warm-start), so it is almost never necessary for a program to call this function explicitly.

### C-Function 59

**Program Load**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 59 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| BX | Base Page paragraph address<br>or 0xFFFF if unsuccessful |

### Explanation

The Program Load function loads the .CMD file specified by the FCB into the TPA. Memory regions are automatically allocated for each segment group as specified by the .CMD header record, and code or data is loaded as required into the allocated regions from the body of the .CMD file. Performance of this function is optimized through the use of multi-sector operations.

Note that this function does not affect the current DMA base or offset addresses.

### C-Function 102

**Read File Date Stamps**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 102 |
| DS:DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>0xFF if the file was not found, or its name has a "?" |

### Explanation

> **Update (TurboDOS86):** This function of CP/M 3 was added by the TurboDOS86 project. It is not in release 1.43.

The Read File Date Stamps function returns the date and time when a file was last changed. The FCB needs the drive, name and type of the file. The file does not have to be open. If the function is successful, it sets these fields of the FCB:

| Offset | Description |
|---|---|
| 12 | Password mode, always zero |
| 24-27 | Create or access stamp, always zero |
| 28-31 | Update stamp: when the file was last changed, or zero if there is no date |

A stamp has the same structure as the date/time packet of C-function 104 (Set Date and Time):

| Offset | Description |
|---|---|
| 0-1 | Date, represented as a 16-bit<br>Julian date with zero corresponding to 31 December 1977. |
| 2 | Hours, represented as two binary coded decimal (BCD) digits |
| 3 | Minutes, represented as two binary coded decimal (BCD) digits |

Files on FAT drives have dates, and so do files on the drives of the Linux file server tdfsd (user number 0 only). TurboDOS keeps no dates on its own (CP/M format) disks: for files there, the function is successful and the update stamp is zero.

NOTE: This function is supported only if the module FILDAT and the OSNTRY of TurboDOS86 "pcsmp" are included during TurboDOS system generation. Any other TurboDOS returns AL=0 and leaves the FCB unchanged. A program that must also run there should first set FCB bytes 24 through 31 to a value that is not a date, such as 0xFF.

### C-Function 104

**Set Date and Time**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 104 |
| DS:DX | date/time packet address |

### Explanation

The Set Date and Time function sets the system date and time. The address of a four- byte date/time packet is passed in DS:DX. The date/time packet has the following structure:

| Offset | Description |
|---|---|
| 0-1 | Date, represented as a 16-bit<br>Julian date with zero correspondign to 31 December 1977. |
| 2 | Hours, represented as two binary coded decimal (BCD) digits |
| 3 | Minutes, represented as two binary coded decimal (BCD) digits |

Seconds are set to zero.

### C-Function 105

**Get Date and Time**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 105 |
| DS:DX | date/time packet address |

**Returned Value**

| Register | Value |
|---|---|
| AL | seconds (two BCD digits) |

### Explanation

The Get Date and Time function returns the system date and time in a four-byte date/time packet whose address is passed in DS:DX. The date/time packet has the following structure:

| Offset | Description |
|---|---|
| 0-1 | Date, represented as a 16-bit<br>Julian date with zero corresponding to 31 December 1977. |
| 2 | Hours, represented as two binary coded decimal (BCD) digits |
| 3 | Minutes, represented as two binary coded decimal (BCD) digits |

Seconds are returned in register AL, represented as two binary coded decimal (BCD) digits.

### C-Function 107

**Return Serial Number**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 107 |
| DS:DX | address of 6-byte S/N field |

### Explanation

The Return Serial Number function returns the CP/M serial number in the 6-byte field whose address is passed in DS:DX. Under TurboDOS, this function always returns six zero bytes.

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 108

**Get/Set Program Return Code**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 108 |
| DX | 0xFFFF (if get)<br>program return code (if set) |

**Returned Value**

| Register | Value |
|---|---|
| BX | program return code (if get) |

### Explanation

The Get/Set Program Return Code function provides a means for one program to pass a 16-bit value to another program. For example, this function can be used to advantage in connection with C-function 47 (Chain to Program).

If register DX is set to 0xFFFF, then this function interrogates the program return code and returns it in register BX. Otherwise, this function sets the program return code to the value passed in register DX.

### C-Function 110

**Get/Set Program Output Delimiter**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 110 |
| DX | 0xFFFF (if get), or |
| DL | output delimiter (if set) |

**Returned Value**

| Register | Value |
|---|---|
| AL | output delimiter (if get) |

### Explanation

The Get/Set Output Delimiter function can be used to set or interrogate the output delimiter used by C-function 9 (Print String). Whenever a program is loaded into the TPA, the output delimiter is initialized to the dollar sign $ character.

If register DX is set to 0xFFFF, then this function interrogates the current output delimiter and returns it in register AL. Otherwise, this function sets the output delimiter to the value passed in register DL.

### C-Function 111

**Print Block**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 111 |
| DS:DX | CCB address |

### Explanation

The Print Block function displays a string of characters on the console screen. The string may be of any length, and is defined by a Character Control Block (CCB) whose address is passed in DS:DX. The CCB is four bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | starting DS-offset of string |
| 2-3 | byte-length of string |

Horizontal tabs are expanded into multiple spaces, based upon tab stops at every eighth column.

### C-Function 112

**List Block**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 112 |
| DS:DX | CCB address |

### Explanation

The List Block function sends a string of characters to be printed according to the current print routing. The string may be of any length, and is defined by a Character Control Block (CCB) whose address is passed in DS:DX. The CCB is four bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | starting DS-offset of string |
| 2-3 | byte-length of string |

Horizontal tabs are not expanded.

### C-Function 134

**Make Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 134 |
| DS:DX | QD address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if cannot make queue |

### Explanation

The Make Queue function emulates the creation of an MP/M queue defined by a Queue Descriptor (QD) whose address is passed in DS:DX. The QD has the following structure:

| Offset | Description |
|---|---|
| 0-5 | zeroes (internal use) |
| 6-13 | queue name in ASCII (8 chars) |
| 14-15 | message length |
| 16-17 | maximum number of messages |

This function causes TurboDOS to create a RAM FIFO having the given queue name (mapped to upper case) and type ".QUE" on the system disk (may be changed by patching QUEDRV) under user number 0 with the "global" attribute. Any file with the same name is deleted. Within the FIFO, the message length is rounded up to the next multiple of 128 bytes. The maximum number of messages must not exceed the capacity of a RAM FIFO (16,256 bytes) and is rounded down as necessary.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 135

**Open Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 135 |
| DS:DX | QPB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if cannot open queue |

### Explanation

The Open Queue function opens an emulated MP/M queue. The queue is defined by a Queue Parameter Block (QPB) whose address is passed in DS:DX. The QPB is 16 bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | zero (internal use) |
| 2-3 | queue pointer |
| 4-5 | zero (internal use) |
| 6-7 | buffer address (DS-offset) |
| 8-15 | queue name in ASCII (8 chars) |

This function causes TurboDOS to open a RAM FIFO having the given queue name (mapped to upper case) and type ".QUE" as previously created by Make Queue (C-function 134). The Open Queue function fills in the "queue pointer" field of the QPB, and ignores the "buffer address" field.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 136

**Delete Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 136 |
| DS:DX | QPB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if cannot delete queue |

### Explanation

The Delete Queue function deletes an emulated MP/M queue. The queue is defined by a Queue Parameter Block (QPB) whose address is passed in DS:DX. The QPB is 16 bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | zero (internal use) |
| 2-3 | queue pointer |
| 4-5 | zero (internal use) |
| 6-7 | buffer address (DS-offset) |
| 8-15 | queue name in ASCII (8 chars) |

The QPB must have been previously opened with Open Queue (C-function 135) so that the QPB "queue pointer" field is valid. The Delete Queue function causes TurboDOS to close the queue and delete the associated RAM FIFO. The "buffer address" and "queue name" fields of the QPB are ignored.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 137

**Read Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 137 |
| DS:DX | QPB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if queue not open |

### Explanation

The Read Queue function reads a message from an emulated MP/M queue. The queue is defined by a Queue Parameter Block (QPB) whose address is passed in DS:DX. The QPB is 16 bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | zero (internal use) |
| 2-3 | queue pointer |
| 4-5 | zero (internal use) |
| 6-7 | buffer address (DS-offset) |
| 8-15 | queue name in ASCII (8 chars) |

The QPB must have been previously opened with Open Queue (C-function 135) so that the QPB "queue pointer" field is valid. The Read Queue function reads a message from the queue into memory starting at the "buffer address" specified in the QPB. If the queue is empty, the calling program is suspended until a message becomes available. The "queue name" field of the QPB is ignored.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 138

**Conditional Read Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 138 |
| DS:DX | QPB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if queue empty or not open |

### Explanation

The Conditional Read Queue function reads a message from an emulated MP/M queue. The queue is defined by a Queue Parameter Block (QPB) whose address is passed in DS:DX. The QPB is 16 bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | zero (internal use) |
| 2-3 | queue pointer |
| 4-5 | zero (internal use) |
| 6-7 | buffer address (DS-offset) |
| 8-15 | queue name in ASCII (8 chars) |

The QPB must have been previously opened with Open Queue (C-function 135) so that the QPB "queue pointer" field is valid. The Conditional Read Queue function reads a message from the queue into memory starting at the "buffer address" specified in the QPB. If the queue is empty, the function returns immediately with a failure code (AL=-1). The "queue name" field of the QPB is ignored.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 139

**Write Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 139 |
| DS:DX | QPB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if queue not open |

### Explanation

The Write Queue function writes a message to an emulated MP/M queue. The queue is defined by a Queue Parameter Block (QPB) whose address is passed in DS:DX. The QPB is 16 bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | zero (internal use) |
| 2-3 | queue pointer |
| 4-5 | zero (internal use) |
| 6-7 | buffer address (DS-offset) |
| 8-15 | queue name in ASCII (8 chars) |

The QPB must have been previously opened with Open Queue (C-function 135) so that the QPB "queue pointer" field is valid. The Write Queue function writes a message to the queue from memory starting at the "buffer address" specified in the QPB. If the queue is full, the calling program is suspended until space becomes available in the queue. The "queue name" field of the QPB is ignored.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 140

**Conditional Write Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 140 |
| DS:DX | QPB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if queue full or not open |

### Explanation

The Conditional Write Queue function writes a message to an emulated MP/M queue. The queue is defined by a Queue Parameter Block (QPB) whose address is passed in DS:DX. The QPB is 16 bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | zero (internal use) |
| 2-3 | queue pointer |
| 4-5 | zero (internal use) |
| 6-7 | buffer address (DS-offset) |
| 8-15 | queue name in ASCII (8 chars) |

The QPB must have been previously opened with Open Queue (C-function 135) so that the QPB "queue pointer" field is valid. The Conditional Write Queue function writes a message to the queue from memory starting at the "buffer address" specified in the QPB. If the queue is full, the function returns immediately with a failure code (AL=-1). The "queue name" field of the QPB is ignored.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 141

**Delay**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 141 |
| DX | tick count |

### Explanation

The Delay function causes the calling process to be suspended for the period of time specified by the tick count passed in register DX. A system "tick" is an implementation-dependent time interval, usually 1/50 or 1/60 of a second. The actual delay may vary from the requested tick count by plus or minus one tick.

If the specified tick count is zero, then the calling program is suspended only long enough to allow any other ready processes to run (a so-called "courtesy" dispatch).

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

### C-Function 142

**Dispatch**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 142 |

### Explanation

The Dispatch function causes the calling process to be suspended only long enough to allow any other ready processes to run (a so- called "courtesy" dispatch).

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

### C-Function 143

**Terminate**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 143 |

### Explanation

The Terminate function terminates the calling program ("warm-start"). It is honored for transient programs only, and is equivalent to System Reset (C-function 0).

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

### C-Function 152

**Parse Filename**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 152 |
| DS:DX | PFCB address |

**Returned Value**

| Register | Value |
|---|---|
| BX | 0 if successful and end of line<br>0FFFFH if error while parsing<br>delimiter offset otherwise |
| DX | delimiter offset |

### Explanation

The Parse Filename function parses an ASCII file specification into FCB format. The function is called with the address of a Parse Filename Control Block (PFCB) in DS:DX. The PFCB is four bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | DS-offset of ASCII input string |
| 2-3 | DS-offset of destination FCB |

This function parses the first file specification it finds in the input string. Leading spaces are ignored. Parsing stops upon encountering a space, comma, semicolon, equal-sign, or any ASCII control character.

The Parse Filename function parses an ASCII file specification of the form:

```
{ud:}filename{.typ}
```

### C-Function 152

where "filename" is a name up to 8 characters long, ".typ" is an optional type up to 3 characters long, and "ud:" is an optional user/drive prefix taking one of the following six forms:

```
uu:   d:   uud:   duu:   uu:d:   d:uu:
```

where "uu" is a decimal user number (0-31) and "d" is a drive letter (A-P).

The FCB drive, name, and type fields (bytes 0 through 11) are initialized according to the parsed file specification. FCB bytes 12 and 14 are zeroed. In the absence of a user number prefix, FCB bytes 13 and 15 are also zeroed. If the file specification includes a user number prefix, however, FCB byte 13 is set to the given user number, and FCB byte 15 is set to -1 (0xFF).

### C-Function 153

**Get Console Number**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 153 |

**Returned Values**

| Register | Value |
|---|---|
| AL | console number |

### Explanation

The Get Console Number function returns a console number in register A. The console number is constructed by taking the network node number from the first entry of the circuit assignment table (CKTAST), adding a constant (RCNOFF, default 0), and masking with another constant (RCNMSK, default 0xFF). The resulting console number should be unique in most simple (one circuit) networks.

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

### C-Function 155

**Get Date and Time**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 155 |
| DS:DX | date/time packet address |

### Explanation

The Get Date and Time function returns the system date and time in a five-byte date/time packet whose address is passed in DS:DX. The date/time packet has the following structure:

| Offset | Description |
|---|---|
| 0-1 | Date, represented as a 16-bit<br>Julian date with 0x0000 corresponding to 31 December 1977. |
| 2 | Hours, represented as two binary coded decimal (BCD) digits |
| 3 | Minutes, represented as two binary coded decimal (BCD) digits |
| 4 | Seconds, represented as two binary coded decimal (BCD) digits |

This is a variation of C-function 105, with seconds returned in the packet rather than in a register.

### C-Function 159

**Detach List Device**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 159 |

### Explanation

> **Update (TurboDOS 1.43 release bulletin):** This MP/M function is now supported. It performs exactly the same function as T-function 28 (Signal End-of-Print). Its purpose is to improve spooled printing with certain applications written in RM-COBOL.

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

### C-Function 160

**Set List**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 160 |
| DL | list device number (0-15) |

### Explanation

The Set List function saves the list device number passed in register DL for use by a subsequent Conditional Attach List (C-function 161).

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

### C-Function 161

**Conditional Attach List**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 161 |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 |

### Explanation

The Conditional Attach List function sets the current printer number or queue number to the device specified in a prior Set List (C-function 160). The print mode (direct, spooled, console) and spool drive are not affected. See T-function 27 (Get/Set Print Mode).

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
