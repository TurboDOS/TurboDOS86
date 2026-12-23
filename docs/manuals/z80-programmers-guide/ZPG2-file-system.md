[TurboDOS 1.4 Z80 Programmer's Guide](README.md)

# Chapter 2: File System

### FILE  SYSTEM

This section describes the TurboDOS file system in detail. It covers the structure of disks and files, the facilities provided to manage files, and the procedures for calling these facilities from application programs.

### Disk Capacity

The TurboDOS file system can support up to sixteen logical drives per processor, identified by the letters A through P. Drives may be local to the processor, or may be attached to another processor and accessed by means of networking.

TurboDOS accomodates any combination of drives from mini-floppies to large hard disks in excess of a gigabyte. Allocation block size may be chosen individually for each drive, and affects maximum drive capacity as follows:

| Alloc. Block Size | Max. Drive Capacity |
|---|---|
| 1K | 256 Kilobytes |
| 2K | 128 Megabytes |
| 4K | 256 Megabytes |
| 8K | 512 Megabytes |
| 16K | 1,024 Megabytes |

Because these limits are so big, it is almost never necessary to partition a physical drive into smaller logical drives under TurboDOS. However, such partitioning is sometimes done for user convenience when using large fixed disks.

For maximum capacity and performance, floppy disks used with TurboDOS are generally formatted with large sector sizes (512 or 1024 bytes), no interleave, and no reserved tracks. However, TurboDOS also accomodates standard CP/M floppy disk formats.

### Disk Organization

Each disk is organized into five areas:

```
 _____________________
|_                   _|
|_                   _|
|_                   _|
|_                   _|
|_   File Storage    _|
|_                   _|
|_                   _|
:_                   _:
|_                   _|
|_____________________|
|                     |
|      Directory      |
|_____________________|
|    Allocation Map   |
 _____________________
|     Volume Label    |
 _____________________
|   Reserved Tracks   |
 _____________________
```

Reserved tracks are required by certain hardware configurations to support cold-start, but are not otherwise used by TurboDOS. The volume label permits a name to be given to each disk. The allocation map contains one bit for each allocation block on the disk, and is used by TurboDOS to keep track of which disk blocks are occupied and which are free. The directory is a table of contents which identifies all files stored on the disk. The remainder of the disk (most of it) is available for file storage.

CP/M does not maintain a volume label or allocation map on the disks it creates. When a CP/M disk is first accessed by TurboDOS, the first few CP/M directory entries are automatically relocated to the end of the directory in order to make room for the label and map. When a TurboDOS disk is accessed by CP/M, the label and map appear to be ordinary deleted directory entries. Thus, disks can be moved freely between CP/M and TurboDOS in spite of the differences in organization.

### Directory Formats

TurboDOS supports two alternative directory formats: linear and hashed. A flag bit in the volume label indicates which format is in use on a particular disk.

The standard linear format is compatible with CP/M, and is searched sequentially. Consequently, look-up speed deteriorates with increasing directory size, and can get painfully slow on large disks with many files.

The optional hashed directory format uses a hashing algorithm to make look-up in large directories much faster. A hashed directory may be used on any disk, but is especially suited for use on hard disks with many files. Hashed directories are _not_ media-compatible with CP/M, but may be converted to linear format whenever exporting to CP/M is needed.

Whether the directory is linear or hashed, searches involving "wild cards" have to be done linearly. Such wild-card searches are typically slower if the directory is hashed.

### File Organization

A file contains a sequence of 128-byte records, and may be up to 134 megabytes (1,048,576 records) long. The records of a file may be read and written sequentially or randomly (by relative record number). Up to 128 records (16K) may be read or written in a single operation. A file may be extended by writing beyond the end of file. TurboDOS automatically allocates disk space when a file is extended, and deallocates it when a file is deleted.

Text files are in ASCII with a RETURN (0DH) and LINEFEED (0AH) at the end of each line of text. Text lines are variable length and may span records. The end of a text file is marked by the character SUB (1AH).

### File Operations

About half of the C-functions supported by TurboDOS are connected with the file system. These functions support the operations needed to manipulate files, directories, and disks.

The following functions provide the basic facilities for sequential file access:

| C-Fcn | Function Name |
|---|---|
| 15 | Open File |
| 16 | Close File |
| 20 | Read Sequential |
| 21 | Write Sequential |
| 22 | Make File |

These additional functions are necessary to support random access and file sharing:

| C-Fcn | Function Name |
|---|---|
| 33 | Read Random |
| 34 | Write Random |
| 35 | Compute File Size |
| 36 | Set Random Record |
| 42 | Lock Record |
| 43 | Unlock Record |

Directory functions include:

| C-Fcn | Function Name |
|---|---|
| 17 | Search for First |
| 18 | Search for Next |
| 19 | Delete File |
| 23 | Rename File |
| 30 | Set File Attributes |

Drive-oriented functions are:

| C-Fcn | Function Name |
|---|---|
| 14 | Select Disk |
| 24 | Return Login Vector |
| 25 | Return Current Disk |
| 28 | Write Protect Disk |
| 29 | Get R/O Vector |
| 31 | Get DPB Address |
| 37 | Reset Drive |
| 46 | Get Free Space |

Finally, some other functions connected with the file system include:

| C-Fcn | Function Name |
|---|---|
| 13 | Reset Disk System |
| 26 | Set DMA Address |
| 32 | Set/Get User Number |
| 44 | Set Multi-Sector Count |
| 47 | Chain to Program |
| 152 | Parse Filename |

Each of these file system C-functions is described in detail later in this document.

### Naming Files

TurboDOS keeps track of files by name, maintaining a directory of files on each disk. A file is identified uniquely by four fields:

- user number (0-31)
- drive letter (A-P)
- file name (up to 8 characters)
- file type (up to 3 characters)

The user number specifies one of 32 logical file libraries on each disk. These libraries allow files to be conveniently segregated by user or application. Generally, user 0 is reserved for global files and user 31 is reserved for log-on security, leaving 1-30 for general use. If no user number is given, the current user number is assumed by default.

The drive letter specifies the disk on which the file is located. If no drive letter is given, the current drive is assumed by default.

The name and type fields are composed of ASCII characters. The file name may have up to eight characters, and the file type may have up to three. Shorter names and types are padded on the right with spaces.

It is suggested that file names and file types be composed from the upper-case letters A-Z and the digits 0-9. Actually, any ASCII characters may be used including lower-case letters, punctuation, and even non-printing control characters. However, such names may not be parsed correctly in commands nor displayed correctly in directories.

The question mark ? is a special wild-card character which may be used in file names and types to match any character in the corresponding position during directory searches.

### Special File Names

TurboDOS gives special meaning to two reserved file names. "$.DIR" refers to the directory area of a disk, while "$.DSK" refers to the entire contents of the physical disk volume (up to the maximum file size of 134 megabytes). These special files may be dumped, patched, or accessed like any ordinary file. However, access is restricted to privileged log-ons only.

### File Control Block

File-oriented C-functions and T-functions are always called with the address of a File Control Block (FCB) in the DE-register. The FCB is a data structure 33 bytes long (36 bytes for random access operations) organized as follows:

| Offset | Field | Description |
|---|---|---|
| 0 | drive | drive code (0-16):<br>0 -> current drive<br>1 -> drive A<br>2 -> drive B<br>:<br>16 -> drive P |
| 1-8 | name | file name in ASCII, padded on right with spaces, high-order bit of each byte reserved for attributes f1-f8 |
| 9-11 | type | file type in ASCII, padded on right with spaces, high-order bit of each byte reserved for attributes t1-t3 |
| 12 | extent | least significant five bits of extent number |

**File Control Block**

| Offset | Field | Description |
|---|---|---|
| 13 | spec1 | flag byte (Do Not Use) |
| 14 | spec2 | most significant eight bits of extent number |
| 15 | record count | number of records in current extent (0-128) |
| 16-31 | map | allocation map of current extent |
| 32 | current record | current record number (0-127) in current extent |
| 33-35 | random record | 20-bit record number (byte 33 is least significant) for randomaccess operations |

In general, the application program must initialize FCB bytes 0-12 before opening, making, or searching for a file. It must also zero FCB byte 32 before reading or writing a file sequentially from the beginning.

When a file is opened, TurboDOS fills FCB bytes 0-31 with information from the directory. Thereafter, the application program should not modify FCB bytes 0-31. When the file is closed, TurboDOS updates the directory with information from the FCB. A directory entry has the same structure as the first 32 bytes of an FCB. In a directory entry, however, byte 0 contains the user number 0-31 to which the file belongs, or the value 0E5H if the directory entry is not in use. Also, byte 13 may contain the exact byte count of the last record in the file.

### File Attributes

File attributes are stored in the high-order bits of the FCB name field bytes f1-f8 and type field bytes t1-t3, and are used to control how a file may be accessed:

| Attribute | Definition |
|---|---|
| f1 | FIFO file attribute |
| f2-f4 | undefined file attributes |
| f5-f8 | interface attributes |
| t1 | read-only file attribute |
| t2 | global file attribute |
| t3 | archived attribute |

The file attribute bits f1-f4 and t1-t3 are recorded in the directory, and may be set or cleared by means of C-function 30 (Set File Attributes). For a newly-created file, all attribute bits are initialized to zero. When a file is opened, its attributes are copied into the FCB. File attributes may also be interrogated by means of C-functions 17 and 18 (Search for First/Next).

The read-only attribute (t1) prevents a file from being written, deleted or renamed. The global attribute (t2) enables a file saved under user 0 to be accessed from any user number (it has no effect for files saved under non-zero user numbers). The archived attribute (t3) is used for incremental file backup, and is automatically cleared by TurboDOS whenever a file is written or renamed. The FIFO attribute (f1) causes a file to be accessed using a special "first-in first-out" access method (described later).

Attributes f2-f4 are undefined, and available to the user. Interface attribute bits f5-f8 cannot be used as file attributes; they specify options for certain C-functions.

### User Numbers

TurboDOS provides 32 file libraries on each disk corresponding to user numbers 0-31. Generally, user 0 is reserved for global files and user 31 is reserved for log-on security, leaving 1-30 for general use.

The current user number is established initially at log-on. For a non-privileged log- on, the user number remains unchanged until log-off. This restricts file access to the corresponding file library (plus global files under user 0). For a privileged log-on, the user number may be changed without restriction by means of C-function 32 (Set/Get User Number).

The current user number is treated as a prefix to file names, thereby allowing each disk directory to contain up to 32 libraries. Most directory functions (make, rename, delete, search, etc.) are restricted to the library corresponding to the current user number. However, files in the user 0 library which have the global file attribute may be opened from any user number. This permits commands, programs, and other common files to be shared by all users.

### File Sharing

In a multi-user TurboDOS system, it is possible for multiple users to access the same file at the same time. This can happen if the users are logged-on to the same user number, or accessing the same global file. TurboDOS supports interlocks to regulate such file sharing at the file or record level.

TurboDOS file sharing facilities are compatible with MP/M, but provide significant extensions to alleviate the most serious deficiencies in MP/M file sharing.

### File Locks

File-level interlocks are supported by means of four distinct modes of opening a file. The open mode is determined by FCB interface attributes f5-f6 when the file is opened or created. The four open modes are called exclusive, shared, read-only, and permissive.

A file opened in _exclusive_ mode is available to the opening process exclusively until it is closed, and may not be opened by any other process. A file cannot be opened in exclusive mode if the file is currently opened (in any mode) by another process.

A file may be opened in _shared_ mode by any number of processes simultaneously. All processes are allowed to read, write and extend the file. Record lock and unlock functions are honored only for file opened in shared mode.

A file may be opened in _read-only_ mode by any number of processes simultaneously. All processes are allowed to read the file, but not to write or extend it.

A file may be opened in _permissive_ mode by any number of processes simultaneously. All processes are allowed to read the file. If any process writes or extends the file, then that process gains an exclusive write-lock on the file, preventing any other process from writing to the file. The exclusive write- lock is released when the locking process closes the file.

In shared and permissive modes, if a process extends a file by adding new records at the end, these records become immediately accessible to other processes that also have the file open.

### Record Locks

Record-level interlocks are controlled by means of explicit locking and unlocking requests made by the application program. This allows concurrent update by multiple processes.

Record locks are by no means automatic, and require explicit cooperative participation by all updating programs. C-functions 42 (Lock Record) and 43 (Unlock Record) are honored only for files opened in the shared mode. Each program must lock a record before reading it, and must unlock the record after updating it.

If a program attempts to lock a record that is already locked by another process, the Lock Record function returns an error code and the program must try again until it is successful. Alternatively, the program can ask TurboDOS to suspend program execution automatically until the lock request can be satisfied.

To extend a shared file in a concurrent update environment, the extending program should first acquire a lock on record N+1 (where N is the last record in the file). The program may then safely write record N+1, and finally unlock N+1.

### Compatibility Modes

The file sharing facilities of TurboDOS are designed to provide compatibility with MP/M, yet at the same time to alleviate the most serious limitations of MP/M file sharing. TurboDOS may be instructed to adhere strictly to MP/M file-sharing rules, or alternatively to relax some of these rules. To this end, TurboDOS provides a byte of "compatibility flags" with the following bit assignments:

| Bit | Flag Name | Affects |
|---|---|---|
| 7 | permissive | default open mode |
| 6 | suspend | lock conflict action |
| 5 | global-write | writing global files |
| 4 | mixed-mode | mixed file open modes |
| 3 | logical | record lock validity |
| 2 | global-inhibit | global file access from non-zero users |
| 1-0 | (not defined) |  |

For each compatibility flag, a zero-bit denotes strict adherence to the MP/M rule, while a one-bit signifies a relaxation of that rule. The initial setting of the compatibility flags may be established during TurboDOS system generation by assigning the desired value to the symbolic location COMPAT. A program may modify its compatibility flags by calling T-function 13 (Set Compatibility Flags), but the flags automatically revert to their initial setting when the program terminates.

> **Update (TurboDOS 1.43 release bulletin):** Bit 2 is the global-inhibit flag. If it is set (by the COMPAT patch point or T-function 13), global files under user number zero are not accessible from non-zero user numbers. Its purpose is to inhibit global file access from TurboDOS/PC.

If the _permissive_ flag (bit 7) is set, the default file open mode is permissive, rather than exclusive (as in MP/M). Specifically, the open mode is determined when a file is opened or created by FCB interface attributes f5-f6, as shown in the following table:

permissive flag = 0 permissive flag = 1

| f6 f5 | open mode |  | f6 f5 | open mode |
|---|---|---|---|---|
|  |  |  |  |  |
| 0 0 | exclusive |  | 0 0 | permissive |
| 0 1 | shared |  | 0 1 | shared |
| 1 0 | read-only |  | 1 0 | read-only |
| 1 1 | read-only |  | 1 1 | exclusive |
| ____________________ |  |  | ____________________ |  |

If the _suspend_ flag (bit 6) is set, then an attempt to lock a record that is already locked by someone else causes the process to be suspended until its lock request can be satisfied. Otherwise, an attempt to lock or write to a record that is already locked by someone else results in an immediate error return code (as in MP/M).

If the _global-write_ flag (bit 5) is set, then a program running under a non-zero user number may both read and write global files. Otherwise, access to global files is strictly read-only (as in MP/M).

If the _mixed-mode_ flag (bit 4) is set, then one process may open a file in shared mode while another has it open in read-only mode (or vice-versa). Otherwise, the shared and read-only modes are mutually exclusive (as in MP/M).

If the _logical_ flag (bit 3) is set, then the FCB random record field for C-functions 42 and 43 (Lock/Unlock Record) is interpreted as an arbitrary 24-bit logical record number which is not validated and does not cause file positioning. Otherwise, the FCB random record field for C-functions 42 and 43 is interpreted as the relative number of a 128- byte record, and causes the file to be positioned to that record (as in MP/M).

### FIFO Files

To facilitate communications between processes, processors and users, TurboDOS supports a special kind of file called a FIFO (first- in, first-out) similar in concept to a Unix pipe. FIFOs are opened, closed, read and written exactly like ordinary sequential files. However, a record written to a FIFO is always appended to the end, and a record read from a FIFO is always taken from the beginning and removed from the FIFO.

A FIFO is differentiated from other files by the presence of the FIFO attribute (f1) in the directory. Record zero of a FIFO is a header record used by TurboDOS to keep track of the FIFO, and is organized as follows:

| Offset | Contents |
|---|---|
| 0 | type (0=RAM, -1=disk) |
| 1 | mode (0=error code, -1=suspend) |
| 2-3 | maximum size (records) |
| 4-5 | current size (records) |
| 6-7 | number of last record read |
| 8-9 | number of last record written |
| 10-127 | (not used, reserved) |

The header specifies whether the body of the FIFO is RAM- or disk-resident, and the maximum number of records it may contain. RAM- resident FIFOs provide high-speed but limited capacity (up to 127 records, usually much less). Disk-resident FIFOs provide large capacity (up to 65,535 records) but slower speed. The FIFO command may be used to create a FIFO and initialize its header.

Normally, reading from an empty FIFO returns an end-of-file code (A=1), and writing to a full FIFO returns a disk-full code (A=2). However, if the mode byte in the FIFO header is set to -1 (suspend), then reading from an empty FIFO or writing to a full FIFO causes the process to be suspended until the FIFO becomes non-empty or non-full.

The header or disk-resident body of a FIFO may be accessed directly using C-functions 33 and 34 (Read/Write Random), thereby bypassing the normal first-in first-out protocol. An attempt to make (C-function 22) an existing FIFO is treated as an open (C-function 15), while an attempt to delete (C-function 19) a FIFO is ignored. The only way to get rid of a FIFO is first to clear the FIFO attribute, then delete it.

### Queue Emulation

In order to support MP/M applications that depend on queues, TurboDOS emulates the MP/M queue facility by using RAM FIFOs. These queue-related C-functions are supported:

| C-Fcn | Function Name |
|---|---|
| 134 | Make Queue |
| 135 | Open Queue |
| 136 | Delete Queue |
| 137 | Read Queue |
| 138 | Conditional Read Queue |
| 139 | Write Queue |
| 140 | Conditional Write Queue |

C-function 134 (Make Queue) creates a RAM FIFO with the specified queue name (mapped to upper case) and type ".QUE", while the other queue-related C-functions operate on such FIFOs. (See the description of C-function 134 for details and limitations.)

### Buffer Management

The TurboDOS buffer manager performs multi- level buffering of physical disk input/output, using least-recently-used (LRU) buffer assignment and other sophisticated optimizations. Buffering provides a manyfold reduction in the number of physical disk accesses during both sequential and random file operations.

The number and/or size of disk buffers may be changed by means of T-function 23 (Set Buffer Parameters), and interrogated by T-function 24 (Get Buffer Parameters). The number of buffers must be at least two, and the buffer size must be at least as large as the physical sector size of the disks being used. For optimum performance, the number of buffers should be as large as possible consistent with the TPA size required.

The buffer manager maintains its buffers on two lists: the "in-use" list and the "free" list. Whenever the file manager requests a disk access, the buffer manager first checks the in-use list to see if the requested disk sector is already in a buffer. Most of the time it is, and no physical disk access is required. If not, the buffer manager attempts to acquire a new buffer from the free list. If the free list is empty, the least- recently-used buffer (at the end of the in- use list) is written out to disk if necessary, and then reused to receive the newly requested disk sector.

### Media Changes

Before a removable disk volume is changed, it is crucial that any buffers relating to that disk are written out if necessary, and returned to the free list. In single-user configurations of TurboDOS, this is done automatically whenever the system pauses for console input. In multi-user configurations, buffers must be explicitly flushed and freed by calling T-function 26 (Flush/Free Buffers) prior to changing disks. This is most commonly done by executing the CHANGE command, but should also be coded into applications that require media changes during operation. For safety, TurboDOS also flushes buffers automatically during any lull in system activity, and frees them automatically whenever a disk drive becomes not-ready.

### Load Optimization

TurboDOS contains a program load optimizer which greatly improves the speed of program loading and overlay fetching from local disk drives. This module scans the allocation map of program files to be loaded into TPA, detects sequentially-allocated file segments (often 16K or more), and loads these segments at the maximum transfer rate of the disk controller. This provides a manyfold increase over normal sequential file access performed one 128-byte record at a time.

The program load optimizer is utilized automatically by the command line interpreter and the autoload processor, and is also accessible to user programs by means of T-function 15 (Load File).

TurboDOS cannot use the optimizer to load from a remote drive over the network, nor to load into a banked TPA (in both cases the TPA is not accessible to the disk controller). Instead, TurboDOS uses its multi-sector read capability to optimize program loading.

### Error Handling

In the event of an unrecoverable disk error, TurboDOS normally displays a diagnostic message in one of these formats:

```
Read Error, Drive A, Track 0, Sector 2
[Retry, Ignore, Abort]

Write Error, Drive B, Track 5, Sector 16
[Retry, Ignore, Abort]

Not Ready Error, Drive C [Retry, Abort]

Spooler Error [Ignore, Abort]
```

and waits for the user to choose the desired recovery option by keying in the appropriate letter (R, I or A).

An application program may elect to intercept and process such errors, however, by calling T-function 7 (Set Error Address). In this case, TurboDOS does not display its usual diagnostic messages. Normal error processing resumes automatically when the application program terminates.

NOTE: Because the buffer manager optimizes disk write operations by deferring them as long as possible, write errors may be reported later than expected and possibly even to a different user than expected.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
