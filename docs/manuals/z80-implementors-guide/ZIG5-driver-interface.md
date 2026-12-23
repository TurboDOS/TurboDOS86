[TurboDOS 1.4 Z80 Implementor's Guide](README.md)

# Chapter 5: Driver Interface

This section explains how to code hardware- dependent device driver modules, and presents formal interface specifications for each category of driver required by TurboDOS.

Following this section is a large appendix that contains assembler source listings of actual driver modules. The sample drivers cover a wide range of peripheral devices, and provide an excellent starting point for your driver development work.

### General Notes

Drivers modules are coded with standard public entrypoint names, and linked to TurboDOS using the GEN command. You may package your drivers into as many or few separate modules as you like. In general, it is easier to reconfigure TurboDOS for a variety of devices if the driver for each device is packaged as a separate module.

TurboDOS is designed to accomodate multiple disk, console, printer, and network drivers. For disk drivers, for instance, the DSKAST is normally set up to refer to disk driver entrypoints DSKDRA#, DSKDRB#, DSKDRC#, and so forth. Each disk driver should be coded with the public entrypoint DSKDR@ (DSKDR% using PASM). The GEN command automatically maps successive definitions of such names by replacing the trailing @ by A, B, C, etc. The same technique may be used for console, printer, and network driver entrypoints.

You must code driver routines to preserve the stack and index registers X and Y, but you may use other registers as desired.

### Initialization

Hardware initialization and interrupt vector set-up should be performed in an initialization routine labelled with the public entry symbol HDWNIT::. TurboDOS calls this routine during cold-start with interrupts disabled.

Your HDWNIT:: routine _must not_ enable interrupts or make calls to WAIT# or DELAY#. In most cases, HDWNIT:: will contain a series of calls to individual driver initialization subroutines contained in other modules.

One-time initialization code that is not needed again should be assembled under the special location counter ?INIT?, so that it doesn't take up space in the resident operating system.

### Console Driver

A console driver should be labelled with the public entry symbol CONDR@ (CONDR%:: using PASM). A console number (from CONAST) is passed in register B. The driver must perform a console I/O operation according to the operation code passed in register E:

| E-reg | Function |
|---|---|
| 0 | Return status in A, char in C |
| 1 | Return input character in A |
| 2 | Output character passed in C |
| 8 | Enter error-message mode |
| 9 | Exit error-message mode |
| 10 | Conditional output char in C |

If E=0, the driver determines if a console input character is available. If no character is available, the driver returns A=0. If an input character is available, the driver returns A=-1 and the input character in C, _but must not "consume" the character_. TurboDOS depends upon this look-ahead capability to detect attention requests. The driver must not dispatch (via WAIT# or DELAY#) when processing an E=0 call.

If E=1, the driver obtains an input character (waiting if necessary) and returns it in A.

If E=2, the driver displays the output character passed in C (waiting if necessary).

If E=8, the driver prepares to display a TurboDOS error message; if E=9, it reverts to normal. TurboDOS always precedes each error message with an E=8 call and follows it with an E=9 call. This gives the driver an opportunity to take special action (25th line, reverse video, etc.) for error messages. For simple consoles, the driver should output a CR-LF in response to E=8 and E=9 calls.

If E=10, the driver determines whether or not it can accept a console output character without dispatching (via WAIT# or DELAY#). If so, it outputs the character passed in C, and returns A=-1 to indicate that the character was accepted. However, if the driver cannot accept a console output character without dispatching, it returns A=0 to indicate that the character was not accepted; TurboDOS will then make an E=2 call to output the same character. This special conditional output call is used by TurboDOS to optimize console output speed by avoiding certain dispatch-related overhead whenever possible.

You should make a special effort to code the console driver to execute the minimum number of instructions possible, especially functions 0, 2, and 10. Excessive use of subroutine calls, stack operations, and other time- consuming coding techniques can make the difference between running the console device at full rated speed or something less. Study the sample driver listings in the appendix with this in mind.

### Printer Driver

A printer driver should be labelled with the public entry symbol LSTDR@ (LSTDR%:: using PASM). A printer number (from PTRAST) is passed in register B. The driver must perform a printer output operation according to the operation code passed in register E:

| E-reg | Function |
|---|---|
| 2 | Print character passed in C |
| 7 | Perform end-of-print-job action |

If E=2, the driver prints the output character passed in C (waiting if necessary).

If E=7, the driver takes any appropriate end- of-print-job action. This is quite hardware- dependent, and may include slewing to top-of- form, homing the print head, dropping the ribbon, and so forth.

### Disk Driver

A disk driver should be labelled with the public entry symbol DSKDR@ (DSKDR%:: using PASM). The driver performs the physical disk operation specified by the Physical Disk Request (PDR) packet whose address is passed by TurboDOS in index register X. The structure of the PDR packet is:

| Offset | Contents |
|---|---|
| ;physical | disk request (PDR) packet |
| 0(X) | .BYTE OPCODE ;operation code |
| 1(X) | .BYTE DRIVE ;drive (base 0) |
| 2(X) | .WORD TRACK ;track (base 0) |
| 4(X) | .WORD SECTOR ;sector (base 0) |
| 6(X) | .WORD SECCNT ;#sectors to rd/wr |
| 8(X) | .WORD BYTCNT ;#bytes to rd/wr |
| 10(X) | .WORD DMAADR ;DMA addr to rd/wr |
| 12(X) | .WORD DSTADR ;DST address |
| ;copy of | disk specification table (DST) |
| 14(X) | .BYTE BLKSIZ ;block size (3-7) |
| 15(X) | .WORD NMBLKS ;#blocks on disk |
| 17(X) | .BYTE NMBDIR ;#directory blocks |
| 18(X) | .BYTE SECSIZ ;sector size (0-7) |
| 19(X) | .WORD SECTRK ;sectors per track |
| 21(X) | .WORD TRKDSK ;tracks on disk |
| 23(X) | .WORD RESTRK ;reserved tracks |

The operation to be performed by the driver is specified in the first byte of the PDR packet (OPCODE) as follows:

| OPCODE | Function |
|---|---|
| 0 | Read sectors from disk |
| 1 | Write sectors to disk |
| 2 | Determine disk type, return DST |
| 3 | Determine if drive is ready |
| 4 | Format track on disk |

If OPCODE=0, the driver reads SECCNT physical sectors (or equivalently, BYTCNT bytes) into DMAADR, starting at TRACK and SECTOR on DRIVE. The driver returns A=0 if the operation is successful, or A=-1 if an unrecoverable error occurs. TurboDOS may request multiple consecutive sectors to be read, but will never request an operation that extends past the end of the track.

If OPCODE=1, the driver writes SECCNT physical sectors (or BYTCNT bytes) from DMAADR, starting at TRACK and SECTOR on DRIVE. The driver returns A=0 if the operation is successful, or A=-1 if an unrecoverable error occurs. TurboDOS may request multiple consecutive sectors to be written, but will never request an operation that extends past the end of the track.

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

The driver returns A=-1 if the operation is successful, or A=0 if the drive is not ready or the disk type is unrecognizable. On successful return, TurboDOS moves a copy of the DST into 14(X) through 24(X), where it is available for subsequent operations.

If OPCODE=3, the driver determines whether DRIVE is ready, and returns A=-1 if it is ready or A=0 if not.

If OPCODE=4, the driver formats (initializes) TRACK on DRIVE, using hardware-dependent formatting information at DMAADR (put there by the FORMAT command). The driver returns A=0 if successful, or A=-1 if an unrecoverable error occurs.

### Bank-Select Driver

Banked-memory systems must include a bank- select driver labelled with the public entry symbol SELBNK::. The function of this routine is simply to select the memory bank (0 or 1) passed in register A. The routine should be coded under the special location counter ?BANK? to ensure it is situated in unswitched common memory. In addition, the SELBNK:: routine must preserve all registers other than A.

All interrupt-driven drivers in a banked- memory system must be designed to service interrupts properly regardless of which bank is active when an interrupt occurs. Drivers for DMA disk controllers must ensure that DMA operations transfer into or out of bank 0 only. Study the sample drivers in the appendix for suggested techniques.

### Network Driver

A network circuit driver should be labelled with the public entry symbol CKTDR@ (CKTDR%:: using PASM). A message buffer address is passed in register DE. The driver must either send or receive a network message, according to the operation code passed in register C:

| C-reg | Function |
|---|---|
| 0 | Receive message into buffer at DE |
| 1 | Send message from buffer at DE |

If C=0, the driver receives a network message into the message buffer whose address is passed in DE (waiting if necessary). If a message is received successfully, the driver returns A=0. If an unrecoverable malfunction of any remote processor is detected, the driver returns A=-1 with the network address of the crashed processor in DE.

If C=1, the driver sends a network message from the message buffer whose address is passed in DE. If the message is sent successfully, the driver returns A=0. If the message could not be sent because of an unrecoverable malfunction of the destination processor, the driver returns A=-1 with the network address of the crashed processor in DE.

The structure of a network message buffer is shown on the next page. The first two words of the buffer are reserved for a linkage used by TurboDOS, and should be ignored by the driver. The 11-byte message header and variable-length message body should be sent or received over the circuit. The driver needs to look at only the first two header fields (MSGLEN and MSGDID) and possibly the last field (MSGFCD).

**Network Driver**

```
; message buffer format
        .WORD ?        ;linkage (ignored)
        .WORD ?        ;   "        "
; 11-byte message header
        .BYTE MSGLEN   ;msg length
        .WORD MSGDID   ;destination addr
        .BYTE MSGPID   ;process id
        .WORD MSGSID   ;source addr
        .WORD MSGOID   ;originator addr
        .BYTE MSGOPR   ;orig'r process id
        .BYTE MSGLVL   ;forwarding level
        .BYTE MSGFCD   ;msg format code
; variable-length body
        .BLKB 7        ;registers ACBEDLH
        .BLKB 1        ;user # and flags
        .BLKB 37       ;optional FCB data
        .BLKB 128      ;optional record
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

The length field MSGLEN represents the number of bytes in the message, including the header and body (but excluding the linkage). On a receive request (C=0), TurboDOS presets MSGLEN to the maximum allowable message length, and expects MSGLEN to contain the actual message length on return. On a send request (C=1), TurboDOS presets MSGLEN to the actual length of the message to be sent.

In a master/slave network, it is often desirable for the circuit driver in the master to periodically "poll" the slave processors on the circuit to detect any slave malfunctions quickly and to effect recovery. If the driver reports that a slave has crashed (by returning A=-1 and DE=network-address), then the circuit driver must not accept any further messages from that slave until TurboDOS has completed its recovery process.

TurboDOS signals the driver that such recovery is complete by sending a dummy message destined for the slave in question with a length of zero. The driver should not actually send such a message to the slave, but could initiate whatever action is appropriate to reset the slave and download a new copy of the slave operating system.

A slave must request an operating system download by sending a special download request message to the master (usually done by a bootstrap routine). The download request message consists of a standard 11-byte header (with MSGPID, MSGOID and MSGFCD zeroed) followed by a 1-byte body containing a "download suffix" character. The master processor addressed by MSGDID will return a reply message whose 128-byte body is the first record of the download file OSSLAVEx.SYS (where "x" is the specified download suffix).

The slave continues to send download request messages and to receive successive download records until it receives a short reply message (1-byte body) signifying end-of-file. The first word of the downloaded file specifies the base address to which the downloaded system should be moved, and the second word specifies the total byte-length of the system. The single byte passed as the body of the final short message identifies the system disk, and should be passed to the system in register A.

The entire failure detection, failure recovery, and slave downloading procedure is very hardware-dependent. Study the driver listing in the appendix for guidance.

### Comm Driver

The comm driver supports the TurboDOS communications extensions (T-functions 34-40), and may be omitted if these functions are not used. The driver should be labelled with the public entry symbol COMDRV::. A comm channel number is passed in register B. The driver must perform an I/O operation according to the operation code passed in register E:

| E-reg | Function |
|---|---|
| 0 | Return input status in A |
| 1 | Return input character in A |
| 2 | Output character passed in C |
| 3 | Set channel baud rate from C |
| 4 | Return channel baud rate in A |
| 5 | Set modem controls from C |
| 6 | Return modem status in A |

If E=0, the driver determines if an input character is available. If one is available, the driver returns A=-1, otherwise A=0.

If E=1, the driver obtains an input character (waiting if necessary) and returns it in A.

If E=2, the driver outputs the character passed in C.

If E=3, the driver sets the channel baud rate according to the baud-rate code passed in C. If E=4, the driver returns the channel baud- rate code in A. See T-functions 37 and 38 in the _Z80 Programmer's Guide_ for baud-rate code definitions.

If E=5, the driver sets the modem controls according to the bit-vector passed in C. If E=6, the driver returns the modem status vector in A. See T-functions 39 and 40 in the _Z80 Programmer's Guide_ for bit-vector definitions.

### Clock Driver

The real-time clock driver does not take the form of a subroutine called by TurboDOS, as do the other drivers described in this section. Rather, the clock driver generally consists of an interrupt service routine which responds to interrupts from a periodic interrupt source (preferably 50 to 60 times a second). The interrupt service routine should call DLYTIC# once per system tick (to synchronize DELAY# requests). It should also call RTCSEC# once per second (that is, every 50 to 60 ticks) to update the system time and date. Finally, it should exit by jumping to ISRXIT# to provide a periodic dispatcher time-slice. Excluding initialization code, a typical clock driver might be coded thus:

```
RTCCNT: .BYTE 60       ;divide-by-60 cntr
RTCISR: SSPD  INTSP#   ;save user's SP
        LXI   SP,INTSTK# ;SP=aux stack
        PUSH  PSW      ;save registers
        PUSH  B        ;  "      "
        PUSH  D        ;  "      "
        PUSH  H        ;  "      "
        IN    PORT     ;reset interrupt
        CALL  DLYTIC#  ;signal one tick
        LXI   H,RTCCNT ;get div-by-60 cnt
        DCR   M        ;decrement counter
        JRNZ  ..X      ;not 60 ticks yet
        MVI   M,60     ;reset counter
        CALL  RTCSEC#  ;signal one second
..X:    POP   H        ;restore registers
        POP   D        ;   "        "
        POP   B        ;   "        "
        POP   PSW      ;   "        "
        LSPD  INTSP#   ;restore user's SP
        JMP   ISRXIT#  ;go to dispatcher
```

If the hardware is capable of determining the date and time-of-day at cold-start (by means of a battery-powered clock, for example), the clock driver may initialize the following public symbols in the RTCMGR module:

```
SECS::  .BYTE 0        ;seconds 0-59
MINS::  .BYTE 0        ;minutes 0-59
HOURS:: .BYTE 0        ;hours   0-24
JDATE:: .WORD 8001H    ;Julian date
                       ;base 31-Dec-47
```

### Bootstrap

The bootstrap is usually contained in a ROM or on a boot track. Its function is to search all disk drives for the TurboDOS loader program OSLOAD.COM, and to load and execute it if found. To generate a bootstrap, use the GEN command to combine the standard bootstrap module OSBOOT with your own hardware-dependent driver. Your driver must define the following public entry symbols: INIT, SELECT, READ, XFER, and RAM.

INIT:: is called once to perform any required hardware initialization. It returns with the load base address (where OSLOAD.COM will be loaded) in HL. This address should normally be 0100H, but may have to be higher for a bootstrap ROM in low-memory.

SELECT:: is called to select the disk drive passed in A (0-15). If the selected drive is not ready or non-existent, it returns A=0. Otherwise, it returns A=-1 and the address of an 11-byte disk specification table (DST) in HL. The DST format is described on page 5-7.

READ:: is called to read one physical sector from the last-selected drive. The track is passed in BC, the sector in DE, and the DMA address in HL. It must return A=0 if successful, or A=-1 if an unrecoverable error occurred.

XFER:: is transferred to at the end of the bootstrap process. In most cases, it needs only to set location 0080H to zero (to simulate a null command tail) and jump to 0100H. However, if INIT returned a loader base other than 0100H, then XFER must move the loader down to 0100H before executing it.

RAM:: defines a 64-byte area that OSBOOT can use for working storage. It should not be located where OSLOAD.COM will be loaded!

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
