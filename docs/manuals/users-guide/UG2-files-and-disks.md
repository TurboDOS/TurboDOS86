[TurboDOS 1.4 User's Guide](README.md)

# Chapter 2: Files and Disks

In this section, you will learn more about how TurboDOS does its most important job: managing your files and disks.

### What is a File?

A "file" is a collection of related information stored on disk. Files may contain data (numbers, text, formulas, pictures, and so on) or computer programs.

You can think of a file on disk as being like a file folder in a file cabinet. When you store information in a file cabinet, you use file folders to group related information together. For instance, one folder might contain information about company employees (names, addresses, telephone numbers, and so forth). You might label this folder "Employee Data" so you can find it later.

Using your computer's disk instead of a file cabinet, you could set up a disk file containing the employee information. You might give this file the name EMPLOYEE.DAT. To keep track of your files, you have to give each one a name.

### Identifying Files

TurboDOS keeps track of your files by name. It maintains a directory of the files on each disk. Whenever you want to access a particular file, you simply identify the one you want by name.

### Names and Types

Within limits, you can give your files any names you want. Each file name can be up to eight characters long. Try to make up names that will remind you what each file contains:

```
EMPLOYEE      CONTRACT      LOANCALC
CUSTOMER      TAXINFO       STARTREK
PAYROLL       USRGUIDE      PAYCHECK
```

As you create more and more files, you will find they begin to fall into natural categories (commands, BASIC programs, documents, data base files, and so forth). To help you group similar files together, you may add an optional extension (called a "file type") to your file names. The file type can be up to three characters long, and is always separated from the file name with a period:

```
EMPLOYEE.DAT  CONTRACT.DOC  LOANCALC.BAS
CUSTOMER.DAT  TAXINFO.DOC   STARTREK.BAS
PAYROLL.DAT   USRGUIDE.DOC  PAYCHECK.BAS
```

Certain file types have special meaning to TurboDOS. For example, Z80 commands (programs) are kept in .COM files, and 8086 commands are kept in .CMD files.

You can make up file names and file types using any desired combination of letters A-Z and digits 0-9. It's a good idea to stay away from punctuation marks.

### Directories

To keep track of your files, TurboDOS maintains a file directory on each disk. For each file, the directory contains the name, type and attributes of the file, what user it belongs to, how big it is, and where it is located on the disk.

You can use the DIR command to display or print the file directory on any of your disks. For example:

```
0A}DIR

THISDISK.LAB  15-Apr-84  900K REMAINING
22 FILES      0A:*.*     324K DISPLAYED

CONTRACT.DOC 12K       STARTREK.BAS  8K
CUSTOMER.DAT 58K       TAXINFO .DOC  2K
EMPLOYEE.DAT 28K       USRGUIDE.DOC 96K
etc.
0A}
```

The DIR command displays the files in alphabetical order by name, and shows you the size of each one in kilobytes. (A kilobyte is 1024 bytes.) It also shows you how much unused space remains on the disk, and other pertinent information.

> **Update (after TurboDOS 1.45):** The display looks different now, with the same information. It also shows the file system of the drive, and whether the drive is local or belongs to another machine. See the DIR command in Chapter 5.

### Wild-Cards

Sometimes it's convenient to be able to refer to an entire group of files, such as "all payroll data files" or "all BASIC program files". For this purpose, TurboDOS provides two special characters ? and * that can be used in file names and types.

You can use the ? in a file name or type as a "wild-card" to match any character in the corresponding position. You can use the * to indicate that all remaining character positions of the file name or type are wild- cards.

For example, the command:

```
0A}DIR_PAY?FILE.DAT
```

might list the following files:

```
PAY0FILE.DAT     PAYAFILE.DAT
PAY5FILE.DAT     PAYXFILE.DAT
PAY9FILE.DAT     PAYZFILE.DAT
```

while the command:

```
0A}DELETE_*.BAS
```

would delete all files of type .BAS from the disk.

You'll find these wild-cards especially useful in connection with certain TurboDOS commands (such as COPY, DIR, DELETE, and RENAME) for processing a group of files without having to name each one individually.

### Drive Selection

Your computer system may be equipped with several disk drives (up to 16 of them). Each drive is assigned a letter A-P. In its command prompt, TurboDOS reminds you which drive it is currently working on.

When you refer to a file by name, TurboDOS normally looks for that file on the current drive. To access a file on a different drive, you have to enter a drive letter and a colon in front of the file name.

For example, if you enter:

```
0A}DELETE_B:DOCUMENT.TXT
```

TurboDOS will look for the file DOCUMENT.TXT on drive B, even though the current drive is drive A.

You can also use a drive specification in front of a command keyword to indicate that you want TurboDOS to load the command from a particular drive:

```
0A}C:DELETE_B:STARTREK.BAS
```

In this example, TurboDOS would look for DELETE.COM (or DELETE.CMD) on drive C, and for STARTREK.BAS on drive B.

If you need to access many commands or files on the same drive, you might find it convenient to change the current drive so that you don't have to keep specifying the drive explicitly on every reference. To change the current drive, simply type the drive letter, a colon, and then RETURN:

```
0A}B:
0B}
```

Notice that TurboDOS changes its command prompt to indicate the new current drive.

### Working with Files

At this point, let's see how you can accomplish some basic file operations using TurboDOS. These include creating, copying, renaming and deleting files.

### Creating Files

TurboDOS does not have any special command to create a file. Most of the time, you create new files by running application programs. For example, to create a text file you would probably use a text editor or word processing program. You can also create files by making copies of other files.

When a program creates a new file, the file starts out empty. As the program writes information to the file, TurboDOS automatically allocates additional disk space. A file can grow as large as needed, limited only by the size of the disk. When a file is deleted, the disk space previously occupied by the file becomes available again.

### Copying Files

To copy a file, use the COPY command:

```
0A}COPY_ORIGINAL.BAS_DUPLICAT.BAS
0A:ORIGINAL.BAS copied to 0A:DUPLICAT.BAS
0A}
```

If the second (destination) file name is not given in the COPY command, then the first (source) name is used:

```
0A}COPY_ORIGINAL.BAS_C:
0A:ORIGINAL.BAS copied to 0C:ORIGINAL.BAS
0A}
```

You can use wild-cards to copy a group of files with a single command:

```
0A}COPY_*.BAS_C:
Confirm individual files (y/n)? N
0A:LOANCALC.BAS copied to 0C:LOANCALC.BAS
0A:ORIGINAL.BAS copied to 0C:ORIGINAL.BAS
0A:STARTREK.BAS copied to 0C:STARTREK.BAS
0A}
```

The COPY command is one of the most useful in TurboDOS. It has numerous features and options that you'll want to study carefully when they're described later in this guide.

### Renaming Files

To change the name of a file, use the RENAME command:

```
0A}RENAME_LOANCALC.BAS_LC.BAS
0A:LOANCALC.BAS renamed 0A:LC      .BAS
0A}
```

Using wild-cards, you can rename a group of files:

```
0A}RENAME_STARTREK.*_TREK.*
Confirm individual files (y/n)? N
0A:STARTREK.BAS renamed 0A:TREK    .BAS
0A:STARTREK.COM renamed 0A:TREK    .COM
0A:STARTREK.DOC renamed 0A:TREK    .DOC
0A:STARTREK.REL renamed 0A:TREK    .REL
0A}
```

### Deleting Files

To erase a file from disk completely, use the DELETE command:

```
0A}DELETE_ORIGINAL.BAS
0A:ORIGINAL.BAS deleted
0A}
```

Like COPY and RENAME, the DELETE command can be used with wild-cards to delete a group of files with one command. You should be especially careful when using DELETE, for obvious reasons.

> **Correction (Second Edition):** With wild cards, DELETE first asks "Ambiguous filename: confirm individual files (y/n)?". Answering N deletes all matching files at once. Answer Y to decide file by file.

### Backing Up

It is _extremely important_ for you to make backup copies of all your disks. Disks can be damaged and files can be erased as a result of human error or equipment failure. Such an event can be catastrophic if you have no backup copy of the lost disks or files. However, if you have been conscientious about making backup copies, you can recover your programs and data easily.

Always make a working copy of any new software package you purchase, and save the original. If the working copy is destroyed for any reason, you can always restore it from the original.

Always make frequent backup copies of any programs and data files you are working on. As a general rule, you should make daily backup copies of all files you created or changed during the day. In many instances, it is prudent to make copies more frequently than once a day.

There are two ways to make backup copies: using the BACKUP command or the COPY command.

### Using BACKUP

The BACKUP command creates an exact duplicate of the contents of one disk on another disk:

```
0A}BACKUP_A:_B:
Insert source disk in drive A
Insert destination disk in drive B
Enter <cr> to begin copying: [RETURN]
......................................
Successful copy
0A}
```

### Using Backup

The BACKUP command can be used only to copy an entire disk to another disk of exactly the same kind and format. BACKUP is the fastest method of copying a disk, because it copies everything in one operation.

### Using COPY

The COPY command can also be used for making backup copies. You can use COPY to copy all files from one disk to another:

```
0A}COPY_A:_B:_;N
0A:ALPHA   .COM copied to 0B:ALPHA   .COM
0A:BETA    .BAS copied to 0B:BETA    .BAS
                   :
                   :
0A:ZULU    .DAT copied to 0B:ZULU    .DAT
0A}
```

COPY is slower than BACKUP because it copies one file at a time. COPY has some advantages, however. You can copy from one kind of disk to another -- from a hard disk to a floppy disk, for example. You can copy selected files or groups of files if you wish. In addition, the COPY command has an "archived" option for copying only those files that have been changed since last time you backed up.

### Working with Disks

So far, we've seen how TurboDOS works with files stored on disk. A single disk can hold dozens of files, sometimes hundreds of them. However, certain TurboDOS commands and facilities deal with the disk itself, rather than with the individual files stored on it.

### Kinds of Disks

A disk is a rotating magnetic medium used by a computer system to store programs and data. Information is recorded on disk magnetically, much as voice or music is recorded on audio tape. The term "disk" applies to several kinds of storage media: floppy disks, removable cartridge disks, and fixed hard disks.

Floppy disks (also called "diskettes") are inexpensive, and often the only kind of storage available on small microcomputer systems. They are removable disks which use a flexible magnetic medium that spins inside a cardboard jacket. Floppy disks come in 8-inch and 5.25-inch diameter sizes (even smaller ones are being developed). They may be recorded on one or both sides, and commonly have capacities of 150K to 1,500K (kilobytes).

Cartridge disks are also removable, but they use a rigid ("hard") medium that allows much more data to be stored on each disk. They are considerably more expensive than floppies, so their use on microcomputer systems has been somewhat limited. Cartridge disks come in 14-inch, 8-inch, and 5.25-inch diameters, and typically hold 2 to 20 megabytes (a megabyte is 1024K, more than a million bytes).

Fixed hard disks (sometimes called "Winchester" disks) use one or several rigid magnetic platters sealed inside an airtight container. They provide a reliable and economical means of storing a lot of information (typically 5 to 50 megabytes), and are rapidly becoming popular in medium-to-large microcomputer systems. The disadvantage of such disks is that they are non-removable. Consequently, some other kind of removable medium (floppy disk, cartridge disk, or tape) is almost always required for backup and archive purposes.

### Disk Formats

Information is recorded on disks along concentric circular "tracks", somewhat like the grooves on a phonograph record. Each track is further subdivided into fixed-length "sectors". The "format" of a disk refers to how many tracks are recorded on the disk (on either one or both sides), how many sectors are recorded on each track, and how many bytes are recorded in each sector.

For some kinds of disks ("hard-sectored"), the format is fixed by the hardware itself. For others ("soft-sectored"), the format must be pre-recorded onto the disk by means of the TurboDOS FORMAT command before the disk can be used. Most floppy disks and many hard disks are soft-sectored.

For maximum capacity and performance, floppy disks used with TurboDOS are generally formatted with large sector sizes (typically 512 or 1024 bytes). However, TurboDOS can also accomodate standard CP/M formats. TurboDOS determines automatically whether a floppy disk is recorded in CP/M or TurboDOS format. TurboDOS-format diskettes hold 25% to 35% more data, and run very much faster. The FORMAT command can initialize a disk in either CP/M or TurboDOS format.

You must use FORMAT to format every disk before it can be used by TurboDOS for the first time:

```
0A}FORMAT_B:
One- or two-sided (1/2)? 2
Single- or double-density (S/D)? D
TurboDOS or CP/M format (T/C)? T
Insert disk to be formatted in drive B
Enter <cr> to begin formatting: [RETURN]
Starting format pass:
......................................
Starting verify pass:
......................................
0A}
```

It is also a good idea to use the ERASEDIR command to create an empty directory on the newly-formatted disk, and to use the LABEL command to give a name to the disk:

```
0A}ERASEDIR_B:
Hashed directory desired (Y/N)? N
OK to erase directory on drive B? Y
Erasing directory
Directory erased, non-hashed
0A}LABEL_B:PAYROLL.DAT
Disk label written
0A}
```

You must use this procedure whenever a new disk is placed into service for the first time. You may also use this procedure whenever you want to erase everything from a used disk and start out fresh. Be careful -- once you use FORMAT or ERASEDIR, any files previously stored on the disk are lost forever.

### Disk Organization

You don't really need to know how disks are organized in order to use TurboDOS, but it can be helpful in understanding certain disk- oriented commands. Each disk is organized by TurboDOS into five areas illustrated below:

```
 _____________________
|                     |
|  File Storage       |
:    .     .          :
:    .     .          :
:    .     .          :
|  File Storage       |
|---------------------|
|  Directory          |
|---------------------|
|  Allocation Map     |
|---------------------|
|  Volume Label       |
|---------------------|
|  Reserved Tracks    |
|_____________________|
```

The "reserved tracks" are required by certain hardware configurations to support system start-up, but not otherwise used by TurboDOS. If your equipment requires reserved tracks, you can use the BOOT command to write information on them.

The "volume label" contains the name you have assigned to the disk. The LABEL command lets you give a name to each of your disks.

The "allocation map" is the area in which TurboDOS keeps track of which portions of the disk storage space are occupied with information, and which portions are free. You can use the FIXMAP command to reconstitute this critical information whenever you suspect it might have become corrupted. It is a good idea to use FIXMAP after any "crash" or other unexplained system malfunction.

The "directory" is a table of contents which lists all files stored on the disk. For each file, there is a directory entry containing the file's name, type, attributes, ownership, size, and location on the disk. The DIR command lets you display or print the directory. The FIXDIR command lets you reorganize the directory when frequent additions and deletions of files cause directory access to become less efficient.

All the rest of the disk (most of it) is available to hold your files. You can obtain details about the format and organization of any disk by using the DRIVE command:

```
0A}DRIVE_C:
Disk drive characteristics, drive C
Maximum data capacity      : 1224K
Allocation block size      : 2048
Number of directory entries:  256
Physical sector size       : 1024
Physical sectors per track :   16
Physical tracks per disk   :   77
Number of reserved tracks  :    0
Media is removable
0A}
```

Unlike TurboDOS, CP/M does not maintain a volume label or allocation map on the disks it creates. When a CP/M disk is first accessed by TurboDOS, the first few CP/M directory entries are automatically relocated to the end of the directory in order to make room for the label and map. When a TurboDOS disk is accessed by CP/M, the label and map appear to be ordinary deleted directory entries. The result is that disks can be moved freely between CP/M and TurboDOS without concern about the differences in organization.

### Directory Formats

In addition to CP/M-compatible "linear" directories, TurboDOS also supports an optional "hashed" directory format that makes look-up in large directories much faster.

The standard linear directory format is media-compatible with CP/M, and is searched sequentially. Because of this, look-up speed gets slower as the directory gets bigger. For hard disks with big directories, look-up time can get painfully slow.

The optional hashed directory format uses a "hashing algorithm", a sophisticated technique for making look-up on large directories much faster. A hashed directory may be used on any disk, but is especially suited for use on hard disks with big directories. Hashed directories are _not_ media-compatible with CP/M (but CP/M applications still run fine).

To initialize a disk to use this optional hashed directory format, use the ERASEDIR command. Alternatively, to change an existing directory from linear to hashed (or vice- versa), use the FIXDIR command:

```
0A}FIXDIR_C:
Hashed directory desired (Y/N)? Y
OK to reorganize directory on drive C? Y
Reorganizing directory-DO NOT INTERRUPT
Directory reorganized, hashed
0A}
```

When you display a hashed directory using DIR, the symbol "(H)" appears in the heading.

Whether the directory is linear or hashed, searches involving "wild cards" have to be done linearly. Such wild-card searches are typically slower if the directory is hashed.

### Changing Disks

Multi-user systems require special care when changing floppy disks (or other removable media). First, you should check to make sure that no other user is using the disk you want to change. Then use the CHANGE command to let TurboDOS know you want to change disks:

```
0A}CHANGE
Enter drive(s) to be changed: BCD
Change drive(s) BCD
Enter <CR> when change complete
```

Wait until the CHANGE command tells you it's okay to change the disks (as above). Then remove and replace disks as required. Finally, press RETURN to advise you are done with the change. Remember, never remove a disk without first entering a CHANGE command.

In a single-user system, it is safe to change disks whenever the system pauses for console input. You don't have to use CHANGE.

### Disk Errors

If you hear a "beep" and see a diagnostic message on your console such as:

```
Read Error, Drive A, Track 0, Sector 2
[Retry, Ignore, Abort]

Write Error, Drive B, Track 5, Sector 16
[Retry, Ignore, Abort]
```

it means that TurboDOS could not read or write the specified disk sector even after a number of retries. When you see such a message, you must choose one of three recovery options (Retry, Ignore, Abort) by keying the letter R, I, or A.

If you key R (retry), TurboDOS will try the read or write operation several more times. If it is still unsuccessful, you will get another message.

If you key I (ignore), processing will continue as if the error had not occurred. This option is not recommended in most situations because it causes processing of invalid data and may lead to other errors.

If you key A (abort), TurboDOS terminates the program you were running when the error occurred.

If you hear a "beep" and see this message on your console:

```
Not Ready Error, Drive C [Retry, Abort]
```

it means TurboDOS could not access the selected drive for one of the following reasons:

```
. there's no such drive on your system
. the drive isn't ready to operate
. the drive's door was left open
. no disk is mounted in the drive
. the disk hasn't been formatted
. the disk format is unrecognizable
. in  the case of certain commands (BACKUP,
   BOOT,  FORMAT and VERIFY),  the drive is
   not  local to the processor in which you
   are executing the command
```

Again, you must select the desired recovery option by keying R or A.

### User Numbers

You know already that TurboDOS maintains a directory on each disk which lists all files on the disk. Within the directory, TurboDOS provides up to 32 separate file libraries corresponding to user numbers 0-31. These libraries are especially useful in a multi- user system, since they allow you to maintain separation between files belonging to different users or applications.

When you first log on to a multi-user TurboDOS system, the system assigns you to one of these user numbers according to the user id that you specify. You can see which user number you have been assigned by looking at the command prompt. For example:

```
5B}
```

tells you that your user number is five. Generally, user 0 is reserved for global files (explained shortly) and user 31 is reserved for log-on security, leaving 1-30 for general use.

Ordinarily, you are confined to your assigned user number from log on until log off. Most file operations (creating, renaming, deleting, searching, etc.) are confined to the library which corresponds to your user number. For example, if you enter the command:

```
5B}DIR
```

you will get a directory of only those files in the user 5 library on drive B.

The log-on mechanism of TurboDOS permits certain user id's to be "privileged", allowing those users to access various protected facilities of TurboDOS. A privileged user may access any user number. User numbers are selected just like drive letters. To change the current user number, for example:

```
5B}12:
12B}20A:
20A}
```

To display the directory for a particular user number and drive:

```
0A}DIR_12B:
```

Or to copy files from one user number and drive to another:

```
0A}COPY_12B:*.BAS_20A:
```

Remember, ordinary (non-privileged) users are not allowed to access other user numbers:

```
5B}12:
12: <-- Non-privileged user
5B}DIR_12:
Non-privileged user
5B}
```

In most single-user TurboDOS systems, log on is not required. You are logged on automatically to user zero and privileged. From there, you can access any user number.

### Subdirectories

> **Update (TurboDOS86):** This section describes additions of the TurboDOS86 project. They are not in release 1.43.

The systems for PCs of TurboDOS86 can use drives with directories, as PC-DOS has them. A directory holds files and more directories. The topmost one is called the root. TurboDOS now has two ways of keeping files apart, and the kind of drive decides which of them you can use:

| Drive | User numbers | Directories | Prompt |
|---|---|---|---|
| CP/M format | 0 to 31, each with its own files | none | 0K}, 5K} |
| FAT (PC-DOS format) | none: all files belong to user 0 | yes | A}, A\LETTERS} |
| tdfsd (Linux file server) | 0 to 31, each with its own files | for user 0 only | 0E}, 0E\LETTERS}, 5E} |

