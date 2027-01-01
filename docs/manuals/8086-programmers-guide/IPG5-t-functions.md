[TurboDOS 1.4 8086 Programmer's Guide](README.md)

# Chapter 5: T-Functions

This section describes the TurboDOS-unique functions ("T-functions") which supplement the C-functions described in the previous section. The T-functions are presented in numerical order, with calling parameters, return values, and a detailed explanation for each.

To invoke a T-function, a program executes the interrupt instruction INT 223 (INT 0xDF) with a function number in register CL. Arguments are passed and values returned in registers, as described below for each T- function.

If a T-function call is made with register CL set to an unsupported function number, TurboDOS returns immediately with register AX set to zero.

T-function calls generally destroy registers AX-BX-CX-DX-SI-DI-BP-ES, but preserve SP-IP and CS-DS-SS.

### T-Function 0

**Reset Operating System**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 0 |

### Explanation

The Reset Operating System function unlocks all locked records, closes all open files, unlocks all locked drives, and terminates any network sessions involving the calling process.

TurboDOS automatically performs this function at each program termination (warm-start), so it is almost never necessary for a program to call this function explicitly.

### T-Function 1

**Create Process**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 1 |
| DX | entrypoint offset |
| BX | workspace offset |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if insufficient memory |

### Explanation

The Create Process function creates a new process which starts execution at the entrypoint offset passed in register DX. The new process is assigned a TurboDOS work area whose offset appears to the new process in register SI, and a 64-word stack area whose offset appears in register SP. If the process requires a re-entrant work area (usually allocated dynamically using T- function 3), its offset should be passed in register BX and will appear to the new process in register DI.

If this function is called with register DX set to zero, it causes the calling process to terminate.

NOTE: This function is intended to be invoked only by resident processes within TurboDOS. It deals with 16-bit offset values that are relative to the operating system base. Consequently, it should never be invoked from a transient program.

### T-Function 2

**Delay Process**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 2 |
| DX | tick count |

### Explanation

The Delay Process function causes the calling process to be suspended for the period of time specified by the tick count passed in register DX. A system "tick" is an implementation-dependent time interval, usually 1/50 or 1/60 of a second. The actual delay may vary from the requested tick count by plus or minus one tick.

If the specified tick count is zero, then the calling program is suspended only long enough to allow any other ready processes to run (a so-called "courtesy" dispatch).

### T-Function 3

**Allocate Memory**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 3 |
| DX | byte-length of requested segment |

**Returned Values**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if insufficient memory |
| BX | segment offset (if successful) |

### Explanation

The Allocate Memory function allocates a contiguous memory segment of the byte-length requested in register DX. If successful, the starting offset of the allocated segment is returned in register BX.

NOTE: This function is intended to be invoked only by resident processes within TurboDOS. It deals with 16-bit offset values that are relative to the operating system base. Consequently, it should never be invoked from a transient program. If a memory segment is allocated by a process and not deallocated before the process terminates, then the space is lost permanently.

### T-Function 4

**Deallocate Memory**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 4 |
| DX | segment offset |

### Explanation

The Deallocate Memory function returns a previously-allocated memory segment to the pool of available memory space.

NOTE: This function is intended to be invoked only by resident processes within TurboDOS. It deals with 16-bit offset values that are relative to the operating system base. Consequently, it should never be invoked from a transient program. The offset passed in DX must be a segment starting offset returned by a prior call to C-function 3 (Allocate Memory), otherwise a system crash may occur.

### T-Function 5

**Send Interprocess Message**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 5 |
| DX | message node offset |
| BX | message offset |

### Explanation

The Send Interprocess Message function provides a means to send messages from one process to another. Register DX specifies the offset of a 10-byte message node which must be initialized as follows:

```
MSGNOD: WORD  0        ;semaphore count
        WORD  MSGNOD+2 ;semaphore head
        WORD  MSGNOD+2 ;    "      "
        WORD  MSGNOD+4 ;msg chain head
        WORD  MSGNOD+4 ; "    "    "
```

Register BX specifies the offset of the message to be sent, which must be prefixed by a 4-byte linkage as follows:

```
MESSAG: WORD  0        ;message linkage
        WORD  0        ;   "       "
        BYTE  ...      ;message text
        BYTE  ...      ;(any length)
```

NOTE: This function is intended to be invoked only by resident processes within TurboDOS. It deals with 16-bit offset values that are relative to the operating system base. Consequently, it should never be invoked from a transient program.

### T-Function 6

**Receive Interprocess Message**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 6 |
| DX | message node offset |

**Returned Value**

| Register | Value |
|---|---|
| BX | message offset |

### Explanation

The Receive Interprocess Message function provides a means to receive messages sent by another process using C-function 5 (Send Interprocess Message). Register DX specifies the offset of a 10-byte message node which must be initialized as follows:

```
MSGNOD: WORD  0        ;semaphore count
        WORD  MSGNOD+2 ;semaphore head
        WORD  MSGNOD+2 ;    "      "
        WORD  MSGNOD+4 ;msg chain head
        WORD  MSGNOD+4 ; "    "    "
```

If no message is available from the specified message node, the calling process is suspended until a message arrives. This function returns in BX the offset of the received message prefixed by a 4-byte linkage.

NOTE: This function is intended to be invoked only by resident processes within TurboDOS. It deals with 16-bit offset values that are relative to the operating system base. Consequently, it should never be invoked from a transient program.

### T-Function 7

**Set Error Address**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 7 |
| DX | error intercept routine offset, or<br>0 to restore default error handling |
| BX | error intercept routine base |

### Explanation

The Set Error Address function enables a program to establish its own error intercept routine to intercept and process unrecoverable disk errors. The address of the intercept routine is passed in BX (base) and DX (offset). Normal TurboDOS error diagnosis is supressed.

The error intercept routine must _not_ call any TurboDOS functions, and must return via a RETF instruction with register AL set to the desired error recovery alternative:

| AL-reg | Recovery Action |
|---|---|
| 0 | retry operation |
| +1 | ignore error |
| -1 | abort program |

If the Set Error Address function is called with DX set to zero, normal TurboDOS error diagnosis is restored. This also happens automatically when the program terminates.

### T-Function 8

**Set Abort Address**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 8 |
| DX | abort intercept routine offset, or<br>0 to restore default abort handling |
| BX | abort intercept routine base |

### Explanation

The Set Abort Address function enables a program to establish its own abort intercept routine to intercept and process user-requested aborts (in response to attention-requests or disk errors). The address of the intercept routine is passed in BX (base) and DX (offset).

The abort intercept routine may exit via a RETF instruction to resume execution of the program at the point of interruption. Alternatively, it may proceed with any desired wrap-up processing and then terminate the program (via C-function 0).

If the Set Abort Address function is called with DX set to zero, normal TurboDOS abort handling restored. This also happens automatically when the program terminates.

### T-Function 9

**Set Date and Time**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 9 |
| BX | Julian date (0 is 31 December 1947) |
| DH | hours (0-23, binary integer) |
| DL | minutes (0-59, binary integer) |
| CH | seconds (0-59, binary integer) |

### Explanation

The Set Date and Time function sets the system date and time. The Julian date passed in register BX is the number of days since the base date of 31 December 1947. Dates prior to the base date are represented by negative values.

The system date and time may also be set by means of C-function 104 (Set Date and Time), but the format of arguments is considerably different.

### T-Function 10

**Get Date and Time**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 10 |

**Returned Values**

| Register | Value |
|---|---|
| BX | Julian date (0 is 31 December 1947) |
| DH | hours (0-23, binary integer) |
| DL | minutes (0-59, binary integer) |
| CH | seconds (0-59, binary integer) |
| CL | system tick count |

### Explanation

The Get Date and Time function returns the system date and time. The Julian date returned in register BX is the number of days since the base date of 31 December 1947. Dates prior to the base date are represented by negative values.

The system tick count returned in register CL is incremented every system tick. It counts from zero to 255, then wraps around to zero. A system tick is an implementation-dependent time interval, usually 1/50 or 1/60 of a second.

The system date and time may also be interrogated by means of C-function 105 (Get Date and Time), but the format of returned values is considerably different.

### T-Function 11

**Rebuild Disk Map**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 11 |
| DL | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if disk write-protected<br>or has files open |

### Explanation

The Rebuild Disk Map function regenerates the allocation map on the disk drive specified in register DL. The principal purpose of this function is to support the FIXMAP command.

### T-Function 12

**Return Serial Number**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 12 |

**Returned Values**

| Register | Value |
|---|---|
| BX | TurboDOS origin number |
| DX | TurboDOS unit number |
| CH | 0 if non-privileged log-on<br>0x80 if privileged log-on |
| CL | 0x14 (TurboDOS version 1.4) |

### Explanation

The Return Serial Number function returns the origin and unit numbers with which this particular copy of TurboDOS was serialized, and may be used in application programs to help prevent unauthorized use.

> **Update (TurboDOS 1.44):** Release 1.44 has no serial number. BX and DX are always 0. The version number is still 0x14, and the flag works as before.

> **Update (after TurboDOS 1.45):** DX returns the release as four decimal digits, two for each part: 0x0145 for 1.45. BX is still 0. The systems of the releases 1.44 and 1.45 return 0 in both registers. Up to 1.43 the origin number is not 0. A program therefore finds a release in DX only if BX is 0 and DX is not.

This function also returns the TurboDOS version number, and a flag which indicates whether or not the current log-on is privileged.

### T-Function 13

**Set Compatibility Flags**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 13 |
| DL | compatibility flags:<br>bit 7 = permissive flag<br>bit 6 = suspend flag<br>bit 5 = global-write flag<br>bit 4 = mixed-mode flag<br>bit 3 = logical flag<br>bit 2 = global-inhibit flag (update)<br>(bits 1-0 not defined) |

### Explanation

The Set Compatibility Flags function enables a program to modify the rules by which file sharing is done. The meaning of each compatibility flag is described in section 2.

When the program terminates, the compatibility flags revert automatically to the default values assigned to the public symbol COMPAT at system generation.

### T-Function 14

**Log-On/Log-Off**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 14 |
| DX | 0xFFFF (if log-off) |
| DL | user number 0-31 (if log-on)<br>with bit 7 set for privileged |
| DH | current disk drive (if log-on):<br>-1 for no change<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if request invalid |

### Explanation

The Log-On/Log-Off function is provided to support log-on security via the LOGON and LOGOFF commands. To log-on, this function is called with the desired user number in register DL (with bit 7 set if a privileged log-on is desired), and with the desired current drive in register DH (or -1 for no change in current drive). To log-off, the function is called with DX set to 0xFFFF.

After a log-off, another log-on request is not honored until a warm-start or C-function 0 (System Reset) has occurred.

NOTE: When this function is called from a resident system process, the argument in DH is ignored.

### T-Function 15

**Load File**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 15 |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 |

### Explanation

The Load File function performs no operation under 8086 TurboDOS. Use C-function 59 (Program Load) to load programs and overlays stored in .CMD format.

### T-Function 16

**Activate Do-File**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 16 |
| DS:DX | FCB address (to activate) |
| DX | 0 (to cancel) |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if file not found |

### Explanation

The Activate Do-File function causes the file specified by the FCB drive, name, and type fields (bytes 0 through 11) to be activated as a do-file. The file need not have been opened. Any currently-active do-file and/or command line is stacked (to be reactivated when the new do-file has been processed to completion). The principal purpose of this function is to support the DO command.

This function may also be called with DX set to zero to cancel all active and stacked do- files.

### T-Function 17

**Disable/Enable Autoload**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 17 |
| DL | 0 to disable autoload<br>-1 to enable autoload |

### Explanation

The Disable/Enable Autoload function may be used to disable the warm-start autoload feature of TurboDOS, or to re-enable the feature after it has been disabled.

TurboDOS automatically disables the warm- start autoload feature whenever it fails to find the file WARMSTRT.AUT on the current disk during a warm-start. Creating such a file on disk (or changing the current disk to one that contains such a file) will not result in autoloading unless the autoload feature is explicitly re-enabled by means of this function.

### T-Function 18

**Send Command Line**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 18 |
| DS:DX | buffer address (to send) |
| DX | 0 (to cancel) |

### Explanation

The Send Command Line function allows a program to specify the next command line to be processed by TurboDOS after the program terminates. The buffer address is passed in DS:DX. The first byte of the buffer must contain the command line byte-length, and the command line text must occupy the second and succeeding bytes of the buffer. Any currently-active command line is stacked, and the new command line is activated.

The commands are echoed to the console as they are executed, unless the command line starts with a leading command separator (backslant) character.

This function may also be called with DX set to zero to cancel all active and stacked command lines.

### T-Function 19

**Return Disk Allocation Information**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 19 |
| DL | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

**Returned Values**

| Register | Value |
|---|---|
| AL | block size:<br>3 for 1K blocks<br>4 for 2K blocks<br>:<br>7 for 16K blocks<br>plus: bit 7 set if fixed disk<br>bit 6 set if EXM=0 forced |
| CL | number of blocks in the directory |
| DX | number of blocks presently unused |
| BX | total number of blocks on the disk |

### Explanation

The Return Disk Allocation Information function returns various parameters concerning the logical organization of the specified disk drive.

### T-Function 20

**Return Physical Disk Information**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 20 |
| DL | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

**Returned Values**

| Register | Value |
|---|---|
| AL | physical sector size:<br>0 for 128-byte sectors<br>1 for 256-byte sectors<br>2 for 512-byte sectors<br>3 for 1K sectors<br>:<br>7 for 16K sectors |
| CX | number of reserved (boot) tracks |
| DX | total number of tracks on the disk |
| BX | number of sectors per track |

### Explanation

The Return Physical Disk Information function returns various parameters concerning the format and physical organization of the specified disk drive.

### T-Function 21

**Get/Set Drive Status**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 21 |
| DL | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |
| DH | 0 to set the drive read/write<br>1 to set the drive read-only<br>-1 to return the drive status |

**Returned Values**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if attempt to set drive status<br>while files are open |
| BL | 0 if drive is not ready<br>-1 if drive is ready |
| BH | 0 if drive is read/write<br>-1 if drive is read-only |

### Explanation

The Get/Set Drive Status function may be used to interrogate the ready and write-protect status of the drive specified by register DL. This function may also be used to change the write-protect status of the drive. The code passed in register DH controls which of these operations is performed, as indicated above.

### T-Function 22

**Physical Disk Access**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 22 |
| DS:DX | PDR packet address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if read/write successful, or<br>drive not ready<br>-1 if read/write unsuccessful, or<br>drive is ready |

### Explanation

The Physical Disk Access function provides direct access to the physical disk drivers. The principal purpose of this function is to support the BOOT, BACKUP, FORMAT, and VERIFY commands. It is honored for privileged log- ons only, and may be used only for disk drives local to the calling processor.

DS:DX contains the address of a 16-byte physical disk request (PDR) packet with the following structure:

| Offset | Description |
|---|---|
| 0 | disk operation code (0-4) |
| 1 | disk drive (0-15) |
| 2-3 | physical track number (base 0) |
| 4-5 | physical sector number (base 0) |
| 6-7 | number of sectors to read/write |
| 8-9 | number of bytes to read/write |
| 10-11 | DMA offset for read/write |
| 12-13 | DMA base (para) for read/write |
| 14-15 | disk specification table address |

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

If the PDR opcode is 3, the ready status of the specified drive is returned in register AL (0 if not ready, -1 if ready).

If the PDR opcode is 4, the specified track of the specified drive is formatted, using hardware-dependent formatting information provided at the specified DMA address.

NOTE: Opcodes 0 (read) and 1 (write) require that the PDR packet contain the address of a valid DST for the specified disk. Therefore, opcode 2 (return DST) should be invoked first to obtain the DST.

### T-Function 23

**Set Buffer Parameters**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 23 |
| DH | number of buffers (minimum 2) |
| DL | buffer size:<br>0 for 128-byte buffers<br>1 for 256-byte buffers<br>2 for 512-byte buffers<br>3 for 1K buffers<br>:<br>7 for 16K buffers |

### Explanation

The Set Buffer Parameters function enables the number and size of disk buffers to be changed. The principal purpose of this function is to support the BUFFERS command.

The specified number of buffers must be at least 2. If the specified number of buffers cannot be allocated due to insufficient memory, then TurboDOS allocates as many as it can. The specified buffer size must be as least as large as the largest physical disk sector size being used.

If this function is called from a slave processor without local disk storage, then the function is passed over the network to be processed in the master.

### T-Function 24

**Get Buffer Parameters**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 24 |

**Returned Values**

| Register | Value |
|---|---|
| BH | number of buffers |
| BL | buffer size:<br>0 for 128-byte buffers<br>1 for 256-byte buffers<br>2 for 512-byte buffers<br>3 for 1K buffers<br>:<br>7 for 16K buffers |

### Explanation

The Get Buffer Parameters function enables the number and size of disk buffers to be interrogated. The principal purpose of this function is to support the BUFFERS command.

If this function is called from a slave processor without local disk storage, then the function is passed over the network to be processed in the master.

### T-Function 25

**Lock/Unlock Drive**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 25 |
| DL | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |
| DH | 0 to unlock drive<br>-1 to lock drive |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if drive in-use or already<br>locked by another process |

### Explanation

The Lock/Unlock Drive function enables a program to secure a lock on a specified disk drive. This function is used by many TurboDOS commands such as BACKUP, CHANGE, FIXDIR, FIXMAP, FORMAT, and VERIFY to ensure that they cannot compromise the processing of other users.

### T-Function 26

**Flush/Free Buffers**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 26 |
| DL | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |
| DH | subfunction flags:<br>bit 7 set to free buffers uncon-<br>ditionally<br>bit 6 set to free buffers after<br>disk error abort<br>bit 5 set to continue after disk<br>error abort<br>bit 4 set to return after disk<br>error abort |

### Explanation

The Flush/Free Buffers function causes all written-to disk buffers for the specified disk drive to be written out (flushed) to the disk. This function may cause disk buffers for the specified drive to be freed, conditionally or unconditionally, according to the subfunction flags passed in register DH.

It is suggested that this function be used prior to media changes and physical disk access (T-function 22).

### T-Function 27

**Get/Set Print Mode**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 27 |
| DL | print mode:<br>0 to print direct<br>1 to print spooled<br>2 to print to the console<br>-1 to leave print mode unchanged |
| DH | printer assignment (if mode = 0)<br>queue assignment (if mode = 1)<br>-1 to leave assignment unchanged |
| CH | spool drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P<br>-1 to leave spool drive unchanged |

**Returned Values**

| Register | Value |
|---|---|
|  | If B = D = E = -1 on entry, returns with: |
| AL | current spool drive |
| BH | current printer or queue assignment |
| BL | current print mode |

### Explanation

The Get/Set Print Mode function is used to set or interrogate print routing, and is provided to support the PRINT command.

Printer and queue assignments are coded thus: 1 for A, 2 for B, ..., 16 for P. Assignment to queue zero causes print files to be left unqueued. Assignment to printer zero causes print output to be discarded. Setting the assignment, mode, or spool drive implies an immediate end-of-print-job condition. If registers CH, DH, and DL are all set to -1, this function simply interrogates and returns the current assignment, mode, and drive.

### T-Function 28

**Signal End-of-Print**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 28 |

### Explanation

The Signal End-of-Print function causes an end-of-print condition. If spooling is in effect, the current print file is closed and (if appropriate) enqueued for background printing.

An end-of-print condition may also occur as the result of a warm-start, attention request, or end-of-print character.

### T-Function 29

**Get/Set De-Spool Mode**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 29 |
| CH | printer:<br>0 for printer A<br>1 for printer B<br>:<br>15 for printer P |
| DL | de-spool mode:<br>0 to process print job<br>1 to suspend print job<br>2 to begin print job over<br>3 to terminate print job<br>-1 to leave mode unchanged |
| DH | de-spool queue assignment:<br>0 to set printer off-line<br>1 for queue A<br>2 for queue B<br>:<br>16 for queue P<br>-1 to leave queue unchanged |

**Returned Values**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if invalid request<br>If D = E = -1 on entry, returns with: |
| BH | current queue assignment (0-16) |
| BL | current de-spool mode (0 or 1) |

### Explanation

The Get/Set De-Spool Mode function is used to control background printing, and is provided to support the PRINTER command. If registers DH and DL are both set to -1, this function simply interrogates and returns the current queue assignment and de-spool mode for the specified printer.

### T-Function 30

**Queue a Print File**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 30 |
| DS:DX | FCB address |
| BH | print queue:<br>0 for queue A<br>1 for queue B<br>:<br>15 for queue P |
| BL | user number (0-31), plus<br>bit 7 set to delete after printing |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if invalid request |

### Explanation

The Queue a Print File function enqueues a text file on a specified print queue for background printing. The file to be enqueued is identified by the FCB drive, name and type fields (bytes 0 through 11), together with the user number passed in register BL.

The drive specified by the FCB must be accessible by the processor in which the specified queue resides, otherwise the request is invalid. To check this, the function may be called with register BL set to -1, in which case the FCB drive and requested queue are checked for validity but no file is queued.

### T-Function 31

**Flush List Buffer**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 31 |

### Explanation

The Flush List Buffer function is used by TurboDOS during direct printing over the network to force any remaining buffered characters to be printed. There should be no need for an application program to call this function.

### T-Function 32

**Network List Out**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 32 |
| DL | output character |

### Explanation

The Network List Out function is used by TurboDOS during direct printing over the network. There should be no need for an application program to call this function.

### T-Function 33

**Remote Console I/O**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 33 |
| DL | console input character, or<br>0 if no console input available |
| DH | 0 to detach remote console<br>-1 to attach remote console |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if CONREM not present<br>1 if successful<br>-1 if executing in master |

### Explanation

The Remote Console I/O function works in conjunction with the CONREM console driver to support the MASTER command. It passes one byte of console input in register DL (if available), and returns a count byte and up to 127 bytes of console output at the current DMA address. There should be no need for an application program to call this function.

### T-Function 34

**Get Comm Channel Status**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 34 |
| DH | channel number, plus<br>bit 7 set if remote channel |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if input character not available<br>-1 if input character is available |

### Explanation

The Get Comm Channel Status function checks to see whether or not an input character is available on the specified comm channel. If a character is available, it returns A = -1. Otherwise, it returns A = 0.

### T-Function 35

**Comm Channel Input**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 35 |
| DH | channel number, plus<br>bit 7 set if remote channel |

**Returned Value**

| Register | Value |
|---|---|
| AL | input character |

### Explanation

The Comm Channel Input function obtains the next input character from the specified comm channel, and returns in in register AL. If no character is available, the calling program is suspended until a character is received.

### T-Function 36

**Comm Channel Output**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 36 |
| DH | channel number, plus<br>bit 7 set if remote channel |
| DL | output character |

### Explanation

The Comm Channel Output function outputs the character passed in register DL on the specified comm channel.

### T-Function 37

**Set Comm Baud Rate**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 37 |
| DH | channel number, plus<br>bit 7 set if remote channel |
| DL | baud rate code (bits 3-0):<br>0 for 50 baud 8 for 1800 baud<br>1 for 75 baud 9 for 2000 baud<br>2 for 110 baud 10 for 2400 baud<br>3 for 134.5 baud 11 for 3600 baud<br>4 for 150 baud 12 for 4800 baud<br>5 for 300 baud 13 for 7200 baud<br>6 for 600 baud 14 for 9600 baud<br>7 for 1200 baud 15 for 19200 baud<br>plus bit 7 set for att'n detection<br>bit 6 set for CTS handshaking<br>bit 5 set for input disabled |

### Explanation

The Set Comm Baud Rate function sets the baud rate and options passed in register DL on the specified comm channel.

### T-Function 38

**Get Comm Baud Rate**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 38 |
| DH | channel number, plus<br>bit 7 set if remote channel |

**Returned Value**

| Register | Value |
|---|---|
| AL | baud rate code (bits 3-0):<br>0 for 50 baud 8 for 1800 baud<br>1 for 75 baud 9 for 2000 baud<br>2 for 110 baud 10 for 2400 baud<br>3 for 134.5 baud 11 for 3600 baud<br>4 for 150 baud 12 for 4800 baud<br>5 for 300 baud 13 for 7200 baud<br>6 for 600 baud 14 for 9600 baud<br>7 for 1200 baud 15 for 19200 baud<br>plus bit 7 set for att'n detection<br>bit 6 set for CTS handshaking<br>bit 5 set for input disabled |

### Explanation

The Set Comm Baud Rate function interrogates the baud rate and options for the specified comm channel, and returns this information in register AL.

### T-Function 39

**Set Modem Controls**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 39 |
| DH | channel number, plus<br>bit 7 set if remote channel |
| DL | modem control vector:<br>bit 7 set for request-to-send<br>bit 6 set for data-terminal-ready<br>bits 5-0 unassigned |

### Explanation

The Set Modem Controls function sets the modem control signals in accordance with the vector passed in register DL on the specified comm channel.

### T-Function 40

**Get Modem Status**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 40 |
| DH | channel number, plus<br>bit 7 set if remote channel |

**Returned Value**

| Register | Value |
|---|---|
| AL | modem status vector:<br>bit 7 set for clear-to-send<br>bit 6 set for data-set-ready<br>bit 5 set for data-carrier-detect<br>bit 4 set for ring-indicator<br>bits 3-0 unassigned |

### Explanation

The Set Modem Status function interrogates the modem status signals for the specified comm channel, and returns this information as a vector in register AL.

### T-Function 41

**User-Defined Function**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 41 |
| CH | network routing:<br>0 if always processed locally<br>1d hex if routed per drive d<br>2p hex if routed per printer p<br>3q hex if routed per queue q<br>-1 if routed to default net addr<br>-2 if routed to net addr in DX |
| DX | user-defined argument passed,<br>or network address (if CH=-2) |
| BX | user-defined argument passed |

**Returned Values**

| Register | Value |
|---|---|
| AL | user-defined value returned |
| CX | user-defined value returned |
| DX | user-defined value returned |
| BX | user-defined value returned |

### Explanation

The User-Defined Function provides a means for adding user-defined extensions to the operating system taking full advantage of the TurboDOS networking facilities. On entry, register CH defines how the request is to be routed over the network. Registers DX and BX plus the 128-byte record at the current DMA address are all passed (over the network if necessary) to a user-defined module with the public entrypoint symbol USRFCN. Upon entry to the USRFCN routine, ES:CX contains the address of the 128-byte record that was passed. The USRFCN routine may return information to the caller in any of the registers AL-BX-CX-DX and in the 128-byte record.

### FATDIR Module

> **Update (TurboDOS86):** FATDIR was added by the TurboDOS86 project. It is not in release 1.43. 32-bit programs (type .386) have functions 232 through 235 for the same purpose, described in Chapter 4 of the _TurboDOS 86 32-Bit Programmer's Guide_.

FATDIR is a user-defined module which programs call through T-function 41. It provides directories on FAT drives (module FATMGR) and on the drives of the Linux file server tdfsd. The commands CD, MKDIR, RMDIR and DIR use it.

**Calling FATDIR**

| Register | Value |
|---|---|
| CL | 41 |
| CH | 10 hex + drive (0 for A), so that the call goes to the processor which has the drive |
| DL | drive (0 for A) |
| DH | 0, except for functions 0, 2 and 6 |
| BL | function number, see below |

The 128-byte record at the current DMA address holds the arguments and results. Use a DMA buffer of 128 bytes for every call, even if a function needs less.

The function numbers depend on the system generation, because other modules may be present. Find them first: put the name "FATDIR", padded with two spaces to 8 characters, in the record, and call with BL=0. Register AL returns the base number, or 0 if the processor which has the drive has no FATDIR module. Add the base number to the function numbers in this table:

| BL = base + | Function | Record on entry | AL returned |
|---|---|---|---|
| 0 | Change directory | path | 0/-1 |
| 1 | Get current directory | - | 0/-1 |
| 2 | Test for directories | - | 0/-1 |
| 3 | Make directory | path | 0/3/5 |
| 4 | Remove directory | path | 0/3/5 |
| 5 | Search directory | search request | 0/-1 |
| 6 | Get/set attributes | file name | 0/2/5 |
| 7 | Rename or move | two paths | 0/2/3/5 |

The values returned in AL are:

| AL | Meaning |
|---|---|
| 0 | successful |
| 2 | file not found |
| 3 | path not found |
| 5 | access denied: see the function |
| 0xFF | error, or the drive has no directories |

Any function may return 0xFF. A processor with FATDIR can also have CP/M format drives. For these the base number is found, but functions 0 through 7 return 0xFF. Use function 2 to test for this.

A path is a string of up to 127 characters, ended by a zero byte. The names are separated by \ or /. A path that starts with a separator starts at the root, any other at the current directory. "." and ".." have their usual meaning. A drive prefix such as "A:" is skipped: registers CH and DL select the drive.

FATDIR does not look at the current user number. Under user numbers 1 through 31 of a tdfsd drive, it still works on the directories of user 0. The directories 1 through 31 in the root of a tdfsd drive hold the files of these user numbers, and the functions do not reach them: function 0 returns -1 for a path into one. Functions 3, 4 and 7 return AL=3 for a path into one, and AL=5 for the directory itself.

**Function 0: Change Directory**

Makes the directory the current one for this drive. TurboDOS keeps a current directory for each combination of processor and drive, and uses it for all C-functions that take an FCB. It remains set when the program ends, so a program that changes it should restore it. If an error is returned, the current directory is unchanged.

With DH=1, tdfsd keeps the directory only for the process that makes the call, and returns DH=2. TurboDOS-Zig uses this to give each session its own directories. Other processors, and older versions of tdfsd, ignore DH.

**Function 1: Get Current Directory**

Returns the path of the current directory in the record, starting with "\\" and ended by a zero byte. The root is "\\". Register DH returns 0xFA for a FAT drive, where no user numbers other than 0 exist. For a tdfsd drive, DH is returned as passed, so pass DH=0. The result has room for a path of 63 characters. A longer path is returned incompletely, so avoid deeper directories.

**Function 2: Test for Directories**

With DH=0, returns AL=0 if the drive has directories. The record is not used.

With DH=1, it also returns the free space and the size of the disk in the record, both in K (1,024 bytes). Use this for a disk with more free space than T-function 19 can return, which is 1 gigabyte with blocks of 16K, and 128 megabytes with the 2K blocks of a tdfsd drive:

| Offset | Description |
|---|---|
| 0-3 | free space in K, 0 for a read-only tdfsd drive |
| 4-7 | size of the disk in K |

A size of 4 terabytes or more is returned as 0xFFFFFFFF. Systems and versions of tdfsd made before this was added return AL=0 and leave the record as it was. So set bytes 4-7 to zero before the call: if they are still zero after it, the size is not available. FATMGR reads the whole file allocation table for this call, as it does for T-function 19, which can take a second on a large disk.

**Function 3: Make Directory**

Creates the directory named last in the path. AL=5 means that the name exists already, or that the disk is full or read-only.

**Function 4: Remove Directory**

Removes an empty directory. AL=5 means that it is not empty, or that it or the disk is read-only. On a FAT drive, AL=5 also means that it is the current directory of a processor, which may be the calling one. On a tdfsd drive this is not checked: a processor whose current directory was removed finds no files there until it changes to another directory.

**Function 5: Search Directory**

Returns one entry of a directory. Unlike C-functions 17 and 18 (Search for First, Search for Next), it returns directories, dates and exact lengths, and other file functions may be called between two searches.

On entry, the record holds:

| Offset | Description |
|---|---|
| 0-1 | position, 0 for the first call |
| 2 | attributes to include |
| 3-13 | name and type, "?" matches any character |
| 22-23 | directory: 0xFFFF for the current one, 0 for the root, or the value returned by an earlier call |

If AL=0, it returns:

| Offset | Description |
|---|---|
| 0-1 | position for the next call |
| 2-12 | name and type |
| 13 | attributes |
| 14-15 | time of the last change |
| 16-17 | date of the last change |
| 18-21 | length in bytes |
| 22-23 | the directory searched |

The attributes are those of PC-DOS:

| Bit | Mask | Meaning |
|---|---|---|
| 0 | 0x01 | read-only |
| 1 | 0x02 | hidden |
| 2 | 0x04 | system |
| 3 | 0x08 | volume label |
| 4 | 0x10 | directory |
| 5 | 0x20 | changed since the last backup |

Ordinary files are always included. Hidden files, system files and directories are included only if their bits are set in byte 2. The value 0x08 returns only the volume label.

The time and date have the format of PC-DOS, and are zero if the file has no date:

| Word | Bits 15-11 | Bits 10-5 | Bits 4-0 |
|---|---|---|---|
| Time | hours | minutes | seconds / 2 |

| Word | Bits 15-9 | Bits 8-5 | Bits 4-0 |
|---|---|---|---|
| Date | year - 1980 | month | day |

The result overwrites the request. Before the next call, keep the position in bytes 0-1 and set bytes 2-13 again. In any directory except the root, the entries "." and ".." are returned, too. In the root of a tdfsd drive, the directories 1 through 31 hold the files of these user numbers.

**Function 6: Get or Set Attributes**

Bytes 0-10 of the record hold the name and type, padded with spaces, of a file in the current directory. "?" is not allowed.

With DH=0, the function returns bytes 13-23 as function 5 does. The name may also be that of a directory.

With DH=1, it sets the attributes to the value in byte 11. Only the bits of mask 0x27 are used. AL=5 means that the name is that of a directory, or that the drive is read-only.

**Function 7: Rename or Move**

Gives a file or directory a new name, a new place in the directories of the same drive, or both. The record holds two paths, each ended by a zero byte: the old one at offset 0 and the new one at offset 64. Each has up to 63 characters. The new path must include the name. AL=5 means that the new name exists already, or that access is denied. Do not move a directory into itself.

**Example**

This program displays the names of the directories in the current directory:

```
;  SUBDIR - list the subdirectories of the current directory
        MODULE  "SUBDIR"

        LOC     Data#

MODNAM: BYTE    "FATDIR  "
NOTSUP: BYTE    "No directories on this drive",13,10,"$"
CRLF:   BYTE    13,10,"$"
DRIVE:  BYTE    0
BASE:   BYTE    0
NEXT:   WORD    0
RECORD: RES     128

        LOC     Code#

START:: MOV     CL,=25          ; get current drive
        INT     0xE0
        MOV     DRIVE,AL
        MOV     DX,&RECORD      ; set DMA address
        MOV     CL,=26
        INT     0xE0
        PUSH    DS              ; module name to the record
        POP     ES
        MOV     SI,&MODNAM
        MOV     DI,&RECORD
        MOV     CX,=8
        CLD
        REP     MOVS    BYTE
        MOV     BL,=0           ; function 0: find module
        CALL    FATDIR
        TEST    AL,AL
        JZ      NOMOD
        MOV     BASE,AL
        MOV     BL,AL           ; probe: is it such a drive?
        ADD     BL,=2
        CALL    FATDIR
        TEST    AL,AL
        JZ      SEARCH
NOMOD:  MOV     DX,&NOTSUP
        MOV     CL,=9
        INT     0xE0
        JMPS    DONE
SEARCH: MOV     AX,NEXT         ; the whole request, each time
        MOV     RECORD,AX
        MOV     BYTE RECORD+2,=0x10     ; include directories
        PUSH    DS
        POP     ES
        MOV     DI,&RECORD+3    ; any name
        MOV     CX,=11
        MOV     AL,='?'
        CLD
        REP     STOS    BYTE
        MOV     WORD RECORD+22,=0xFFFF  ; current directory
        MOV     BL,BASE
        ADD     BL,=5
        CALL    FATDIR
        TEST    AL,AL
        JNZ     DONE
        MOV     AX,RECORD
        MOV     NEXT,AX
        TEST    BYTE RECORD+13,=0x10
        JZ      SEARCH          ; an ordinary file
        MOV     BYTE RECORD+13,='$'
        MOV     DX,&RECORD+2
        MOV     CL,=9
        INT     0xE0
        MOV     DX,&CRLF
        MOV     CL,=9
        INT     0xE0
        JMPS    SEARCH
DONE:   MOV     CL,=0
        INT     0xE0

FATDIR: MOV     CH,DRIVE        ; call the owner of the drive
        OR      CH,=0x10
        MOV     DL,DRIVE
        MOV     DH,=0
        MOV     CL,=41
        INT     0xDF
        RET

        END
```

Assemble it with "TASM SUBDIR.A -X". Then enter "TLINK SUBDIR.CMD", and answer the first prompt * with SUBDIR and the second with RETURN.

NOTE: FATDIR is available on FAT drives only if the modules FATMGR and USRSUP of TurboDOS86 "pcsmp" are included during TurboDOS system generation. tdfsd always has it. In any other TurboDOS, the search for the module returns AL=0.

### PCPOWER Module

> **Update (TurboDOS86):** PCPOWER was added by the TurboDOS86 project. It is not in release 1.43.

PCPOWER is a user-defined module in the master of a PC with several processors (TurboDOS86 "pcsmp"). Programs call it through T-function 41 to switch the computer off or to restart it. Before that, it writes the disk buffers of all local drives, and the lengths of all open files on FAT drives.

| Register | Value |
|---|---|
| CL | 41 |
| CH | -1, so that the call goes to the master, or 0 for a program that runs on the master |
| BL | function number, see below |

Find the base number first, as with FATDIR: put the name "PCPOWER", padded with one space to 8 characters, in the record, and call with BL=0.

| BL = base + | Function | AL returned |
|---|---|---|
| 0 | Test for power off | 0 if function 1 works on this computer, otherwise 0xFF |
| 1 | Power off | 0xFF if the computer is still running |
| 2 | Restart | 0xFF if the computer is still running |

Power off works only on virtual machines of QEMU, such as those of Proxmox. Restart works on a real PC too. If one of them succeeds, it does not return. If it fails, nothing is lost and all programs go on.

Programs on other processors are not ended first. What they have written to closed files, and to open files on FAT drives, is on the disk. After an open file on a CP/M drive, only closing it does that.

### T-Function 42

**Reorganize Disk Directory**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 42 |
| DL | disk drive:<br>0 for drive A<br>1 for drive B<br>:<br>15 for drive P |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 if disk write-protected<br>or has files open |

### Explanation

The Reorganize Disk Directory function reorganizes the directory on the disk drive specified in register DL. If the hashed-directory flag bit in the volume label has been changed, this function will convert a hashed directory into linear format (or vice versa). The principal purpose of this function is to support the FIXDIR command.

NOTE: In certain cases, this function may take a very long time to complete (possibly hours), and cannot be interrupted once invoked.

> **Update (TurboDOS 1.43 release bulletin):** T-functions 44 through 49 were added to support the file-sharing and record-locking features of MS-DOS 3.1 used by TurboDOS/PC. Software 2000 recommends that they not be used in application programs, because they are subject to change in future releases. Functions marked ‡ were introduced before 1.43.

### T-Function 44

**Open File (sharing)**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 44 |
| CH | sharing vector |
| DX | FCB address |
| BL | three-way flag (0, 1 or -1) |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 otherwise |

### Explanation

The sharing vector passed in register CH is defined as follows:

| Bit | 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
|---|---|---|---|---|---|---|---|---|
| Meaning | DR | DW | DC | DP | AR | AW | AC | AP |

Bits 7-4 are sharing bits: DR = deny read, DW = deny write, DC = deny compatibility, DP = deny permissive. Bits 3-0 are access bits: AR = access read, AW = access write, AC = access compatibility, AP = access permissive.

If BL = 0, the file identified in the FCB is opened. The action is identical to C-function 15 (Open File) except that sharing is specified by the sharing vector in CH rather than by FCB interface attributes F5 and F6, and the S2 byte of the FCB is not zeroed.

If BL = 1, the file is opened as above, and the directory S1 byte is also returned at FCB[32].

If BL = -1, the file is opened as above, and the exact byte-length of the file is also returned as a 32-bit integer at FCB[32-35].

### T-Function 45

**Make File (sharing) ‡**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 45 |
| CH | sharing vector |
| DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 otherwise |

### Explanation

The sharing vector passed in register CH is the same as described for T-function 44. The file identified in the FCB is created and opened. The action is identical to C-function 22 (Make File) except that sharing is specified by the sharing vector in CH rather than by FCB interface attributes F5 and F6, and the S2 byte of the FCB is not zeroed.

### T-Function 46

**Lock Region ‡**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 46 |
| DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 otherwise |

### Explanation

This function locks a region of a file. The region is specified by a byte-offset and a byte-length passed as 32-bit integers at the current DMA address and DMA+4, respectively.

### T-Function 47

**Unlock Region ‡**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 47 |
| DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 otherwise |

### Explanation

This function unlocks a region of a file. The region is specified by offset and length passed at the current DMA address, as described for T-function 46, and must be exactly the same region specified in a previous lock.

### T-Function 48

**Set File Length**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 48 |
| DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 otherwise |

### Explanation

This function updates the exact byte-length of a file. The new byte-length is passed as a 32-bit integer at the current DMA address.

### T-Function 49

**Return File Length**

**Entry Arguments**

| Register | Value |
|---|---|
| CL | 49 |
| DX | FCB address |

**Returned Value**

| Register | Value |
|---|---|
| AL | 0 if successful<br>-1 otherwise |

### Explanation

This function returns the exact byte-length of a file as a 32-bit integer at the current DMA address.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
