[TurboDOS 1.4 8086 Implementor's Guide](README.md)

# Chapter 2: System Generation

This section explains the TurboDOS system generation procedure in detail. It describes how to use TLINK to link a desired set of TurboDOS modules together, and details the numerous system patch points which may be modified during system generation. Step-by- step procedures and examples are provided.

### Introduction

The functional modules of TurboDOS are distributed in relocatable object form (.O files). Hardware-dependent driver modules are furnished in the same fashion. The TurboDOS TLINK command is a specialized linker used to bind the desired combination of modules together into an executable version of TurboDOS. TLINK also includes a symbolic patch facility used to modify a variety of operating system parameters.

To generate a complete TurboDOS system, you typically must use TLINK several times. At minimum, you have to generate both a loader OSLOAD.CMD and a master operating system OSMASTER.SYS. For a networking system you also have to generate a slave operating system OSSLAVE.SYS. Complex networks may require generation of several different slave or master configurations. Finally, you may have to use TLINK to generate a cold-start bootstrap routine for the start-up PROM or boot track.

At cold-start, the bootstrap routine loads the loader program OSLOAD.CMD into the TPA of the master computer and executes it. OSLOAD loads the master operating system from the file OSMASTER.SYS into memory. The master operating system then down-loads the slave operating system from the file OSSLAVE.SYS over the network into each slave computer.

### TLINK Command

The TLINK command is a specialized linker used for 8086 TurboDOS system generation, and may also be used as a general-purpose linker for object modules produced by the TurboDOS assembler TASM.

**Syntax**

```
TLINK inputfn {outputfn} {-options}
```

### Explanation

The TLINK command links a specified collection of relocatable object modules together into a single executable file. The "inputfn" argument identifies the two input files used by TLINK: a configuration file "inputfn.GEN" and a parameter file "inputfn.PAR". The "outputfn" argument specifies the name of the executable output file to be created (normally type .CMD or .SYS). If "outputfn" is omitted from the command, then "inputfn" is also used as the name of the executable output file, and should include an explicit file type (.CMD or .SYS).

If the .GEN file is found, it must contain the list of object modules (.O files) to be linked together. If the configuration file is not found, then TLINK operates in an interactive mode. You are prompted by an asterisk * to enter a series of directives from the console. The syntax of each directive (or each line of the .GEN file) is:

```
objfile {,objfile}... {;comment}
```

The object files are assumed to have type .O unless a type is given explicitly. A null directive (or the end of the .GEN file) terminates the prompting sequence and causes processing to proceed.

After obtaining the list of modules from the file or console, TLINK links all of the modules together, a two-pass process that displays the name of each module as it is encountered. When the linking phase is complete, TLINK looks for a parameter file "inputfn.PAR" and processes it if present (described below). Finally, the executable file (.CMD or .SYS) is written out to disk.

NOTE: Each module of the TurboDOS operating system is magnetically serialized with a unique serial number. The serial number consists of two components: an "origin number" which identifies the issuing TurboDOS licensee, and a "unit number" which uniquely identifies each copy of TurboDOS issued by that licensee. When used for TurboDOS operating system generation, TLINK verifies that all modules to be linked are serialized consistently, and serializes the executable file accordingly.

> **Update (TurboDOS 1.44):** The modules of release 1.44 have no serial number, and TLINK links them as they are. It still checks modules that have one, such as an old driver: their origin number must be 0x18, the one of TLINK, and all of their unit numbers must be the same. Otherwise it reports a serial number violation.

### Options

Options are always preceded by a "-" prefix, and may appear before, between, or after the file names. Several options may be concatenated after a single "-" prefix.

| Option | Explanation |
|---|---|
| -8 | Force 8080 model (single group) |
| -B | No 128-byte base page |
| -C | List to console, not to printer |
| -D | Force data group G-Max to 64K |
| -H | No .CMD header |
| -L | Listing only, no output file |
| -M | List link map |
| -R | List inter-module references |
| -S | List sorted symbol table |
| -U | List unsorted symbol table |
| -X | Diagnose undefined references |

> **Update (TurboDOS 1.43 release bulletin):** The -8, -B and -H options are now independent. (Before 1.43, -H implied both -8 and -B.) When TLINK is used for 8086 TurboDOS system generation, -B and -H are enabled automatically and the operating system is linked as a small model by default. To force the 8080 model, include -8 explicitly in the TLINK command.

### Parameter File

TLINK includes a symbolic patch facility that may be used during TurboDOS system generation to override various operating system parameters and to effect necessary software corrections. Patches must be stored in a .PAR file. The syntax of each .PAR file entry is:

```
location = value {,value}... {;comment}
```

where the "value" arguments are to be stored in consecutive memory locations starting with the address specified by "location".

The "location" argument may be the name of a public symbol, an integer constant, or an expression composed of names and integer constants connected by + or - operators. Integer constants must begin with a digit to distinguish them from names. Constants of the form "0xdddd" are taken to be hexadecimal. Constants of the form "0dddddd" are taken to be octal. Constants that start with a nonzero digit are taken to be decimal. The "location" expression must be followed by an equal-sign = character.

The "value" arguments may be expressions (as defined above) or quoted ASCII strings, and must be separated by commas. A "value" expression is stored as a 16-bit word if its value exceeds 255 or if it is enclosed in parentheses (...) or brackets [...]; otherwise, it is stored as an 8-bit byte. An expression enclosed in brackets is treated as IP-relative (for example, the target address of a CALL or JMP instruction). A quoted ASCII string must be enclosed by quotes "...", and is stored as a sequence of 8-bit bytes. Within a quoted string, ASCII control characters may be specified by using TASM backslant escape sequences.

### Example

In the following example, TLINK is used to link a single-user TurboDOS system for an IBM Personal Computer, using the modules listed in OSMASTER.GEN and patches in OSMASTER.PAR, creating the executable file OSMASTER.SYS.

```
0A}TLINK_OSMASTER.SYS_-M
Copyright 1984, Software 2000, Inc.
* ; Single-user without spooling for
* ; IBM Personal Computer with 256K RAM
* STDSINGL  ;standard single-user pkg.
* CPMSUP    ;seldom-used CP/M functions
* CONIPC    ;IBM PC console driver
* LSTACA    ;IBM PC serial list driver
* NITIPC    ;IBM PC initialization
* DSKIPC    ;IBM PC floppy disk driver
* MSTIPC    ;IBM PC 256K mem spec table
* RTCIPC    ;IBM PC real-time clock drvr

Pass 1
LCLUSR LCLTBL CMDINT AUTLOD SGLUSR etc.

Pass 2
LCLUSR LCLTBL CMDINT AUTLOD SGLUSR etc.

Processing parameter file:
; Patches for single-user w/o spooling
OSMLEN = 1024 ;dynamic memory area (16K)
OSMTOP = 0x1000  ;but limit to first 64K
AUTUSR = 0x80 ;logon to user 0 privileg.
NMBUFS = 8    ;number of disk buffers
EOPCHR = 0x1A ;end-of-print character ^Z
SRHDRV = 1    ;search drive A
PRTMOD = 0    ;direct printing mode

Writing output file A:OSMASTER.SYS
0A}
```

**Error Messages**

```
Serial number violation
Not enough memory
No object files specified
Can't open object file
Non-privileged user
Unexpected EOF in object file
Bad token in object file: <type>
Can't create output file
Can't write output file
Load address out-of-bounds
Duplicate transfer address
Duplicate def: <name>
Undefined name: <name>
Too many externals in module
Name table overflow
```

### Patch Points

The following table describes various public symbols in TurboDOS which you may wish to modify using the symbolic patch facility of TLINK. (Other patch points may exist in hardware-dependent drivers, but they are beyond the scope of this document.)

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| ABTCHR | 0x03 ;CTRL-C | CONTBL | Abort character (after attention). |
| ATNBEL | 0x07 ;CTRL-G | CONTBL | Attention-received warning character. |
| ATNCHR | 0x13 ;CTRL-S | CONTBL | Attention character. May be patched to another character if the default value of CTRL-S is needed by application programs. A common choice is zero (NUL), which allows the console BREAK key to be used as an attention key. |
| AUTUSR | 0xFF | AUTLOG | Automatic log-on user number. Default value of 0xFF requires that user log-on via LOGON command. If automatic log-on desired at cold-start, patch AUTUSR to the desired user number (0-31), and set the sign-bit if a privileged log-on is desired. Generally patched to 0x80 in single-user systems to cause automatic privileged log-on to user zero. |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| BFLDLY | (300) | FLUSHR | Buffer flush delay determines how often disk buffers are written to disk, stated in system "ticks". Default value (300 decimal) causes buffers to be flushed about every five seconds (assuming 60 ticks per second). |
| BUFBAS | (0000) | BUFMGR | Base paragraph address of external disk buffer area (see BUFLEN). |
| BUFLEN | (0000) | BUFMGR | Length (in paragraphs) of external disk buffer area starting at BUFLEN. Default value (0000) indicates that buffers are to be allocated from the regular dynamic memory pool (see OSMLEN, OSMTOP). |
| BUFSIZ | 3 | BUFMGR | Default disk buffer size (0=128, 1=256, 2=512, 3=1K,..., 7=16K). Default value specifies 1K disk buffers. |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| CKTAST | (0x0000),(CKTDRA), | NETTBL | (0x0100),(CKTDRB), (0x0200),(CKTDRC), (0x0300),(CKTDRD) Circuit assignment table defines network topology. Contains NMBCKT two-word entries, one for each network circuit to which this processor is attached. The first word of each entry specifies the network address by which this processor is known on a particular circuit, and the second word specifies the entrypoint address of the circuit driver responsible for that circuit. (Possibly several circuits may be handled by the same driver.) |
| CLBLEN | 157 | CMDINT | Command line buffer length defines longest permissible command line. The default value permits two 80-char lines. |
| CLPCHR | "}" | CMDINT | Command line prompt character. |
| CLSCHR | "\\" | CMDINT | Command line separator character. |
| COLDFN | 0,"COLDSTRT","AUT" | AUTLOD | File name and drive for cold-start autoload processing (in FCB format). |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| COMPAT | 0 | FILCOM | Default compatibility flags which define rules to be used for file-sharing. Patch to 0xF8 to relax most MP/M restrictions. Per the 1.43 release bulletin, bit 2 (0x04) is the global-inhibit flag, which blocks access to user 0 global files from other user numbers. |
| CONAST | 0,(CONDRA) | CONTBL | Console assignment table defines how console I/O is handled. First byte passed to console driver, and commonly defines the channel number (e.g., serial port) to be used for the console. Following word specifies the entrypoint address of the console driver to be used. |
| CPMVER | 0x31 | NONFIL | CP/M BDOS version number returned by C-function 12 in BL-register. |
| DEFDID | (0) | NETTBL | Default network destination ID, used for routing all network requests that are not related to a particular disk drive, queue or printer. In a slave, DEFDID should be set to the network address of the master. |

**Patch Points**

| Symbol | Default Value | Module |
|---|---|---|
| DSKAST | 0,(DSKDRA),1,(DSKDRB),<br>0xFF,(0),0xFF,(0),... | DSKTBL |
| Disk assignment | table, an array of | 16 |
| three-byte | entries (one for each | rive |
| letter | -P) that defines which drives | are |
| local, | emote, and invalid. |  |
| For a local | drive, the first byte | must |
| not have | the sign-bit set. That | yte is |
| passed | o the disk driver, and is | common- |
| ly used | to differentiate between | ultiple |
| drives | onnected to a single controller. |  |
| The following | word specifies the | ntry- |
| point address | of the disk driver | o be |
| used. |  |  |
| For a remote | drive, the first byte | must |
| have the | sign-bit set. The low-order |  |
| bits of | that byte specify the drive | let- |
| ter to | e accessed on the remote | roces- |
| sor. The | following word specifies | the |
| network | address of the remote processor. |  |
| For an | nvalid drive, the first byte | must |
| be 0xFF, | and the following word should | be |
| (0). |  |  |
| NOTE: | n slave configurations STDSLAVE |  |
| and STDSLAVX, | the default values | re: |
| DSKAST | 0x80,(0),0x81,(0),<br>0x82,(0),0x83,(0),<br>...,0x8E,(0),0x8F,(0) |  |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| DSPPAT | 1,1,1,...,1 | LSTTBL | De-spool printer assignment table, an array of 16 bytes (one for each printer letter A-P) that defines the initial queue to which each printer is assigned. Values 1 through 16 correspond to queues A-P, and 0 means that the printer is offline. The default value assigns all printers to queue A. |
| ECOCHR | 0x10 ;CTRL-P | CONTBL | Echo-print character (after attention). |
| EOPCHR | 0 | LSTTBL | End-of-print character. May be patched to any non-null character, in which case the presence of that character in the print output stream will automatically signal an end-of-print-job condition. The value zero disables this feature. |
| FWDTBL | (0xFFFF),(0xFFFF), | NETTBL | (0xFFFF),(0xFFFF),0xFF Network forwarding table, an array of two-byte entries that define any explicit message forwarding routes to be used by this processor. The first byte of each entry specifies a "foreign" circuit number N, and the second byte a "domestic" circuit number C. Any messages destined for circuit N will be routed via circuit C. This table is variable-length, terminated by 0xFF, and defaults to empty. |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| LDCOLD | 0xFF | AUTLOD | Cold-start autoload enable flag. Patch to zero if you want to disable the coldstart autoload feature (COLDSTRT.AUT). |
| LDWARM | 0xFF | AUTLOD | Warm-start autoload enable flag. Patch to zero if you want to disable the warmstart autoload feature (WARMSTRT.AUT). |
| LOADFN | 0,"OSMASTER","SYS" | OSLOAD | Default file name and drive (in FCB format) loaded by OSLOAD.COM. Drive field (FCB byte 0) may be patched to an explicit drive value to inhibit scanning. |
| LOGUSR | 31 | FILCOM | User number for logged-off state. |
| MAXMBS | 0 | NETMGR | Maximum number of message buffers that will ever be allocated. Default value of 0 means number of message buffers is limited only to size of available memory. |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| MAXRPS | 0 | NETMGR | Maximum number of reply packets that will ever be allocated. Default value of 0 means number of reply packets is limited only to the size of available memory. |
| NMBCKT | 1 | NETTBL | Number of network circuits to which this processor is connected. |
| NMBMBS | 0 | NETMGR | Number of message buffers pre-allocated at cold-start. Message buffers are allocated dynamically as needed, but this may cause fragmentation which prevents you from changing the size of the disk buffer pool with the BUFFERS command. If this is important, patching NMBMBS to a suitable positive value will eliminate the problem (twice the number of network nodes is a good starting value to try). |
| NMBRPS | 0 | NETMGR | Number of reply packets pre-allocated at cold-start. Reply packets are allocated dynamically as needed, but this may cause fragmentation which prevents you from changing the size of the disk buffer pool with the BUFFERS command. If this is important, patching NMBRPS to a suitable positive value will eliminate the problem (the number of network nodes is a good starting value to try). |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| NMBSVC | 2 | NETSVC | Number of network server processes to be activated. (The number of network nodes is a good starting value to try.) |
| NMBUFS | 4 | BUFMGR | Default number of disk buffers allocated at cold-start. Must be at least 2. For optimum performance, allocate as many buffers as possible (consistent with TPA and other memory requirements). |
| OSMLEN | (128) ;2K bytes | MEMMGR | Length (in paragraphs) of the memory area to be allocated immediately above the TurboDOS operating system resident for dynamic working storage. This area must accomodate disk buffers if no external disk buffer area is defined (BUFLEN is zero). The default value (128 paragraphs or 2K bytes) is appropriate for a simple slave with no disk buffers. For other configurations, patch OSMLEN to a value large enough to accomodate dynamic memory needs. Divide required length in bytes by 16 to give the value of OSMLEN in paragraphs. (See OSMTOP.) |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| OSMTOP | (0000) | MEMMGR | Absolute upper bound (paragraph address) for dynamic working storage area. The actual upper bound is either OSMTOP or the top of TurboDOS plus OSMLEN, whichever is smaller. The default value of zero indicates no specified upper bound. |
| PRTCHR | 0x0C ;CTRL-L | CONTBL | End-print character (after attention). This is a console attention-response, not to be confused with EOPCHR. |
| PRTMOD | 1 | LCLTBL | Initial print mode for local user. The default value of 1 specifies spooling. Patch to 0 for direct, or 2 for console. |

**Patch Points**

| Symbol | Default Value | Module |
|---|---|---|
| PTRAST | 0,(LSTDRA),0xFF,(0),<br>0xFF,(0),0xFF,(0),... | LSTTBL |
| Printer | assignment table, an array | of 16 |
| three-byte | entries (one for each | rinter |
| letter | -P) that defines which printers |  |
| are local, | remote, and invalid. |  |
| For a local | printer, the first byte | must |
| not have | the sign-bit set. That | yte is |
| passed | o the disk printerr, and | s com- |
| monly defines | the channel number | e.g., |
| serial | ort) to be used for the printer. |  |
| The following | word specifies the | ntry- |
| point address | of the printer driver. |  |
| For a remote | printer, the first byte | must |
| have the | sign-bit set. The low-order |  |
| bits of | that byte specify the printer |  |
| letter | o be accessed on the remote | pro- |
| cessor. | The following word specifies | the |
| network | address of the remote processor. |  |
| For an | nvalid printer, the first | byte |
| must be | 0xFF, and the following word |  |
| should | e (0). |  |
| NOTE: | n slave configurations STDSLAVE |  |
| and STDSLAVX, | the default values | re: |
| PTRAST | 0x80,(0),0x81,(0),<br>0x82,(0),0x83,(0),<br>...,0x8E,(0),0x8F,(0) |  |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| QUEAST | 0,(0),0xFF,(0), | LSTTBL | 0xFF,(0),0xFF,(0),... Queue assignment table, an array of 16 three-byte entries (one for each queue letter A-P) that defines which queues are local, remote, and invalid. For a local queue, all three bytes must be set to zero. For a remote queue, the first byte must have the sign-bit set. The low-order bits of that byte specify the queue letter to be accessed on the remote processor. The following word specifies the network address of the remote processor. For an invalid queue, the first byte must be 0xFF, and the following word should be (0). NOTE: In slave configurations STDSLAVE and STDSLAVX, the default values are: QUEAST = 0x80,(0),0x81,(0), 0x82,(0),0x83,(0), ...,0x8E,(0),0x8F,(0) |
| QUEDLY | (0000) | QUEMGR | Polling delay used in unconditional Read Queue (when queue is empty) and Write Queue (when queue is full), stated in system "ticks". If RTC driver is available, patch to largest delay that yields reasonable queue performance. |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| QUEDRV | 0xFF | QUEMGR | Drive used for FIFOs that emulate MP/M queues. Default value 0xFF means use the system disk (disk from which TurboDOS was loaded at cold-start). Patch to 0 - 15 to specify a particular drive A-P. |
| QUEPTR | 1 | LCLTBL | Initial queue or printer assignment. If PRTMOD = 1 (spooling), QUEPTR specifies a queue assignment. If PRTMOD = 0 (direct) QUEPTR specifies a printer assignment. In both cases, values 1 through 16 correspond to letters A-P, and zero means do not queue or print off-line. |
| RCNMSK | 0xFF | MPMSUP | Mask used in deriving a console number from a network node in C-function 153. |
| RCNOFF | 0 | MPMSUP | Offset used in deriving a console number from a network node in C-function 153. |
| RESCHR | 0x11 ;CTRL-Q | CONTBL | Resume character (after attention). |

