[TurboDOS/PC 1.0 Guide](README.md)

# Chapter 1: User's Guide

In this section, you will learn everything you need to know to start using TurboDOS/PC: what it is, what it does, how to start it running, how to use its basic facilities, and what to do in case of errors.

### Overview of TurboDOS/PC

TurboDOS/PC is a software product that interfaces MS-DOS machines with a TurboDOS network. It runs on an IBM Personal Computer or any other 8086-family microcomputer system that uses MS-DOS or PC-DOS. TurboDOS/PC allows your PC to become a TurboDOS network client, and to access the resources of TurboDOS file and print servers in the network.

Your PC continues to operate normally under control of its native MS-DOS operating system with full access to its local disks and other peripheral devices. The only effect of the network connection provided by TurboDOS/PC is that the PC has access to more disks and printers than before.

### Remote Disks

For example, your PC might have two local disk drives that you access as A: and B:. Once TurboDOS/PC has been loaded, you will also be able to access additional disks C:, D:, etc. These will actually refer to remote disk drives attached to one or more TurboDOS file servers. However, you can use them just as if they were extra local disk drives.

All the usual file- and directory-oriented commands of MS-DOS (like COPY, DEL, REN, DIR, CHDIR, MKDIR, RMDIR, etc.) work exactly the same with remote disks as with local ones. MS-DOS application programs, overlays and data files may be copied to and executed from remote disks (except for packages that use copy-protection schemes to prevent this).

### Remote Printing

Similarly, TurboDOS/PC allows you to route printed output either to the local printer attached to your PC or to remote printers attached to TurboDOS print servers. A new command named PRINT (part of TurboDOS/PC) lets you control where print output should be routed. The same command lets you specify whether you want your remote printing to be "direct" or "spooled".

In direct printing, your print output is sent directly to the selected remote printer and printed immediately. In spooled printing, however, your print output is first saved in a print file on a remote disk, then printed afterwards as a background activity. Spooled printing frees your PC to work on another task without having to wait for the printing to finish. It also makes it possible for many users to share one printer without interfering with one another.

### Mostly Invisible

As you can see, there's not a great deal to learn about using TurboDOS/PC. For the most part, it is an invisible extension to the native MS-DOS operating system that comes with your PC. It makes your PC act as if it had more disks and more printers (although these devices really belong to other machines in the network). There are a few new commands to learn (like PRINT) but you probably won't need to use them very often. Mostly, you can ignore TurboDOS/PC and just enjoy the added disks and printers at your disposal!

### Hardware Required

TurboDOS/PC works with an IBM Personal Computer or any other machine that uses MS-DOS. Your PC must be equipped with a suitable high-speed network port (usually an accessory board) that connects to the TurboDOS network.

> **Update (TurboDOS86):** A PC with an Ethernet card and a packet driver can use the drives of the Linux file server tdfsd, either with TurboDOS/PC or with the new program TPCRDR, which also works with FreeDOS and later versions of MS-DOS. See [Chapter 5](PCG5-tpcnet.md).

### Getting Started

In most cases, you should load TurboDOS/PC right after MS-DOS boots up. TurboDOS/PC consists of several MS-DOS transient programs (.COM files). Each program can be installed simply by typing its name as an MS-DOS command. Which ones you should install depends on the MS-DOS version you are using:

| Name | Description |
|---|---|
| TURBOPC1 | TurboDOS/PC for MS-DOS or PC-<br>DOS version 1.xx only. |
| TURBOPC2 | TurboDOS/PC for MS-DOS or PC-<br>DOS versions 2.xx or 3.0x. |
| TURBOPC3 | Additional program to permit execution of programs from remote disks, needed only with<br>MS-DOS or PC-DOS version 3.0x. |
| TURBOPRN | Additional program required for remote printing with all versions of MS-DOS or PC-DOS. |

In the examples on the following page (and throughout the remainder of this document), underlines are used to indicate the items you need to key in. The rest is displayed by the computer.

**MS-DOS 1.xx Startup**

```
The IBM Personal Computer DOS
Version 1.xx (C)Copyright IBM Corp. 19xx
A>TURBOPC1
TurboDOS/PC 1.0x (#)
Copyright 1985, Software 2000, Inc.
Local drives:    A-B
Remote drives:   C-F
Remote printers: A-B
Remote queues:   A-P
A>TURBOPRN
A>
```

**MS-DOS 2.xx Startup**

```
The IBM Personal Computer DOS
Version 2.xx (C)Copyright IBM Corp. 19xx
A>TURBOPC2
TurboDOS/PC 1.0x (#)
Copyright 1985, Software 2000, Inc.
Local drives:    A-B
Remote drives:   C-F
Remote printers: A-B
Remote queues:   A-P
A>TURBOPRN
A>
```