Three commands work with directories. They are described in Chapter 5:

| Command | Purpose |
|---|---|
| CD | Changes or displays the current directory |
| MKDIR | Creates a directory |
| RMDIR | Removes an empty directory |

For example:

```
A}MKDIR_LETTERS
A}CD_LETTERS
A\LETTERS}DIR
...(display of the files in LETTERS)...
A\LETTERS}CD_..
A}
```

**The current directory.** Each drive has its own current directory, and so does each processor (console). It is the root at first, and stays the same when you select another drive or user number. To return to the root, use "CD \\", not "0:".

**Paths.** A path is a list of directory names separated by / or \\. If it starts with a separator, it starts at the root, otherwise at the current directory. The name ".." means the directory above. A name has the form of a file name: up to 8 characters, and a type of up to 3.

**Files.** Only CD, MKDIR, RMDIR and DIR take a path. All other commands of TurboDOS work in the current directory of the drive that you name. To copy a file into a directory of drive E, for example, make that the current directory first:

```
A}CD_E:/LETTERS
A}COPY_JOHN.DOC_E:
```

**Programs.** If a program (.CMD, .386 or .EXE) is not in the current directory of drive A, TurboDOS also looks for it in the root of drive A. So you can use your commands from any directory. This does not apply to other files.

**User numbers on FAT drives.** If you are a privileged user, your commands run as user 0 while a FAT drive is the current drive, whatever your user number is. TurboDOS remembers the number for the other drives:

