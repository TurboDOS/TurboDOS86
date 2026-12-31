[TurboDOS 1.4 Z80 Programmer's Guide](README.md)

# Chapter 5: T-Functions

This section describes the TurboDOS-unique functions ("T-functions") which supplement the C-functions described in the previous section. The T-functions are presented in numerical order, with calling parameters, return values, and a detailed explanation for each.

To invoke a T-function, a program executes a CALL to location 0050H in the Base Page with a function number in register C. Arguments are passed and values returned in registers, as described below for each T-function.

If a T-function call is made with register C set to an unsupported function number, TurboDOS returns immediately with register A set to zero.

T-function calls generally destroy registers A-B-C-D-E-H-L, but preserve X, Y, and the alternate register set.

### T-Function 0

**Reset Operating System**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 0 |

### Explanation

The Reset Operating System function unlocks all locked records, closes all open files, unlocks all locked drives, and terminates any network sessions involving the calling process.

TurboDOS automatically performs this function at each program termination (warm-start), so it is almost never necessary for a program to call this function explicitly.

### T-Function 1

**Create Process**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 1 |
| DE | entrypoint address |
| HL | workspace address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if insufficient memory |

### Explanation

The Create Process function creates a new process which starts execution at the entrypoint address passed in register DE. The new process is assigned a TurboDOS work area whose address appears to the new process in index register X, and a 64-word stack area whose address appears in the stack pointer register. If the process requires a re- entrant work area (usually allocated dynamically using T-function 3), its address should be passed in register HL and will appear to the new process in index register Y.

If this function is called with register DE set to zero, it causes the calling process to terminate.

NOTE: This function is not intended for use by transient programs, and must be used with great care.

### T-Function 2

**Delay Process**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 2 |
| DE | tick count |

### Explanation

The Delay Process function causes the calling process to be suspended for the period of time specified by the tick count passed in register DE. A system "tick" is an implementation-dependent time interval, usually 1/50 or 1/60 of a second. The actual delay may vary from the requested tick count by plus or minus one tick.

If the specified tick count is zero, then the calling program is suspended only long enough to allow any other ready processes to run (a so-called "courtesy" dispatch).

### T-Function 3

**Allocate Memory**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 3 |
| DE | byte-length of requested segment |

**Returned Values**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if insufficient memory |
| HL | segment address (if successful) |

### Explanation

The Allocate Memory function allocates a contiguous memory segment of the byte-length requested in register DE. If successful, the starting address of the allocated segment is returned in register HL.

NOTE: This function is not intended for use by transient programs, and must be used with great care. If a memory segment is allocated by a transient program and not deallocated before the program terminates, then the space is lost permanently.

### T-Function 4

**Deallocate Memory**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 4 |
| DE | segment address |

### Explanation

The Deallocate Memory function returns a previously-allocated memory segment to the pool of available memory space.

NOTE: This function is not intended for use by transient programs, and must be used with great care. The address passed in DE must be a segment starting address returned by a prior call to C-function 3 (Allocate Memory), otherwise a system crash may occur.

### T-Function 5

**Send Interprocess Message**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 5 |
| DE | message node address |
| HL | message address |

### Explanation

The Send Interprocess Message function provides a means to send messages from one process to another. Register DE specifies the address of a 10-byte message node which must be initialized as follows:

```
MSGNOD: .WORD 0        ;semaphore count
        .WORD MSGNOD+2 ;semaphore head
        .WORD MSGNOD+2 ;    "      "
        .WORD MSGNOD+4 ;msg chain head
        .WORD MSGNOD+4 ; "    "    "
```

Register HL specifies the address of the message to be sent, which must be prefixed by a 4-byte linkage as follows:

```
MESSAG: .WORD 0        ;message linkage
        .WORD 0        ;   "       "
        .BYTE ...      ;message text
        .BYTE ...      ;(any length)
```

NOTE: This function is not intended for use by transient programs, and must be used with great care.

### T-Function 6

**Receive Interprocess Message**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 6 |
| DE | message node address |

**Returned Value**

| Register | Value |
|---|---|
| HL | message address |

### Explanation

The Receive Interprocess Message function provides a means to receive messages sent by another process using C-function 5 (Send Interprocess Message). Register DE specifies the address of a 10-byte message node which must be initialized as follows:

```
MSGNOD: .WORD 0        ;semaphore count
        .WORD MSGNOD+2 ;semaphore head
        .WORD MSGNOD+2 ;    "      "
        .WORD MSGNOD+4 ;msg chain head
        .WORD MSGNOD+4 ; "    "    "
```

If no message is available from the specified message node, the calling process is suspended until a message arrives. This function returns in HL the address of the received message prefixed by a 4-byte linkage.

NOTE: This function is not intended for use by transient programs, and must be used with great care.

### T-Function 7

**Set Error Address**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 7 |
| DE | error intercept routine address, or<br>0 to restore default error handling |

### Explanation

The Set Error Address function enables a program to establish its own error intercept routine to intercept and process unrecoverable disk errors. The address of the intercept routine is passed in register DE. Normal TurboDOS error diagnosis is supressed.

The error intercept routine must _not_ call any TurboDOS functions, and must return via a RET instruction with register A set to the desired error recovery alternative:

| A-reg | Recovery Action |
|---|---|
| 0 | retry operation |
| +1 | ignore error |
| -1 | abort program |

If the Set Error Address function is called with register DE set to zero, normal TurboDOS error diagnosis is restored. This also happens automatically when the program terminates.

### T-Function 8

**Set Abort Address**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 8 |
| DE | abort intercept routine address, or<br>0 to restore default abort handling |

### Explanation

The Set Abort Address function enables a program to establish its own abort intercept routine to intercept and process user-requested aborts (in response to attention-requests or disk errors). The address of the intercept routine is passed in register DE.

The abort intercept routine may exit via a RET instruction to resume execution of the program at the point of interruption. Alternatively, it may proceed with any desired wrap-up processing and then terminate the program.

If the Set Abort Address function is called with register DE set to zero, normal TurboDOS abort handling restored. This also happens automatically when the program terminates.

### T-Function 9

**Set Date and Time**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 9 |
| HL | Julian date (0 is 31 December 1947) |
| D | hours (0-23, binary integer) |
| E | minutes (0-59, binary integer) |
| B | seconds (0-59, binary integer) |

### Explanation

The Set Date and Time function sets the system date and time. The Julian date passed in register HL is the number of days since the base date of 31 December 1947. Dates prior to the base date are represented by negative values.

The system date and time may also be set by means of C-function 104 (Set Date and Time), but the format of arguments is considerably different.

### T-Function 10

**Get Date and Time**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 10 |

**Returned Values**

| Register | Value |
|---|---|
| HL | Julian date (0 is 31 December 1947) |
| D | hours (0-23, binary integer) |
| E | minutes (0-59, binary integer) |
| B | seconds (0-59, binary integer) |
| C | system tick count |

### Explanation

The Get Date and Time function returns the system date and time. The Julian date returned in register HL is the number of days since the base date of 31 December 1947. Dates prior to the base date are represented by negative values.

The system tick count returned in register C is incremented every system tick. It counts from zero to 255, then wraps around to zero. A system tick is an implementation-dependent time interval, usually 1/50 or 1/60 of a second.

The system date and time may also be interrogated by means of C-functions 105 and 155, but the format of returned values is considerably different.

### T-Function 11

**Rebuild Disk Map**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 11 |
| E | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if disk write-protected<br>or has files open |

### Explanation

The Rebuild Disk Map function regenerates the allocation map on the disk drive specified in register E. The principal purpose of this function is to support the FIXMAP command.

### T-Function 12

**Return Serial Number**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 12 |

**Returned Values**

| Register | Value |
|---|---|
| HL | TurboDOS origin number |
| DE | TurboDOS unit number |
| B | 0 if non-privileged log-on<br>80H if privileged log-on |
| C | 14H (TurboDOS version 1.4) |

### Explanation

The Return Serial Number function returns the origin and unit numbers with which this particular copy of TurboDOS was serialized, and may be used in application programs to help prevent unauthorized use.

> **Update (TurboDOS 1.44):** Release 1.44 has no serial number. HL and DE are always 0. The version number is still 14H, and the flag works as before.

> **Update (after TurboDOS 1.45):** DE returns the release as four decimal digits, two for each part: 0145H for 1.45. HL is still 0. The systems of the releases 1.44 and 1.45 return 0 in both registers. Up to 1.43 the origin number is not 0. A program therefore finds a release in DE only if HL is 0 and DE is not.

This function also returns the TurboDOS version number, and a flag which indicates whether or not the current log-on is privileged.

### T-Function 13

**Set Compatibility Flags**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 13 |
| E | compatibility flags:<br>bit 7 = permissive flag<br>bit 6 = suspend flag<br>bit 5 = global-write flag<br>bit 4 = mixed-mode flag<br>bit 3 = logical flag<br>bit 2 = global-inhibit flag (update)<br>(bits 1-0 not defined) |

### Explanation

The Set Compatibility Flags function enables a program to modify the rules by which file sharing is done. The meaning of each compatibility flag is described in section 2.

When the program terminates, the compatibility flags revert automatically to the default values assigned to the public symbol COMPAT at system generation.

### T-Function 14

**Log-On/Log-Off**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 14 |
| DE | 0FFFFH (if log-off) |
| E | user number 0-31 (if log-on)<br>with bit 7 set for privileged |
| D | current disk drive (if log-on):<br>-1 for no change<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if request invalid |

### Explanation

The Log-On/Log-Off function is provided to support log-on security via the LOGON and LOGOFF commands. To log-on, this function is called with the desired user number in register E (with bit 7 set if a privileged log-on is desired), and with the desired current drive in register D (or -1 for no change in current drive). To log-off, the function is called with both DE set to 0FFFFH.

After a log-off, another log-on request is not honored until a warm-start or C-function 0 (System Reset) has occurred.

NOTE: When this function is called from a resident system process, the D-register argument is ignored.

### T-Function 15

**Load File**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 15 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>1 if not enough memory to load file<br>-1 if file not found |

### Explanation

The Load File function loads the file specified by the FCB drive, name, and type fields (bytes 0 through 11) into memory starting at the current DMA address. The file need not have been opened. If the top of the TPA is reached before the end-of-file is encountered, the loading stops and an error is returned.

If the specified drive is local to the processor in which the call is made and the TPA is non-banked, the program load optimizer is used. If the drive is not local or the TPA is banked, multi-sector operations are used to optimize performance.

This function is used by the TurboDOS command interpreter to load .COM files into the TPA, and may also be used by application programs to fetch overlays.

### T-Function 16

**Activate Do-File**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 16 |
| DE | FCB address (to activate)<br>0 (to cancel) |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if file not found |

### Explanation

The Activate Do-File function causes the file specified by the FCB drive, name, and type fields (bytes 0 through 11) to be activated as a do-file. The file need not have been opened. Any currently-active do-file and/or command line is stacked (to be reactivated when the new do-file has been processed to completion). The principal purpose of this function is to support the DO command.

This function may also be called with DE set to zero to cancel all active and stacked do- files.

### T-Function 17

**Disable/Enable Autoload**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 17 |
| E | 0 to disable autoload<br>-1 to enable autoload |

### Explanation

The Disable/Enable Autoload function may be used to disable the warm-start autoload feature of TurboDOS, or to re-enable the feature after it has been disabled.

TurboDOS automatically disables the warm- start autoload feature whenever it fails to find the file WARMSTRT.AUT on the current disk during a warm-start. Creating such a file on disk (or changing the current disk to one that contains such a file) will not result in autoloading unless the autoload feature is explicitly re-enabled by means of this function.

### T-Function 18

**Send Command Line**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 18 |
| DE | buffer address (to send)<br>0 (to cancel) |

### Explanation

The Send Command Line function allows a program to specify the next command line to be processed by TurboDOS after the program terminates. The buffer address is passed in register DE. The first byte of the buffer must contain the command line byte-length, and the command line text must occupy the second and succeeding bytes of the buffer. Any currently-active command line is stacked, and the new command line is activated.

The commands are echoed to the console, unless the command line starts with a leading command separator (backslant) character.

This function may also be called with DE set to zero to cancel all active and stacked command lines.

### T-Function 19

**Return Disk Allocation Information**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 19 |
| E | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

**Returned Values**

| Register | Value |
|---|---|
| A | block size:<br>3 for 1K blocks<br>4 for 2K blocks<br>:<br>7 for 16K blocks<br>plus: bit 7 set if fixed disk<br>bit 6 set if EXM=0 forced |
| C | number of blocks in the directory |
| DE | number of blocks presently unused |
| HL | total number of blocks on the disk |

### Explanation

The Return Disk Allocation Information function returns various parameters concerning the logical organization of the specified disk drive.

### T-Function 20

**Return Physical Disk Information**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 20 |
| E | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

**Returned Values**

| Register | Value |
|---|---|
| A | physical sector size:<br>0 for 128-byte sectors<br>1 for 256-byte sectors<br>2 for 512-byte sectors<br>3 for 1K sectors<br>:<br>7 for 16K sectors |
| BC | number of reserved (boot) tracks |
| DE | total number of tracks on the disk |
| HL | number of sectors per track |

### Explanation

The Return Physical Disk Information function returns various parameters concerning the format and physical organization of the specified disk drive.

### T-Function 21

**Get/Set Drive Status**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 21 |
| E | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |
| D | 0 to set the drive read/write<br>1 to set the drive read-only<br>-1 to return the drive status |

**Returned Values**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if attempt to set drive status<br>while files are open |
| L | 0 if drive is not ready<br>-1 if drive is ready |
| H | 0 if drive is read/write<br>-1 if drive is read-only |

### Explanation

The Get/Set Drive Status function may be used to interrogate the ready and write-protect status of the drive specified by register E. This function may also be used to change the write-protect status of the drive. The code passed in register D controls which of these operations is performed, as indicated above.

### T-Function 22

**Physical Disk Access**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 22 |
| DE | PDR packet address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if read/write successful, or<br>drive not ready<br>-1 if read/write unsuccessful, or<br>drive is ready |

### Explanation

The Physical Disk Access function provides direct access to the physical disk drivers. The principal purpose of this function is to support the BOOT, BACKUP, FORMAT, and VERIFY commands. It is honored for privileged log- ons only, and may be used only for local disk drives and non-banked TPA.

Register DE contains the address of a 14-byte physical disk request (PDR) packet with the following structure:

| Offset | Description |
|---|---|
| 0 | disk operation code (0-4) |
| 1 | disk drive (0-15) |
| 2-3 | physical track number (base 0) |
| 4-5 | physical sector number (base 0) |
| 6-7 | number of sectors to read/write |
| 8-9 | number of bytes to read/write |
| 10-11 | DMA address for read/write |
| 12-13 | disk specification table address |

The physical operation performed depends upon the disk operation code in the PDR packet.

If the PDR opcode is 0, the specified number of physical sectors (or bytes) are read from the specified drive, track, and sector into the specified DMA address.

If the PDR opcode is 1, the specified number of physical sectors (or bytes) are written to the specified drive, track, and sector from the specified DMA address.

If the PDR opcode is 2, the type of the specified disk is determined, and an 11-byte disk specification table (DST) is returned at the specified DMA address, structured as follows:

| Offset | Description |
|---|---|
| 0 | block size (3=1K,4=2K,...,7=16K) |
| 1-2 | total number of blocks on disk |
| 3 | number of directory blocks |
| 4 | sector size (0=128,...,7=16K) |
| 5-6 | number of sectors per track |
| 7-8 | number of tracks on the disk |
| 9-10 | number of reserved (boot) tracks |

If the PDR opcode is 3, the ready status of the specified drive is returned in register A (0 if not ready, -1 if ready).

If the PDR opcode is 4, the specified track of the specified drive is formatted, using hardware-dependent formatting information provided at the specified DMA address.

NOTE: Opcodes 0 (read) and 1 (write) require that the PDR packet contain the address of a valid DST for the specified disk. Therefore, opcode 2 (return DST) should be invoked first to obtain the DST.

### T-Function 23

**Set Buffer Parameters**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 23 |
| D | number of buffers (minimum 2) |
| E | buffer size:<br>0 for 128-byte buffers<br>1 for 256-byte buffers<br>2 for 512-byte buffers<br>3 for 1K buffers<br>:<br>7 for 16K buffers |

### Explanation

The Set Buffer Parameters function enables the number and size of disk buffers to be changed. The principal purpose of this function is to support the BUFFERS command.

The specified number of buffers must be at least 2. If the specified number of buffers cannot be allocated due to insufficient memory, then TurboDOS allocates as many as it can. The specified buffer size must be as least as large as the largest physical disk sector size being used.

If this function is called from a slave processor without local disk storage, then the function is passed over the network to be processed in the master.

### T-Function 24

**Get Buffer Parameters**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 24 |

**Returned Values**

| Register | Value |
|---|---|
| A | memory size in pages (0 if 64K) |
| H | number of buffers |
| L | buffer size:<br>0 for 128-byte buffers<br>1 for 256-byte buffers<br>2 for 512-byte buffers<br>3 for 1K buffers<br>:<br>7 for 16K buffers |

### Explanation

The Get Buffer Parameters function enables the number and size of disk buffers to be interrogated. The principal purpose of this function is to support the BUFFERS command.

If this function is called from a slave processor without local disk storage, then the function is passed over the network to be processed in the master.

### T-Function 25

**Lock/Unlock Drive**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 25 |
| E | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |
| D | 0 to unlock drive<br>-1 to lock drive |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if drive in-use or already<br>locked by another process |

### Explanation

The Lock/Unlock Drive function enables a program to secure a lock on a specified disk drive. This function is used by many TurboDOS commands such as BACKUP, CHANGE, FIXDIR, FIXMAP, FORMAT, and VERIFY to ensure that they cannot compromise the processing of other users.

### T-Function 26

**Flush/Free Buffers**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 26 |
| E | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |
| D | subfunction flags:<br>bit 7 set to free buffers uncon-<br>ditionally<br>bit 6 set to free buffers after<br>disk error abort<br>bit 5 set to continue after disk<br>error abort<br>bit 4 set to return after disk<br>error abort |

### Explanation

The Flush/Free Buffers function causes all written-to disk buffers for the specified disk drive to be written out (flushed) to the disk. This function may cause disk buffers for the specified drive to be freed, conditionally or unconditionally, according to the subfunction flags passed in register D.

It is suggested that this function be used prior to media changes and physical disk access (T-function 22).

### T-Function 27

**Get/Set Print Mode**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 27 |
| E | print mode:<br>0 to print direct<br>1 to print spooled<br>2 to print to the console<br>-1 to leave print mode unchanged |
| D | printer assignment (if mode = 0)<br>queue assignment (if mode = 1)<br>-1 to leave assignment unchanged |
| B | spool drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P<br>-1 to leave spool drive unchanged |

**Returned Values**

| Register | Value |
|---|---|
|  | If B = D = E = -1 on entry, returns with: |
| A | current spool drive |
| H | current printer or queue assignment |
| L | current print mode |

### Explanation

The Get/Set Print Mode function is used to set or interrogate print routing, and is provided to support the PRINT command.

Printer and queue assignments are coded thus: 1 for A, 2 for B, ..., 16 for P. Assignment to queue zero causes print files to be left unqueued. Assignment to printer zero causes print output to be discarded. Setting the assignment, mode, or spool drive implies an immediate end-of-print-job condition. If registers B, D, and E are all set to -1, this function simply interrogates and returns the current assignment, mode, and drive.

### T-Function 28

**Signal End-of-Print**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 28 |

### Explanation

The Signal End-of-Print function causes an end-of-print condition. If spooling is in effect, the current print file is closed and (if appropriate) enqueued for background printing.

An end-of-print condition may also occur as the result of a warm-start, attention request, or end-of-print character.

### T-Function 29

**Get/Set De-Spool Mode**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 29 |
| B | printer:<br>0 for printer A<br>1 for printer B<br>:<br>15 for printer P |
| E | de-spool mode:<br>0 to process print job<br>1 to suspend print job<br>2 to begin print job over<br>3 to terminate print job<br>-1 to leave mode unchanged |
| D | de-spool queue assignment:<br>0 to set printer off-line<br>1 for queue A<br>2 for queue B<br>:<br>16 for queue P<br>-1 to leave queue unchanged |

**Returned Values**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if invalid request<br>If D = E = -1 on entry, returns with: |
| H | current queue assignment (0-16) |
| L | current de-spool mode (0 or 1) |

### Explanation

The Get/Set De-Spool Mode function is used to control background printing, and is provided to support the PRINTER command. If registers D and E are both set to -1, this function simply interrogates and returns the current queue assignment and de-spool mode for the specified printer.

### T-Function 30

**Queue a Print File**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 30 |
| DE | FCB address |
| H | print queue:<br>0 for queue A<br>1 for queue B<br>:<br>15 for queue P |
| L | user number (0-31), plus<br>bit 7 set to delete after printing |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if invalid request |

### Explanation

The Queue a Print File function enqueues a text file on a specified print queue for background printing. The file to be enqueued is identified by the FCB drive, name and type fields (bytes 0 through 11), together with the user number passed in register L.

The drive specified by the FCB must be accessible by the processor in which the specified queue resides, otherwise the request is invalid. To check this, the function may be called with register L set to -1, in which case the FCB drive and requested queue are checked for validity but no file is queued.

### T-Function 31

**Flush List Buffer**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 31 |

### Explanation

The Flush List Buffer function is used by TurboDOS during direct printing over the network to force any remaining buffered characters to be printed. There should be no need for an application program to call this function.

### T-Function 32

**Network List Out**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 32 |
| E | output character |

### Explanation

The Network List Out function is used by TurboDOS during direct printing over the network. There should be no need for an application program to call this function.

### T-Function 33

**Remote Console I/O**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 33 |
| E | console input character, or<br>0 if no console input available |
| D | 0 to detach remote console<br>-1 to attach remote console |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if CONREM not present<br>1 if successful<br>-1 if executing in master |

### Explanation

The Remote Console I/O function works in conjunction with the CONREM console driver to support the MASTER command. It passes one byte of console input in register E (if available), and returns a count byte and up to 127 bytes of console output at the current DMA address. There should be no need for an application program to call this function.

### T-Function 34

**Get Comm Channel Status**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 34 |
| D | channel number, plus<br>bit 7 set if remote channel |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if input character not available<br>-1 if input character is available |

### Explanation

The Get Comm Channel Status function checks to see whether or not an input character is available on the specified comm channel. If a character is available, it returns A = -1. Otherwise, it returns A = 0.

### T-Function 35

**Comm Channel Input**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 35 |
| D | channel number, plus<br>bit 7 set if remote channel |

**Returned Value**

| Register | Value |
|---|---|
| A | input character |

### Explanation

The Comm Channel Input function obtains the next input character from the specified comm channel, and returns in in register A. If no character is available, the calling program is suspended until a character is received.

### T-Function 36

**Comm Channel Output**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 36 |
| D | channel number, plus<br>bit 7 set if remote channel |
| E | output character |

### Explanation

The Comm Channel Output function outputs the character passed in register E on the specified comm channel.

### T-Function 37

**Set Comm Baud Rate**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 37 |
| D | channel number, plus<br>bit 7 set if remote channel |
| E | baud rate code (bits 3-0):<br>0 for 50 baud 8 for 1800 baud<br>1 for 75 baud 9 for 2000 baud<br>2 for 110 baud 10 for 2400 baud<br>3 for 134.5 baud 11 for 3600 baud<br>4 for 150 baud 12 for 4800 baud<br>5 for 300 baud 13 for 7200 baud<br>6 for 600 baud 14 for 9600 baud<br>7 for 1200 baud 15 for 19200 baud<br>plus bit 7 set for att'n detection<br>bit 6 set for CTS handshaking<br>bit 5 set for input disabled |

### Explanation

The Set Comm Baud Rate function sets the baud rate and options passed in register E on the specified comm channel.

### T-Function 38

**Get Comm Baud Rate**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 38 |
| D | channel number, plus<br>bit 7 set if remote channel |

**Returned Value**

| Register | Value |
|---|---|
| A | baud rate code (bits 3-0):<br>0 for 50 baud 8 for 1800 baud<br>1 for 75 baud 9 for 2000 baud<br>2 for 110 baud 10 for 2400 baud<br>3 for 134.5 baud 11 for 3600 baud<br>4 for 150 baud 12 for 4800 baud<br>5 for 300 baud 13 for 7200 baud<br>6 for 600 baud 14 for 9600 baud<br>7 for 1200 baud 15 for 19200 baud<br>plus bit 7 set for att'n detection<br>bit 6 set for CTS handshaking<br>bit 5 set for input disabled |

### Explanation

The Set Comm Baud Rate function interrogates the baud rate and options for the specified comm channel, and returns this information in register A.

### T-Function 39

**Set Modem Controls**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 39 |
| D | channel number, plus<br>bit 7 set if remote channel |
| E | modem control vector:<br>bit 7 set for request-to-send<br>bit 6 set for data-terminal-ready<br>bits 5-0 unassigned |

### Explanation

The Set Modem Controls function sets the modem control signals in accordance with the vector passed in register E on the specified comm channel.

### T-Function 40

**Get Modem Status**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 40 |
| D | channel number, plus<br>bit 7 set if remote channel |

**Returned Value**

| Register | Value |
|---|---|
| A | modem status vector:<br>bit 7 set for clear-to-send<br>bit 6 set for data-set-ready<br>bit 5 set for data-carrier-detect<br>bit 4 set for ring-indicator<br>bits 3-0 unassigned |

### Explanation

The Set Modem Status function interrogates the modem status signals for the specified comm channel, and returns this information as a vector in register A.

### T-Function 41

**User-Defined Function**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 41 |
| B | network routing:<br>0 if always processed locally<br>1d hex if routed per drive d<br>2p hex if routed per printer p<br>3q hex if routed per queue q<br>-1 if routed to default net addr<br>-2 if routed to net addr in DE |
| DE | user-defined argument passed,<br>or network address (if B=-2) |
| HL | user-defined argument passed |

**Returned Values**

| Register | Value |
|---|---|
| A | user-defined value returned |
| BC | user-defined value returned |
| DE | user-defined value returned |
| HL | user-defined value returned |

### Explanation

The User-Defined Function provides a means for adding user-defined extensions to the operating system taking full advantage of the TurboDOS networking facilities. On entry, register B defines how the request is to be routed over the network. Registers DE and HL plus the 128-byte record at the current DMA address are all passed (over the network if necessary) to a user-defined module with the public entrypoint symbol USRFCN. Upon entry to the USRFCN routine, register BC contains the address of the 128-byte record that was passed. The USRFCN routine may return information to the caller in any of the seven registers A-B-C-D-E-H-L and in the 128-byte record.

### T-Function 42

**Reorganize Disk Directory**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 42 |
| E | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 if disk write-protected<br>or has files open |

### Explanation

The Reorganize Disk Directory function reorganizes the directory on the disk drive specified in register E. If the hashed-directory flag bit in the volume label has been changed, this function will convert a hashed directory into linear format (or vice versa). The principal purpose of this function is to support the FIXDIR command.

NOTE: In certain cases, this function may take a very long time to complete (possibly hours), and cannot be interrupted once invoked.

### T-Function 43

**Select Memory Bank**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 43 |
| E | 0 to select bank 0<br>1 to select bank 1<br>-1 to interrogate current bank |

**Returned Value**

| Register | Value |
|---|---|
| A | current bank (0 or 1) |

### Explanation

The Select Memory Bank function selects the memory bank in which the TPA resides, according to the bank number (0 or 1) passed in register E. If E = -1, this function simply interrogates the current bank mode and returns the current bank number (0 or 1) in register A. This function is honored for privileged log-ons only, and is provided primarily to support the BANK command.

A request to select bank 0 is ignored if there is not enough free memory in bank 0 for a minimum-size TPA, as defined by the patchable symbol MEMBLL. (More specifically, bank 0 cannot be selected unless MEMBAS-MEMRES-3 is greater than or equal to MEMBLL.)

This function has no effect in a non-banked system, and always shows that bank 0 is selected.

> **Update (TurboDOS 1.43 release bulletin):** T-functions 44 through 49 were added to support the file-sharing and record-locking features of MS-DOS 3.1 used by TurboDOS/PC. Software 2000 recommends that they not be used in application programs, because they are subject to change in future releases. They are not supported from bank 1 of banked Z80 TurboDOS configurations. Functions marked ‡ were introduced before 1.43.

### T-Function 44

**Open File (sharing)**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 44 |
| B | sharing vector |
| DE | FCB address |
| L | three-way flag (0, 1 or -1) |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 otherwise |

### Explanation

The sharing vector passed in register B is defined as follows:

| Bit | 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
|---|---|---|---|---|---|---|---|---|
| Meaning | DR | DW | DC | DP | AR | AW | AC | AP |

Bits 7-4 are sharing bits: DR = deny read, DW = deny write, DC = deny compatibility, DP = deny permissive. Bits 3-0 are access bits: AR = access read, AW = access write, AC = access compatibility, AP = access permissive.

If L = 0, the file identified in the FCB is opened. The action is identical to C-function 15 (Open File) except that sharing is specified by the sharing vector in B rather than by FCB interface attributes F5 and F6, and the S2 byte of the FCB is not zeroed.

If L = 1, the file is opened as above, and the directory S1 byte is also returned at FCB[32].

If L = -1, the file is opened as above, and the exact byte-length of the file is also returned as a 32-bit integer at FCB[32-35].

### T-Function 45

**Make File (sharing) ‡**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 45 |
| B | sharing vector |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 otherwise |

### Explanation

The sharing vector passed in register B is the same as described for T-function 44. The file identified in the FCB is created and opened. The action is identical to C-function 22 (Make File) except that sharing is specified by the sharing vector in B rather than by FCB interface attributes F5 and F6, and the S2 byte of the FCB is not zeroed.

### T-Function 46

**Lock Region ‡**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 46 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 otherwise |

### Explanation

This function locks a region of a file. The region is specified by a byte-offset and a byte-length passed as 32-bit integers at the current DMA address and DMA+4, respectively.

### T-Function 47

**Unlock Region ‡**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 47 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 otherwise |

### Explanation

This function unlocks a region of a file. The region is specified by offset and length passed at the current DMA address, as described for T-function 46, and must be exactly the same region specified in a previous lock.

### T-Function 48

**Set File Length**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 48 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 otherwise |

### Explanation

This function updates the exact byte-length of a file. The new byte-length is passed as a 32-bit integer at the current DMA address.

### T-Function 49

**Return File Length**

**Entry Arguments**

| Register | Value |
|---|---|
| C | 49 |
| DE | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| A | 0 if successful<br>-1 otherwise |

### Explanation

This function returns the exact byte-length of a file as a 32-bit integer at the current DMA address.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
