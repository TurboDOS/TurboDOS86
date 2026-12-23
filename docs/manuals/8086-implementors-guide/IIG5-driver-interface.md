[TurboDOS 1.4 8086 Implementor's Guide](README.md)

# Chapter 5: Driver Interface

This section explains how to code hardware- dependent device driver modules, and presents formal interface specifications for each category of driver required by TurboDOS.

Following this section is a large appendix that contains assembler source listings of actual driver modules. The sample drivers cover a wide range of peripheral devices, and provide an excellent starting point for your driver development work.

### General Notes

Drivers modules are coded with standard public entrypoint names, and linked to TurboDOS using the TLINK command. You may package your drivers into as many or few separate modules as you like. In general, it is easier to reconfigure TurboDOS for a variety of devices if the driver for each device is packaged as a separate module.

TurboDOS is designed to accomodate multiple disk, console, printer, and network drivers. For disk drivers, for instance, the DSKAST is normally set up to refer to disk driver entrypoints DSKDRA#, DSKDRB#, DSKDRC#, and so forth. Each disk driver should be coded with the public entrypoint DSKDR_. TLINK automatically maps successive definitions of such names by replacing the trailing _ by A, B, C, etc. The same technique may be used for console, printer, and network driver entrypoints.

You must code driver routines to preserve CS, DS, SS, SP, SI and DI registers, but you may use other registers as desired.

### Initialization

Hardware initialization and interrupt vector set-up should be performed in an initialization routine labelled with the public entry symbol HDWNIT::. TurboDOS calls this routine during cold-start with interrupts disabled.

Your HDWNIT:: routine _must not_ enable interrupts or make calls to WAIT# or DELAY#. In most cases, HDWNIT:: will contain a series of calls to individual driver initialization subroutines contained in other modules.

### Memory Table

All 8086 TurboDOS systems must include a table that specifies the size and layout of main memory. The table must be labelled with the public symbol MEMTBL. It must begin with a byte value that specifies the number of discontiguous regions of main memory (up to eight), followed by two words for each region which specify the base address and length of the segment (both in paragraphs). The first segment in the table must be large enough to contain the resident portion of 8086 TurboDOS plus the dynamic workspace (given by OSMLEN).

The following example illustrates the simple case of a system with 256K of contiguous memory starting at zero:

```
MODULE  "MEMTBL"       ;module ident
        LOC   Data#    ;data segment
MEMTBL::               ;memory spec table
        BYTE  1        ;just one region
        WORD  0x40     ;base (paragraph)
        WORD  0x4000-0x40  ;length (para)
        END
```

Note that the first 0x40 paragraphs (1K bytes) are reserved for 8086 interrupt vectors and must not be included in MEMTBL.

### Console Driver

A console driver should be labelled with the public entry symbol CONDR_. A console number (from CONAST) is passed in register CH. The driver must perform a console I/O operation according to the operation code passed in register DL:

| DL= | Function |
|---|---|
| 0 | Return status in AL, char in CL |
| 1 | Return input character in AL |
| 2 | Output character passed in CL |
| 8 | Enter error-message mode |
| 9 | Exit error-message mode |
| 10 | Conditional output char in CL |

If DL=0, the driver determines if a console input character is available. If no character is available, the driver returns AL=0. If an input character is available, the driver returns AL=-1 and the input character in CL, _but must not "consume" the character_. TurboDOS depends upon this look-ahead capability to detect attention requests. The driver must not dispatch (via WAIT# or DELAY#) when processing a DL=0 call.

If DL=1, the driver returns an input character in AL (waiting if necessary).

If DL=2, the driver displays the output character passed in CL (waiting if necessary).

If DL=8, the driver prepares to display a TurboDOS error message; if DL=9, it reverts to normal. TurboDOS always precedes each error message with an DL=8 call and follows it with an DL=9 call. This gives the driver an opportunity to take special action (25th line, reverse video, etc.) for error messages. For simple consoles, the driver should output CR-LF in response to DL=8 or 9.

If DL=10, the driver determines whether or not it can accept a console output character without dispatching (via WAIT# or DELAY#). If so, it outputs the character passed in CL, and returns AL=-1 to indicate that the character was accepted. However, if the driver cannot accept a console output character without dispatching, it returns AL=0 to indicate that the character was not accepted; TurboDOS will then make an DL=2 call to output the same character. This special conditional output call is used by TurboDOS to optimize console output speed by avoiding certain dispatch-related overhead whenever possible.

You should make a special effort to code the console driver to execute the minimum number of instructions possible, especially functions 0, 2, and 10. Excessive use of subroutine calls, stack operations, and other time- consuming coding techniques can make the difference between running the console device at full rated speed or something less. Study the sample driver listings in the appendix with this in mind.

### Printer Driver

A printer driver should be labelled with the public entry symbol LSTDR_. A printer number (from PTRAST) is passed in register CH. The driver must perform a printer output operation according to the operation code passed in register DL:

| DL= | Function |
|---|---|
| 2 | Print character passed in CL |
| 7 | Perform end-of-print-job action |

If DL=2, the driver prints the output character passed in CL (waiting if necessary).

If DL=7, the driver takes any appropriate end-of-print-job action. This is quite hardware-dependent, and may include slewing to top-of-form, homing the print head, dropping the ribbon, and so forth.

### Disk Driver

A disk driver should be labelled with the public entry symbol DSKDR_. The driver performs the physical disk operation specified by the Physical Disk Request (PDR) packet whose address is passed by TurboDOS in index register SI. The structure of the PDR packet is:

| Offset | Contents |
|---|---|
| ;physical | disk request (PDR) packet |
| 0[SI] | BYTE OPCODE ;operation code |
| 1[SI] | BYTE DRIVE ;drive (base 0) |
| 2[SI] | WORD TRACK ;track (base 0) |
| 4[SI] | WORD SECTOR ;sector (base 0) |
| 6[SI] | WORD SECCNT ;#sectors to rd/wr |
| 8[SI] | WORD BYTCNT ;#bytes to rd/wr |
| 10[SI] | WORD DMAOFF ;DMA offs to rd/wr |
| 12[SI] | WORD DMABAS ;DMA base to rd/wr |
| 14[SI] | WORD DSTADR ;DST address |
| ;copy of | disk specification table (DST) |
| 16[SI] | BYTE BLKSIZ ;block size (3-7) |
| 17[SI] | WORD NMBLKS ;#blocks on disk |
| 19[SI] | BYTE NMBDIR ;#directory blocks |
| 20[SI] | BYTE SECSIZ ;sector size (0-7) |
| 21[SI] | WORD SECTRK ;sectors per track |
| 23[SI] | WORD TRKDSK ;tracks on disk |
| 25[SI] | WORD RESTRK ;reserved tracks |

The operation to be performed by the driver is specified in the first byte of the PDR packet (OPCODE) as follows:

| OPCODE | Function |
|---|---|
| 0 | Read sectors from disk |
| 1 | Write sectors to disk |
| 2 | Determine disk type, return DST |
| 3 | Determine if drive is ready |
| 4 | Format track on disk |

If OPCODE=0, the driver reads SECCNT physical sectors (or equivalently, BYTCNT bytes) into DMAOFF/DMABAS, starting at TRACK and SECTOR on DRIVE. The driver returns AL=0 if the operation is successful, or AL=-1 if an unrecoverable error occurs. TurboDOS may request multiple consecutive sectors to be read, but will never request an operation that extends past the end of the track.

If OPCODE=1, the driver writes SECCNT physical sectors (or BYTCNT bytes) from DMAOFF/DMABAS, starting at TRACK and SECTOR on DRIVE. The driver returns AL=0 if the operation is successful, or AL=-1 if an unrecoverable error occurs. TurboDOS may request multiple consecutive sectors to be written, but will never request an operation that extends past the end of the track.

If OPCODE=2, the driver must determine the type of disk mounted in DRIVE, and must return, in the DSTADR field of the PDR packet, the address of an 11-byte disk specification table (DST) structured as follows:

| Offset | Description |
|---|---|
| 0 | block size (3=1K,4=2K,...,7=16K) |
| 1-2 | total number of blocks on disk |
| 3 | number of directory blocks |
| 4 | sector size (0=128,...,7=16K) |
| 5-6 | number of sectors per track |
| 7-8 | number of tracks on the disk |
| 9-10 | number of reserved (boot) tracks |

The first byte of the DST (BLKSIZ) specifies the allocation block size in bits 2-0. In addition, bit 7 is set if the disk is fixed (non-removable), and bit 6 is set if file extents are limited to 16K (EXM=0).

The driver returns AL=-1 if the operation is successful, or AL=0 if the drive is not ready or the disk type is unrecognizable. On successful return, TurboDOS moves a copy of the DST into 16[SI] through 26[SI], where it is available for subsequent operations.

If OPCODE=3, the driver determines whether DRIVE is ready, and returns AL=-1 if it is ready or AL=0 if not.

If OPCODE=4, the driver formats (initializes) TRACK on DRIVE, using hardware-dependent formatting information at DMAOFF/DMABAS (put there by the FORMAT command). The driver returns AL=0 if successful, or AL=-1 if an unrecoverable error occurs.

### Network Driver

A network circuit driver should be labelled with the public entry symbol CKTDR_. A message buffer address is passed in register DX. The driver must either send or receive a network message, according to the operation code passed in register CL:

| CL= | Function |
|---|---|
| 0 | Receive message into buffer at DX |
| 1 | Send message from buffer at DX |

If CL=0, the driver receives a network message into the message buffer whose address is passed in DX (waiting if necessary). If a message is received successfully, the driver returns AL=0. If an unrecoverable malfunction of any remote processor is detected, the driver returns AL=-1 with the network address of the crashed processor in DX.

If CL=1, the driver sends a network message from the message buffer whose address is passed in DX. If the message is sent successfully, the driver returns AL=0. If the message could not be sent because of an unrecoverable malfunction of the destination processor, the driver returns AL=-1 with the network address of the crashed processor in DX.

The structure of a network message buffer is shown on the next page. The first two words of the buffer are reserved for a linkage used by TurboDOS, and should be ignored by the driver. The 11-byte message header and variable-length message body should be sent or received over the circuit. The driver needs to look at only the first two header fields (MSGLEN and MSGDID) and possibly the last field (MSGFCD).

**Network Driver**

```
; message buffer format
        WORD  ?        ;linkage (ignored)
        WORD  ?        ;   "        "
; 11-byte message header
        BYTE  MSGLEN   ;msg length
        WORD  MSGDID   ;destination addr
        BYTE  MSGPID   ;process id
        WORD  MSGSID   ;source addr
        WORD  MSGOID   ;originator addr
        BYTE  MSGOPR   ;orig'r process id
        BYTE  MSGLVL   ;forwarding level
        BYTE  MSGFCD   ;msg format code
; variable-length body
        RES   7        ;registers
        RES   1        ;user # and flags
        RES   37       ;optional FCB data
        RES   128      ;optional record
```

The message format code field MSGFCD contains bit-encoded flags that define the format and context of each network message. This field may be ignored by most simple drivers, but its contents may be useful in complex network environments. Encoding of MSGFCD is:

| Bit | Meaning |
|---|---|
| 0 | first message of session |
| 1 | last message of session |
| 2 | continuation message follows |
| 3 | request includes FCB data |
| 4 | request includes record data |
| 5 | reply includes FCB data |
| 6 | reply includes record data |
| 7 | this is a reply message |

The length field MSGLEN represents the number of bytes in the message, including the header and body (but excluding the linkage). On a receive request (CL=0), TurboDOS presets MSGLEN to the maximum allowable message length, and expects MSGLEN to contain the actual message length on return. On a send request (CL=1), TurboDOS presets MSGLEN to the actual length of the message to be sent.

In a master/slave network, it is often desirable for the circuit driver in the master to periodically "poll" the slave processors on the circuit to detect any slave malfunctions quickly and to effect recovery. If the driver reports that a slave has crashed (by returning AL=-1 and DX=network-address), then the circuit driver must not accept any further messages from that slave until TurboDOS has completed its recovery process.

TurboDOS signals the driver that such recovery is complete by sending a dummy message destined for the slave in question with a length of zero. The driver should not actually send such a message to the slave, but could initiate whatever action is appropriate to reset the slave and download a new copy of the slave operating system.

A slave must request an operating system download by sending a special download request message to the master (usually done by a bootstrap routine). The download request message consists of a standard 11-byte header (with MSGPID, MSGOID and MSGFCD zeroed) followed by a 1-byte body containing a "download suffix" character. The master processor addressed by MSGDID will return a reply message whose 128-byte body is the first record of the download file OSSLAVEx.SYS (where "x" is the specified download suffix).

The slave continues to send download request messages and to receive successive download records until it receives a short reply message (1-byte body) signifying end-of-file. The single byte passed as the body of the final short message identifies the system disk, and should be passed to the system in register AL.

The entire failure detection, failure recovery, and slave downloading procedure is very hardware-dependent. Study the driver listing in the appendix for guidance.

### Comm Driver

The comm driver supports the TurboDOS communications extensions (T-functions 34-40), and may be omitted if these functions are not used. The driver should be labelled with the public entry symbol COMDRV. A comm channel number is passed in register CH. The driver must perform an I/O operation according to the operation code passed in register DL:

| DL= | Function |
|---|---|
| 0 | Return input status in AL |
| 1 | Return input character in AL |
| 2 | Output character passed in CL |
| 3 | Set channel baud rate from CL |
| 4 | Return channel baud rate in AL |
| 5 | Set modem controls from CL |
| 6 | Return modem status in AL |

If DL=0, the driver determines if an input character is available. If one is available, the driver returns AL=-1, otherwise AL=0.

If DL=1, the driver returns an input character in AL (waiting if necessary).

If DL=2, the driver outputs the character passed in CL.

If DL=3, the driver sets the channel baud rate according to the baud-rate code passed in CL. If DL=4, the driver returns the channel baud-rate code in AL. See T-functions 37 and 38 in the _8086 Programmer's Guide_ for baud-rate code definitions.

If DL=5, the driver sets the modem controls according to the bit-vector passed in CL. If DL=6, the driver returns the modem status vector in AL. See T-functions 39 and 40 in the _8086 Programmer's Guide_ for bit-vector definitions.

### Clock Driver

The real-time clock driver does not take the form of a subroutine called by TurboDOS, as do the other drivers described in this section. Rather, the clock driver generally consists of an interrupt service routine which responds to interrupts from a periodic interrupt source (preferably 50 to 60 times a second). The interrupt service routine should call DLYTIC# once per system tick (to synchronize DELAY# requests). It should also call RTCSEC# once per second (that is, every 50 to 60 ticks) to update the system time and date. Finally, it should exit by jumping to ISRXIT# to provide a periodic dispatcher time-slice. Excluding initialization code, a typical clock driver might be coded thus:

```
RTCCNT: BYTE  60       ;divide-by-60 cntr
RTCISR: PUSH  AX       ;save registers
        PUSH  BX       ;  "      "
        PUSH  CX       ;  "      "
        PUSH  DX       ;  "      "
        PUSH  DS       ;  "      "
        CALL  GETSDS#  ;get system DS
        CALL  DLYTIC#  ;signal one tick
        DEC   RTCCNT   ;decrement counter
        JNZ   __X      ;not 60 ticks yet
        MOV   RTCCNT,=60  ;reset counter
        CALL  RTCSEC#  ;signal one second
__X:    MOV   DX,&EOIR ;DX=&end-of-int
        MOV   AX,=INTN ;AX=interrupt#
        OUT   DX,AX    ;reset interrupt
        POP   DS       ;restore registers
        POP   DX       ;   "        "
        POP   CX       ;   "        "
        POP   BX       ;   "        "
        POP   AX       ;   "        "
        JMP   ISRXIT#  ;go to dispatcher
```

If the hardware is capable of determining the date and time-of-day at cold-start (by means of a battery-powered clock, for example), the clock driver may initialize the following public symbols in the RTCMGR module:

```
SECS::  BYTE  0        ;seconds 0-59
MINS::  BYTE  0        ;minutes 0-59
HOURS:: BYTE  0        ;hours   0-24
JDATE:: WORD  0x8001   ;Julian date
                       ;base 31-Dec-47
```

### Bootstrap

The bootstrap is usually contained in a ROM or on a boot track. Its function is to search all disk drives for the TurboDOS loader program OSLOAD.CMD, and to load and execute it if found. To generate a bootstrap, use TLINK to combine the standard bootstrap module OSBOOT.O with your own hardware-dependent driver. Your driver must define the following public names: INIT, SELECT, READ, XFER, CODE, and DATA.

INIT:: is called once to perform any required hardware initialization. It returns with register AX set to the paragraph address of the load base (where the file OSLOAD.CMD should be loaded into memory by the bootstrap). This address should be chosen so that OSLOAD will not overlay the bootstrap or the operating system to be loaded.

SELECT:: is called to select the disk drive passed in AL (0-15). If the selected drive is not ready or non-existent, it returns AL=0. Otherwise, it returns AL=-1 and the address of an 11-byte disk specification table (DST) in register SI (see page 5-7).

READ:: is called to read one physical sector from the last-selected drive. The track is passed in CX, the sector in DX, the DMA offset in BX, and the DMA base in ES. It must return AL=0 if successful, or AL=-1 if an unrecoverable error occurred.

XFER:: is transferred to at the end of the bootstrap process. In most cases, this routine must set register DS to the base paragraph address of the loader (normally the load base returned by INIT:: plus 8 to allow for the .CMD header), set location DS:0080 to zero (to simulate a null command tail), and jump to the loader (using a JMPF to set CS=DS and IP=0x100).

CODE:: defines the base paragraph (CS value) under which the bootstrap itself is to be executed. OSBOOT loads this value into register CS before calling INIT::, SELECT::, READ:: or XFER::.

DATA:: defines the base paragraph (DS value) of a 128-byte RAM area that OSBOOT may use for working storage. (It should not be located where OSLOAD.CMD will be loaded!) OSBOOT loads this value into register DS before calling INIT::, SELECT::, READ:: or XFER::.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
