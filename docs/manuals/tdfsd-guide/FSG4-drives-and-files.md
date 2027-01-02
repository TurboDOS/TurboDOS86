[TDFSD File Server Guide](README.md)

# Chapter 4: Drives and Files

This section explains how tdfsd presents Linux directories as TurboDOS drives.

### Defining Drives

A "drive" line gives a drive letter to a directory. A line for a read-only drive ends with "ro":

```
drive A = /srv/tdos/A
drive B = /home/shared/letters
drive C = /srv/tdos/archive ro
```

Drives without a line do not exist. A read-only drive shows no free space, and commands that would change it report an error:

```
0C}DELETE NOTES.TXT

Destination drive read only
* 
```

The asterisk is the prompt of the command. Press RETURN to leave it.

These are the letters of tdfsd. The letters that you type on a TurboDOS computer are assigned by the table DSKAST in its .PAR file. In the systems for diskless slaves, the letters A through O are the same drives of tdfsd, and P is left free for a disk of the slave. The other computers in Chapter 3 use different letters.

The volume label that DIR and DRIVE show is the name of the Linux directory.

The directory must exist when a computer uses the drive. tdfsd does not create it.

### File Names

TurboDOS shows Linux files whose names have up to 8 characters, and optionally a dot and up to 3 more. Files with other names are hidden, but nothing happens to them.

| Linux file | Under TurboDOS |
|---|---|
| hello.txt | HELLO.TXT |
| Report.86 | REPORT.86 |
| README | README |
| long name file.text | hidden (too long, contains spaces) |
| notes.txt.old | hidden (two dots) |
| .profile | hidden (starts with a dot) |

Lower and upper case make no difference to TurboDOS. If a directory contains two files whose names differ only in case, one of them is hidden, and the log mentions it if you use option -v. New files get upper case names.

**Long names.** Add " long" to the line of a drive to see the other files, too:

```
drive B = /srv/tdos/B long
```

Each of them gets a short name, which tdfsd calculates from the long one: "long name file.text" becomes LO~ with five letters or digits, and the type TEX. DIR shows it, and every program can use it. The short name of a file is always the same, on every server. Files whose names start with a dot stay hidden.

- A program that saves a file by replacing it keeps the long name of the file.
- If two files get the same short name, both stay hidden. Give one of them another name, under Linux or on a computer with TurboDOS-Zig.
- Consider that DELETE \*.\* and COPY \*.\* then include these files. Without " long" they do not.

A computer with TurboDOS-Zig uses the long names themselves, on every drive and without this setting. See "Long File Names" in Chapter 2 of the User's Guide.

### User Numbers

The files of user 0 are in the directory of the drive itself. The files of the users 1 through 31 are in subdirectories with these numbers. tdfsd creates such a subdirectory when the first file is written:

```
0B}5:
5B}COPY 0B:HELLO.TXT TEST.TXT

 0B:HELLO   .TXT   copied to    5B:TEST    .TXT
```

```
$ ls /srv/tdos/B
5  hello.txt
$ ls /srv/tdos/B/5
TEST.TXT
```

A file of user 0 with the global attribute can be opened under all user numbers.

### Directories

User 0 can also use other Linux subdirectories, with the commands CD, MKDIR and RMDIR and the DIR command of the TurboDOS86 project. The User's Guide describes these commands.

```
0B}MKDIR LETTERS/OLD

0B}CD LETTERS

0B}DIR ;D

Directory of B:/LETTERS   TDFSD  remote 0101 B:
2027-01-04 01:18
        <DIR>       2027-01-04 01:18  OLD
        1,536       2027-01-04 01:09  JOHN.DOC
1 SUBDIRECTORY, 1 FILE 2K, 54,167,244K free

0B}CD OLD

0B}CD
B:\LETTERS\OLD
```

Type "/" between the names, because "\\" separates commands in TurboDOS.

- Each computer, and each processor of a "pcsmp" computer, has its own current directory on each drive. It remains after a program has ended, until the computer restarts. On a computer with TurboDOS-Zig, each session has its own.
- Other programs, such as COPY, do not accept directory names. They work in the current directory.
- Programs (.CMD, .386 and .EXE) in the main directory of drive A of tdfsd are found from all its directories. Other files are not.
- The directories 1 through 31 in the main directory belong to the user numbers. CD does not enter them: type "5:" instead of "CD 5". MKDIR, RMDIR and RENAME do not reach them with a path either.
- RMDIR removes empty directories only.
- CD also enters directories with long names, by their short names. CD refuses a directory whose path, with short names, is longer than 63 characters.

Programs use directories by means of the FATDIR module, which is built into tdfsd. The Programmer's Guide describes it under T-function 41.

### File Attributes

SET changes the attributes of a file and SHOW displays them:

```
0B}SET HELLO.TXT ;R

 0B:HELLO   .TXT   set to   R

0B}SHOW HELLO.TXT

 0B:HELLO   .TXT   has attributes:   R
```

| Attribute | On Linux |
|---|---|
| R, read-only | The owner has no write permission ("chmod u-w"). |
| A, archived | Extended attribute "user.turbodos.attr" |
| G, global | Extended attribute "user.turbodos.attr" |
| F, FIFO | Extended attribute "user.turbodos.attr" |

Because of this, the Linux file system has to support extended attributes of users. Ext4, XFS and Btrfs do. "getfattr -d FILE" displays them. The CP/M-86 emulator emu2 uses the same form, so attributes that you set there are valid here, and the reverse.

### Text Files

tdfsd never changes the contents of a file. Lines in TurboDOS text files end with carriage return and line feed, while Linux uses line feed only. Convert a file if a program needs it:

```
sed 's/$/\r/' notes.txt > /srv/tdos/B/NOTES.TXT       (Linux to TurboDOS)
tr -d '\r\032' < /srv/tdos/B/NOTES.TXT > notes.txt    (TurboDOS to Linux)
```

The second command also removes the Control-Z characters that some programs write at the end of a text.

### File Lengths, Dates and the Clock

TurboDOS programs read files in records of 128 bytes. If the last record of a Linux file is not complete, tdfsd fills it with Control-Z characters while a program reads it. The file on the disk stays as it is. COPY and all programs that use the exact file length (T-functions 48 and 49) keep the length to the byte.

The date of a file is the time when Linux last changed it. DIR displays it with option ;D for the files of user 0.

Diskless slaves get date and time from the Linux clock when they ask for it. Setting the date with the DATE command of a slave does not change the Linux clock.

### Sharing Files and Locking Records

The rules in the section "File Sharing" of the Programmer's Guide apply between all computers and programs that tdfsd serves:

- A program that opens a file in exclusive mode keeps all others out. If the file is already open, the open fails.
- Programs that open a file in shared mode can lock records or regions. A program can wait for a lock, or get an error at once.
- Nobody can delete or rename a file that another program has open.
- tdfsd closes the files of a program and frees its locks when the program ends, and when its computer restarts.

Linux programs do not take part in this. tdfsd does not see that a Linux editor has a file open, and a Linux program does not see the locks of TurboDOS.

If a computer on Ethernet or on a real serial line is switched off while it has files open, they stay locked for 2 minutes, because it might only be paused. The setting "silence" changes this time. If the same computer starts again earlier, its files are free at once.

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