```
A}5:
A}K:
5K}
```

A user number that you type in front of a file name is taken literally: 5A:JOHN.DOC is never found if A is a FAT drive. The same happens to A:JOHN.DOC while a CP/M format or tdfsd drive is current and your user number is not 0; type 0A:JOHN.DOC then. If you are not a privileged user, you keep your user number on FAT drives, too, and the prompt shows it. You can use the files there only if that number is 0.

**User numbers on tdfsd drives.** The directories belong to user 0. The users 1 to 31 have one library each, as on a CP/M format disk. On the Linux machine, these are the directories named 1 to 31 in the root of the drive. Do not use these numbers as names of your own directories there: CD refuses them. Select the user number instead, with "5:" and not "CD 5".

### Long File Names

> **Update (TurboDOS-Zig):** This section describes an addition of TurboDOS-Zig, of January 2027. The Z80 and the 8086 have names of up to 8 characters with a type of up to 3.

On FAT drives and on the drives of the Linux file server tdfsd, TurboDOS-Zig uses the long names that Windows and Linux use. A name can have up to 255 characters, with spaces, small letters and more than one period. Put quotes around a name that has a space or a semicolon:

```
A}COPY_"B:Letter to the bank.txt"_C:
0B:Letter to the bank.txt copied to 0C:Letter to the bank.txt
A}CD_B:"My Letters"
A}DELETE_"B:Old ones/*.txt"_;N
```

