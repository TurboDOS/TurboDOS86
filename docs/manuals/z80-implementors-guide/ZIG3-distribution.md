[TurboDOS 1.4 Z80 Implementor's Guide](README.md)

# Chapter 3: Distribution

This section explains the TurboDOS distribution procedure in detail. It covers TurboDOS licensing requirements, and the obligations of licensed distributors, dealers, and end- users. It describes how to make up and serialize TurboDOS distribution disks.

Although this section is of concern primarily to licensed TurboDOS distributors, we've included it here so that dealers and end- users can gain a better perspective on the overall distribution process.

> **Update (TurboDOS 1.44):** This chapter describes how Software 2000 distributed TurboDOS. It is kept for its history. The modules of release 1.44 have no serial number, so serialization and the SERIAL command are no longer used.

### TurboDOS Licensing

TurboDOS is a proprietary software product of Software 2000, Inc. As such, it is protected by law against unauthorized use and reproduction. Authorization to use and/or reproduce TurboDOS is granted only by written license agreement.

### Legal Protection

TurboDOS programs and documentation are copyrighted, which means it is against the law to make copies without express written authorization from Software 2000 to do so.

The word "TurboDOS" is a trademark owned by Software 2000 and registered in Class 9 (computer software) and Class 16 (documentation) with the trademark offices of the United States and most of the developed countries of the free world. This means it is against the law to make use of the TurboDOS trademark without express written authorization from Software 2000.

Software 2000 has licensed certain companies to distribute TurboDOS. Such distributors are authorized to use the TurboDOS trademark, and to reproduce, distribute, and sub-license TurboDOS programs and documentation to dealers and end-users.

### User Obligations

TurboDOS may be used only after the user has paid the required license fee, signed a copy of the TurboDOS end-user license agreement, and returned the signed agreement to the issuing TurboDOS distributor. Then, TurboDOS may be used only in strict conformance with the terms of the license.

Each end-user license allows TurboDOS to be used on one specific computer system identified by make, model, and serial number. The end-user license may not be transferred from one computer system to another, and expressly forbids copying programs and documentation except as required for backup purposes only.

A separate license fee must be paid and a separate license signed for each computer system on which TurboDOS is used. Network slave computers that cannot operate stand- alone do not have to be licensed separately from the network master. (This would be the case, for example, if the slave computers have no local disk storage, or if TurboDOS is furnished in a form that cannot be run stand- alone on the slave computers.) However, networked computers that are also capable of stand-alone operation under TurboDOS must each be licensed separately.

### Dealer Obligations

A dealer must sign a TurboDOS dealer agreement and return the signed agreement to the issuing distributor. Then, the dealer is permitted to purchase pre-serialized copies of TurboDOS programs and documentation from the distributor, and to resell them to end- users. Dealers may not reproduce TurboDOS programs or documentation for any purpose. Before delivering each copy of TurboDOS, the dealer must see to it that the end-user signs the TurboDOS end-user license agreement and returns it to the issuing distributor.

### Distributor Obligations

Each licensed TurboDOS distributor is provided a master copy of TurboDOS relocatable modules and command programs on diskette. A distributor is allowed to reproduce and distribute copies of TurboDOS to dealers and end-users, but only in connection with certain specifically authorized hardware (usually manufactured or sold by the distributor). The distributor is required to serialize each copy of TurboDOS with a unique sequential magnetic serial number, and to register each serial number promptly with Software 2000. (Serialization is described in more detail below.)

Each distributor is also provided with a master copy of TurboDOS documentation, either in camera-ready hardcopy or in ASCII files on disk. The distributor is responsible for reproducing the documentation and furnishing it with each copy of TurboDOS it issues.

A distributor must require each dealer to sign and return a TurboDOS dealer agreement before issuing copies of TurboDOS to the dealer for resale. A distributor must require each end-user to sign and return a TurboDOS end-user license agreement before issuing a copy of TurboDOS directly to the end-user.

### Serialization

Each copy of TurboDOS is magnetically serialized with a unique serial number. Such serialization helps ensure that reproduction and distribution of TurboDOS is done in strict accordance with the required licensing and registration procedures, and facilitates tracing of unlicensed copies of the software.

Each relocatable module of TurboDOS distributed to a dealer or end-user has a magnetic serial number composed of two parts:

```
.  an  origin  number that  identifies  the
   issuing distributor, and

.  a  sequential unit number that  uniquely
   identifies each copy of TurboDOS  issued
   by that distributor.
```

During system generation, the GEN command verifies that all modules making up a TurboDOS configuration are serialized consistently, and magnetically serializes the resulting executable version of TurboDOS accordingly.

The relocatable modules on the master disk furnished to each licensed TurboDOS distributor are partially serialized with an origin number only. Each distributor is provided a serialization program (SERIAL.COM) that must be used to add a unique sequential unit number to each copy of TurboDOS issued by the distributor. The GEN command will not accept partially-serialized modules that have not been serialized with a unit number. Conversely, the SERIAL command will not re- serialize modules that have already been fully serialized.

### Technical Support

Software 2000 maintains telephone and telex "hot-lines" to provide TurboDOS technical assistance to its distributors. These are unlisted numbers providing direct access to the authors of the TurboDOS operating system, and are furnished only to licensed TurboDOS distributors. We encourage distributors to take advantage of this service whenever technical questions or problems arise in using or configuring TurboDOS.

It is the responsibility of each licensed distributor to provide technical support to its dealers and end-user customers. Software 2000 _cannot_ assist dealers or end-users directly. Where exceptional circumstances seem to require direct contact between Software 2000 technical personnel and a dealer or end-user, this must be handled strictly by prior arrangement between Software 2000 and the distributor.

### SERIAL Command

The SERIAL command enables TurboDOS distributors to magnetically serialize relocatable modules of TurboDOS for distribution.

**Syntax**

```
SERIAL srcefile destfile ;Unnn {options}
SERIAL ;Unnn {options}
```

### Explanation

The SERIAL command works exactly like the COPY command, and accepts exactly the same arguments and options. However, SERIAL has the additional function of magnetically serializing relocatable modules as they are copied. SERIAL serializes files of type .REL (Z80 modules) and type .O (8086 modules). Other files are copied without any change.

The unit number must be specified on the command line as ;Unnn, where "nnn" represents a decimal unit number in the range 0-65535. Unit numbers must be assigned sequentially, starting with 1. Unit number 0 is reserved by convention for in-house use by the distributor.

SERIAL produces fully-serialized modules that are encoded with the distributor's origin number and the specified unit number. GEN does not accept TurboDOS modules unless they have been fully serialized in this fashion.

**Options**

| Option | Explanation |
|---|---|
| SERIAL | ccepts all COPY options, plus: |
| ;Unnn | Relocatable modules (type .REL or .O) are magnetically serialized with unit number nnn, which must be a decimal integer in the range 0 to 65535. This "option" is mandatory for SERIAL. |

**Example**

```
0A}SERIAL_*.REL_B:_;U289N
0A:AUTLOD  .REL copied to 0B:AUTLOD.  REL
0A:AUTLOG  .REL copied to 0B:AUTLOG.  REL
                    :
0A:SYSNIT.  REL copied to 0B:SYSNIT.  REL
0A}
```

**Error Messages**

```
SERIAL incorporates all COPY error mes-
sages, plus:

Unit number not specified
Origin number violation
File is already serialized
Unexpected EOF in .O or .REL file
```

### PACKAGE Command

The PACKAGE command lets you combine any collection of relocatable modules into a single concatenated .REL file.

**Syntax**

```
PACKAGE srcefile {destfile}
```

### Explanation

PACKAGE may be used to construct custom packages of TurboDOS modules, make additions or changes to the supplied STDxxxxx packages, pre-package collections of driver modules, and so forth.

The "srcefile" argument specifies the name of an input file "srcefile.PKG" that lists the modules to be packaged. The "destfile" argument specifies the name of the concatenated .REL file to be created. If "destfile" is omitted, then the "srcefile" argument is also used as the name of the output .REL file.

If the .PKG file is found, it must contain the list of relocatable modules (.REL files) to be linked together. If the configuration file is not found, then the PACKAGE command operates in an interactive mode. You are prompted by an asterisk * to enter a series of directives from the console. The syntax of each directive is:

```
relfile {,relfile}... {;comment}
```

A null directive terminates the prompting sequence and causes processing to proceed.

After obtaining the list of modules from the file or console, PACKAGE concatenates all of the modules together (displaying the name of each module as it is encountered) and writes the result to the output file.

**Example**

```
0A}PACKAGE_STDLOADR
* ; STDLOADR.PKG standard loader package
* OSLOAD,LDRMSG,OSNTRY,FILMGR,FILSUP
* FILCOM,BUFMGR,DSKMGR,DSKTBL,NONFIL
* CONMGR,CONTBL,DSPSGL,COMSUB
OSLOAD LDRMSG OSNTRY FILMGR FILSUP etc.
0A}
```

**Error Messages**

```
File name missing from command
Invalid input file name
Non-privileged user
Unexpected EOF in input file
Disk is full
Can't make output file
Can't open input file
No input files
```

### Distribution Procedure

Here is the procedure to be followed by distributors when creating each copy of TurboDOS to be issued to a dealer or end-user:

1. Assign a unique sequential unit number for this copy of TurboDOS, and register it immediately by filling out a serial number registration card (or agreed-to substitute) and mailing to Software 2000, Inc.

2. Format a new disk, and label it with the following information clearly legible:

```
. trademark TurboDOS®

. version number (1.4x)

. origin and unit numbers (oo/uuuu)

. statutory copyright notice:
  Copyright 198x by Software 2000, Inc.
  All rights reserved.
```

3. Use the SERIAL command to copy and serialize the appropriate files from your distribution master disk to the new disk. Use the tables on the following page to guide you in determining what files to put on the new disk.

```
IMPORTANT  NOTE:   Be  absolutely  certain
that  the  new disk does not  contain  any
unserialized modules or SERIAL.COM!
```

4. Using the new serialized disk, use the GEN command to generate an executable loader and operating system. Follow the system generation procedure described in the previous section.

5. In addition to the serialized disk, you should issue copies of TurboDOS documentation and a start-up PROM (if applicable).

The following table may be used for guidance in preparing TurboDOS disks for distribution. In addition to the files shown, you need to include hardware-dependent driver modules and utility programs as appropriate.

| single-user w/o spooler | single-user with spooler | multi-user networking |
|---|---|---|
| STDLOADR.REL | STDLOADR.REL | STDLOADR.REL |
| STDSINGL.REL | STDSINGL.REL | STDSINGL.REL |
| - | STDSPOOL.REL | STDSPOOL.REL |
| - | - | STDMASTR.REL |
| - | - | STDSLAVE.REL |
| - | - | STDSLAVX.REL |
| FASLOD .REL | FASLOD .REL | FASLOD .REL |
| BNKMGR .REL | BNKMGR .REL | BNKMGR .REL |
| CPMSUP .REL | CPMSUP .REL | CPMSUP .REL |
| MPMSUP .REL | MPMSUP .REL | MPMSUP .REL |
| RTCNUL .REL | RTCNUL .REL | RTCNUL .REL |
| PATCH .REL | PATCH .REL | PATCH .REL |
| SUBMIT .REL | SUBMIT .REL | SUBMIT .REL |
| OSBOOT .REL | OSBOOT .REL | OSBOOT .REL |
| - | - | NETLOD .REL |
| - | - | NETREQ .REL |
| - | - | NETFWD .REL |
| - | - | BNKREQ .REL |
| - | - | MSGFMT .REL |
| - | - | NETSVC .REL |
| - | - | QUEMGR .REL |
| - | - | CONREM .REL |
| AUTOLOAD.COM | AUTOLOAD.COM | AUTOLOAD.COM |
| BACKUP .COM | BACKUP .COM | BACKUP .COM |
| BANK .COM | BANK .COM | BANK .COM |
| - | - | BATCH .COM |
| BOOT .COM | BOOT .COM | BOOT .COM |
| BUFFERS .COM | BUFFERS .COM | BUFFERS .COM |
| - | - | CHANGE .COM |
| COPY .COM | COPY .COM | COPY .COM |
| DATE .COM | DATE .COM | DATE .COM |
| DELETE .COM | DELETE .COM | DELETE .COM |
| DIR .COM | DIR .COM | DIR .COM |
| DO .COM | DO .COM | DO .COM |
| DRIVE .COM | DRIVE .COM | DRIVE .COM |
| DUMP .COM | DUMP .COM | DUMP .COM |
| ERASEDIR.COM | ERASEDIR.COM | ERASEDIR.COM |
| - | - | FIFO .COM |
| FIXDIR .COM | FIXDIR .COM | FIXDIR .COM |
| FIXMAP .COM | FIXMAP .COM | FIXMAP .COM |
| FORMAT .COM | FORMAT .COM | FORMAT .COM |
| GEN .COM | GEN .COM | GEN .COM |
| LABEL .COM | LABEL .COM | LABEL .COM |
| - | - | LOGOFF .COM |
| - | - | LOGON .COM |
| - | - | MASTER .COM |
| PRINT .COM | PRINT .COM | PRINT .COM |
| - | PRINTER .COM | PRINTER .COM |
| - | QUEUE .COM | QUEUE .COM |
| - | - | RECEIVE .COM |
| RELCVT .COM | RELCVT .COM | RELCVT .COM |
| RENAME .COM | RENAME .COM | RENAME .COM |
| - | - | SEND .COM |
| SET .COM | SET .COM | SET .COM |
| SHOW .COM | SHOW .COM | SHOW .COM |
| TYPE .COM | TYPE .COM | TYPE .COM |
| VERIFY .COM | VERIFY .COM | VERIFY .COM |

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
