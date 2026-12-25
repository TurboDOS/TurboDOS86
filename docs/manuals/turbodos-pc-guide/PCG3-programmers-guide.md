[TurboDOS/PC 1.0 Guide](README.md)

# Chapter 3: Programmer's Guide

This section is intended for the assembly- language programmer interested in writing PC applications to be used with TurboDOS/PC. It describes the TurboDOS/PC program interface, the implementation of sub-directories on remote disks, and certain limitations that may be important to programmers.

### Program Interface

For the most part, TurboDOS/PC is invisible to applications, and supports all MS-DOS operating system calls in a fully transparent fashion. However, it does provide the additional capability for application programs to invoke most disk- and print-oriented TurboDOS C-functions and T-functions.

TurboDOS functions are invoked by executing an INT 0x21 instruction with register AX set to 0xFF00 (for C-functions) or 0xFF01 (for T- functions). The function number is passed in register CL and the function arguments are passed in other registers, following normal TurboDOS register conventions.

Disk-oriented TurboDOS functions apply only to remote drives, and return an error code (AL=0xFF) if an attempt is made to use them for local drives. Don't forget to set up current disk, current user number, and current DMA segment and offset; under TurboDOS/PC these values all default to zero.

In T-function 27 (Get/Set Print Mode), print mode 2 means "local" (instead of "console"). C-function 5 (List Output) and T-functions 28 (Signal End-of-Print) and 31 (Flush List Buffer) perform no operation if the current print mode is "local" or "offline".

The following tables list all C-functions and T-functions supported by TurboDOS/PC. For more detail, see _TurboDOS Programmer's Guide_.

### C-Function Summary

The following C-functions are supported by TurboDOS/PC. Call via INT 0x21 with register AX set to 0xFF00.

| CL= | C-Function Name | Arguments Passed | Values Returned |
|---|---|---|---|
| 5 | List Output | DL = char | - |
| 14 | Select Disk | DL = drive (0=A) | - |
| 15 | Open File | DS:DX = &FCB | AL = (-1 if err) |
| 16 | Close File | DS:DX = &FCB | AL = (-1 if err) |
| 17 | Search for First | DS:DX = &FCB | AL = (-1 if err) |
| 18 | Search for Next | - | AL = (-1 if err) |
| 19 | Delete File | DS:DX = &FCB | AL = (-1 if err) |
| 20 | Read Sequential | DS:DX = &FCB | AL = (NZ if err) |
| 21 | Write Sequential | DS:DX = &FCB | AL = (NZ if err) |
| 22 | Make File | DS:DX = &FCB | AL = (-1 if err) |
| 23 | Rename File | DS:DX = &FCB | AL = (-1 if err) |
| 25 | Return Current Disk | - | AL = drive (0=A) |
| 26 | Set DMA Address | DS:DX = &DMA | - |
| 30 | Set File Attributes | DS:DX = &FCB | AL = (-1 if err) |
| 32 | Get/Set User Number | DL = -1<br>DL = user number | AL = user number<br>- |
| 33 | Read Random | DS:DX = &FCB | AL = (NZ if err) |
| 34 | Write Random | DS:DX = &FCB | AL = (NZ if err) |
| 35 | Compute File Size | DS:DX = &FCB | AL = (-1 if err) |
| 36 | Set Random Record | DS:DX = &FCB | - |
| 42 | Lock Record | DS:DX = &FCB | AL = (NZ if err) |
| 43 | Unlock Record | DS:DX = &FCB | AL = (NZ if err) |
| 51 | Set DMA Base | DX = DMA base para | - |
| 52 | Get DMA Address | - | ES:BX = DMA addr |

### T-Function Summary

The following T-functions are supported by TurboDOS/PC. Call via INT 0x21 with register AX set to 0xFF01.