- Capitals and small letters are the same when you name a file. A new file keeps the letters that you typed. On a tdfsd drive there can be two files that differ only in capitals: type such a name exactly. Otherwise the commands display "Name fits two files: use the same capitals".
- The commands CD, COPY, DELETE, DIR, DUMP, MKDIR, RENAME, RMDIR, SET, SHOW and TYPE accept long names, and a path in front of them. The names in a path are separated by /.
- In a long name, \* stands for any number of characters, also in the middle, and ? for one. \*.\* means all files. RENAME \*.txt \*.old changes what follows the last period.
- Each file also has a short name, such as LETTER~1.TXT (LE~7K2QX.TXT on a tdfsd drive), for programs that do not know long names. You can type it, too. Wild-cards look at the long name only.
- Drives in CP/M format have short names only, and so do the drives of a tdfsd from before January 2027. TurboDOS never shortens a name for you. COPY displays "Letter to the bank.txt not copied, drive A has only names of 8 and 3 characters" and goes on with the next file. Type a short name as the destination instead.
- The prompt shows the short names of directories.
- FAT drives have no user numbers: 1B: to 31B: are refused with "Invalid user number", and 0B: means the rights of user 0. On tdfsd drives, the files of the users 1 to 31 can have long names, too.

### File Attributes

