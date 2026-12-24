[TurboDOS 1.4 8086 Implementor's Guide](README.md)

# Chapter 1: Architecture

This section introduces you to the internal architecture of the TurboDOS operating system. TurboDOS is highly modular, consisting of more than forty separate functional modules distributed in relocatable form. These modules are "building blocks" that you can combine in various ways to produce a family of compatible operating systems. This section describes the modules in detail, and describes how to combine them in various configurations.

Possible TurboDOS configurations include:

- single-user without spooling
- single-user with spooling
- network master
- simple network slave (no local disks)
- complex network slave (with local disks)

Numerous subtle variations are possible in each of these categories.

### Module Hierarchy

The diagram on page 1-3 illustrates how the functional modules of TurboDOS interact. As the diagram shows, the architecture of TurboDOS can be viewed as a three-level hierarchy.

### Process Level

The highest level of the hierarchy is the _process level_. TurboDOS can support many concurrent processes at this level. There is one active process that supports the local user who is executing commands and programs in the local TPA. There are also processes to support users running on other computers and making requests of the local computer over the network. There are processes to handle background printing (de-spooling) on local printers. Finally, there is a process that periodically causes disk buffers to be written out to disk.

### Kernel Level

The intermediate level of the hierarchy is the _kernel level_. The kernel supports the various C-functions and T-functions, and controls the sharing of computer resources such as processor time, memory, peripheral devices, and disk files. Processes make requests of the kernel through the entrypoint module OSNTRY, which decodes each C-function and T-function by number and invokes the appropriate kernel module.

### Driver Level

The lowest level of the hierarchy is the _driver level_, and contains all the device- dependent drivers necessary to interface TurboDOS to the particular hardware being used. Drivers must be provided for all peripherals, including console, printers, disks, communications channels, and network interface. A driver is also required for the real-time clock (or other periodic interrupt source).

TurboDOS is designed to interface with almost any kind of peripheral hardware. It operates most efficiently with interrupt-driven, DMA- type interfaces, but can also work fine using polled and programmed-I/O devices.

### TurboDOS Loader

The TurboDOS loader OSLOAD.CMD is a program containing an abbreviated version of the kernel and drivers. Its purpose is to load the full TurboDOS operating system from a disk file (OSMASTER.SYS) into memory at each system cold-start.

```
 _______________________________________________________________
|                   TurboDOS Module Hierarchy                   |
 _______________________________________________________________
|                                                               |
|                       Despool Lcl Usr Net Svc Buffers         |
                        _______ _______ _______ _______
|                       DSPOOL  LCLUSR  NETSVC  FLUSHR          |
|                          |    LCLMSG  NETTBL     |            |
| Process Level            |    LCLTBL  NETFWD     |            |
|                          |    CMDINT     |       |            |
|                          |    AUTLOD     |       |            |
|               Loader     |    SGLUSR     |       |            |
                _______
|               OSLOAD     |    AUTLOG     |       |            |
|               LDRMSG     |     BIOS      |       |            |
|                  |       |    SUBMIT     |       |            |
|                  |       |       |       |       |            |
                    _______________________________
|----------------------------------|----------------------------|
|                                  |                            |
|                               Decode                          |
                                _______
| Kernel Level                  OSNTRY                          |
|                                  |                            |
      _____________________________________________________
|    |             |               |       |       |       |    |
| Memory         Other           File   Net Req  Clock  Support |
  ______        _______         _______ _______ _______ _______
| MEMMGR        NONFIL          FILMGR  NETMGR  RTCMGR  DSPCHR  |
|    |          CPMSUP          FILSUP  NETREQ     |    DSPSGL  |
|    |          MPMSUP          FILCOM  MSGFMT     |    COMSUB  |
|    |          QUEMGR          FILLOK  NETTBL     |            |
|    |             |            FFOMGR  NETLOD     |            |
|    |             |            DRVLOK     |       |            |
|    |             |               |       |       |            |
|    |             |               |       |       |            |
            _______________
|    |     |       |       |       |       |       |            |
|    |  Comm Ch Printer Console Record     |       |    Initial |
        _______ _______ _______ _______                 _______
|    |  COMMGR  LSTMGR  CONMGR  BUFMGR     |       |    SYSNIT  |
|    |     |    LSTTBL  CONTBL  DSKMGR     |       |       |    |
|    |     |    SPOOLR  DOMGR   DSKTBL     |       |       |    |
|    |     |    SPLMSG  INPLN      |       |       |       |    |
|    |     |       |       |       |       |       |       |    |
|----|-----|-------|-------|-------|-------|-------|-------|----|
| Driver Level     |       |       |       |       |       |    |
|    |     |       |       |       |       |       |       |    |
|    |  Comm Ch Printer Console  Disk   Network  Clock  Initial |
        _______ _______ _______ _______ _______ _______ _______
|    |  COMDRV  LSTDRA  CONDRA  DSKDRA  CKTDRA  RTCDRV  HDWNIT  |
| Memory        LSTDRB    or    DSKDRB  CKTDRB    or            |
  ______
| MEMTBL         etc.   CONREM   etc.    etc.   RTCNUL          |
|_______________________________________________________________|
```

**Process Modules**

| Module | Function |
|---|---|
| LCLUSR | Responsible for supporting local user's TPA activities. |
| LCLMSG | Contains all O/S error messages. |
| LCLTBL | Local user option table. |
| CMDINT | Command interpreter, processes commands from local user. |
| AUTLOD | Autoload routine which processes<br>COLDSTRT.AUT and WARMSTRT.AUT. |
| SGLUSR | Flushes disk buffers at each console input. Use for singleuser systems instead of FLUSHR. |
| AUTLOG | Automatic log-on routine. Used when full log-on security is not desired. See AUTUSR patch point. |
| BIOS | Direct BIOS Call (C-fcn 50). |
| SUBMIT | Routine to emulate CP/M processing of $$$.SUB files. |
| NETSVC | Services network requests from other processors on the network. |
| NETTBL | Tables to define local network topology, used by NETSVC+NETREQ. |
| NETFWD | Manages network message forwarding. Requires NETREQ+NETSVC. |
| DSPOOL | Processes background printing. |
| FLUSHR | Periodically flushes disk buffers. Use for network master configuration instead of SGLUSR. |

**Kernel Modules**

| Module | Function |
|---|---|
| OSNTRY | Kernel entrypoint module which decodes each C-function and<br>T-function by number and invokes the appropriate kernel module. |
| FILMGR | File manager responsible for requests involving local files. |
| FILSUP | File support routines used by<br>FILMGR. |
| FILCOM | Processes common file-oriented requests that are never sent over the network. |
| FILLOK | File- and record-level interlock routines called by FILMGR. |
| FFOMGR | FIFO management routines called by FILLOK. |
| DRVLOK | Drive interlock routines. |
| BUFMGR | Buffer manager called by FILMGR.<br>Maintains pool of disk buffers used to speed local file access. |
| DSKMGR | Disk manager responsible for physical access to local disks, called by BUFMGR. |
| DSKTBL | Table defining drives A-P as local or remote disk drives. |
| NONFIL | Responsible for functions that are not file-oriented. |
| CPMSUP | Processes C-functions 7, 8, 24,<br>28, 29, 31, 37 and 107 which are rarely used. May be omitted. |

**Kernel Modules**

| Module | Function |
|---|---|
| MPMSUP | Processes C-functions 141-143,<br>153, 159, 160, 161 (optional). |
| QUEMGR | Emulates MP/M queues, supports<br>C-functions 134-140 (optional).<br>Requires MPMSUP. |
| CONMGR | Responsible for console I/O. |
| CONTBL | Links CONMGR to console driver. |
| DOMGR | Responsible for do-files. |
| INPLN | Console input line editor used by CMDINT and C-function 10. |
| FANLED | Console input line editor with command recall, used instead of INPLN (TurboDOS86 only). |
| LSTMGR | Responsible for printer output. |
| LSTTBL | Table defining printers A-P and queues A-P as local or remote. |
| SPOOLR | Print spooler which diverts print output to a spool file when spooling is activated.<br>Also handles direct printing to remote printers. |
| COMMGR | Responsible for communications channel functions. |
| NETREQ | Responsible for issuing network request messages for all functions not processed locally. |
| MSGFMT | Network message format table used by NETREQ. |
| NETMGR | Network message routing routine used by NETSVC and NETREQ. |

**Kernel Modules**

| Module | Function |
|---|---|
| NETLOD | Loads programs over the network. |
| RTCMGR | Real-time clock manager keeps system date and time. |
| DSPCHR | Multi-task dispatcher which controls sharing of the local processor among multiple processes. |
| DSPSGL | Null dispatcher used as alternative to DSPCHR when only one process is required (OSLOAD.CMD and single-user w/o spooling). |
| MEMMGR | Memory manager responsible for dynamic allocation of memory, and for supporting TPA allocation C-functions (53-58). |
| COMSUB | Common subroutines used in all configurations. |
| SYSNIT | System initialization routine executed at system cold-start. |
| RTCNUL | Null real-time clock driver, used in configurations where there is no periodic interrupt source. |
| CONREM | Remote console driver for network master to support MASTER command. |
| PATCH | 128 bytes of zeroes, may be included to provide patch area. |

**Driver Modules**

| Module | Function |
|---|---|
| CONDR_ | Console I/O driver. |
| LSTDR_ | Printer output driver(s). |
| DSKDR_ | Disk driver(s). |
| CKTDR_ | Network circuit driver(s). |
| COMDRV | Communications channel driver. |
| RTCDRV | Real-time clock driver. |
| MEMTBL | Table defining the size and structure of main memory (RAM). |
| HDWNIT | Cold-start initialization for all hardware-dependent drivers. |

### Standard Packages

To simplify the system generation process, the most commonly-used combinations of TurboDOS modules are pre-packaged into the following standard configurations:

| Package | Description |
|---|---|
| STDLOADR | cold-start loader |
| STDSINGL | single-user without spooling |
| STDSPOOL | single-user with spooling |
| STDMASTR | network master |
| STDSLAVE | simple slave w/o local disks |
| STDSLAVX | complex slave with local disks |

The contents of each standard package is detailed in the matrix on the next page. Most TurboDOS requirements can be satisfied by linking the appropriate standard package together with a few additional modules plus the requisite driver modules.

| Module | K | LOADR | SINGL | SPOOL | MASTR | SLAVE | SLAVX |
|---|---|---|---|---|---|---|---|
| AUTLOD | .2 | - | AUTLOD | AUTLOD | AUTLOD | AUTLOD | AUTLOD |
| AUTLOG | .0 | - | AUTLOG | AUTLOG | AUTLOG | AUTLOG | AUTLOG |
| BIOS | .3 | - | BIOS | BIOS | BIOS | BIOS | BIOS |
| BUFMGR | 1.2 | BUFMGR | BUFMGR | BUFMGR | BUFMGR | - | BUFMGR |
| CMDINT | 1.7 | - | CMDINT | CMDINT | CMDINT | CMDINT | CMDINT |
| COMMGR | .1 | - | COMMGR | COMMGR | COMMGR | COMMGR | COMMGR |
| COMSUB | .2 | COMSUB | COMSUB | COMSUB | COMSUB | COMSUB | COMSUB |
| CONMGR | .4 | CONMGR | CONMGR | CONMGR | CONMGR | CONMGR | CONMGR |
| CONREM | .5 | - | - | - | + | - | - |
| CONTBL | .0 | CONTBL | CONTBL | CONTBL | CONTBL | CONTBL | CONTBL |
| CPMSUP | .3 | - | + | + | + | + | + |
| DOMGR | .4 | - | DOMGR | DOMGR | DOMGR | DOMGR | DOMGR |
| DRVLOK | .1 | - | - | - | DRVLOK | - | - |
| DSKMGR | .6 | DSKMGR | DSKMGR | DSKMGR | DSKMGR | - | DSKMGR |
| DSKTBL | .0 | DSKTBL | DSKTBL | DSKTBL | DSKTBL | DSKTBL | DSKTBL |
| DSPCHR | .7 | - | - | DSPCHR | DSPCHR | DSPCHR | DSPCHR |
| DSPOOL | 1.0 | - | - | DSPOOL | DSPOOL | - | DSPOOL |
| DSPSGL | .2 | DSPSGL | DSPSGL | - | - | - | - |
| FFOMGR | 1.1 | - | - | - | FFOMGR | - | - |
| FILCOM | .4 | FILCOM | FILCOM | FILCOM | FILCOM | FILCOM | FILCOM |
| FILLOK | 2.0 | - | - | - | FILLOK | - | - |
| FILMGR | 2.5 | FILMGR | FILMGR | FILMGR | FILMGR | - | FILMGR |
| FILSUP | 2.9 | FILSUP | FILSUP | FILSUP | FILSUP | - | FILSUP |
| FLUSHR | .2 | - | - | - | FLUSHR | - | - |
| INPLN | .2 | - | INPLN | INPLN | INPLN | INPLN | INPLN |
| LCLMSG | .4 | - | LCLMSG | LCLMSG | LCLMSG | LCLMSG | LCLMSG |
| LCLTBL | .0 | - | LCLTBL | LCLTBL | LCLTBL | LCLTBL | LCLTBL |
| LCLUSR | 1.1 | - | LCLUSR | LCLUSR | LCLUSR | LCLUSR | LCLUSR |
| LDRMSG | .1 | LDRMSG | - | - | - | - | - |
| LSTMGR | .3 | - | LSTMGR | LSTMGR | LSTMGR | LSTMGR | LSTMGR |
| LSTTBL | .1 | - | LSTTBL | LSTTBL | LSTTBL | LSTTBL | LSTTBL |
| MEMMGR | 1.2 | - | MEMMGR | MEMMGR | MEMMGR | MEMMGR | MEMMGR |
| MPMSUP | .1 | - | + | + | + | + | + |
| MSGFMT | .1 | - | - | - | + | MSGFMT | MSGFMT |
| NETFWD | .3 | - | - | - | + | + | + |
| NETLOD | .3 | - | - | - | + | NETLOD | NETLOD |
| NETMGR | .9 | - | - | - | NETMGR | NETMGR | NETMGR |
| NETREQ | 1.6 | - | - | - | + | NETREQ | NETREQ |
| NETSVC | 1.8 | - | - | - | NETSVC | + | + |
| NETTBL | .0 | - | - | - | NETTBL | NETTBL | NETTBL |
| NONFIL | .2 | NONFIL | NONFIL | NONFIL | NONFIL | NONFIL | NONFIL |
| OSLOAD | 1.1 | OSLOAD | - | - | - | - | - |
| OSNTRY | .5 | OSNTRY | OSNTRY | OSNTRY | OSNTRY | OSNTRY | OSNTRY |
| PATCH | .1 | + | + | + | + | + | + |
| PGMLOD | 1.0 | - | PGMLOD | PGMLOD | PGMLOD | PGMLOD | PGMLOD |
| QUEMGR | 1.3 | - | - | - | + | + | + |
| RTCMGR | .1 | - | RTCMGR | RTCMGR | RTCMGR | - | RTCMGR |
| RTCNUL | .1 | + | + | + | + | + | + |
| SGLUSR | .1 | - | SGLUSR | SGLUSR | - | - | SGLUSR |
| SPLMSG | .1 | - | - | SPLMSG | SPLMSG | SPLMSG | SPLMSG |
| SPOOLR | .6 | - | - | SPOOLR | SPOOLR | SPOOLR | SPOOLR |
| SUBMIT | .2 | - | + | + | + | + | + |
| SYSNIT | .1 | - | SYSNIT | SYSNIT | SYSNIT | SYSNIT | SYSNIT |

### Optional Modules

To supplement the standard packages, certain optional modules (marked by "+" in the matrix above) may have to be added. The following table explains where these optional modules are required:

| Module | Where Required |
|---|---|
| CONREM | Network masters with no console (instead of CONDR_). |
| CPMSUP | To support C-fcns 7, 8, 24, 28, 29, 31, 37 and 107. |
| MPMSUP | To support C-fcns 134-143, 153, 159, 160 and 161. |
| MSGFMT | Network masters that make requests over the network. |
| NETFWD | To support forwarding of network messages. |
| NETLOD | Network masters that load programs over the network. |
| NETREQ | Network masters that make requests over the network. |
| PATCH | Wherever a supplementary patch area is required. |
| QUEMGR | To support MP/M queue emulation (C-fcns 134-140.) |
| RTCNUL | Wherever no RTC driver is available. |
| SUBMIT | To emulate CP/M processing of $$$.SUB. |

### Memory Model

> **Update (TurboDOS 1.43 release bulletin):** Before version 1.43, 8086 TurboDOS used an "8080 memory model": all operating system code and data, including drivers, had to fit in a single segment of no more than 64K. Starting with 1.43, the operating system uses a "small memory model", with one segment for code and one for data, each up to 64K. This nearly doubles the dynamic data space available for users, open files and locked records in a typical master configuration, and lets large driver modules be used without reducing that space. Z80 TurboDOS is not affected.

| Segment | 8080 model (before 1.43) | Small model (1.43 and later) |
|---|---|---|
| OS dynamic data | 32K (typical) | 61K (typical) |
| Driver static data | 1K | 1K |
| OS static data | 2K | 2K |
| Driver code | 6K | 6K |
| OS code | 23K | 23K |
| Limit | 64K code + data combined | 64K data, 64K code |

### Memory Required

To estimate the memory required by a particular TurboDOS configuration, you need to take into account the combined size of all functional modules, driver modules, disk buffers, and other dynamic storage.

Drivers typically require 1K to 4K, and can be even larger if the hardware is especially complex. Disk buffer space should be as large as possible for optimum performance, especially in a network master. About 4K of disk buffer space is reasonable for a single- user system, although less can be used in a pinch. Other dynamic storage doesn't usually exceed 1K in single-user systems, 2K in network masters.

The following table gives typical memory requirements for standard TurboDOS configurations:

```
       LOADR SINGL SPOOL MASTR SLAVE SLAVX
___________________________________________

 O/S     10K   17K   19K   25K   13K   22K
 Drivers  2K    2K    2K    3K    1K    2K
 Buffers  4K    4K    4K   16K    -     4K
 Dynamic  1K    1K    1K    3K    2K    2K
         ___   ___   ___   ___   ___   ___

 Total   17K   24K   26K   47K   16K   30K
```

### Other Languages

To facilitate translation into languages other than English, TurboDOS has been implemented with all textual messages segregated into separate modules. All such message modules are available in source form to TurboDOS OEM licensees upon request.

The following modules contain all TurboDOS operating system messages:

| Module | Contains |
|---|---|
| LCLMSG | Most operating system messages. |
| SPLMSG | Spooler error messages. |
| LDRMSG | Loader messages for OSLOAD.CMD. |

In addition, a separate message module is available for each TurboDOS command.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