**MS-DOS 3.0x Startup**

```
The IBM Personal Computer DOS
Version 3.0x (C)Copyright IBM Corp. 19xx
A>TURBOPC2
TurboDOS/PC 1.0x (#)
Copyright 1985, Software 2000, Inc.
Local drives:    A-B
Remote drives:   C-F
Remote printers: A-B
Remote queues:   A-P
A>TURBOPC3
A>TURBOPRN
A>
```

### Automatic Startup

You can arrange for TurboDOS/PC to be loaded automatically each time you boot up your PC. This method is strongly recommended. For automatic startup, you must create a file named AUTOEXEC.BAT containing the appropriate TurboDOS/PC commands. (See your MS-DOS or PC-DOS manual for details of how to do this. Look under "Batch Processing".)

### Startup Errors

If an error occurs during the startup phase, TurboDOS/PC will display one of the following error messages after its copyright notice:

```
Already_installed
You  are trying to  install  TurboDOS/PC
twice.  Your second attempt is ignored.

Insufficent_memory
There is not enough memory to accomodate
TurboDOS/PC.

<filename>_not_present
The  network  driver file <filename>  is
not present.

<filename>_load_error
The  network driver file <filename>  was
located  but could not be read  success
fully.
```

In each case, TurboDOS/PC is not installed.

### Drives and Files

TurboDOS/PC expands the disk capacity of your PC by giving you access to remote drives belonging to TurboDOS file servers attached to your network.

### Drive Letters

In order to enable you to access the various disk drives attached to your PC, MS-DOS assigns a unique letter to each drive. Thus, "A:" denotes the first drive on your system, "B:" denotes the second drive, and so on. The number of local disk drives varies from machine to machine, and may even be zero (for a diskless workstation). Most commonly, PCs are equipped with two local disk drives (either two flexible disk drives or one fixed and one flexible).

Using TurboDOS/PC, drive letters beyond the last local drive are used to denote remote drives belonging to TurboDOS file servers. Up to 16 remote drives may be accessible. The actual number of remote drives and the specific assignment of drive letters depends your particular network configuration.

Note that the early drive letters (starting with "A:") are reserved for local drives, and the later letters are used for remote drives. If this proves inconvenient, TurboDOS/PC provides a REASSIGN command that lets you change the drive letter assignments around. For example:

```
A>REASSIGN_A=D_D=A
```