File attributes may be used to control how a file can be accessed. TurboDOS defines four such attributes: Read-only, Global, Archived, and FIFO. Each of these attributes is explained in detail below.

> **Update (TurboDOS 1.43 release bulletin):** TurboDOS also has a "Directory" attribute (F2), which TurboDOS/PC uses to identify MS-DOS directories. The SET and SHOW commands accept a "D" option for it.

You can set and clear file attributes with the SET command. For example:

```
0A}SET_*.COM_;N_+RG_-A
 0A:COPY    .COM set to   RG
 0A:DELETE  .COM set to   RG
 0A:RENAME  .COM set to   RG
0A}
```

sets all .COM files to Read-only, Global, and _not_ Archived. The SHOW command lets you see the settings of file attributes.

### Read-Only File

TurboDOS lets you protect important files and disks against accidental destruction by marking them with the "read-only" attribute. Read-only files can't be written, deleted or renamed. (To delete, rename or modify a read-only file intentionally, you must first clear the read-only attribute.)

### Global File

If you save a file under user 0 and mark it with the "global" attribute, you can access that file from any user number. This provides a convenient way to make selected files available to all users. For example, you'd probably want to do this with most TurboDOS commands and other common programs. (Otherwise, you'd have to put duplicate copies under each user number, wasting disk space.) Remember, global files must be in the user 0 library -- otherwise, the global attribute has no effect.