| CL= | T-Function Name | Arguments Passed | Values Returned |
|---|---|---|---|
| 0 | Reset O/S | - | - |
| 9 | Set Date and Time | BX = Julian date<br>DH = hours<br>DL = minutes<br>CH = seconds | - |
| 10 | Get Date and Time | - | BX = Julian Date<br>DH = hours<br>DL = minutes<br>CH = seconds<br>CL = tick count |
| 11 | Rebuild Disk Map | DL = drive (A=0) | AL = 0/-1 |
| 19 | Get Alloc Info | DL = drive (0=A) | AL = block size<br>CL = dir blocks<br>DX = free blocks<br>BX = tot. blocks |
| 20 | Get Physical Info | DL = drive (0=A) | AL = sector size<br>CX = res. tracks<br>DX = tot. tracks<br>BX = sectors/trk |
| 21 | Get/Set Drv Status | DL = drive (0=A)<br>DH = 0 (set R/W)<br>DH = 1 (set R/O)<br>DH = -1 (get) | AL = 0/-1<br>BL = -1 if ready<br>BH = -1 if R/O |
| 23 | Set Buffer Params | DH = # of buffers<br>DL = buffer size | - |
| 24 | Get Buffer Params | - | AL = mem. size<br>BH = # buffers<br>BL = buffer size |
| 25 | Lock/Unlock Drive | DL = drive (0=A)<br>DH = 0 (unlock)<br>DH = -1 (lock) | AL = 0/-1 |
| 26 | Flush/Free Buffers | DL = drive (0=A)<br>DH = subfunctions | - |
| 27 | Get/Set Print Mode | DL = print mode<br>DH = printer/queue<br>CH = spool drive | AL = spool drive<br>BH = prntr/queue<br>BL = print mode |
| 28 | Signal End-of-Print | - | - |
| 29 | Get/Set Despool Mod | DL = despool mode<br>DH = queue assgnmt<br>CH = printer | AL = 0/-1 |
| 30 | Queue a Print File | DS:DX = &FCB<br>BH = print queue<br>BL = user#/delete | AL = 0/-1 |
| 31 | Flush List Buffer | - | - |
| 33 | Remote Console I/O | DL = 0/char<br>DH = -1 to attach | AL = 0/1/-1 |
| 41 | User-Defined Fcn | CH = net routing<br>BX & DX userdef | AL,BX-DX userdef |
| 42 | Reorg Disk Dir | DL = drive (0=A) | AL = 0/-1 |

### Implementation of Sub-Directories

Starting with version 2.00, MS-DOS supports UNIX-type sub-directories. When the user creates a new sub-directory by means of the MKDIR command or the corresponding MS-DOS function call, MS-DOS creates three new directory entries:

1. An entry in the parent directory under the name of the new sub-directory and pointing to the new sub-directory.

2. An entry in the new sub-directory under the name "." pointing to the new sub- directory itself.

3. An entry in the new sub-directory under the name ".." pointing to the parent directory.

When the user creates a new sub-directory on a remote disk, TurboDOS/PC emulates the action of MS-DOS by creating three new directory entries as above. These entries appear in the TurboDOS disk directory as empty read-only files flagged with a special attribute (f2) to indicate that they represent MS-DOS sub-directories. The spec1 byte (offset 13) of the directory entry specifies the user number to which the entry "points".

### Known Limitations

The following limitations of TurboDOS/PC should be carefully noted by programmers and implementors:

1. TurboDOS/PC has been tested extensively on the IBM Personal Computer under DOS versions 1.10, 2.00, 2.11, and 3.00 as supplied by IBM. It should work properly with any MS-DOS version 1.xx, 2.xx, or 3.0x (except possibly for very early 1.0x versions that were plagued with problems).

2. TurboDOS/PC interfaces with the TurboDOS network stricly on a request-only basis. It provides no capability for the PC to be a network file- or print-server.

3. Remote files are not date/time stamped. Applicable MS-DOS functions return file date/time fields zero-filled. When used on a remote drive, the DIR command displays the date/time fields as blank.

4. MS-DOS versions 2.00 and beyond allow console I/O to be redirected to a file. If console I/O is redirected to a remote disk file, however, only UNIX-style (handle-oriented) I/O functions are redirected properly by TurboDOS/PC; CP/M- style console I/O functions (1-12) are not redirected. Consequently, redirection to a remote file works properly for all internal MS-DOS commands, but may not work for some external commands and transient programs that use CP/M-style console I/O.

5. TurboDOS/PC interfaces with TurboDOS version 1.40 and later. It does not work with earlier versions of TurboDOS because the format of network messages changed starting with version 1.40.

6. TurboDOS/PC allows a maximum of 20 file handles and 32 remote files to be open concurrently in each PC. If 32 remote files are open, a request to open or create an additional remote file causes the least recently used remote file not attached to an active file handle to be closed automatically. Program termination causes all remote files to be closed automatically.

7. The MS-DOS file attributes "hidden" and "system" are not supported for remote files. The other MS-DOS file attributes ("read-only", "volume-id", "directory", and "archive") are all supported.