**Patch Points**

| Symbol | Default Value | Module | Description |
|---|---|---|---|
| SCANDN | 0 | OSLOAD | Scan direction flag for OSLOAD. Patch to 0xFF to scan P-to-A (instead of A-to-P). |
| SLVFN | "OSSLAVE ","SYS" | NETSVC | Name and type of file (in FCB format) to be down-loaded into slave processors. |
| SPLDRV | 0xFF | LCLTBL | Initial spool drive. Default value 0xFF indicates spool to system disk (disk from which TurboDOS was loaded at cold-start). Patch to 0 - 15 to specify drive A-P. |
| SRHDRV | 0 | CMDINT | Search drive for command files. Patch to value 1 through 16 to search drive A-P if command is not found on current (default) drive. Patch to 0xFF to search system disk (disk from which TurboDOS was loaded at cold-start). Default value 0 disables this feature altogether. |
| SUBFN | 0,"$$$ ","SUB" | SUBMIT | FCB for emulating CP/M submit files. |
| WARMFN | 0,"WARMSTRT","AUT" | AUTLOD | File name and drive for warm-start autoload processing (in FCB format). |

> **Update (TurboDOS86):** The module FANLED of TurboDOS86 takes the place of INPLN. It has the same entry point INPLN, so a system must contain only one of the two: replace INPLN by FANLED in the .PKG file and run PACKAGE. The TurboDOS86 build script for PCs does this for masters and slaves. FANLED takes 424 bytes more than INPLN, and 512 bytes of dynamic memory. These symbols define its keys:
>
> | Symbol | Default Value | Function of the key |
> |---|---|---|
> | FANAB | 0x15 ;CTRL-U | Delete the entire line. |
> | FANBG | 0x01 ;CTRL-A | Cursor to the beginning of the line. |
> | FANBK | 0x02 ;CTRL-B | Cursor back one character. |
> | FANDB | 0x08 ;CTRL-H | Delete the character before the cursor. |
> | FANDF | 0x04 ;CTRL-D | Delete the character at the cursor. |
> | FANEL | 0x05 ;CTRL-E | Cursor to the end of the line. |
> | FANFC | 0x06 ;CTRL-F | Cursor forward one character. |
> | FANKB | 0x18 ;CTRL-X | Delete from the beginning of the line to the cursor. |
> | FANKF | 0x0B ;CTRL-K | Delete from the cursor to the end of the line. |
> | FANQU | 0x11 ;CTRL-Q | Insert the next key as it is. |
> | FANRC | 0x12 ;CTRL-R | Call back the last command line. |
> | FANYA | 0x19 ;CTRL-Y | Insert what was deleted last. |
>
> DEL (0x7F), RETURN and the cursor keys of ANSI terminals are fixed.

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

