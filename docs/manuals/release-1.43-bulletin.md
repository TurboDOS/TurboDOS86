[All manuals](README.md)

# Release Bulletin: TurboDOS 1.43 and TurboDOS/PC 1.08

_May 1986_

_Part of the Second Edition, with Release 1.43 updates, 2026 by Lodden Services, LLC._

## Release Summary

TurboDOS release 1.43 incorporates significant improvements in two major areas: 8086 memory models and TurboDOS/PC file-sharing.

**8086 Memory Models.** TurboDOS 1.43 incorporates changes to the 8086 operating system that relax the 64K size restriction imposed by prior versions. By increasing the memory space available to the 8086 operating system, the new version is capable of supporting more users, more open files, and more complex drivers than before.

OEMs will have to make minor changes to some existing 8086 driver modules in order to work with TurboDOS 1.43. The principal change required is in the area of poll routines.

This memory model enhancement is primarily of benefit to networking TurboDOS systems using an 8086-family file server. It does not affect Z80 TurboDOS.

**TurboDOS/PC File Sharing.** Support of MS-DOS 3.1 file-sharing and record-locking features was first introduced in a prior release (TurboDOS 1.42, TurboDOS/PC 1.05). However, it turned out that there were rather severe problems with the file-sharing features in that release. Consequently, this area has been substantially reworked in the present release (TurboDOS 1.43, TurboDOS/PC 1.08).

In order for a TurboDOS file server to support the file-sharing and record-locking features of MS-DOS 3.1, it was necessary to add some new functions to TurboDOS (T-functions 44-49). Although these new functions are described in this bulletin, it is recommended that they _not_ be used in application programs. These new functions are subject to change in future releases. Furthermore, they are not supported from bank 1 of banked Z80 TurboDOS configurations.

**Warnings.** _TurboDOS 1.43 and TurboDOS/PC 1.08 must be installed as a pair. Neither TurboDOS nor TurboDOS/PC will work correctly with prior versions of the other._

_TurboDOS 1.43 incorporates all bug fixes that were made by patches to version 1.42. Do not attempt to use 1.42 patches with version 1.43._

**Note.** This bulletin describes the significant external changes to TurboDOS since the publication of the TurboDOS 1.4 manuals. Changes introduced prior to version 1.43 are flagged by the symbol ‡.

## 8086 Memory Models

Prior to version 1.43, 8086 TurboDOS was implemented using an "8080 memory model," which means that all of the code and data used by the operating system (including drivers) was limited to a single memory segment that could not exceed 64K (see figure 1). Since a typical master OS configuration requires roughly 32K for code and static data, this leaves only 32K or so for the dynamic data space that TurboDOS uses to keep track of users, open files, locked records, and so forth. (In cases where drivers are unusually large, even less dynamic space is available.) The amount of memory available for dynamic data space limits the number of users and open files that can be supported by a single TurboDOS server.

Starting with version 1.43, 8086 TurboDOS uses a "small memory model." This means that the operating system makes use of two memory segments, one containing code and the other containing data, each of which may be up to 64K long (see figure 2). This nearly doubles the amount of dynamic data space available in a typical configuration. It also permits large driver modules to be used without impacting the amount of dynamic data space available.

**Figure 1. 8080 Memory Model (prior to 1.43).** Typical sizes; 64K maximum for code and data combined.

| Area | Typical size |
|---|---|
| OS Dynamic Data | 32K |
| Driver Static Data | 1K |
| OS Static Data | 2K |
| Driver Code | 6K |
| OS Code | 23K |

**Figure 2. Small Memory Model (1.43 and beyond).** Typical sizes; 64K maximum data and 64K maximum code.

| Segment | Area | Typical size |
|---|---|---|
| Data | OS Dynamic Data | 61K |
| Data | Driver Static Data | 1K |
| Data | OS Static Data | 2K |
| Code | Driver Code | 6K |
| Code | OS Code | 23K |

## 8086 Driver Changes

OEMs will have to make minor changes to some existing 8086 driver modules in order to work with release 1.43. The principal change is in the area of poll routines.

Prior to 1.43, the code of each poll routine was immediately preceded by a two-word linkage (for example, "PL:" in figure 3). This linkage is used by the operating system to maintain a linked list of active poll routines.

Starting with 1.43, this poll routine linkage must be moved to the data segment, and a pointer to the poll routine code must be appended to the linkage (see figure 4).