### Archived File

The "archived" attribute works together with the COPY command to provide a convenient mechanism for doing incremental file backup. This attribute is set automatically whenever a file is archived by the COPY command, and cleared automatically whenever a file is written or renamed. When the COPY command is used for archiving, it automatically skips over files which have the archived attribute set. As a result, only files that have been written or renamed since the last archiving cycle are copied.

This incremental backup facility is particularly useful for backing up fixed disks, where copying all files would be too slow.

### FIFO File

The "FIFO" attribute causes a file to be accessed by TurboDOS using a special first- in-first-out access method. FIFO files are especially convenient for inter-process and inter-user communications, and are described in more detail in the _Programmer's Guide_.

### Read-Only Drive

TurboDOS allows drives to be marked read-only much in the same fashion as files. Another variation of the SET command is used:

```
0A}SET_C:_;+R
Drive C set to read-only
0A}SET_C:_;-R
Drive C set to read/write
0A}
```

Setting a drive read-only prevents TurboDOS from making any attempt to write to that drive. This is a good way to protect important disks against accidental destruction while making backup copies, for instance.

### File Searches

Whenever you ask to access a file, TurboDOS first searches the library corresponding to the current (or specified) user number. If the file is not found, TurboDOS then searches the user 0 library to see if the file is there and is marked as global. For example, if you entered this command:

