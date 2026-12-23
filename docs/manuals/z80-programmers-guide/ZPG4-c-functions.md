[TurboDOS 1.4 Z80 Programmer's Guide](README.md)

# Chapter 4: C-Functions

This section describes the CP/M-compatible functions ("C-functions") supported by TurboDOS. The C-functions are presented in numerical order, with calling parameters, return value, and a detailed explanation for each.

To invoke a C-function, a program executes a CALL to location 0005H in the Base Page with a function number in register C. Byte-length arguments are passed in register E, and word- length arguments in register DE. C-functions return byte-length values in register A (duplicated in L), or word-length values in register HL (duplicated in BA).

If a C-function call is made with register C set to an unsupported function number, TurboDOS returns immediately with registers HL and BA zeroed.

C-function calls generally destroy registers A-B-C-D-E-H-L, but preserve X, Y, and the alternate register set.

### C-Function 0

**System Reset**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 0 |

### Explanation

The System Reset function terminates the calling program ("warm-start"). Program termination is more commonly performed by executing a jump to location 0000H, which has exactly the same effect.

Program termination ends any active print job, and restores the current user number and current drive that were in effect when the program was originally loaded into TPA. In a multi-user TurboDOS system, program termination closes any open files, and releases any locked records or devices.

### C-Function 1

**Console Input**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 1 |

**Returned Value**

| Register | Value |
|---|---|
| A | input character |

### Explanation

The Console Input function obtains the next character from the console keyboard, and returns it in register A. If no character is available, the calling program is suspended until a character is typed.

Graphic characters and certain control characters (carriage-return, line-feed, and backspace) are echoed to the console screen. Horizontal tabs are expanded into multiple spaces, based upon tab stops at every eighth column.

### C-Function 2

**Console Output**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 2 |
| E | output character |

### Explanation

The Console Output function displays the character passed in register E on the console screen. Horizontal tabs are expanded into multiple spaces, based upon tab stops at every eighth column.

### C-Function 3

**Raw Console Input**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 3 |

**Returned Value**

| Register | Value |
|---|---|
| A | input character |

### Explanation

The Raw Console Input function obtains the next character from the console keyboard, and returns it in register A. If no character is available, the calling program is suspended until a character is typed. Input characters are not echoed to the console screen.

This function is compatible with MP/M. (In CP/M 2.2, this function is Input from Reader Device. In CP/M 3, this function is Auxiliary Input.)

### C-Function 4

**Raw Console Output**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 4 |
| E | output character |

### Explanation

The Raw Console Output function displays the character passed in register E on the console screen. Horizontal tabs are not expanded.

This function is compatible with MP/M. (In CP/M 2.2, this function is Output to Punch Device. In CP/M 3, this function is Auxiliary Output.)

### C-Function 5

**List Output**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 5 |
| E | output character |

### Explanation

The List Output function sends the character passed in register E to be printed according to the current print routing. Horizontal tabs are not expanded.

### C-Function 6

**Direct Console I/O**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 6 |
| E | -1 (for combined status/input)<br>-2 (for status)<br>-3 (for raw input)<br>output character (for raw output) |

**Returned Value**

| Register | Value |
|---|---|
| A | input character or status |

### Explanation

The Direct Console I/O function performs one of four possible sub-functions, depending upon the argument passed in register E.

If E = -1 (0FFH), then any available console input character is returned in register A, without echo to the screen. If no character is available, the function returns A = 0.

If E = -2 (0FEH), then this function returns console status (A = 0 if no console input is available, or A = -1 otherwise). Equivalent to C-function 11 (Get Console Status).

If E = -3 (0FDH), then this function obtains the next console input character and returns it in register A, without echo to the screen. If no character is available, the calling program is suspended until a character is typed. Equivalent to C-function 3 (Raw Console Input).

For other values of E, this function displays the character on the console screen. Horizontal tabs are not expanded. Equivalent to C-function 4 (Raw Console Output).

### C-Function 7

**Get I/O Byte**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 7 |

**Returned Value**

| Register | Value |
|---|---|
| A | contents of I/O byte (loc 0003H) |

### Explanation

This function simply returns the value of Base Page location 0003H (which is used in some implementations to control serial I/O device assignment).

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 8

**Set I/O Byte**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 7 |
| E | new value of I/O byte (loc 0003H) |

### Explanation

This function simply sets the value of Base Page location 0003H (which is used in some implementations to control serial I/O device assignment).

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 9

**Print String**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 9 |
| DE | string address |

### Explanation

The Print String function displays a string of characters on the console screen. The string may be of any length, and is terminated by a reserved delimiter. The delimiter is normally the dollar-sign $ character, but may be changed by means of C-function 110 (Get/Set Output Delimiter). Horizontal tabs are expanded into multiple spaces, based upon tab stops at every eighth column.

### C-Function 10

**Read Console Buffer**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 10 |
| DE | buffer address |

### Explanation

The Read Console Buffer function reads an entire line of edited input from the console. The input buffer whose address is passed in register DE has the following structure:

| Offset | Direction | Description |
|---|---|---|
| 0 | passed | max input size (N) |
| 1 | returned | actual input (0-N) |
| 2 to N+1 | returned | input characters |

The first byte of the buffer must be preset to the maximum number of characters allowed in the input line.

Console input is accepted until terminated by a carriage-return. Input errors may be corrected by typing BACKSPACE or DELETE to erase one character at a time, or CTRL-U or CTRL-X to erase the entire line. Characters in excess of the maximum are not accepted, and diagnosed with a "beep". Input characters are echoed to the console screen. Unlike CP/M, this function does not expand tabs in TurboDOS.

Upon return, the second byte of the buffer contains the actual number of input characters in the buffer. The input line is returned starting at the third byte of the buffer. The terminating carriage-return is neither stored in the buffer nor included in the count. Unused buffer positions following the last input character are uninitialized.

### C-Function 11

**Get Console Status**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 11 |

**Returned Value**

| Register | Value |
|---|---|
| A | -1 if console input is available<br>0 if console input is not available |

### Explanation

The Get Console Status function checks to see whether or not a console input character is available. If console input is available, it returns A = -1. Otherwise, it returns A = 0.

### C-Function 12

**Return Version**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 12 |

**Returned Values**

| Register | Value |
|---|---|
| H | 00H (meaning: CP/M, not MP/M) |
| L | 31H (meaning: BDOS version 3.1) |
| DE | network address |

### Explanation

The Return Version function provides information on the latest compatible version of CP/M. (The BDOS version number returned in register L may be changed by patching the symbol CPMVER during system generation.)

This function also returns a network address in register DE. This address is obtained from the first entry of the circuit assignment table (CKTAST). It may be used wherever a unique processor or console identification is required.

### C-Function 13

**Reset Disk System**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 13 |

### Explanation

In TurboDOS, the only effect of the Reset Disk System function is to reset the current DMA address to 0080H. (See C-function 26, Set DMA Address.)

### C-Function 14

**Select Disk**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 14 |
| E | selected disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

### Explanation

The Select Disk function causes the disk drive specified in register E to be selected as the current (default) disk drive. The current drive is used in subsequent file operations whenever the FCB drive field is set to zero.

### C-Function 15

**Open File**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 15 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if file not found |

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
| C | 16 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if file not found |

### Explanation

The Close File function closes a file previously opened by an Open File (15) or Make File (22) C-function. The directory is updated if necessary to reflect any new blocks allocated to the file, and any locked records are unlocked.

If FCB interface attribute f5 is set, this function performs a "partial close" operation which updates the directory but leaves the file open.

### C-Function 17

**Search for First**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 17 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | entry number (0-3) if successful<br>-1 if file not found |

### Explanation

The Search for First function scans the directory for the first entry which matches the FCB drive, name, type, and extent fields (bytes 0 through 12) and the current user number. An ASCII question mark (3FH) in any FCB byte 1 through 12 is treated as a wild- card which matches any character in the corresponding byte position of the directory entry.

If the search is successful, this function returns a directory record (containing four 32-byte directory entries) at the current DMA address, and with a value in register A (0-3) that indicates which of the four entries was found to match the FCB. If the search is not successful, the function returns -1 (0FFH) in register A.

If the Search for First function succeeds in finding an entry which matches the given FCB, then C-function 18 (Search for Next) may be called repeatedly to locate all remaining matches in the directory.

A special situation occurs if the FCB drive field (byte 0) is set to a question mark (3FH). In this case, the remainder of the FCB is ignored, the directory of the current drive is searched, and the Search for First function returns the very first directory entry (usually the volume label). The Search for Next function will then return each successive directory entry in sequence, regardless of user number. Even deleted entries are returned in this case.

### C-Function 18

**Search for Next**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 18 |

**Returned Value**

| Register | Value |
|---|---|
| A | entry number (0-3) if successful<br>-1 if file not found |

### Explanation

The Search for Next function continues the search initiated by C-function 17 (Search for First). If the search is successful, this function returns a directory record (containing four 32-byte directory entries) at the current DMA address, and with a value in register A (0-3) that indicates which of the four entries was found to match the FCB. If the search is not successful, the function returns -1 (0FFH) in register A.

### C-Function 19

**Delete File**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 19 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if no file was deleted |

### Explanation

The Delete File function deletes the file specified by the FCB drive, name, and type fields (bytes 0 through 11) and the current user number. ASCII question marks (3FH) may be used as wild-cards anywhere in the FCB name and type fields, in which case this function deletes all matching files.

A program may delete a file that it has open, in which case a close is performed implicitly before the file is deleted. However, a program is not permitted to delete a file that another process has open, nor a file that has the read-only or FIFO attributes.

If FCB interface attribute f5 is set, this function performs no operation and returns A=0 to indicate successful completion. (This is for compatibility with M/PM, where the f5 attribute causes only XFCBs to be deleted.)

### C-Function 20

**Read Sequential**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 20 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>1 if at end-of-file<br>128 if FCB current record invalid |

### Explanation

The Read Sequential function reads the next one or more 128-byte records from a file into memory starting at the current DMA address. The number of records to be read (up to 128) is determined by C-function 44 (Set Multi- Sector Count). The default is one record.

The given FCB must have been previously opened by an Open (15) or Make (22) C-function, and the FCB current record field (byte 32) initialized to zero.

This function uses the FCB extent and current record fields to determine the record to be read, then increments the current record field in preparation for the next sequential operation. If the current record field overflows, the next extent is opened and the current record field is reset to zero.

If the file being read is a FIFO, records are read from the beginning and removed from the FIFO. Reading an empty FIFO either suspends or returns end-of-file (A=1) depending upon the mode byte in the FIFO header. However, if FCB interface attribute f5 is set, reading an empty FIFO always returns end-of-file.

### C-Function 21

**Write Sequential**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 21 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>1 if file too large (>134 Mb)<br>2 if disk full or file read-only<br>8 if attempt to write locked record<br>128 if FCB current record invalid<br>-1 if no directory space |

### Explanation

The Write Sequential function writes the next one or more 128-byte records of a file from memory starting at the current DMA address. The number of records to be written (up to 128) is determined by C-function 44 (Set Multi-Sector Count). The default is one.

The given FCB must have been previously opened by an Open (15) or Make (22) C-function, and the FCB current record field (byte 32) initialized to zero. This function uses the FCB extent and current record fields to determine the record to be write, then increments the current record field in preparation for the next sequential operation. If the current record field overflows, the next extent is opened (or created if it does not exist) and the current record is zeroed.

If the file being written is a FIFO, records are appended to the end. Writing a full FIFO either suspends or returns disk-full (A=2) depending on the FIFO header mode byte. However, if FCB interface attribute f5 is set, writing a full FIFO always returns disk-full.

### C-Function 22

**Make File**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 22 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if directory full, file exists,<br>or FCB invalid |

### Explanation

The Make File function creates a new (empty) file specified by the FCB drive, name, type, and extent fields (bytes 0 through 12). Normally, the extent field (byte 12) should be set to zero. The directory entry for the new file is placed under the current user number. All file attributes are initialized to zero. A request to make a file that already exists is denied.

The newly-created file is left in an open state. If the FCB interface attribute f5 is set, then the file is left open in shared mode. Otherwise, the file is left open in either exclusive or permissive mode, depending on compatibility flag bit 7 (permissive).

The calling program should zero the FCB current record field (byte 32) before doing sequential reads or writes on the file.

### C-Function 23

**Rename File**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 23 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if file not found, file in-use,<br>or file name invalid |

### Explanation

The Rename File function renames the file specified by the FCB drive, name, and type fields (bytes 0 through 11) and the current user number. The file is given the new name and type specified in bytes 17 through 27 of the FCB. Wild-card characters (ASCII question marks) are not allowed in either the old or new name. All remaining bytes of the FCB are disregarded by this function.

A program may rename a file that it has open, in which case a close is performed implicitly before the file is renamed. However, a program is not permitted to rename a file that another process has open, nor a file that has the read-only attribute.

### C-Function 24

**Return Login Vector**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 24 |

**Returned Value**

| Register | Value |
|---|---|
| HL | login vector |

### Explanation

The Return Login Vector function tests the ready status of all disk drives. It returns a 16-bit vector in register HL containing a one-bit for each drive that is ready for access, and a zero-bit for each drive that is not ready or not defined. The least significant bit corresponds to drive A, and the most significant bit to drive P.

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 25

**Return Current Disk**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 25 |

**Returned Value**

| Register | Value |
|---|---|
| A | current disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

### Explanation

The Return Current Disk function returns the identity of the current (default) disk drive in register A.

### C-Function 26

**Set DMA Address**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 26 |
| DE | DMA address |

### Explanation

The Set DMA Address function causes the memory address specified in register DE to be used as the record buffer address for subsequent file read and write operations. In a banked memory system, the DMA address is always interpreted as an address in the same memory bank as the TPA.

Whenever a program is loaded into the TPA, the DMA address is initialized to 0080H, the address of the default record buffer in the Base Page. C-function 13 (Reset Disk System) also sets the DMA address to 0080H.

### C-Function 27

**Get ALV Address**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 27 |

**Returned Value**

| Register | Value |
|---|---|
| HL | 0 |

### Explanation

This function performs no operation in TurboDOS. (Under CP/M, it returns the address of the memory-resident allocation vector for the current disk.)

### C-Function 28

**Write Protect Disk**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 28 |

### Explanation

The Write Protect Disk function marks the current (default) disk drive as read-only, preventing any program from writing to the disk. C-function 37 (Reset Drive) must be used to enable writes to the disk once again.

Unlike CP/M, TurboDOS does not re-enable writing after warm-start, C-function 0 (System Reset), or C-function 13 (Reset Disk System). Consequently, write-protection of a disk drive is not nearly so temporary as it is in CP/M.

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 29

**Get Read-Only Vector**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 29 |

**Returned Value**

| Register | Value |
|---|---|
| HL | read-only vector |

### Explanation

The Get Read-Only Vector function returns a 16-bit vector in register HL containing a one-bit for each disk drive that is write- protected, and a zero-bit for each drive that is not. The least significant bit corresponds to drive A, and the most significant bit to drive P.

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 30

**Set File Attributes**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 30 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if file not found or in-use |

### Explanation

The Set File Attributes function searches the directory for the file specified by the FCB drive, name, and type fields (bytes 0 through 11) and the current user number, and updates the file attributes in the directory from those in the FCB. (File attributes are stored in the high-order bit of FCB bytes 1-4 and 9-11.)

In addition, if FCB interface attribute f6 is set, this function updates the last record byte count of the file. The count is obtained from the current record field (byte 32) of the FCB, and stored in the spec1 field (byte 13) of each directory entry.

A program may set attributes on a file that it has open, in which case a close is performed implicitly before the attributes are set. However, a program is not permitted to set attributes on a file that another process has open.

### C-Function 31

**Get DPB Address**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 31 |

**Returned Value**

| Register | Value |
|---|---|
| HL | DPB address |

### Explanation

The Get DPB Address function causes TurboDOS to construct a CP/M-style Disk Parameter Block (DPB) for the current drive, and to return its memory address in register HL.

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 32

**Get/Set User Number**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 32 |
| E | -1 to get user number<br>0-31 to set user number |

**Returned Value**

| Register | Value |
|---|---|
| A | user number 0-31 |

### Explanation

The Get/Set User Number function can be used either to set or to return the current user number. If the value -1 (0FFH) is passed in register E, this function returns the current user number in register A. If some other value is passed in register E and if the caller is a privileged log-on, this function sets the current user number to the specified value (modulo 32). A request to set the current user number from a non-privileged log-on is ignored.

### C-Function 33

**Read Random**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 33 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>1 if reading unwritten data<br>3 if error changing extents<br>4 if reading unwritten extent<br>6 if random record number invalid |

### Explanation

The Read Random function reads one or more consecutive 128-byte records from a file into memory starting at the current DMA address. The number of records to be read (up to 128) is determined by C-function 44 (Set Multi- Sector Count). The default is one record.

The first record to be read is specified by a 20-bit random record number obtained from the FCB random record field (bytes 33 through 35). The given FCB must have been previously opened by an Open (15) or Make (22) C-function.

This function sets the FCB extent and current record fields to correspond with the record that was read. Unlike C-function 20 (Read Sequential), however, it does not increment the current record field after reading. Thus, if the Read Random function is followed by a Read Sequential or Write Sequential, the same record is re-accessed.

### C-Function 34

**Write Random**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 34 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>2 if disk full or write-protected<br>3 if error changing extents<br>5 if no directory space<br>6 if random record number invalid<br>8 if writing locked record |

### Explanation

The Write Random function writes one or more consecutive 128-byte records of a file from memory starting at the current DMA address. The number of records to be written (up to 128) is determined by C-function 44 (Set Multi-Sector Count). The default is one record.

The first record to be written is specified by a 20-bit random record number obtained from the FCB random record field (bytes 33 through 35). The given FCB must have been previously opened by an Open (15) or Make (22) C-function.

This function sets the FCB extent and current record fields to correspond with the record that was written. Unlike C-function 21 (Write Sequential), however, it does not increment the current record field after writing. Thus, if the Write Random function is followed by a Read Sequential or Write Sequential, the same record is re-accessed.

### C-Function 35

**Compute File Size**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 35 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if file not found |

### Explanation

The Compute File Size function searches the directory for the file specified by the FCB drive, name, and type fields (bytes 0 through 11). If the file is found, this function sets the FCB random record field (bytes 33 through 35) to a value one greater than the record number of the last record in the file. Thus, a succeeding Write Random function (34) will append an additional record at the end of the file.

In TurboDOS, the Compute File Size function returns the correct result whether the file is open or closed.

### C-Function 36

**Set Random Record**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 36 |
| DE | FCB address |

### Explanation

The Set Random Record function returns the current file position of an open file in the random record field (bytes 33-35) of the FCB. (The file position is determined from the values of the FCB extent, spec2, and current record fields.) Since the Read Sequential (20) and Write Sequential (21) functions do not update the random record field of the FCB, this function is useful when switching from sequential to random access.

### C-Function 37

**Reset Drive**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 37 |
| DE | reset vector |

### Explanation

The Reset Drive function write-enables the disk drives specified by the 16-bit reset vector passed in register DE. The reset vector contains a one-bit for each disk drive that is to be write-enabled, and a zero-bit for each drive that is not. The least significant bit corresponds to drive A, and the most significant bit to drive P.

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 40

**Write Random with Zero Fill**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 40 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>2 if disk full or write-protected<br>3 if error changing extents<br>5 if no directory space<br>6 if random record number invalid<br>8 if writing locked record |

### Explanation

The Write Random with Zero Fill function is implemented in TurboDOS as a synonym for Write Random (C-function 34).

### C-Function 42

**Lock Record**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 42 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>1 if positioning to unwritten data<br>3 if error changing extents<br>4 if positioning to missing extent<br>6 if random record number invalid<br>8 if locked by another process |

### Explanation

The Lock Record function attempts to obtain a lock on one or more consecutive records, starting with the 20-bit random record number obtained from FCB random record field (bytes 33 through 35). The number of records locked (up to 128) is determined by C-function 44 (Set Multi-Sector Count). The default is one record. The given FCB must have been previously opened in shared mode. If the file is not open in shared mode, this function performs no operation and returns A=0.

The file is positioned to the specified record, unless compatibility flag bit 3 (logical) is set or the file is a FIFO. If the record is already locked by another process, this function either suspends or returns an error (A=8) depending on the setting of compatibility flag bit 6 (suspend).

If the FCB random record field is set to the 24-bit value 0FFFFFFH, then this function attempts to obtain an all-inclusive lock (on all records of the file at once). In this case, no positioning is performed.

### C-Function 43

**Unlock Record**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 43 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>1 if positioning to unwritten data<br>3 if error changing extents<br>4 if positioning to missing extent<br>6 if random record number invalid |

### Explanation

The Unlock Record function unlocks one or more consecutive records, starting with the 20-bit random record number obtained from FCB random record field (bytes 33 through 35). The number of records unlocked (up to 128) is determined by C-function 44 (Set Multi-Sector Count). The default is one record. Attempting to unlock a record which was not previously locked does not return an error. The given FCB must have been previously opened in shared mode. If the file is not open in shared mode, this function performs no operation and returns a successful result.

The file is positioned to the specified record, unless compatibility flag bit 3 (logical) is set or the file is a FIFO.

If the FCB random record field is set to the 24-bit value 0FFFFFFH, then this function releases any all-inclusive lock on the file, but does not affect any individual record locks. In this case, no positioning is performed.

### C-Function 44

**Set Multi-Sector Count**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 44 |
| E | number of records (1-128) |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 |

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
| C | 46 |
| E | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 |

### Explanation

The Get Disk Free Space function determines the amount of free space on the specified disk drive. It returns a 24-bit binary value (the number of free 128-byte records) as a three byte quantity stored at the current DMA address, least significant byte first.

### C-Function 47

**Chain to Program**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 47 |
| E | 0 to revert to original disk/user<br>-1 to retain current disk/user |

### Explanation

The Chain to Program function provides a means of chaining from one program to another. The calling program must place a valid TurboDOS command line, terminated by a null byte, in the Base Page record buffer starting at location 0080H. This function terminates the calling program, and then executes the command line. The commands are echoed to the console as they are executed, unless the command line starts with a command separator (backslant) character.

If E = 0, the current disk and current user number reverts to what it was when the calling program was originally loaded into the TPA (the normal warm-start procedure). If E = -1, however, the current disk and current user number at the time of call is retained.

### C-Function 104

**Set Date and Time**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 104 |
| DE | date/time packet address |

### Explanation

The Set Date and Time function sets the system date and time. The address of a four- byte date/time packet is passed in DE. The date/time packet has the following structure:

| Offset | Description |
|---|---|
| 0-1 | Date, represented as a 16-bit<br>Julian date with 0000H corresponding to 31 December 1977. |
| 2 | Hours, represented as two binary coded decimal (BCD) digits |
| 3 | Minutes, represented as two binary coded decimal (BCD) digits |

Seconds are set to zero.

### C-Function 105

**Get Date and Time**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 105 |
| DE | date/time packet address |

**Returned Value**

| Register | Value |
|---|---|
| A | seconds (two BCD digits) |

### Explanation

The Get Date and Time function returns the system date and time in a four-byte date/time packet whose address is passed in DE. The date/time packet has the following structure:

| Offset | Description |
|---|---|
| 0-1 | Date, represented as a 16-bit<br>Julian date with 0000H corresponding to 31 December 1977. |
| 2 | Hours, represented as two binary coded decimal (BCD) digits |
| 3 | Minutes, represented as two binary coded decimal (BCD) digits |

Seconds are returned in register A, represented as two binary coded decimal (BCD) digits.

### C-Function 107

**Return Serial Number**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 107 |
| DE | address of 6-byte S/N field |

### Explanation

The Return Serial Number function returns the CP/M serial number in the 6-byte field whose address is passed in DE. Under TurboDOS, this function always returns six zero bytes.

NOTE: This function is supported only if the optional module CPMSUP is included during TurboDOS system generation.

### C-Function 108

**Get/Set Program Return Code**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 108 |
| DE | 0FFFFH (if get)<br>program return code (if set) |

**Returned Value**

| Register | Value |
|---|---|
| HL | program return code (if get) |

### Explanation

The Get/Set Program Return Code function provides a means for one program to pass a 16-bit value to another program. For example, this function can be used to advantage in connection with C-function 47 (Chain to Program).

If register DE is set to 0FFFFH, then this function interrogates the program return code and returns it in register HL. Otherwise, this function sets the program return code to the value passed in register DE.

### C-Function 110

**Get/Set Program Output Delimiter**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 110 |
| DE | 0FFFFH (if get), or |
| E | output delimiter (if set) |

**Returned Value**

| Register | Value |
|---|---|
| A | output delimiter (if get) |

### Explanation

The Get/Set Output Delimiter function can be used to set or interrogate the output delimiter used by C-function 9 (Print String). Whenever a program is loaded into the TPA, the output delimiter is initialized to the dollar sign $ character.

If register DE is set to 0FFFFH, then this function interrogates the current output delimiter and returns it in register A. Otherwise, this function sets the output delimiter to the value passed in register E.

### C-Function 111

**Print Block**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 111 |
| DE | CCB address |

### Explanation

The Print Block function displays a string of characters on the console screen. The string may be of any length, and is defined by a Character Control Block (CCB) whose address is passed in register DE. The CCB is four bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | starting address of string |
| 2-3 | byte-length of string |

Horizontal tabs are expanded into multiple spaces, based upon tab stops at every eighth column.

### C-Function 112

**List Block**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 112 |
| DE | CCB address |

### Explanation

The List Block function sends a string of characters to be printed according to the current print routing. The string may be of any length, and is defined by a Character Control Block (CCB) whose address is passed in register DE. The CCB is four bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | starting address of string |
| 2-3 | byte-length of string |

Horizontal tabs are not expanded.

### C-Function 134

**Make Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 134 |
| DE | QD address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if cannot make queue |

### Explanation

The Make Queue function emulates the creation of an MP/M queue defined by a Queue Descriptor (QD) whose address is passed in register DE. The QD has the following structure:

| Offset | Description |
|---|---|
| 0-1 | zeroes (internal use) |
| 2-9 | queue name in ASCII (8 chars) |
| 10-11 | message length |
| 12-13 | maximum number of messages |

This function causes TurboDOS to create a RAM FIFO having the given queue name (mapped to upper case) and type ".QUE" on the system disk (patch QUEDRV to change) under user 0 with the "global" attribute. Any file with the same name is deleted. Within the FIFO, the message length is rounded up to the next multiple of 128 bytes (and must not exceed 256 bytes if accessed from a banked TPA). The maximum number of messages must not exceed the capacity of a RAM FIFO (16,256 bytes) and is rounded down as necessary.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 135

**Open Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 135 |
| DE | QPB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if cannot open queue |

### Explanation

The Open Queue function opens an emulated MP/M queue. The queue is defined by a Queue Parameter Block (QPB) whose address is passed in register DE. The QPB is 12 bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | queue pointer |
| 2-3 | buffer address |
| 4-11 | queue name in ASCII (8 chars) |

This function causes TurboDOS to open a RAM FIFO having the given queue name (mapped to upper case) and type ".QUE" as previously created by Make Queue (C-function 134). The Open Queue function fills in the "queue pointer" field of the QPB, and ignores the "buffer address" field.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 136

**Delete Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 136 |
| DE | QPB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if cannot delete queue |

### Explanation

The Delete Queue function deletes an emulated MP/M queue. The queue is defined by a Queue Parameter Block (QPB) whose address is passed in register DE. The QPB is 12 bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | queue pointer |
| 2-3 | buffer address |
| 4-11 | queue name in ASCII (8 chars) |

The QPB must have been previously opened with Open Queue (C-function 135) so that the QPB "queue pointer" field is valid. The Delete Queue function causes TurboDOS to close the queue and delete the associated RAM FIFO. The "buffer address" and "queue name" fields of the QPB are ignored.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 137

**Read Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 137 |
| DE | QPB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if queue not open |

### Explanation

The Read Queue function reads a message from an emulated MP/M queue. The queue is defined by a Queue Parameter Block (QPB) whose address is passed in register DE. The QPB is 12 bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | queue pointer |
| 2-3 | buffer address |
| 4-11 | queue name in ASCII (8 chars) |

The QPB must have been previously opened with Open Queue (C-function 135) so that the QPB "queue pointer" field is valid. The Read Queue function reads a message from the queue into memory starting at the "buffer address" specified in the QPB. If the queue is empty, the calling program is suspended until a message becomes available. The "queue name" field of the QPB is ignored.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 138

**Conditional Read Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 138 |
| DE | QPB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if queue empty or not open |

### Explanation

The Conditional Read Queue function reads a message from an emulated MP/M queue. The queue is defined by a Queue Parameter Block (QPB) whose address is passed in register DE. The QPB is 12 bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | queue pointer |
| 2-3 | buffer address |
| 4-11 | queue name in ASCII (8 chars) |

The QPB must have been previously opened with Open Queue (C-function 135) so that the QPB "queue pointer" field is valid. The Conditional Read Queue function reads a message from the queue into memory starting at the "buffer address" specified in the QPB. If the queue is empty, the function returns immediately with a failure indication (A=-1). The "queue name" field of the QPB is ignored.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 139

**Write Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 139 |
| DE | QPB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if queue not open |

### Explanation

The Write Queue function writes a message to an emulated MP/M queue. The queue is defined by a Queue Parameter Block (QPB) whose address is passed in register DE. The QPB is 12 bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | queue pointer |
| 2-3 | buffer address |
| 4-11 | queue name in ASCII (8 chars) |

The QPB must have been previously opened with Open Queue (C-function 135) so that the QPB "queue pointer" field is valid. The Write Queue function writes a message to the queue from memory starting at the "buffer address" specified in the QPB. If the queue is full, the calling program is suspended until space becomes available in the queue. The "queue name" field of the QPB is ignored.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 140

**Conditional Write Queue**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 140 |
| DE | QPB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if queue full or not open |

### Explanation

The Conditional Write Queue function writes a message to an emulated MP/M queue. The queue is defined by a Queue Parameter Block (QPB) whose address is passed in register DE. The QPB is 12 bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | queue pointer |
| 2-3 | buffer address |
| 4-11 | queue name in ASCII (8 chars) |

The QPB must have been previously opened with Open Queue (C-function 135) so that the QPB "queue pointer" field is valid. The Conditional Write Queue function writes a message to the queue from memory starting at the "buffer address" specified in the QPB. If the queue is full, the function returns immediately with a failure indication (A=-1). The "queue name" field of the QPB is ignored.

NOTE: This function is supported only if the optional modules QUEMGR and MPMSUP are included during TurboDOS system generation.

### C-Function 141

**Delay**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 141 |
| DE | tick count |

### Explanation

The Delay function causes the calling process to be suspended for the period of time specified by the tick count passed in register DE. A system "tick" is an implementation-dependent time interval, usually 1/50 or 1/60 of a second. The actual delay may vary from the requested tick count by plus or minus one tick.

If the specified tick count is zero, then the calling program is suspended only long enough to allow any other ready processes to run (a so-called "courtesy" dispatch).

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

### C-Function 142

**Dispatch**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 142 |

### Explanation

The Dispatch function causes the calling process to be suspended only long enough to allow any other ready processes to run (a so- called "courtesy" dispatch).

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

### C-Function 143

**Terminate**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 143 |

### Explanation

The Terminate function terminates the calling program ("warm-start"). It is honored for transient programs only, and is equivalent to System Reset (C-function 0).

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

### C-Function 152

**Parse Filename**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 152 |
| DE | PFCB address |

**Returned Value**

| Register | Value |
|---|---|
| HL | 0 if successful and end of line<br>0FFFFH if error while parsing<br>delimiter address otherwise |
| DE | delimiter address |

### Explanation

The Parse Filename function parses an ASCII file specification into FCB format. The function is called with the address of a Parse Filename Control Block (PFCB) in DE. The PFCB is four bytes long, and has the following structure:

| Offset | Description |
|---|---|
| 0-1 | address of ASCII input string |
| 2-3 | address of destination FCB |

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

The FCB drive, name, and type fields (bytes 0 through 11) are initialized according to the parsed file specification. FCB bytes 12 and 14 are zeroed. In the absence of a user number prefix, FCB bytes 13 and 15 are also zeroed. If the file specification includes a user number prefix, however, FCB byte 13 is set to the given user number, and FCB byte 15 is set to -1 (0FFH).

### C-Function 153

**Get Console Number**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 153 |

**Returned Values**

| Register | Value |
|---|---|
| A | console number |

### Explanation

The Get Console Number function returns a console number in register A. The console number is constructed by taking the network node number from the first entry of the circuit assignment table (CKTAST), adding a constant (RCNOFF, default 0), and masking with another constant (RCNMSK, default 0FFH). The resulting console number should be unique in most simple (one circuit) networks.

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

### C-Function 155

**Get Date and Time**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 155 |
| DE | date/time packet address |

### Explanation

The Get Date and Time function returns the system date and time in a five-byte date/time packet whose address is passed in DE. The date/time packet has the following structure:

| Offset | Description |
|---|---|
| 0-1 | Date, represented as a 16-bit<br>Julian date with 0000H corresponding to 31 December 1977. |
| 2 | Hours, represented as two binary coded decimal (BCD) digits |
| 3 | Minutes, represented as two binary coded decimal (BCD) digits |
| 4 | Seconds, represented as two binary coded decimal (BCD) digits |

This is a variation of C-function 105, with seconds returned in the packet rather than in a register.

### C-Function 159

**Detach List Device**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 159 |

### Explanation

> **Update (TurboDOS 1.43 release bulletin):** This MP/M function is now supported. It performs exactly the same function as T-function 28 (Signal End-of-Print). Its purpose is to improve spooled printing with certain applications written in RM-COBOL.

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

### C-Function 160

**Set List**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 160 |
| E | list device number (0-15) |

### Explanation

The Set List function saves the list device number passed in register E for use by a subsequent Conditional Attach List (C-function 161).

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

### C-Function 161

**Conditional Attach List**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 161 |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 |

### Explanation

The Conditional Attach List function sets the current printer number or queue number to the device specified in a prior Set List (C-function 160). The print mode (direct, spooled, console) and spool drive are not affected. See T-function 27 (Get/Set Print Mode).

NOTE: This function is supported only if the optional module MPMSUP is included during TurboDOS system generation.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
