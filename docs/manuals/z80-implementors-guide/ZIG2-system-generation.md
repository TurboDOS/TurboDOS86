[TurboDOS 1.4 Z80 Implementor's Guide](README.md)

# Chapter 2: System Generation

This section explains the TurboDOS system generation procedure in detail. It describes how to use the GEN command to link a desired set of TurboDOS modules together, and details the numerous system patch points which may be modified during system generation. Step-by- step procedures and examples are provided.

### Introduction

The functional modules of TurboDOS are distributed in relocatable form (.REL files). Hardware-dependent driver modules are furnished in the same fashion. The TurboDOS GEN command is a specialized linker used to bind the desired combination of modules together into an executable version of TurboDOS. The GEN command also includes a symbolic patch facility used to modify a variety of operating system parameters.

To generate a complete TurboDOS system, you typically must use the GEN command several times. At minimum, you have to generate both a loader OSLOAD.COM and a master operating system OSMASTER.SYS. For a networking system you also have to generate a slave operating system OSSLAVE.SYS. Complex networks may require generation of several different slave or master configurations. Finally, you may have to use GEN to generate a cold-start bootstrap routine for the start-up PROM or boot track.

At cold-start, the bootstrap routine loads the loader program OSLOAD.COM into the TPA of the master computer and executes it. OSLOAD loads the master operating system from the file OSMASTER.SYS into the upper portion of memory. The master operating system then down-loads the slave operating system from the file OSSLAVE.SYS over the network into each slave computer.

### GEN Command

The GEN command is a specialized linker for software modules in Microsoft relocatable format, and is designed primarily for use in TurboDOS system generation.

**Syntax**

```
GEN srcefile {destfile} {;options}
```

### Explanation

The GEN command links a specified collection of relocatable modules together into a single executable program. The "srcefile" argument specifies the names of two input files: a configuration file "srcefile.GEN" and a parameter file "srcefile.PAR". The "destfile" argument specifies the name of the executable output file to be created (normally type .COM or .SYS). If "destfile" is omitted, then the "srcefile" argument is also used as the name of the executable output file, and should include an explicit file type (.COM or .SYS).

If the configuration file "srcefile.GEN" is found, it must contain the list of relocatable modules (.REL files) to be linked together. If the configuration file is not found, then the GEN command operates in an interactive mode. You are prompted by an asterisk * to enter a series of directives from the console. The syntax of each directive is:

```
relfile {,relfile}... {;comment}
```

A null directive terminates the prompting sequence and causes processing to proceed.

After obtaining the list of modules from the file or console, GEN links all of the modules together, a two-pass process that displays the name of each module as it is encountered.

When the linking phase is complete, GEN looks for a parameter file "srcefile.PAR" and processes it if found. The parameter file (if present) must be a text file containing symbolic patches. The syntax of each .PAR file entry is:

```
location = value {,value}... {;comment}
```

where the "value" arguments are to be stored in consecutive memory locations starting with the address specified by "location".

The "location" argument may be the name of a public symbol, a hexadecimal number, or an expression composed of names and hex numbers connected by + or - operators. Hex numbers must begin with a digit (for example, 0FFFF) to distinguish them from names. The "location" expression must be followed by an equal-sign = character.

The "value" arguments may be expressions (as defined above) or quoted ASCII strings, and must be separated by commas. A "value" expression is stored as a 16-bit word if its value exceeds 255 or if it is enclosed in parentheses; otherwise, it is stored as an 8- bit byte. A quoted ASCII string may be enclosed by either quotes "..." or apostrophes '...', and is stored as a sequence of 8- bit bytes. Within a quoted string, ASCII control characters may be specified by using circumflex (example: "^X" denotes CTRL-X).

After the .PAR file (if any) is processed and the necessary patches made, GEN writes the executable file out to disk.

Each relocatable TurboDOS module is magnetically serialized with a unique serial number. The serial number consists of two components: an "origin number" which identifies the issuing TurboDOS licensee, and a "unit number" which uniquely identifies each copy of TurboDOS issued by that licensee. The GEN command verifies that all modules to be linked are serialized consistently, and serializes the executable file accordingly.

> **Update (TurboDOS 1.44):** The modules of release 1.44 have no serial number, and GEN links them as they are. It still checks modules that have one, such as an old driver: their origin number must be 18H, the one of GEN, and all of their unit numbers must be the same. Otherwise it reports a serial number violation.

**Options**

| Option | Explanation |
|---|---|
| ;Kxxxx | Indicates that a system for a banked-memory environment is to be generated, and defines the hexadecimal base address "xxxx" of the common (non-switched) memory segment. |
| ;Lxxxx | Defines the hexadecimal address<br>"xxxx" as the lower boundary of the executable program. Default for .COM files is ;L0100. |
| ;M | Prints a load map. |
| ;S | Prints a sorted symbol table. |
| ;Uxxxx | Defines the hexadecimal address<br>"xxxx" as the upper boundary of the executable program. Default for .SYS files is ;UFFFF. |
| ;X | Diagnoses any references to undefined symbols. Default is not to diagnose such references, since they are quite normal in<br>TurboDOS system generation. |

### Example

In the following example, GEN is used to link a single-user TurboDOS system for a banked- memory system, using the modules listed in OSMASTER.GEN and the patches in OSMASTER.PAR, creating the executable file OSMASTER.SYS.

```
0A}GEN_OSMASTER.SYS_;MKC000
Copyright 1984, Software 2000, Inc.
* ; Single-user without spooling
* ; Banked-memory, common starts at C000
* STDSINGL  ;standard single-user system
* BNKMGR    ;banked-memory system
* CPMSUP    ;seldom-used CP/M functions
* BNKDRV    ;bank-select driver
* CONDRV    ;console driver
* LSTDRV    ;printer driver
* SPDDRV    ;serial/parallel driver
* RTCDRV    ;real-time clock driver
* DSKDRV    ;floppy disk driver
* DST58F    ;disk spec table 5/8 floppy
* NITDRV    ;driver initialization
* INTDRV    ;driver interrupt handler

Pass 1
LCLUSR LCLTBL CMDINT AUTLOD SGLUSR etc.

Pass 2
LCLUSR LCLTBL CMDINT AUTLOD SGLUSR etc.

Processing parameter file:
; Patches for single-user w/o spooling
AUTUSR = 80 ;logon to user 0 privileged
NMBUFS = 8  ;number of disk buffers
PTRAST = 2  ;printer on channel 2
EOPCHR = "^Z" ;end-of-print character
SRHDRV = 1  ;search drive A
PRTMOD = 0  ;direct printing mode

Writing output file A:OSMASTER.SYS
0A}
```

**Error Messages**

```
File name missing from command
Invalid input file name
Non-privileged user
Serial number violation
Not enough memory
Vacuous input file(s)
Unexpected EOF in input file
Disk is full
Can't make output file
No input files
Can't open input file
Load address out-of-bounds
Multiple defined starting address
Duplicate symbol: <name>
Undefined symbol: <name>
```

### Patch Points

The following table describes various public symbols in TurboDOS which you may wish to modify using the symbolic patch facility of the GEN command. (Other patch points may exist in hardware-dependent drivers, but they are beyond the scope of this document.)

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| ABTCHR | "^C" | CONTBL | Abort character (after attention). |
| ATNBEL | "^G" | CONTBL | Attention-received warning character. |
| ATNCHR | "^S" | CONTBL | Attention character. May be patched to another character if the default value of CTRL-S is needed by application programs. A common choice is zero (NUL), which allows the console BREAK key to be used as an attention key. |
| AUTUSR | 0FF | AUTLOG | Automatic log-on user number. Default value of 0FF requires that user log-on via LOGON command. If automatic log-on desired at cold-start, patch AUTUSR to the desired user number (00-1F), and set the sign-bit if a privileged log-on is desired. Generally patched to 80 in single-user systems to cause automatic privileged log-on to user zero. |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| BFLDLY | (012C) | FLUSHR | Buffer flush delay determines how often disk buffers are written to disk, stated in system "ticks". Default value (300 decimal) causes buffers to be flushed about every five seconds (assuming 60 ticks per second). |
| BUFSIZ | 3 | BUFMGR | Default disk buffer size (0=128, 1=256, 2=512, 3=1K,..., 7=16K). Default value specifies 1K disk buffers. |
| CKTAST | (0000),CKTDRA, | NETTBL | (0100),CKTDRB, (0200),CKTDRC, (0300),CKTDRD Circuit assignment table defines network topology. Contains NMBCKT two-word entries, one for each network circuit to which this processor is attached. The first word of each entry specifies the network address by which this processor is known on a particular circuit, and the second word specifies the entrypoint address of the circuit driver responsible for that circuit. (Possibly several circuits may be handled by the same driver.) |
| CLBLEN | 9D | CMDINT | Command line buffer length defines longest permissible command line. The default value permits two 80-char lines. |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| CLPCHR | "}" | CMDINT | Command line prompt character. |
| CLSCHR | "\" | CMDINT | Command line separator character. |
| COLDFN | 0,"COLDSTRT","AUT" | AUTLOD | File name and drive for cold-start autoload processing (in FCB format). |
| COMPAT | 0 | FILCOM | Default compatibility flags which define rules to be used for file-sharing. Patch to 0F8 to relax most MP/M restrictions. Per the 1.43 release bulletin, bit 2 (04H) is the global-inhibit flag, which blocks access to user 0 global files from other user numbers. |
| CONAST | 0,CONDRA | CONTBL | Console assignment table defines how console I/O is handled. First byte passed to console driver, and commonly defines the channel number (e.g., serial port) to be used for the console. Following word specifies the entrypoint address of the console driver to be used. |
| CPMVER | 31 | NONFIL | CP/M BDOS version number returned by C-function 12 in L-register. |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| CURBNK | 1 | BNKMGR | Initial memory bank selected for TPA at cold-start. Applicable to banked-memory systems only. Patch to 0 to select nonbanked mode at cold-start. |
| DEFDID | (0000) | NETTBL | Default network destination ID, used for routing all network requests that are not related to a particular disk drive, queue or printer. In a slave, DEFDID should be set to the network address of the master. |
| DSKAST | 00,DSKDRA,01,DSKDRB, | DSKTBL | 0FF,(0000),0FF,(0000),... Disk assignment table, an array of 16 three-byte entries (one for each drive letter A-P) that defines which drives are local, remote, and invalid. For a local drive, the first byte must not have the sign-bit set. That byte is passed to the disk driver, and is commonly used to differentiate between multiple drives connected to a single controller. The following word specifies the entrypoint address of the disk driver to be used. For a remote drive, the first byte must have the sign-bit set. The low-order bits of that byte specify the drive letter to be accessed on the remote processor. The following word specifies the network address of the remote processor. |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| DSKAST | (Continued) | DSKTBL | For an invalid drive, the first byte must be 0FF, and the following word should be (0000). NOTE: In slave configurations STDSLAVE and STDSLAVX, the default values are: DSKAST = 80,(0000),81,(0000), 82,(0000),83,(0000), ...,8E,(0000),8F,(0000) |
| DSPPAT | 01,01,01,...,01 | LSTTBL | De-spool printer assignment table, an array of 16 bytes (one for each printer letter A-P) that defines the initial queue to which each printer is assigned. Hex values 01 through 10 correspond to queues A-P, and 0 means that the printer is off-line. The default value assigns all printers to queue A. |
| ECOCHR | "^P" | CONTBL | Echo-print character (after attention). |
| EOPCHR | 0 | LSTTBL | End-of-print character. May be patched to any non-null character, in which case the presence of that character in the print output stream will automatically signal an end-of-print-job condition. The value zero disables this feature. |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| FWDTBL | (0FFFF),(0FFFF),(0FFFF), | NETTBL | (0FFFF),0FF Network forwarding table, an array of two-byte entries that define any explicit message forwarding routes to be used by this processor. The first byte of each entry specifies a "foreign" circuit number N, and the second byte a "domestic" circuit number C. Any messages destined for circuit N will be routed via circuit C. This table is variable-length, terminated by 0FF, and defaults to empty. |
| LDCOLD | 0FF | AUTLOD | Cold-start autoload enable flag. Patch to zero if you want to disable the coldstart autoload feature (COLDSTRT.AUT). |
| LDWARM | 0FF | AUTLOD | Warm-start autoload enable flag. Patch to zero if you want to disable the warmstart autoload feature (WARMSTRT.AUT). |
| LOADFN | 0,"OSMASTER","SYS" | OSLOAD | Default file name and drive (in FCB format) loaded by OSLOAD.COM. Drive field (FCB byte 0) may be patched to an explicit drive value to inhibit scanning. |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| LOGUSR | 1F | FILCOM | User number for logged-off state. Default value is 31 decimal. |
| MAXMBS | 0 | NETMGR | Maximum number of message buffers that will ever be allocated. Default value of 0 means number of message buffers is limited only to size of available memory. |
| MAXRPS | 0 | NETMGR | Maximum number of reply packets that will ever be allocated. Default value of 0 means number of reply packets is limited only to the size of available memory. |
| MEMBLL | (1100) | MEMMGR | Memory base lower limit, prevents allocation of dynamic memory space below this address when bank 0 is selected. Default value guarantees minimum of 4K TPA in bank 0 (enough to run BANK or BUFFERS). |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| MEMRES | (0100) | LCLUSR | Memory reserve, used when loading a program into TPA to provide a safety margin between the base of dynamic memory space and the top of bank 0 TPA. This allows dynamic space to grow by MEMRES bytes before the program in bank 0 TPA has to be aborted by TurboDOS. The MEMRES value may have to be increased above the 256byte default value for reliable operation especially in non-banked network masters. |
| MEMTOP | (0FFFF) | OSLOAD | Top of memory address for purposes of the RAM diagnostic test performed by OSLOAD. Patch to (0000) to omit test altogether. |
| NMBCKT | 1 | NETTBL | Number of network circuits to which this processor is connected. |
| NMBMBS | 0 | NETMGR | Number of message buffers pre-allocated at cold-start. Message buffers are allocated dynamically as needed, but this may cause fragmentation which prevents you from obtaining more TPA by reducing the size of the disk buffer pool. If this is important, patching NMBMBS to a suitable positive value will eliminate the problem (twice the number of network nodes is a good starting value to try). |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| NMBRPS | 0 | NETMGR | Number of reply packets pre-allocated at cold-start. Reply packets are allocated dynamically as needed, but this may cause fragmentation which prevents you from obtaining more TPA by reducing the size of the disk buffer pool. If this is important, patching NMBRPS to a suitable positive value will eliminate the problem. (The number of network nodes is a good starting value to try.) |
| NMBSVC | 2 | NETSVC | Number of network server processes to be activated. (The number of network nodes is a good starting value to try.) |
| NMBUFS | 4 | BUFMGR | Default number of disk buffers allocated at cold-start. Must be at least 2. For optimum performance, allocate as many buffers as possible (consistent with TPA and other memory requirements). |
| PRTCHR | "^L" | CONTBL | End-print character (after attention). This is a console attention-response, not to be confused with EOPCHR. |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| PRTMOD | 1 | LCLTBL | Initial print mode for local user. The default value of 1 specifies spooling. Patch to 0 for direct, or 2 for console. |
| PTRAST | 00,LSTDRA,0FF,(0000), | LSTTBL | 0FF,(0000),0FF,(0000),... Printer assignment table, an array of 16 three-byte entries (one for each printer letter A-P) that defines which printers are local, remote, and invalid. For a local printer, the first byte must not have the sign-bit set. That byte is passed to the disk printerr, and is commonly defines the channel number (e.g., serial port) to be used for the printer. The following word specifies the entrypoint address of the printer driver to be used. For a remote printer, the first byte must have the sign-bit set. The low-order bits of that byte specify the printer letter to be accessed on the remote processor. The following word specifies the network address of the remote processor. For an invalid printer, the entry should be 0FF,(0000). NOTE: In slave configurations STDSLAVE and STDSLAVX, the default values are: PTRAST = 80,(0000),81,(0000), 82,(0000),83,(0000), ...,8E,(0000),8F,(0000) |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| QUEAST | 00,(0000),0FF,(0000), | LSTTBL | 0FF,(0000),0FF,(0000),... Queue assignment table, an array of 16 three-byte entries (one for each queue letter A-P) that defines which queues are local, remote, and invalid. For a local queue, all three bytes must be set to zero. For a remote queue, the first byte must have the sign-bit set. The low-order bits of that byte specify the queue letter to be accessed on the remote processor. The following word specifies the network address of the remote processor. For an invalid queue, the entry should be 0FF,(0000). NOTE: In slave configurations STDSLAVE and STDSLAVX, the default values are: QUEAST = 80,(0000),81,(0000), 82,(0000),83,(0000), ...,8E,(0000),8F,(0000) |
| QUEDLY | (0000) | QUEMGR | Polling delay used in unconditional Read Queue (when queue is empty) and Write Queue (when queue is full), stated in system "ticks". If RTC driver is available, patch to largest delay that yields reasonable queue performance. |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| QUEDRV | 0FF | QUEMGR | Drive used for FIFOs that emulate MP/M queues. Default value 0FF means use the system disk (disk from which TurboDOS was loaded at cold-start). Patch to 00 - 0F to specify a particular drive A-P. |
| QUEPTR | 1 | LCLTBL | Initial queue or printer assignment. If PRTMOD = 1 (spooling), QUEPTR specifies a queue assignment. If PRTMOD = 0 (direct) QUEPTR specifies a printer assignment. In both cases, hex values 01 through 10 correspond to letters A-P, and zero means do not queue or print off-line. |
| RCNMSK | 0FF | MPMSUP | Mask used in deriving a console number from a network node in C-function 153. |
| RCNOFF | 0 | MPMSUP | Offset used in deriving a console number from a network node in C-function 153. |
| RESCHR | "^Q" | CONTBL | Resume character (after attention). |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| SCANDN | 0 | OSLOAD | Scan direction flag for OSLOAD. Patch to 0FFH to scan P-to-A (instead of A-to-P). |
| SLVFN | "OSSLAVE ","SYS" | NETSVC | Name and type of file (in FCB format) to be down-loaded into slave processors. |
| SPLDRV | 0FF | LCLTBL | Initial spool drive. Default value 0FF spools to system disk (from which Turbo- DOS was loaded at cold-start). Patch to 00 - 0F to specify a drive A-P. |
| SRHDRV | 0 | CMDINT | Search drive for command files. Patch to 01 - 10 hex to search drive A-P if command is not found on current drive, or patch t0 0FF to search system disk (from which TurboDOS was loaded at cold-start). Default value 0 disables this feature. |
| SUBFN | 0,"$$$ ","SUB" | SUBMIT | Submit file name searched for by optional CP/M submit-file emulator. |
| WARMFN | 0,"WARMSTRT","AUT" | AUTLOD | File name and drive for warm-start autoload processing (in FCB format). |

### Network Operation

TurboDOS accomodates a wide variety of network topologies, ranging from the simplest point-to-point master/slave networks to the most complex star, ring, and hierarchical structures.

### Network Model

A TurboDOS network is defined to consist of up to 255 _circuits_, with up to 255 _nodes_ (processors) on each circuit. Each node has a unique 16-bit _network address_ consisting of an 8-bit circuit number plus an 8-bit node number (on that circuit).

Any processor may be connected to several circuits, if desired. A processor connected to multiple circuits has multiple network addresses, one for each circuit. Such a processor even may be set up to perform message forwarding from one circuit to another, permitting dialogue between network nodes that do not share a common circuit between them (more on this later).

### Network Tables

The actual network topology is defined by a series of tables in each processor. The tables are set up during system generation, and define the network as "seen" from the viewpoint of each processor. The tables are:

| Symbol | Description |
|---|---|
| NMBCKT | A byte value that defines the number of network circuits to which this processor is connected. |

**Network Tables**

| Symbol | Description |
|---|---|
| CKTAST | The circuit assignment table containing NMBCKT entries defining the network address by which this processor is known on each circuit, and specifying the network circuit driver responsible for each handling each circuit. |
| DSKAST | The disk assignment table that specifies for all drive letters<br>A-P which are local, remote, and invalid. This table specifies a network address for each remote drive, and a disk driver for each local drive. |
| PTRAST | The printer assignment table that specifies for all printer letters A-P which are local, remote, and invalid. This table specifies a network address for each remote printer, and a printer driver for each local printer. |
| QUEAST | The queue assignment table that specifies for all queue letters<br>A-P which are local, remote, and invalid. This table specifies a network address for each remote queue. |
| DEFDID | The default network destination<br>ID, used for routing all network requests that are not related to a specific disk drive, printer, or queue. |

**Network Tables**

| Symbol | Description |
|---|---|
| FWDTBL | The message forwarding table that specifies any additional circuits (not directly connected to this processor) which may be accessed via explicit message forwarding, and how messages destined for such circuits are to be routed. |

These tables are pre-defined with default values to make set-up of simple master/slave networks very easy. For complex multi- circuit networks, the set-up is somewhat more complicated (as might be expected).

Refer to the preceding _Patch Points_ subsection for details of the organization and defaults for these network tables.

### Message Forwarding

The forwarding module of TurboDOS (NETFWD) supports both "implicit" and "explicit" forwarding of network messages. To understand the distinction, consider the case of a network with three processors (P1, P2, and P3) connected by two circuits (C1 and C2) as follows:

```
____                ____               ____
    |              |    |             |
 P1 |------C1------| P2 |------C2-----| P3
____|              |____|             |____
```

A program running in P1 makes an access to drive D. Suppose the disk assignment tables in the three processors are set up in the following fashion:

```
.  P1's  DSKAST  defines its drive D  as  a
   remote reference to P2's drive B.

.  P2's  DSKAST  defines its drive B  as  a
   remote  reference to P3's drive A.

.  P3's  DSKAST  defines its drive A  as  a
   local device attached directly to P3.
```

In this case, P1's access to its drive D actually winds up implicitly accessing P3's drive A. This is _implicit_ forwarding.

Alternatively, suppose P1's DSKAST defines its drive D as a remote reference to P3's drive A, and that P1's FWDTBL provides that messages destined for circuit C2 may be routed via C1. In this case, P1 sends a request to P3 on circuit C1. P2 receives the request, recognizes that it should be forwarded, and retransmits the request to P3 via circuit C2. Thus, P1 accesses P3's drive A with the assistance of P2, but this time P1 is not aware of P2's role in the transaction. This is _explicit_ forwarding.

### A Complex Example

Let's take a reasonably complex network situation and see how to construct the required .GEN and .PAR files.

Our hardware is an S-100 microcomputer system consisting of a Z80 CPU board, a 64K memory board, hard disk and floppy disk controller boards (all these make up the master processor), and several single-board slave processors on the same bus. The master processor is interfaced to two printers, one daisywheel and the other matrix, via RS232 serial ports. The daisywheel printer is on serial port 0 and uses XON/XOFF protocol, while the matrix printer is on port 1 and uses clear-to-send handshaking. In addition, the master has a high-speed RS422 interface connecting it to another S-100 system of similar configuration some distance away.

We want to configure a TurboDOS system for this hardware that permits all of the users of each S-100 system to access the hard disk, floppy disks, and printers attached to both the local and remote S-100 system. We might create the following OSMASTER.GEN file:

```
; OSMASTER.GEN for complex example
STDMASTR ; standard master package
FASLOD   ; non-banked program load
NETREQ   ; to make requests of other sys
MSGFMT   ; needed by NETREQ
CONREM   ; no console on the master
LSTXON   ; XON/XOFF for daisy    (LSTDRA)
LSTCTS   ; CTS for matrix        (LSTDRB)
DSKHDC   ; hard disk controller  (DSKDRA)
DSKFDC   ; floppy disk control.  (DSKDRB)
CKTSLV   ; circuit driver for slaves (C0)
CKT422   ; circuit driver for RS422  (C1)
RTCDRV   ; real-time clock driver
NITDRV   ; hardware initialization driver
```

Our system generation task is completed by creating the companion OSMASTER.PAR file:

```
; OSMASTER.PAR for complex example
NMBCKT = 2             ; 2 net circuits
CKTAST = (0000),CKTDRA ; ckt 0 for slaves
         (0100),CKTDRB ; ckt 1 via RS422
DSKAST = 00,DSKDRA ; drv A is local HD
         00,DSKDRB ; drv B is local FD0
         01,DSKDRB ; drv C is local FD1
         80,(0101) ; drv D is remote HD
         81,(0101) ; drv E is remote FD0
         82,(0101) ; drv F is remote FD1
PTRAST = 00,LSTDRA ; ptr A is lcl daisy
         01,LSTDRB ; ptr B is lcl matrix
         80,(0101) ; ptr C is rmt daisy
         81,(0101) ; ptr D is rmt matrix
QUEAST = 00,(0000) ; queue A is local
         00,(0000) ; queue B is local
         80,(0101) ; queue C is remote A
         81,(0101) ; queue D is remote B
DEFDID = (0101)    ; default other master
DSPPAT = 1,2,3,4   ; assgn ptrs to queues
MEMRES = (0400)    ; 1K safety margin
NMBMBS = 0A        ; 10 message buffers
NMBRPS = 5         ; 5 reply packets
NMBSVC = 5         ; 5 server processes
NMBUFS = 14        ; 20 1K disk buffers
```

The generation of the second master operating system could be identical, except that all occurrences of network addresses (0100) and (0101) in the OSMASTER.PAR file would be reversed. Generation of the slave operating system would be very straightforward, and identical for both systems.

If you study this example thoroughly until you understand the reason for every .GEN and .PAR file entry, you should have little trouble setting up your own "sysgens".

### Sysgen Procedure

To conclude this section, here is a suggested step-by-step procedure for generating a new version of TurboDOS:

1. Bring up a previous version of TurboDOS. If this is your first attempt to generate a TurboDOS system, you may bring up CP/M instead. However, if you are using CP/M, all disks will have to be in a format compatible with both CP/M and TurboDOS (e.g., eight-inch one-sided single-density with 128-byte sectors).

2. Make a working copy of your TurboDOS distribution disk. Do not use the original disk (in case something goes wrong). Insert the working diskette in a convenient disk drive.

3. Using your favorite text editor, create or revise the file OSMASTER.GEN containing the names of the relocatable modules to be linked together. Generally, this will consist of the appropriate STDxxxxx standard package plus selected additional modules and all required device drivers.

4. Using your editor once again, create or revise the file OSMASTER.PAR containing any required patches. This may be omitted if no patches are desired.

5. Using the command _GEN_OSMASTER.SYS_, generate an executable system in accordance with the .GEN and .PAR files just constructed. If your hardware has less than 64K installed, don't forget to use the ;Uxxxx option on the GEN command. If your hardware has banked memory, don't forget to use the ;Kxxxx option.

6. In a similar fashion, construct a new loader by creating or revising the files OSLOAD.GEN and OSLOAD.PAR, then using the command _GEN_OSLOAD.COM_ to generate the executable loader.

7. For a master/slave network system, construct a slave operating system in the same manner. Create or revise the files OSSLAVE.GEN and OSSLAVE.PAR, then use the command _GEN_OSSLAVE.SYS_ to generate the down-loadable slave operating system.

8. To test the newly-generated system, eject all disks other than your working disk (again, in case something goes wrong). Enter the command _OSLOAD_. The new system should cold-start. If it fails to come up or to function properly, you will have to start over at step 1 and check your work carefully -- there is most likely an error in one of your .GEN or .PAR files, or a "bug" in one of your drivers.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