```
5B}TYPE_C:TAXINFO.DOC
```

TurboDOS would first search the user 5 library on drive C. If it can't find TAXINFO.DOC there, then it searches the user 0 directory on drive C, looking for TAXINFO.DOC marked with the global attribute. If both searches are unsuccessful, the TYPE command displays the message "File Not Found".

The search procedure for command files (programs) is similar, but with one added complication. TurboDOS can be configured with a specified "search drive" which is searched automatically if you don't specify an explicit drive letter, and if the normal search of the current drive fails. Using the previous example, if your system is configured with drive A as the "search drive", TurboDOS would search for the command file TYPE.COM (or TYPE.CMD) in the following sequence:

- drive B, user 5
- drive B, user 0 (global)
- drive A, user 5
- drive A, user 0 (global)

before giving up and displaying the message "Command Not Found".

### File Sharing

In a multi-user TurboDOS system, it is quite possible that two or more users may want to access the same file at the same time. This can happen if the users are logged on to the same user number, or if they are accessing the same global file. TurboDOS has various facilities to regulate such file sharing.

### File Locks

As a general rule, TurboDOS allows any number of users to read a file at the same time, but only one user may write the file. (This is called the "permissive" rule.) If a second user tries to write the file before the first user is finished, the second user will receive an error message. The exact message depends upon the application programs being run, but is usually something like "cannot write file" or "disk full".

Alternatively, it is possible to set up TurboDOS so that only one user can access any file at a time. (This is called the "exclusive" rule.) If your system is set up in this fashion, and if a second user tries to access the file before the first is finished, the second user will receive an error message, usually something like "cannot open file" or "file not found".

### Record Locks

TurboDOS also has record locking facilities that make it possible for several users to access and update common files at the same time. Record locking is not automatic. Programs must make explicit requests for TurboDOS to open files in a special "shared" mode, and to lock and unlock records.

Remember, simultaneous updating requires application programs specially-written for a multi-user environment. Ordinary single-user applications will not do.

### Summary

This section has explained how TurboDOS manages your files on disk. You've learned what files are, how they are identified by name, and how you can create, copy, rename and delete them. You know how TurboDOS disks are organized, and the proper procedures for formatting disks, changing disks, and recovering from disk errors. You understand the importance of making frequent backup copies of your important programs and data files. And you know about user numbers, file attributes, and file sharing. Congratulations!

Next, we look at how TurboDOS handles printing and print spooling.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