The TurboDOS module NETFWD supports both "implicit" and "explicit" forwarding of network messages. To understand the distinction, consider the case of a network with three processors (P1, P2, and P3) connected by two circuits (C1 and C2) as follows:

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

Our hardware is a board-and-bus microcomputer system consisting of an 80286 CPU running in unmapped (8086) mode, 128K of RAM, hard disk and floppy disk subsystems (all these make up the master processor), and several single- board slave computers with 80186 CPUs and 256K of RAM each. The master processor is interfaced to two printers via RS232 serial ports: a daisywheel printer on port 0 using XON/XOFF protocol and a matrix printer on port 1 using clear-to-send handshaking. In addition, the master has a high-speed RS422 interface connecting it to another board-and- bus system of similar configuration some distance away.

We want to configure a TurboDOS system for this hardware that permits all of the users of each system to access the hard disk, floppy disks, and printers attached to both the local and remote system. We might create the following OSMASTER.GEN file:

```
; OSMASTER.GEN for complex example
STDMASTR ; standard master package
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
MEMTBL   ; memory specification table
```

Our system generation task is completed by creating the companion OSMASTER.PAR file:

```
; OSMASTER.PAR for complex example
NMBCKT = 2         ; 2 network circuits:
CKTAST = (0x0000),(CKTDRA) ; C0 = bus
         (0x0100),(CKTDRB) ; C1 = RS422
DSKAST = 0x00,(DSKDRA) ; drv A=local HD
         0x00,(DSKDRB) ; drv B=local FD0
         0x01,(DSKDRB) ; drv C=local FD1
         0x80,(0x0101) ; drv D=remote HD
         0x81,(0x0101) ; drv E=remote FD0
         0x82,(0x0101) ; drv F=remote FD1
PTRAST = 0x00,(LSTDRA) ; ptr A=lcl daisy
         0x01,(LSTDRB) ; ptr B=lcl matrix
         0x80,(0x0101) ; ptr C=rmt daisy
         0x81,(0x0101) ; ptr D=rmt matrix
QUEAST = 0x00,(0x0000) ; queue A=local
         0x00,(0x0000) ; queue B=local
         0x80,(0x0101) ; queue C=remote A
         0x81,(0x0101) ; queue D=remote B
DEFDID = (0x0101)  ; default=other master
DSPPAT = 1,2,3,4   ; assgn ptrs to queues
OSMLEN = (0x0600)  ; 24K dynamic memory
COMPAT = 0xB8      ; compatibility flags
NMBSVC = 5         ; 5 server processes
NMBUFS = 20        ; 20 1K disk buffers
```