temporarily switches the letters assigned to drives A: and D:. (Using REASSIGN can get rather confusing, however, so we don't recommend it unless you have a compelling reason.)

### Remote Drives vs. Local Drives

You can use remote drives to do just about anything that is allowed on local drives. All of the usual file- and directory-oriented MS-DOS commands work equally well on local and remote drives. However, there are a few differences:

1. Physical disk operations that bypass the MS-DOS file system are not allowed on remote drives. Don't try to use commands like CHKDSK, DISKCOMP, DISKCOPY or FORMAT on remote drives. If you do, you will get an error message like "invalid drive specification" (no harm will be done).

2. Files on remote drives are not "stamped" with the date and time of creation. If you use the DIR command to look at the directory of a remote drive, you will see that the date and time fields of the directory display will be blank. (TPCRDR shows the dates of files on servers that keep them. See Chapter 5.)

3. Files on remote drives may be shared by other MS-DOS and TurboDOS computers connected to your network. This can be a great advantage because common programs and data may be accessed several users at the same time. On the other hand, you may wish to keep private files on your local drives to prevent others from accessing them.

### Sub-Directories

Starting with version 2.00, MS-DOS allows you to segregate the files on a disk into several "sub-directories". This allows grouping of files by owner, application, or other convenient category. Each such sub-directory is identified by a "pathname". (See your MS-DOS manual for more details.)

TurboDOS has a similar mechanism whereby disk files may be segregated into 32 different sub-directories identified by "user numbers" from 0 to 31. In order to allow MS-DOS users to access remote drives belonging to TurboDOS file servers, TurboDOS/PC maintains a mapping between each MS-DOS sub-directory pathname and the corresponding TurboDOS user number.

One particular user number (commonly, zero) corresponds to the MS-DOS root directory. For MS-DOS version 1.xx (which does not support sub-directories), this is the only user number that may be accessed. For MS-DOS version 2.00 and beoynd, however, the remaining 31 user numbers may be mapped into any desired tree of MS-DOS sub-directories.

The usual MS-DOS commands MKDIR and RMDIR are used to create and delete sub-directories on remote drives. For example:

```
A>MKDIR_D:FRANCIS
A>MKDIR_D:FRANCIS\INVEST
A>MKDIR_D:FRANCIS\GAMES
```

creates three new sub-directories on remote drive D:. Normally, each newly-created sub- directory is automatically assigned by TurboDOS/PC to the next available user number. You don't need to be concerned about user numbers unless you need to access the same files from a TurboDOS machine.

However, it is possible for you to explicitly assign a sub-directory to a particular user number. To do this, you must prefix the sub- directory name in the MKDIR command by "nn#". A couple of examples should make this clear:

```
A>MKDIR_D:FRANCIS\9#USERNINE
A>MKDIR_D:20#TWENTY
```

Not more than one sub-directory may be assigned to a particular user number on a remote drive.

> **Update (TurboDOS86):** TPCRDR makes real directories on the drives of tdfsd and on FAT drives. TurboDOS/PC cannot use those, and TPCRDR cannot use the ones described here. See "Sub-Directories and Mixed Networks" in Chapter 5.

### Remote Disk Changes

If any remote drives in your network are floppy disks or other removable media, you must take special care before removing or changing them. First, you should check to make sure that no other user is using the disk you want to change. Then use the CHANGE command to let the file-server know you want to change disks:

```
A>CHANGE
Enter drive(s) to be changed: DEF
Change drive(s) DEF
Enter <CR> when change complete
```

Wait until the CHANGE command tells you it's okay to change the disks (as above). Then remove and replace disks as required. Finally, press RETURN to advise you are done with the change. Remember, never remove a remote disk without first entering a CHANGE command.

Since your local disk drives are not shared, these precautions do not apply to them. Don't use CHANGE when changing local disks.

### Disk Errors

If you hear a "beep" and see a diagnostic message on your console such as:

```
Read Error, Drive D, Track 0, Sector 2
(Retry, Ignore, Abort)

Write Error, Drive F, Track 5, Sector 16
(Retry, Ignore, Abort)
```

it means that the file-server could not read or write the specified disk sector even after a number of retries. When you see such a message, you must choose one of three recovery options (Retry, Ignore, Abort) by keying the letter R, I, or A.

If you key R (retry), TurboDOS/PC will try the read or write operation several more times. If it is still unsuccessful, you will get another message.

If you key I (ignore), processing will continue as if the error had not occurred. This option is not recommended in most situations because it causes processing of invalid data and may lead to other errors.

If you key A (abort), TurboDOS/PC terminates the program you were running when the error occurred.

NOTE: If you use REASSIGN to re-assign drive letters, the drive letters reported in these error messages will be the _original_ ones prior to re-assignment.

If you hear a "beep" and see this message on your console:

```
Not Ready Error, Drive C (Retry, Abort)
```

it means the file-server could not access the selected drive for one of the following reasons:

- there's no such drive on your network
- the drive isn't ready to operate
- the drive's door was left open
- no disk is mounted in the drive
- the disk hasn't been formatted
- the disk format is unrecognizable

Again, you must select the desired recovery option by keying R or A.

### Printing

TurboDOS/PC allows you to route printed output either to the _local_ printer attached to your PC or to _remote_ printers attached to TurboDOS print servers on the network.

Your network may be equipped with several remote printers (up to 16 of them), all of which may be in use simultaneously. Each remote printer is assigned a letter (A, B, C, etc.) You can select which printer to use, and can change your selection at any time.

For remote printing, you also have the choice of two different methods: _direct_ and _spooled_.

### Local Printing

To route print output to the local printer attached to your PC, use this command:

```
A>PRINT_LOCAL
Printing is to LOCAL
A>
```

### Direct Printing

You can route print output directly to any remote printer on a character-by-character basis. This is the simplest method of printing, and is useful for very long print jobs (e.g. overnight) and for certain special situations such as single-sheet printing.

To select direct printing mode, you need to specify which remote printer you wish to use:

```
A>PRINT_PRINTER=B
Printing is to PRINTER B
A>
```

Direct printing has some drawbacks, however. For one thing, when you use direct printing, your PC is tied up until the print job has finished. Printers are generally the slowest components of any computer system, and you will find they are are often a bottleneck limiting how much work you can get done.

Another drawback of direct printing is that it is very awkward to use in a multi-user environment. If two users attempt to print directly to the same printer at the same time, the result is a merged printout that is not likely to be of much use to either user. Thus, direct printing requires that users carefully coordinate among themselves to avoid such conflicts.

You can avoid both of these problems by using spooled printing.

### Spooled Printing

When you select spooled printing, TurboDOS/PC automatically intercepts your print output and saves it in a print file on a remote disk. This process is called "spooling".

When the print job is done, TurboDOS/PC automatically causes the contents of the print file to be printed. This process is called "de-spooling", and is performed by a print server in the background independent of your PC. You can go ahead and run your next program without waiting for the printing to finish. When the printing is complete, the print file is deleted automatically.

In a multi-user environment, several users may be generating spooled print output at the same time without any interference. As their jobs finish, the print files are queued automatically for de-spooling on a first-come first-served basis.

To select spooled printing mode, you need to specify the print queue on which you want your print job placed (more about print queues shortly). You may also specify the remote disk drive onto which you want the print file to be written:

```
A>PRINT_DRIVE=C_QUEUE=A
Printing is to SPOOLER on DRIVE C
            to QUEUE A
A>PRINT_QUEUE=B
Printing is to SPOOLER on DRIVE C
            to QUEUE B
A>
```

If you specify the spool drive (first example above), it must be a _remote_ drive. If you don't specify the spool drive (second example above), it will remain the same as before.

### Print Jobs

When a program generates its first character of print output, a new "print job" begins. If spooled printing is in effect, TurboDOS/PC automatically creates a new print file at this point. Subsequent print output is spooled to this print file until the print job ends, whereupon TurboDOS/PC closes the print file and queues it for de-spooling.

In most cases, the print job ends automatically at the conclusion of the program. However, the print job may also be ended by an explicit "signal end-of-print" request from the program, or by the presence of a reserved end-of-print character in the print output stream (if one is defined for your system).

### Print Queues

TurboDOS/PC supports up to 16 print queues. A print queue is simply a list of print jobs awaiting de-spooled printing. Each queue has a letter (A, B, C, etc.). You can assign a particular remote printer to de-spool from a particular print queue. Jobs are always printed from a queue on a first-come first- served basis.

The simplest way to use these queues is to assign each remote printer to a different queue -- for example, printer A to queue A, printer B to queue B, and so on. However, queues may be used in more imaginitive ways.

Even if your network has only one remote printer, you may want to make use of several print queues to group together print jobs with similar forms requirements and/or priorities. For example, you could use queue A for jobs requiring wide paper, queue B for jobs to be printed on narrow paper, queue C for jobs to be printed on pre-printed invoice forms, queue D for computer-printed checks, and so forth. Whenever the printer is done printing all jobs from one queue, you can reassign the printer to a different queue after changing to the appropriate kind of paper.

If your network has multiple remote printers, you can assign two or more printers to the same print queue. In this case, the workload is automatically shared among the printers. This technique is fine if you don't care which printer is used to print which job.

### Queue Assignment

To assign a particular printer to de-spool from a particular queue, use the command:

```
A>PRINTER_A_QUEUE=C
PRINTER A assigned to QUEUE C
A>
```

If the printer is currently printing, the new assignment takes effect at the end of the current print job.

To display the current queue assignment of a particular printer:

```
A>PRINTER_A
PRINTER A assigned to QUEUE C
A>
```

To take a particular printer off-line at the end of the current print job:

```
A>PRINTER_A_OFFLINE
PRINTER A assigned to OFFLINE
A>
```

The purpose of taking a printer off-line is to prevent subsequent de-spooling to that printer. This is useful when you want to change paper or ribbons, or when you want to reserve the printer for direct printing.

### Print Job Control

De-spooling is an automatic background activity which generally requires no human attention. If something goes wrong, however, you can exercise manual control. To temporarily suspend de-spooling to a particular remote printer (if the paper jams, for example):

```
0A}PRINTER_A_STOP
PRINTER A assigned to QUEUE C (Stopped)
0A}
```

To resume de-spooling from the point it was stopped:

```
0A}PRINTER_A_GO
PRINTER A assigned to QUEUE C
0A}
```

To stop de-spooling to a specified printer and restart the current print job from the beginning when de-spooling is resumed:

```
0A}PRINTER_A_BEGIN
PRINTER A assigned to QUEUE C (Stopped)
0A}
```

To terminate the current print job on a specified printer, and continue with the next queued job:

```
0A}PRINTER_A_TERMINATE
PRINTER A assigned to QUEUE C
0A}
```

The terminated print file is not deleted.

### Spooler Errors

If you hear a "beep" and see the following diagnostic message on your console:

```
Spooler Error (Ignore, Abort)
```

it means that the disk to which you were spooling has run out of space in the middle of your print job. TurboDOS/PC has closed your print file (prematurely), but has _not_ queued it for de-spooling.

When you see this message, you must choose one of the two recovery options (Ignore or Abort) by keying the letter I or A.

If you key I (ignore), your print routing is set to "off-line", and your program will continue with any further print output discarded. Remember to reset your print routing when the program is finished.

If you key A (abort), your program will be terminated.

---

_Copyright 1985 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