OEMs will also have to examine their driver code carefully to find and eliminate any code sequences which rely implicitly on the 8080 memory model (for example, which assume that CS=DS). If you have trouble bringing up TurboDOS 1.43, it will almost certainly be a driver coding problem of this sort.

_Note: Z80 driver modules do not require any such changes._

**Figure 3. Old poll routine coding (prior to 1.43).**

```
     LOC  Data#        ;data segment
SPH: WORD 0,.+2,.+2    ;event semaphore

     LOC  Code#        ;code segment
     ...
     MOV  DX,&PL       ;get linkage addr
     CALL LNKPOL#      ;activate poll rtn
     CALL PR           ;optional pre-test
     MOV  BX,&SPH      ;get semaphore addr
     CALL WAIT#        ;wait for event
     ...
PL:  WORD 0,0          ;poll rtn linkage
PR:  IN   AL,=STAT     ;get device status
     TEST AL,=MASK     ;did event occur?
     JZ   PX           ;if not, exit
     MOV  BX,&SPH      ;get semaphore addr
     CALL SIGNAL#      ;signal event
     MOV  BX,&PL       ;get linkage addr
     CALL UNLINK#      ;deactivate poll rtn
PX:  RET               ;done
```

**Figure 4. New poll routine coding (1.43 and beyond).**

```
     LOC  Data#        ;data segment
SPH: WORD 0,.+2,.+2    ;event semaphore
PL:  WORD 0,0,&PR      ;poll rtn linkage

     LOC  Code#        ;code segment
     ...
     MOV  DX,&PL       ;get linkage addr
     CALL LNKPOL#      ;activate poll rtn
     CALL PR           ;optional pre-test
     MOV  BX,&SPH      ;get semaphore addr
     CALL WAIT#        ;wait for event
     ...
PR:  IN   AL,=STAT     ;get device status
     TEST AL,=MASK     ;did event occur?
     JZ   PX           ;if not, exit
     MOV  BX,&SPH      ;get semaphore addr
     CALL SIGNAL#      ;signal event
     MOV  BX,&PL       ;get linkage addr
     CALL UNLINK#      ;deactivate poll rtn
PX:  RET               ;done
```

## TurboDOS/PC Support T-Functions

Six new T-functions (44-49) have been added to support the file-sharing and record-locking features of MS-DOS 3.1. Although the calling sequences for these new functions are described below, it is recommended that they _not_ be used in application programs. These new T-functions are subject to change in future releases. Furthermore, they are not supported from bank 1 of banked Z80 TurboDOS configurations.

Registers are shown as Z80/8086.

**T-fcn 44 (Open File).** This function opens a file. On entry:

- B/CH = sharing vector
- C/CL = 44
- DE/DX = FCB address
- L/BL = three-way flag

The sharing vector passed in B/CH is defined as follows:

| Bit | 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
|---|---|---|---|---|---|---|---|---|
| Field | DR | DW | DC | DP | AR | AW | AC | AP |
| Group | Sharing | Sharing | Sharing | Sharing | Access | Access | Access | Access |

Sharing bits: DR = deny read, DW = deny write, DC = deny compatibility, DP = deny permissive.

Access bits: AR = access read, AW = access write, AC = access compatibility, AP = access permissive.

On exit, A/AL = 0 if successful, -1 otherwise.

If L/BL = 0, the file identified in the FCB is opened. The action is identical to C-fcn 15 (Open File) except that sharing is specified by the sharing vector in B/CH rather than by FCB interface attributes F5 and F6, and the S2 byte of the FCB is not zeroed.

If L/BL = 1, the file is opened as above, _plus_ the directory S1 byte is returned at FCB[32].

If L/BL = -1, the file is opened as above, _plus_ the exact byte-length of the file is returned as a 32-bit integer at FCB[32-35].

**‡T-fcn 45 (Make File).** This function creates a new file. On entry:

- B/CH = sharing vector
- C/CL = 45
- DE/DX = FCB address

The sharing vector passed in B/CH is the same as described for T-fcn 44. On exit, A/AL = 0 if successful, -1 otherwise.

The file identified in the FCB is opened. The action is identical to C-fcn 22 (Make File) except that sharing is specified by the sharing vector in B/CH rather than by FCB interface attributes F5 and F6, and the S2 byte of the FCB is not zeroed.

**‡T-fcn 46 (Lock Region).** This function locks a region of a file. On entry:

- C/CL = 46
- DE/DX = FCB address

On exit, A/AL = 0 if successful, -1 otherwise.

The region to be locked is specified by a byte-offset and a byte-length passed as 32-bit integers at current DMA and current DMA+4, respectively.

**‡T-fcn 47 (Unlock Region).** This function unlocks a region of a file. On entry:

- C/CL = 47
- DE/DX = FCB address

On exit, A/AL = 0 if successful, -1 otherwise.

The region to be unlocked is specified by offset and length passed at current DMA just as described for T-fcn 46, and must be exactly the same region specified in a previous lock.

**T-fcn 48 (Set File Length).** This function updates the exact byte-length of a file. On entry:

- C/CL = 48
- DE/DX = FCB address

On exit, A/AL = 0 if successful, -1 otherwise.

The new byte-length of the file is passed as a 32-bit integer at current DMA.

**T-fcn 49 (Return File Length).** This function returns the exact byte-length of a file. On entry:

- C/CL = 49
- DE/DX = FCB address

On exit, A/AL = 0 if successful, -1 otherwise.

The new byte-length of the file is returned as a 32-bit integer at current DMA.

## TurboDOS/PC File Sharing and Record Locks

TurboDOS/PC 1.08 supports the following file-sharing and record-locking extensions introduced in MS-DOS 3.1. For complete details of these functions, refer to the _Microsoft MS-DOS 3.1 Programmer's Reference Manual_.

**‡DOS-fcn 3D hex (Open a File).** This function now takes an open-mode byte in register AL that specifies both access mode and sharing mode:

| Bit | 7 | 6 5 4 | 3 | 2 1 0 |
|---|---|---|---|---|
| Field | I | S | R | A |

- I = inheritance flag
- S = sharing mode: 0 = compatibility, 1 = deny read/write, 2 = deny write, 3 = deny read, 4 = deny none
- R = reserved (ignored)
- A = access mode: 0 = read access, 1 = write, 2 = read/write

The _access mode_ declares the manner in which the calling program intends to access the file, while the _sharing mode_ declares the restrictions that the calling program wishes to place upon access by other programs.

**‡DOS-fcn 59 hex (Get Extended Error).** This function may be called following any other function that returns an error. It returns:

- AX = extended error code
- BH = error class
- BL = suggested action
- CH = locus

**‡DOS-fcn 5C hex (Lock/Unlock File).** This function allows locking and unlocking of any contiguous region of a file, defined by byte-offset and byte-length. On entry:

- AH = 5C hex
- AL = 0 to lock, 1 to unlock
- BX = file handle
- CX:DX = byte-offset of region
- SI:DI = byte-length of region

When locking, an error is returned if the lock could not be secured. When unlocking, the specified region must be exactly the same as the region specified in a previous lock request.

## Other Enhancements

**SET and SHOW Commands.** These TurboDOS commands now honor a new "D" option for manipulating and displaying the "Directory" (F2) attribute, which is used by TurboDOS/PC to identify MS-DOS directories.

**TLINK Changes.** To support the memory model changes in 8086 TurboDOS 1.43, TLINK has been changed so that the following linker options:

- -8 = 8080 model
- -B = no base page
- -H = no .CMD header

are all independent. (In pre-1.43 versions of TLINK, the -H option implied both -8 and -B options.)

When using TLINK for system generation of 8086 TurboDOS, the options -B and -H are automatically enabled. The operating system is linked as a small model by default. However, you can force the operating system to be linked as an 8080 model by including the -8 option explicitly in the TLINK command.

**‡C-fcn 159 (Detach List Device).** This MP/M function is supported by TurboDOS if the module _MPMSUP_ is installed. It performs exactly the same function as T-fcn 28 (Signal End-of-Print). The purpose of this enhancement is to improve the action of spooled printing with certain applications written in RM-COBOL.

**‡Global-Inhibit.** Bit 2 of the TurboDOS compatibility flag byte has been defined as the _global inhibit_ flag. If this bit is set (by means of the _COMPAT_ patch point or T-fcn 13), global files under user number zero are not accessible from non-zero user numbers. The purpose of this enhancement is to inhibit global file access from TurboDOS/PC.

---

_TurboDOS is a registered trademark of Software 2000, Inc., 1127 Hetrick Avenue, Arroyo Grande, CA 93420, U.S.A. Release bulletin copyright 1986 Software 2000, Inc._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