The generation of the second master operating system could be identical, except that all occurrences of network addresses (0x0100) and (0x0101) in the OSMASTER.PAR file would be reversed. Generation of the slave operating system would be very straightforward, and identical for both systems.

If you study this example thoroughly until you understand the reason for every .GEN and .PAR file entry, you should have little trouble setting up your own "sysgens".

### Sysgen Procedure

To conclude this section, here is a suggested step-by-step procedure for generating a new version of TurboDOS:

1. Bring up a previous version of 8086 TurboDOS. If this is your first attempt to generate an 8086 TurboDOS system, you may bring up CP/M-86 instead. However, if you are using CP/M, all disks will have to be in a format compatible with both CP/M and TurboDOS (e.g., eight-inch one-sided single-density with 128-byte sectors).

2. Make a working copy of your TurboDOS distribution disk. Do not use the original disk (in case something goes wrong). Insert the working diskette in a convenient disk drive.

3. Using your favorite text editor, create or revise the file OSMASTER.GEN containing the names of the relocatable modules to be linked together. Generally, this will consist of the appropriate STDxxxxx standard package plus selected additional modules and all required device drivers.

4. Using your editor once again, create or revise the file OSMASTER.PAR containing any required patches. This may be omitted if no patches are desired.

5. Using the command _TLINK_OSMASTER.SYS_, generate an executable master operating system in accordance with the .GEN and .PAR files.

6. In a similar fashion, construct a new loader by creating or revising the files OSLOAD.GEN and OSLOAD.PAR, then using the command _TLINK_OSLOAD.CMD_ to generate the executable loader.

7. For a master/slave network system, construct a slave operating system in the same manner. Create or revise the files OSSLAVE.GEN and OSSLAVE.PAR, then use the command _TLINK_OSSLAVE.SYS_ to generate the down-loadable slave operating system.

8. To test the newly-generated system, eject all disks other than your working disk (again, in case something goes wrong). Enter the command _OSLOAD_. The new system should cold-start. If it fails to come up or to function properly, you will have to start over at step 1 and check your work carefully -- there is most likely an error in one of your .GEN or .PAR files, or a "bug" in one of your drivers.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