8. It is not possible to move a remote file to a different sub-directory using MS- DOS function 86.

9. MS-DOS makes use of "wildcard" directory searches much more often than TurboDOS. Such searches must be performed linearly and cannot be optimized by hashing. Consequently, TurboDOS/PC tends to perform poorly with remote disks that have very large directory areas. In the case of a large fixed disk, it may be advantageous to use multiple partitions rather than one large directory area.

### Programs and TPCRDR

> **Update (TurboDOS86):** This part describes TPCRDR, which is not in TurboDOS/PC 1.08. See Chapter 5.

TPCRDR is a network redirector: it answers the functions of interrupt 0x2F with AH = 0x11, through which MS-DOS passes on the file operations of network drives. A program uses the normal MS-DOS functions and needs no change. The TurboDOS C-functions and T-functions of this section, called with AX = 0xFF00 or 0xFF01, are available with TPCRDR, too. They work in the root directory of the drives that TPCRDR connected.

TPCRDR turns each operation into the network messages that TurboDOS/PC 1.08 sends:

| Operation | TurboDOS functions |
|---|---|
| Open | T-function 44, with the sharing mode |
| Create | C-function 19, then T-function 45 |
| Read | C-function 33, up to 128 records for each request |
| Write | C-function 34, then T-function 48 for the exact length |
| Close | C-function 16 |
| Delete | C-function 19 |
| Rename | C-function 23, in the same directory |
| Set attributes | C-function 30 |
| Search | C-functions 17 and 18 |
| Free space | T-function 19 |
| Lock, unlock | T-functions 46 and 47 |

On tdfsd drives and FAT drives, it uses the user-defined module FATDIR (T-function 41) for directories, searches, attributes, and renaming. There, DOS-function 56 hex can also move a file to a different directory of the same drive. See the _TurboDOS 1.4 8086 Programmer's Guide_ for a description of FATDIR.

For programmers, these points are important:

1. DOS-function 5C hex (Lock/Unlock File) returns error 21 hex if another PC has locked any part of the region. The region is extended to whole records of 128 bytes. DOS-function 68 hex (Commit File) does nothing, too: each write has already been sent to the server when it returns.

2. The sharing mode of DOS-function 3D hex is observed by the server. In compatibility mode, a file that is opened for reading denies writing to others, and a file that is opened for writing denies both.

3. DOS-function 57 hex returns the date 1-01-80 for an open remote file. A date that you set is not kept.

4. The 25th remote file opened at the same time is refused with error 4 (too many open files).

### MS-DOS 3.1 File Sharing and Record Locks

> **Update (TurboDOS 1.43 release bulletin):** TurboDOS/PC 1.08 supports the following file-sharing and record-locking extensions introduced in MS-DOS 3.1. TurboDOS/PC 1.08 must be installed together with TurboDOS 1.43; neither works correctly with earlier versions of the other. For full details of these functions, see the _Microsoft MS-DOS 3.1 Programmer's Reference Manual_. Functions marked ‡ were introduced before this release.

**DOS-function 3D hex (Open a File) ‡**

This function now takes an open-mode byte in register AL that specifies both access mode and sharing mode:

| Bit | 7 | 6 5 4 | 3 | 2 1 0 |
|---|---|---|---|---|
| Field | I | S | R | A |

- I = inheritance flag
- S = sharing mode: 0 = compatibility, 1 = deny read/write, 2 = deny write, 3 = deny read, 4 = deny none
- R = reserved (ignored)
- A = access mode: 0 = read, 1 = write, 2 = read/write

The access mode declares how the calling program intends to access the file. The sharing mode declares the restrictions the calling program wishes to place on access by other programs.

**DOS-function 59 hex (Get Extended Error) ‡**

This function may be called after any other function that returns an error. It returns:

| Register | Value |
|---|---|
| AX | extended error code |
| BH | error class |
| BL | suggested action |
| CH | locus |

**DOS-function 5C hex (Lock/Unlock File) ‡**

This function locks or unlocks any contiguous region of a file, defined by byte-offset and byte-length.

| Register | Value |
|---|---|
| AH | 5C hex |
| AL | 0 to lock, 1 to unlock |
| BX | file handle |
| CX:DX | byte-offset of region |
| SI:DI | byte-length of region |

When locking, an error is returned if the lock could not be secured. When unlocking, the region must be exactly the same as the region specified in a previous lock request.

---

_Copyright 1985 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
