[TurboDOS 1.4 User's Guide](README.md)

# Chapter 5: Commands

This section describes each TurboDOS command in detail. For ease of reference, the commands are presented in alphabetical order.

### Presentation

This section uses the following notation:

. Keywords are shown in capital letters,

```
and must be entered as shown.   (You can
use either upper- or lower-case.)
```

. Parameters are shown in lower-case, and are described in the following text.

. Items shown in braces {} are optional.

```
If you want to include such an  optional
item,  do not type the braces,  but only
the information inside.
```

. An ellipsis ... indicates that the pre

```
ceding  item  may  be repeated  as  many
times as you like.
```

. Spaces and punctuation characters must

```
be  entered as shown (except for  braces
{} and elipses ...).
```

. Command options are usually introduced

```
by  semicolon;  several  options may  be
combined following a single semicolon.
```

The command name and any file name arguments in the command tail may be prefixed by a drive letter, a user number, or both. Any of the following prefix formats are accepted:

```
d:file       uud:file      uu:d:file
uu:file      duu:file      d:uu:file
```

where "d" is a drive letter (A-P), "uu" is a user number (0-31) and "file" is a file name.

### AUTOLOAD Command

The AUTOLOAD command lets you set up a command sequence to be executed automatically at each cold-start or warm-start.

**Syntax**

```
AUTOLOAD command {|command}...
```

### Explanation

If you wish, TurboDOS will automatically load any program or execute any command sequence at initial start-up (cold-start), or at the conclusion of each program you run (warm- start). If the file COLDSTRT.AUT exists on the start-up disk, TurboDOS will execute it automatically at each cold-start. If the file WARMSTRT.AUT exists on the current disk, TurboDOS will execute it automatically at each warm-start.

You can use the AUTOLOAD command to create these .AUT files. The command tail consists of the command(s) to be executed automatically. Note that if multiple commands are given, they must be separated with the deli

**miter**

```
rather than \.
```

The AUTOLOAD command always creates a file named AUTOLOAD.AUT on the current drive under the current user number. By renaming this file as COLDSTRT.AUT or WARMSTRT.AUT, you will cause the specified command(s) to be executed automatically at each cold-start or warm-start. A newly created .AUT file does not affect system operation until the next system start-up.

**Example**

```
0A}AUTOLOAD_DATE_SET|BASIC_MENU
Auto load file created
0A}RENAME_AUTOLOAD.AUT_COLDSTRT.AUT
 0A:AUTOLOAD.AUT renamed 0A:COLDSTRT.AUT
0A}
```

**Error Messages**

```
Error creating auto load file
```

**Patch Points**

| Z80 | 8086 | Val | Description |
|---|---|---|---|
| 103H | CS+4 | "\|" | Special delimiter |
| 104H | CS+5 | "\" | Normal delimiter |

### BACKUP Command

The BACKUP command performs a fast copy of an entire disk onto another disk of the same type and format, and is generally used for purposes of backup.

**Syntax**

```
BACKUP s: d: {;options}
```

### Explanation

The BACKUP performs a track-by-track copy from the source drive "s:" to the destination drive "d:". Source and destination disks must be of exactly the same type and format, and must both be attached to the processor in which the command is executed. In a Z80 banked-memory system, the command must be executed from bank 0. Use of this command is restricted to privileged log-ons only.

**Options**

| Option | Explanation |
|---|---|
| ;R | BACKUP repeats continuously (allowing multiple disks to be backed up) until terminated by typing CTRL-C. |

**Example**

```
0A}BACKUP_A:_B:
Insert source disk in drive A
Insert destination disk in drive B
Enter <CR> to begin copying [RETURN]
.......................................
Successful copy
0A}
```

**Error Messages**

```
Non-privileged user
No source drive specified
No destination drive specified
Unable to lockout source drive
Unable to lockout destination drive
Source drive not ready
Destination drive not ready
Disk types not identical
Insufficient memory for copy
Read error, Drive: d, Track: nn
Write error, Drive: d, Track: nn
Unable to execute from bank 1
```

### BANK Command

In a banked Z80 system, the BANK command lets you to change from bank-switched to non-bank- switched operation, and vice versa.

**Syntax**

```
BANK 0
BANK 1
BANK
```

### Explanation

The first form selects the non-bank-switched mode of operation in which the TPA resides in memory bank 0 (along with TurboDOS). There must be sufficient free memory in bank 0 for at least a minimal TPA, otherwise an error is diagnosed and bank 1 remains active.

The second form selects the bank-switched mode in which the TPA occupies bank 1. The third form displays the current bank mode.

The BANK command has no effect in a non- banked system, and always shows that bank 0 is selected. Use of this command is restricted to privileged log-ons only.

**Examples**

```
0A}BANK
Current bank number: 1
0A}BANK_0
Current bank number: 0
0A}
```

**Error Messages**

```
Invalid bank number requested
Insufficient memory in bank 0
Non-privileged user
```

### BATCH Command

The BATCH command provides a convenient way of entering TurboDOS command strings into a FIFO for processing by a dedicated batch processor in a networking system.

**Syntax**

```
BATCH command {|command}...
```

### Explanation

To make use of the BATCH command, you must have previously set up a FIFO with the standard name BATCH.DO; in most cases, this FIFO should be set up as a global file under user number 0 on drive A, and should have the "suspend" option selected (see FIFO command). The batch processor executes the command "DO BATCH" (usually autoloaded) at system start- up. Thereafter, any command string written to the FIFO will wake up the batch processor and be executed. Whenever the FIFO becomes empty, the batch processor will be suspended awaiting additional work to do.

You can use the BATCH command to write any command or string of commands to the FIFO. If multiple commands are given in the BATCH command tail, they must be separated with the

```
delimiter | rather than \.   BATCH writes the
command(s) to BATCH.DO,  converting each | to
```

a \ and prefixing the command string with commands to select the proper drive and user number.

**Example**

```
5C}BATCH_PASM_PROG|RELCVT_PROG
Message sent to FIFO
5C}
```

The command above writes the following text to BATCH.DO:

```
5C:\PASM PROG\RELCVT PROG
```

**Error Messages**

```
BATCH.DO FIFO not found
BATCH.DO file not FIFO
BATCH.DO FIFO is full
Excessive command length
```

**Patch Points**

| Z80 | 8086 | Val | Description |
|---|---|---|---|
| 103H | CS+4 | "\|" | Special delimiter |
| 104H | CS+5 | "\" | Normal delimiter |
| 105H | CS+6 | 0 | Drive for BATCH.DO (0=A, 1=B,..., 15=P) |

### BOOT Command

The BOOT command lets you access any reserved tracks ("boot tracks") on a disk.

**Syntax**

```
BOOT s: destfile
BOOT srcefile d:
BOOT s: d:
```

### Explanation

Some hardware configurations require that certain tracks on a disk be reserved (e.g., for a cold-start loader or alternate track table). The BOOT command provides a means for reading, writing, or copying such reserved tracks.

The first form reads the reserved tracks from the source drive "s:" and writes the data to the destination file "destfile". The second form reads a source file "srcefile" and writes the contents to the reserved tracks on destination drive "d:". The last form copies the reserved tracks from source drive "s:" to destination drive "d:".

The BOOT command reads the entire source (tracks or file) into memory before writing the data out to the destination (tracks or file). If the source is too big to fit into the TPA, you will get an error message.

The disk(s) containing boot tracks to be read or written must be attached to the processor in which the command is executed. In a Z80 banked-memory system, the command must be executed from bank 0. Use of the BOOT command is restricted to privileged log-ons.

**Examples**

```
0A}BOOT_B:_BOOTSAVE.SYS
Reading boot tracks: ***
Writing destination file: .........
Operation successful
0A}BOOT_BOOTCODE.SYS_B:
Reading source file: ..........
Writing boot tracks: ***
Operation successful
0A}BOOT_B:_A:
Reading boot tracks: ***
Writing boot tracks: ***
Operation successful
0A}
```

**Error Messages**

```
Non-privileged user
No source drive/filename specified
No destination drive/filename specified
Can't find source file
Can't read boot tracks
Can't write destination file
Can't write boot tracks
Not enough memory
Unable to execute from bank 1
```

### BUFFERS Command

The BUFFERS command lets you change the number and/or size of disk buffers maintained by TurboDOS.

**Syntax**

```
BUFFERS {Nnumber} {Ssize}
```

### Explanation

The BUFFERS command sets the number of buffers to "number" and the buffer size to "size". The minimum number of buffers allowed by TurboDOS is 2. The buffer size is given in decimal bytes, and must be one of the following: 128, 256, 512, 1024, 2048, 4096, 8192, or 16384. The buffer size should not be smaller than the physical sector size of the disks being used.

If there is not enough memory to allocate the requested number of buffers of the specified size, the BUFFERS command will allocate as many as it can. If either the "N" or "S" argument is omitted, the corresponding parameter remains unchanged. If both are omitted, the command simply displays the current parameters.

The use of the BUFFERS command to change buffer parameters is restricted to privileged log-ons only. In a networking system, if the BUFFERS command is executed in a slave processor without any local disk storage, then it refers to the buffer pool in the master processor.

**Example**

```
0A}BUFFERS_N6
Number of buffers: 6
Length of buffers: 1024
0A}
```

**Error Messages**

```
Non-privileged user
Minimum number of buffers = 2
Maximum number of buffers = 255
Invalid buffer size requested
```

### CD Command

The CD command changes or displays the current directory of a drive.

> **Update (TurboDOS86):** This command was added by the TurboDOS86 project. It is not in release 1.43. It works on FAT drives and on the drives of the Linux file server tdfsd. See "Subdirectories" in Chapter 2.

**Syntax**

```
CD {d:}path
CD {d:}
```

### Explanation

The first form makes the directory specified by "path" the current directory of drive "d:", or of the current drive if you omit "d:". The second form displays the current directory.

CD does not select the drive. Each drive has its own current directory, and each processor has its own set of them.

The names in "path" are separated by / or \\. A path that starts with a separator starts at the root. ".." is the directory above.

The character \ normally separates commands. After CD, MKDIR and RMDIR it belongs to the path, up to the next space. To enter another command on the same line, type a space first.

On a FAT drive, the user number makes no difference. On a tdfsd drive, only user 0 has directories.

**Examples**

```
A}CD_LETTERS
A\LETTERS}CD
A:\LETTERS
A\LETTERS}CD_..
A}CD_\LETTERS\OLD
A\LETTERS\OLD}CD_\
A}CD_E:/JRL
A}CD_E:
E:\JRL
A}CD_LETTERS_\DIR
...(display of the files in LETTERS)...
A\LETTERS}
```

**Error Messages**

```
Invalid directory.
Not a FAT drive.
Directories belong to user 0.
```

"Not a FAT drive" means that the drive has no directories.

### CHANGE Command

You must use CHANGE before removing a disk from any drive on a multi-user system.

**Syntax**

```
CHANGE {drivelist}
```

### Explanation

The command tail consists of a list of drive letters A...P corresponding to the disks that you want to change, or an asterisk * if you want to change all disks. If you omit the drive list, CHANGE will prompt you for it. Before shutting down a multi-user TurboDOS system, it is a good idea to enter the command "CHANGE *".

If any of the drives you request are in use by another user, your request will be denied. Otherwise, you will be prompted to change the requested disk(s), and to enter RETURN when you are done. Until you have pressed RETURN, no other user will be allowed to access the disk(s) that you are changing.

**Options**

| Option | Explanation |
|---|---|
| ;N | Pause for RETURN is bypassed. |

**Examples**

```
0A}CHANGE_BCD
Change drive(s) BCD
Enter <CR> when change complete [RETURN]
0A}CHANGE_*_;N
Change drive(s) ABCDEFGHIJKLMNOP
0A}
```

**Error Messages**

```
Invalid drive(s) requested
Following drive(s) in use: d...
Unable to free drive(s): d...
```

### COPY Command

The COPY command lets you copy individual disk files or groups of files.

**Syntax**

```
COPY srcefile destfile {;options}
COPY {;options}
```

### Explanation

The COPY command makes a copy of the file specified by "srcefile". The new file is created on the drive and with the filename specified by "destfile".

You may use wild-card characters (? and *) in the "srcefile" argument to indicate that multiple files are to be copied. Wild-card characters may also be used in the "destfile" argument to indicate that the corresponding characters of each source filename are to be used in the destination filename.

If you give a "srcefile" or "destfile" argument consisting of only a drive letter and/or user number prefix, COPY assumes a filename of all wild cards (in other words, C: is equivalent to C:*.*).

If you omit both "srcefile" and "destfile" from the command (second form), then the COPY command operates in an interactive mode. You are prompted by an asterisk * to enter a series of directives from the console. The syntax of each directive is:

```
srcefile destfile {;options}
```

Options specified within a directive take precedence over options specified in the COPY command itself. A null directive (RETURN only) terminates the COPY command.

**Options**

| Option | Explanation |
|---|---|
| ;A | Only source files without the<br>"archived" attribute are copied.<br>These source files are given the<br>"archived" attribute after they are copied. This provides a means for incremental backup of large disks. |
| ;B | Allows a large source file to be copied in sections to multiple destination disks, or to restore such a file from multiple source disks. If this option is specified, the "srcefile" argument cannot contain wild cards. |
| ;C | If the destination fills up,<br>COPY allows you to change the disk in the destination drive and continue copying. This is useful when backing up a hard disk to floppy disks. |
| ;E | COPY erases each source file after copying to destination. |
| ;N | If "srcefile" contains wild cards, COPY does not ask you for confirmation before copying each file. If a destination file already exists, COPY does not ask you for confirmation before deleting it. |
| ;R | COPY replaces files on the destination disk, but doesn't copy files that don't already exist on the destination disk |

**Options**

| Option | Explanation |
|---|---|
| ;X | Copying is not performed if the destination file already exists. |
| ;Y | If "srcefile" contains wild cards, COPY asks you for confirmation before copying each file.<br>If a destination file already exists, COPY asks you for confirmation before deleting it. |

> **Correction (Second Edition):** If "srcefile" contains wild cards and you give neither ;N nor ;Y, COPY first asks "Ambiguous filename: confirm individual files (y/n)?". N does not cancel: all matching files are processed without asking again. Answer Y to be asked about each file.

> **Update (TurboDOS-Zig):** "srcefile" and "destfile" can have a path and a long name, and "destfile" can be a directory. See "Long File Names" in Chapter 2. The copy keeps the date and time of the last change of the file, on FAT drives and on the drives of a tdfsd from January 2027 on. Elsewhere it gets the present date or has none.

**Examples**

```
0A}COPY_*.BAS_B:_;N
0A:AMORTIZE.BAS copied to 0B:AMORTIZE.BAS
0A:PRIMES  .BAS copied to 0B:PRIMES  .BAS
0B:STARTREK.BAS already exists, deleted
0A:STARTREK.BAS copied to 0B:STARTREK.BAS
0A}COPY
* AUTOLOAD.COM_B:_;E
0A:AUTOLOAD.COM copied to 0B:AUTOLOAD.COM
0A:AUTOLOAD.COM deleted
* [RETURN]
0A}

and for privileged log-ons:

0A}COPY_*.DAT_7B:_;NE
0A:STOCKS  .DAT copied to 7B:STOCKS  .DAT
0A:STOCKS  .DAT deleted
0A:BONDS   .DAT copied to 7B:BONDS   .DAT
0A:BONDS   .DAT deleted
0A}
```

**Error Messages**

```
Invalid filename 1
Invalid filename 2
Ambiguous filename not permitted with
     option B
Destination drive read-only
<filename> copy to same filename
<filename> FIFO file, not copied
File not found
Unable to lock destination drive
Unable to free drive
Unable to open source file
Unable to create destination file
Unable to read source file
Unable to write destination file
Unable to close source file
Unable to close destination file
Unable to set attributes on source file
Unable to set attributes on destination
     file
Insufficient memory
Non-privileged user
```

### DATE Command

The DATE command lets you set or display the system date and time.

**Syntax**

```
DATE {SET}
```

### Explanation

If "SET" is specified, the DATE command prompts you interactively to enter the new system date and time. The required format for the date is "dd mmm yy", and for the time "hh:mm:ss" (see Examples). You may leave the date or time unchanged by typing RETURN in response to the prompt.

If "SET" is not specified, the DATE command simply displays the current system date and time.

> **Update (TurboDOS 1.44):** The DATE command of release 1.43 shows the years after 1999 wrongly ("<6" for 2026) and takes a typed 26 as 1926. The DATE command of release 1.44 corrects this. On the 8086, a year of two digits is 1978 to 1999 for 78 to 99, and 2000 to 2077 for 00 to 77. You may also type four digits, from 1948 to 2099. Wrong input is asked for again.

**Examples**

```
0A}DATE_SET
Date: 07_Dec_41
Time: 16:15:00
0A}DATE
Date: 07 Dec 41
Time: 16:15:08
0A}
```

### DELETE Command

The DELETE command lets you delete individual disk files or groups of files.

**Syntax**

```
DELETE filename {;options}
DELETE {;options}
```

### Explanation

The DELETE command permanently deletes the file specified by "filename" from disk.

You may use wild-card characters (? and *) in the "filename" argument to indicate that multiple files are to be deleted.

If you omit "filename" from the command (second form), then the DELETE command operates in an interactive mode. You are prompted by an asterisk * to enter a series of directives from the console. The syntax of each directive is:

```
filename {;options}
```

Options specified within a directive take precedence over options specified in the DELETE command itself. A null directive (RETURN only) terminates the DELETE command.

**Options**

| Option | Explanation |
|---|---|
| ;N | If "filename" contains wild cards, DELETE does not ask you for confirmation before deleting each file. |
| ;Y | If "filename" contains wild cards, DELETE asks you for confirmation before deleting each file. |

> **Correction (Second Edition):** If "filename" contains wild cards and you give neither ;N nor ;Y, DELETE first asks:
>
> ```
> Ambiguous filename: confirm individual files (y/n)?
> ```
>
> **Answering N does not cancel the command. It deletes all matching files without asking again.** Answer Y to be asked "Ok to delete (y/n)?" for each file. There, Y deletes the file and N keeps it. Any other answer repeats the question.
>
> ;Y asks before deleting even if "filename" has no wild cards.

**Examples**

```
0A}DELETE_*.BAS_;N
 0A:AMORTIZE.BAS deleted
 0A:PRIMES  .BAS deleted
 0A:STARTREK.BAS deleted
0A}DELETE_B:MAXI*.*_;Y
 0B:MAXICOMP.TXT   OK to delete (y/n)? N
 0B:MAXIMUMS.COM   OK to delete (y/n)? Y
 0B:MAXIMUMS.COM deleted
 0B:MAXIMUMS.ASM   OK to delete (y/n)? Y
 0B:MAXIMUMS.ASM deleted
0A}DELETE_*.TMP
Ambiguous filename: confirm individual files (y/n)? Y
 0A:T1      .TMP   Ok to delete (y/n)? N
 0A:T2      .TMP   Ok to delete (y/n)? Y
 0A:T2      .TMP   deleted
0A}DELETE_*.TMP
Ambiguous filename: confirm individual files (y/n)? N
 0A:T1      .TMP   deleted
0A}DELETE
* AUTOLOAD.COM
 0A:AUTOLOAD.COM deleted
* *.TXT_;N
 0A:REFERENC.TXT deleted
 0A:USERGUID.TXT deleted
* [RETURN]
0A}

and for privileged log-ons:

0A}DELETE_7B:*.DAT_;N
 7B:STOCKS  .DAT deleted
 7B:BONDS   .DAT deleted
0A}
```

**Error Messages**

```
Destination drive read-only
<filename> read-only, not deleted
<filename> FIFO file, not deleted
File not found
Invalid filename
Insufficient memory
Network error
Non-privileged user
```

### DIR Command

The DIR command displays an alphabetized disk directory on the console or printer.

**Syntax**

```
DIR filename {;options}
DIR prefix: {;options}
DIR {;options}
```

### Explanation

The "filename" argument generally contains wild-card characters (? and *), and specifies the user number, drive letter, and group of files to be included in the directory. If you specify only a drive letter and/or user number prefix (second form), all files on the specified drive/user are displayed. If you omit the filename argument altogether (third form), all files on the current drive/user are displayed.

In all cases, the directory display starts out with a preamble containing the following information:

- user number, drive, and "filename"
- disk label
- current date and time
- hashed directory indicator: (H)
- free space remaining on disk
- number of files displayed
- combined size of files displayed

This preamble is followed by an alphabetized list of filenames, with the size of each file shown. Read-only files are distinguished by a colon : (rather than a period .) between the filename and filetype.

If there are too many files to fit on the screen, DIR waits at the end of each screenfull for you to press RETURN.

**Options**

| Option | Explanation |
|---|---|
| ;D | The date and time of the last change is shown for each file (not in release 1.43). |
| ;L | The directory is printed rather than displayed on the console. |

**Examples**

```
0A}DIR_;L
...(printout of all 0A: files)...
0A}DIR_B:
...(display of all 0B: files)...
0A}

and for privileged log-ons:

0A}DIR_5:
...(display of all 5A: files)...
0A}DIR_7B:*.DAT
...(display of only 7B:*.DAT files)...
0A}
```

> **Update (after TurboDOS 1.45):** The Z80, the 8086 and TurboDOS-Zig have the same DIR command, which is made from one source. Its display looks different:
>
> ```
> 0A}DIR_B:
> Directory of B:/          TDFSD  remote 0101 B:
> Disk WORK  2027-01-04 14:30
> LETTERS  <DIR>      CONTRACT.DOC   12K  CUSTOMER.DAT   58K  USRGUIDE:DOC   96K
> 1 SUBDIRECTORY, 3 FILES 166K, 2,345,600K free
> 0A}
> ```
>
> - The heading shows the drive, the directory and the "filename", and the user number if it is not 0. Then comes the file system: FAT, TDFSD (a drive of the Linux file server tdfsd) or CP/M (all other drives, also on another TurboDOS machine).
> - The last part says where the drive is: "local", or "remote" with the network address of the machine and the letter that the drive has there. It needs the module DRVTBL. Systems without it, such as the multiprocessor PC system, do not show it.
> - The second line has the disk label, the date and time, and (H) for a hashed directory. The last line has the number of files, their combined size and the free space.
> - Directories are listed before the files, as \<DIR\>. They exist on FAT drives, and for user number 0 on the drives of tdfsd.
> - "filename" may contain a path, with the names separated by "/". If it is the name of a directory, all of that directory is displayed. ".." is the directory above. The current directory does not change.
> - Option ;D displays one line for each file, with its exact size, the date and time when it was last changed, and R/O if it is read-only. Files on CP/M drives and under other user numbers of tdfsd have no dates.
> - After a full screen, CTRL-C ends the display and RETURN goes on.
>
> ```
> A}DIR_LETTERS
> ...(display of directory LETTERS)...
> A}DIR_E:/JRL/SUB/*.TXT_;D
> ...(display of some files of E:/JRL/SUB, with dates)...
> ```
>
> There are more error messages: "Directory not found", "No directories on this drive", "Invalid drive" (also for a drive that is offline), "Invalid user number", "Invalid filename" and "Invalid option". The command has no patch points.
>
> **TurboDOS-Zig** has one line for each file on FAT drives and on the drives of tdfsd, with its long name (see "Long File Names" in Chapter 2). An R marks a read-only file. Other drives are displayed in columns, as above.
>
> ```
> A}DIR_"B:/My Letters"
> Directory of B:/My Letters  FAT    local
> 2027-01-04 14:30
> 2027-01-01  12:05    <DIR>          Old ones
> 2026-12-28  09:14          18,204   Quarterly Report.txt
> 2026-12-20  16:40           1,024 R README.TXT
> 1 SUBDIRECTORY, 2 FILES 19K, 2,345,600K free
> A}
> ```
>
> The DIR command of releases 1.44 and 1.45 has the display described above this note. On the 8086 it also knows directories and option ;D.

**Error Messages**

```
Insufficient memory
Network error
Non-privileged user
```

**Patch Points**

| Z80 | 8086 | Val | Description |
|---|---|---|---|
| 103H | CS+4 | 3 | Left margin for ;L opt |
| 104H | CS+5 | "^L" | Clear-screen character |

### DO Command

The DO command lets you execute a pre-defined sequence of TurboDOS commands which you have previously saved in a disk file.

**Syntax**

```
DO filename {arg1 arg2 ... argN}
```

### Explanation

The "filename" argument specifies the file of TurboDOS commands to be executed (called the "do-file"). If "filename" does not specify an explicit filetype, then .DO is assumed. The DO command causes the commands contained in the do-file to be executed in sequence. A do-file may contain embedded DO commands, and TurboDOS supports such "nesting" of do-files to any reasonable depth.

The optional arguments "arg1" through "argN" are substituted into marked locations in the do-file. Any number of arguments is permitted. If arguments contain embedded spaces, they must be enclosed in single or double quotes. The presence of one or more of these arguments causes the DO command to make a temporary copy of the do-file in which the arguments are substituted as required. The commands in the temporary file are then executed in sequence. The temporary file is given the same filename as the original do- file, except that the last character of the filetype is changed to a dollar sign (e.g., GENERATE.DO is copied to GENERATE.DO$). The last entry in the temporary file is a DELETE command which causes the temporary file to be deleted.

The do-file is simply a text file, each line of which contains a valid TurboDOS command or command string. You can create do-files with any text editing program.

If argument substitution is desired, then you must mark each substitution point in the do- file by enclosing the argument number in braces {}. For example, {3} in the do-file will be replaced by the value of "arg3" of the DO command. A default value may follow the argument number, separated by a comma ({3,TEMP} for example), and will be used if the corresponding argument of the DO command is missing or null.

Note that if a do-file contains such marked substitution points, then the invoking DO command _must_ contain at least one substitution argument to trigger the substitution process. A null argument such as "" or '' is sufficient.

Certain commands (such as COPY, RENAME and DELETE) and other programs expect interactive input from the console. If such a command or program is executed within a do-file, then its console input comes from the do-file rather than the console (in most cases).

If the last entry in a do-file is a DO command that reinvokes the same do-file, the trailing RETURN/LINEFEED should be omitted to avoid recursion that is nested too deeply.

### Examples

See preceding section on Batch Processing for examples of the DO command.

**Error Messages**

```
Unable to activate DO file
Non-privileged user
```

**Patch Points**

| Z80 | 8086 | Val | Description |
|---|---|---|---|
| 103H | CS+4 | "{" | Left param delimiter |
| 104H | CS+5 | "}" | Right param delimiter |

### DRIVE Command

The DRIVE command displays information about the format of a disk.

**Syntax**

```
DRIVE {d:} {;options}
```

### Explanation

The DRIVE command displays the format of the disk specified by the "d:" argument, as shown in the example below. If you omit the "d:" argument, then the format of the disk in the current drive is displayed. The display may be on the console or printer.

**Options**

| Option | Explanation |
|---|---|
| ;L | The disk format information is printed, rather than displayed on the console. |

**Example**

```
0A}DRIVE_B:
 Disk format, drive B:DOCUMENT.TXT
 Maximum data capacity      : 1224K
 Allocation block size      : 2K
 Number of directory entries: 1024
 Physical sector size       : 1024
 Physical sectors per track : 16
 Physical tracks per disk   : 77
 Number of reserved tracks  : 0
 Removable media
0A}
```

**Error Messages**

```
Network error
```

### DUMP Command

The DUMP command displays a combined hexadecimal and ASCII file dump on the console or printer.

**Syntax**

```
DUMP filename {;options}
```

### Explanation

The DUMP command displays the contents of the file specified by "filename" in both hexadecimal and ASCII formats. The dump may be directed to either the console or printer.

**Options**

| Option | Explanation |
|---|---|
| ;L | The dump is printed, rather than displayed on the console. |

**Examples**

```
0A}DUMP_B:DUMP.COM
...(hex/ASCII dump of 0B:DUMP.COM)...
0A}

and for privileged log-ons:

0A}DUMP_7B:BONDS.DAT
...(hex/ASCII dump of 7B:BONDS.DAT)...
0A}
```

**Error Messages**

```
File not found
Non-privileged user
```

### ERASEDIR Command

The ERASEDIR command lets you erase the entire directory of a disk.

**Syntax**

```
ERASEDIR d:
```

### Explanation

The ERASEDIR command erases all files on the disk specified by the "d:" argument, regardless of user number or read-only attributes. It also lets you specify whether the newly- initialized directory should be maintained in linear or hashed format.

WARNING: Once you use this command, all files on the disk are lost forever. Use caution.

Use of the ERASEDIR command is restricted to privileged log-ons only.

**Example**

```
0A}ERASEDIR_B:
Hashed directory desired (Y/N)? Y
OK to erase directory on drive B (Y/N)? Y
Erasing directory
Directory erased, hashed
0A}
```

**Error Messages**

```
Non-privileged user
No drive specified
Unable to erase directory
```

### FIFO Command

The FIFO command lets you create FIFO files.

**Syntax**

```
FIFO filename
```

### Explanation

FIFO's are special files supported by TurboDOS to facilitate communications between users and processors. More details may be found in the TurboDOS Programmers Guide.

If the FIFO identified by "filename" already exists, then the FIFO command displays its characteristics. Otherwise, the FIFO command prompts you interactively for the necessary parameters to create a new FIFO.

**Examples**

```
0A}FIFO_B:BATCH.DO
FIFO file not found, creating new file
Enter FIFO type (Ram/Disk): D
Suspend processing on full/empty (Y/N): Y
Enter max nbr of records (1-65535): 1000
FIFO file created
0A}FIFO_B:BATCH.DO
FIFO is Disk resident
FIFO does suspend process on full/empty
Maximum number of records: 1000
Current number of records: 0
0A}
```

**Error Messages**

```
No FIFO file name specified
File not FIFO
Unable to create FIFO file
Unable to read FIFO file header
Non-privileged user
```

### FIXDIR Command

The FIXDIR command lets you reorganize a disk directory whenever frequent additions and deletions of files have caused directory access to become less efficient. FIXDIR also lets you convert a disk directory from linear to hashed or vice-versa.

**Syntax**

```
FIXDIR d:
```

### Explanation

The FIXDIR command reorganizes the directory on the disk specified by the "d:" argument. It also lets you specify whether the newly- reorganized directory should be maintained in linear or hashed format.

For linear directories, FIXDIR eliminates all deleted entries and compresses all directory entries at the beginning of the directory area. For hashed directories, FIXDIR re- hashes each entry to ensure optimum access efficiency.

You cannot use FIXDIR on a drive that is in use by another user. Use of the FIXDIR command is restricted to privileged log-ons only.

WARNING: Execution of FIXDIR cannot be interrupted by an "attention" from the console. Any attempt to abort via hardware reset is likely to result in loss of one or more files. It is a good idea to make a backup copy of the disk before using FIXDIR.

WARNING: If conversion from linear to hashed format (or vice-versa) is requested, FIXDIR may take a long time (in extreme cases, hours). Do not attempt conversion unless adequate time is available to complete the operation. Also, it is wise to make a backup copy of the disk before using FIXDIR.

WARNING: Conversion from linear to hashed format may occasionally require more than one FIXDIR pass to ensure proper hashing of all directory entries. If you encounter trouble accessing certain files after conversion to hashed format, simply run FIXDIR again.

**Example**

```
0A}FIXDIR_B:
Hashed directory desired (Y/N)? Y
OK to reorganize directory on drive B? Y
Reorganizing directory-DO NOT INTERRUPT
Directory reorganized, hashed
0A}
```

**Error Messages**

```
Non-privileged user
No drive specified
Unable to reorganize directory
```

### FIXMAP Command

The FIXMAP command lets you regenerate the allocation map for a disk.

**Syntax**

```
FIXMAP d:
```

### Explanation

In order to keep track of which blocks of disk space are occupied and which are free, TurboDOS maintains on each disk an allocation map for that disk's space. Certain program malfunctions (failure to close a newly- created file, for example) can create discrepancies between the allocation map and the directory of a disk. The result is that disk blocks may occasionally become unavailable.

The FIXMAP command regenerates the allocation map on the disk specified by the "d:" argument, thereby reclaiming any disk blocks that may have become unavailable in this fashion.

You cannot use FIXMAP on a drive that is in use by another user. Use of the FIXMAP command is restricted to privileged log-ons only.

**Examples**

```
0A}FIXMAP_B:
OK to regenerate disk map on drive B? Y
Regenerating disk map
Disk map regenerated
0A}FIXMAP_C:
OK to regenerate disk map on drive C? Y
Regenerating disk map
Disk map regenerated, 3 blocks gained
0A}
```

**Error Messages**

```
Unable to regenerate disk map
Non-privileged user
No drive specified
```

### FORMAT Command

You must use the FORMAT command to pre-record format information on each new disk before it is used for the first time.

**Syntax**

```
FORMAT d: {;options}
```

### Explanation

The FORMAT command initializes and then verifies the disk identified by "d:", which must be attached to the processor in which the command is executed. In a Z80 banked-memory system, the command must be executed from bank 0. Use of the FORMAT command is restricted to privileged log-ons only.

WARNING: Once you use this command, all files on the disk are lost forever. Use caution.

If the hardware supports multiple disk formats, the FORMAT command may require certain hardware-dependent options to specify the particular format desired. If you don't include all of the necessary options in the command, then FORMAT will prompt you for them interactively. The examples below are typical for floppy disks.

**Options**

| Option | Explanation |
|---|---|
| ;R | FORMAT repeats continuously (allowing multiple disks to be formatted) until terminated by typing CTRL-C. |
| ;V | FORMAT performs only the verify pass (and omits the formatting pass). |

**Options**

| Option | Explanation |
|---|---|
| NOTE: | he following hardware-dependent ptions are typical for floppy isk versions of FORMAT. |
| ;1 | One-sided diskette |
| ;2 | Two-sided diskette |
| ;S | Single-density recording (FM) |
| ;D | Double-density recording (MFM) |
| ;T | TurboDOS format (big sectors) |
| ;C | CP/M format (small sectors) |
| ;3 | 35-track minifloppy (48 tpi) |
| ;4 | 40-track minifloppy (48 tpi) |
| ;8 | 80-track minifloppy (96 tpi) |

**Example**

```
0A}FORMAT_B:
One- or two-sided (1/2)? 2
Single- or double-density (S/D)? D
TurboDOS or CP/M format (T/C)? T
Insert disk to be formatted in drive B
Enter <CR> to begin formatting: [RETURN]
Starting format pass:
.......................................
Successful format
Starting verify pass:
.......................................
Successful verify
0A}
```

**Error Messages**

```
Non-privileged user
Unable to execute from bank 1
No format drive specified
Unable to lockout format drive
Format drive not ready
Verify drive not ready
Insufficient memory to format
Insufficient memory to verify
Format error, Drive: d, Track nn
Verify error, Drive: d, Track nn
```

### LABEL Command

The LABEL command lets put a volume label on a disk.

**Syntax**

```
LABEL filename
```

### Explanation

The LABEL command writes a new volume label on the disk identified in the "filename" argument (or the current drive if no drive letter is specified explicitly). The name and type fields of "filename" are used as the volume label. The volume label may be displayed using the DIR or DRIVE commands.

**Example**

```
0A}LABEL_B:PAYABLES.DAT
Disk label written
0A}DRIVE_B:
Disk format, drive B:PAYABLES.DAT
...(etc.)...
0A}
```

**Error Messages**

```
Unable to label disk
Invalid disk label
```

### LOGOFF Command

In a multi-user system, the LOGOFF command lets you terminate your session.

**Syntax**

```
LOGOFF
```

### Explanation

Executing the LOGOFF command has the following effects:

- current user number is set to 31
- current drive is set to system disk
- access to global files is inhibited

The library for user number 31 normally contains only the LOGON command file and the USERID.SYS validation file (see LOGON command). Consequently, no further activity can be performed until a successful LOGON has taken place.

If the file SYSLOG.SYS is also present in the user 31 library, then LOGOFF automatically records the log-off in that file.

**Examples**

```
5C}LOGOFF
31A}
```

**Error Messages**

```
Unable to log off
```

### LOGON Command

In a multi-user system, the LOGON command lets you start a new console session.

**Syntax**

```
LOGON
```

### Explanation

The LOGON command provides password-type security for the purpose of protecting private file libraries and preventing unauthorized access to the system.

The LOGON command prompts you interactively to enter your user-id, and validates whatever you enter against a validation file called USERID.SYS in the user 31 library. This file is an ordinary text file which may be created with any text editing program, and contains an entry of the following format for each valid user-id:

```
userid,{password},uu{P},{d:},{cmdline}
```

where "userid" and "password" are up to eight characters in length, "uu" is a user number (0-30), "d:" is a drive letter (A-P), and "cmdline" is any valid TurboDOS command line.

If your user-id has an associated password specified in USERID.SYS, then the LOGON command prompts you to enter a password, and validates it. If your user-id and password are both found to be valid, then the log-on succeeds. A successful log-on has the following effects:

- access to global files is enabled
- "nn" sets current user number
- "P" sets privileged user (if present)
- "d:" sets current drive (if present)
- "cmdline" is executed (if present)

If the system date and time have not been set since start-up, LOGON prompts for and sets the date and time.

If the file SYSLOG.SYS is present in the user 31 library, then the LOGON command automatically records your log-on in that file. In this case, LOGON prompts you for an activity description, and records it in the log entry.

It is common practice to make a copy of the LOGON command under the name WARMSTRT.AUT in the user 31 library, which causes LOGON to be executed automatically at start-up and immediately after each LOGOFF.

**Example**

```
31A}LOGON
System log on
Enter user id: Barbara
Enter password: Shazam
Enter date: 15_Apr_84
Enter time: 14:25:30
Enter activity: Payroll
5C}
```

**Error Messages**

```
Invalid user id
Incorrect password
Invalid date
Unable to log on
```

**Patch Points**

| Z80 | 8086 | Val | Description |
|---|---|---|---|
| 103H | CS+4 | "^L" | Clear-screen character |

### MASTER Command

The MASTER command lets you temporarily attach your console to the "master" processor in a network system.

**Syntax**

```
MASTER
```

### Explanation

In many TurboDOS systems, disks and other shared peripherals are attached to a "master" or "server" processor which is separate from the "slave" processors to which user consoles are attached. If you need to run a program in the master processor (the BACKUP, BOOT, FORMAT or VERIFY commands, for example), you can use the MASTER command to assign your console to the master temporarily. To detach from the master (and resume normal console operation), enter an Attention/Abort sequence (typically CTRL-S/CTRL-C).

While attached to the master, you can send attention requests to the master processor by using a special attention character (CTRL-A) instead of the regular one (CTRL-S).

Use of the MASTER command is restricted to privileged log-ons only. Do not attempt to run MASTER from more than one console at a time. If you do, console output from the master will be randomly distributed across two or more consoles, and be undecipherable. If this should occur by mistake, simply detach all but one of the consoles.

The MASTER command can be used only if the master processor operating system is configured with a special remote console driver module CONREM. See the _Implementor's Guide_ for details.

**Example**

```
5C}MASTER
Console attached to master processor
0A}FORMAT_B:
       :
       :
0A}[CTRL-S][CTRL-C]
Console detached from master processor
5C}
```

**Error Messages**

```
Console already attached to master
Non-privileged user
Remote console driver not present
```

**Patch Points**

| Z80 | 8086 | Val | Description |
|---|---|---|---|
| 103H | CS+4 | "^A" | Special attention char |
| 104H | CS+5 | "^S" | Normal attention char |

### MKDIR Command

The MKDIR command creates a directory.

> **Update (TurboDOS86):** This command was added by the TurboDOS86 project. It is not in release 1.43. It works on FAT drives and on the drives of the Linux file server tdfsd. See "Subdirectories" in Chapter 2.

**Syntax**

```
MKDIR {d:}path
```

### Explanation

The last name in "path" is the new directory. The directories before it must exist already. The current directory does not change. See the CD command for the rules for "path".

On a tdfsd drive, the new directory belongs to user 0, even if you give the command under another user number. You cannot create directories with the names 1 to 31 in the root of a tdfsd drive. They hold the files of these user numbers.

**Examples**

```
A}MKDIR_LETTERS
A}MKDIR_\LETTERS\OLD
A}MKDIR_E:/JRL
A}
```

**Error Messages**

```
Usage: MKDIR [d:]path
Path not found.
Unable to create directory (exists or access denied).
Directory operations not supported on this drive.
```

"Unable to create directory" also appears if a file has that name, or if the disk is full.

### MOUNT Command

The MOUNT command shows where your drives are, and changes them while the system is running.

> **Update (after TurboDOS 1.45):** This command was added in January 2027, for the Z80, the 8086 and TurboDOS-Zig. It goes back to the MOUNT command of the System Manager (Lodden Technology, 1986).

**Syntax**

```
MOUNT d: AS d: ON node {;M}
MOUNT d: OFFLINE {;M}
MOUNT DISPLAY
MOUNT RESTORE {;M}
```

### Explanation

The first form makes the drive with the first letter the same as a drive of another machine in the network. The second letter is the letter that the drive has on that machine. "node" is the network address of the machine, in one of two forms:

| Form | Meaning |
|---|---|
| 0101 | Four hexadecimal digits: two for the circuit, and two for the processor on that circuit |
| B1 | The circuit as a letter (A is 0, B is 1) and the processor as a decimal number. B1 is the same as 0101, and B35 the same as 0123. |

If that machine has the drive, MOUNT displays its file system and its free space. Otherwise it displays "but that drive is not ready". The letter has been changed then, too.

OFFLINE takes a drive away. Its letter is invalid until you give it to a drive again. DISPLAY lists all sixteen letters. RESTORE gives you the drives back that the machine has for everybody.

You change only the drives of your own session. Other users, and the other sessions of the same machine, keep theirs. When you log off, your drives are again those of the machine.

- Only a privileged user can change drives. MOUNT DISPLAY is for everybody.
- A local disk cannot become another drive. It can only go offline, and only in your session.
- A drive with a do-file that is running, or with a print job that is open, cannot be changed.
- Keep the drive that has the commands. If you take it away, MOUNT itself can't be loaded any more, and only a log-off or a restart gives you the drive back.
- Afterwards, use CD to see which directory is the current one on that drive.
- Do not change a drive while another program of your session has files open on it. That program would go on with the files of the same names on the new drive.

The system must contain the module DRVTBL.

**Options**

| Option | Explanation |
|---|---|
| ;M | Changes the drives of the machine, for all sessions that start later. Your own session keeps its drives until you enter MOUNT RESTORE. MOUNT RESTORE ;M gives the machine the drives that it had when it was started. |

**Examples**

```
0A}MOUNT_O:_AS_A:_ON_0102
O: remote 0102 A:, TDFSD, 2,345,600K free

0A}MOUNT_DISPLAY
A: remote 0101 A:
B: local
...
O: remote 0102 A:
P: offline

0A}MOUNT_O:_OFFLINE
O: offline

0A}MOUNT_RESTORE
Drives as the machine's

0A}
```

**Error Messages**

```
Only a privileged user can change drives
That is a local drive
That drive is in use
Invalid node
This system has no module DRVTBL
The drives can't be changed
```

MOUNT without an argument, or with a wrong one, displays how to use the command.

### PRINT Command

The PRINT command lets you control routing of your print output.

**Syntax**

```
PRINT {option}...
```

### Explanation

The PRINT command may include one or more of the options described below. A PRINT command with no option arguments causes your current print routing to be displayed on the console. In a multi-user system, each user controls his own print routing independently.

**Options**

| Option | Explanation |
|---|---|
| CONSOLE | Print output is routed to your |
| C | console (not to a printer) |
| DRIVE=d | Drive "d" is used for spooling, |
| D=d | where "d" is a drive letter in the range A through P. |
| FILE | Print output is spooled to disk, |
| F | but not automatically queued for printing. |
| OFF |  |
| O | Print output is discarded. |
| PRINTER=p |  |
| P=p | Print output is routed direct to printer "p" without spooling to disk, where "p" is a printer letter in the range A through P. |
| QUEUE=q | Print output is spooled to disk, |
| Q=q | and then automatically queued on queue "q" for printing, where<br>"q" is a queue letter in the range A through P. |

**Examples**

```
0A}PRINT_DRIVE=C_QUEUE=A
Printing is to SPOOLER on DRIVE C
            to QUEUE A
0A}PRINT_P=B
Printing is to PRINTER B
0A}PRINT_C
Printing is to CONSOLE
0A}PRINT_O
Printing is to OFFLINE
0A}
```

**Error Messages**

```
Invalid request
```

### PRINTER Command

The PRINTER command lets you control de- spooling on any selected printer.

**Syntax**

```
PRINTER p {option}...
```

### Explanation

The "p" argument is a printer letter in the range A through P, and identifies the printer to be controlled. The PRINTER command may include one or more of the options described below. A PRINT command with no option arguments causes the current status of printer "p" to be displayed on the console. In a multi-user system, any printer may be controlled from any console.

**Options**

| Option | Explanation |
|---|---|
| BEGIN |  |
| B | Stop de-spooling to printer, and reposition current print job to start at the beginning again when de-spooling is resumed. |
| GO | Resume de-spooling to printer |
| G | after STOP or BEGIN. |
| OFFLINE | Take printer offline at the end |
| O | of current print job. No further de-spooled printing will be done, but printer is available for direct printing. |
| QUEUE=q | De-spool to printer from print |
| Q=q | queue "q", where "q" is a queue letter in the range A through P.<br>If printer is currently printing from another queue, the new assignment takes effect at the end of the current print job. |

**Options**

| Option | Explanation |
|---|---|
| STOP | Stop de-spooling to printer, |
| S | pending subsequent GO or TERMI-<br>NATE. |
| TERMINATE |  |
| T | Terminate the current print job, and continue with the next job in the queue. The terminated print file is not deleted, and may be manually requeued with the QUEUE command. |

**Examples**

```
0A}PRINTER_B_QUEUE=A
Printer B Assigned to QUEUE A
0A}PRINTER_B_STOP
Printer B Assigned to QUEUE A (Stopped)
0A}
```

**Error Messages**

```
Invalid request
```

### QUEUE Command

The QUEUE command lets you manually queue print files (or any text file) for de-spooled printing.

**Syntax**

```
QUEUE filename {;options}
QUEUE {;options}
```

### Explanation

The QUEUE command queues the file specified by "filename" for de-spooled printing.

You may use wild-card characters (? and *) in the "filename" argument to indicate that multiple files are to be queued.

If you omit "filename" from the command (second form), then the QUEUE command operates in an interactive mode. You are prompted by an asterisk * to enter a series of directives from the console. The syntax of each directive is:

```
filename {;options}
```

Options specified within a directive take precedence over options specified in the QUEUE command itself. A null directive (RETURN only) terminates the QUEUE command.

**Options**

| Option | Explanation |
|---|---|
| ;D | Queued file(s) are to be deleted automatically after printing. |
| ;N | If "filename" contains wild cards, QUEUE does not ask you for confirmation before each file is queued. |
| ;Q=q | File(s) are queued on print queue "q", where "q" is a queue letter in the range A through P. (If this option is omitted, the queue specified in the last<br>PRINT command is used.) |
| ;S | Queued file(s) are to be saved after printing, not deleted. (If neither ;D nor ;S are specified, then ;S is assumed.) |
| ;Y | If "filename" contains wild cards, QUEUE asks you for confirmation before each file is queued. |

> **Correction (Second Edition):** If "filename" contains wild cards and you give neither ;N nor ;Y, QUEUE first asks "Ambiguous filename: confirm individual files (y/n)?". N does not cancel: all matching files are processed without asking again. Answer Y to be asked about each file.

**Example**

```
0A}QUEUE_-PRINT-.*_;NDQ=A
 0A:-PRINT- .008 queued
 0A:-PRINT- .014 queued
 0A:-PRINT- .020 queued
0A}
```

**Error Messages**

```
No queue letter available
Invalid queue letter requested
File not found
Invalid filename
Insufficient memory
```

### RECEIVE Command

The RECEIVE command reads one record from a FIFO and displays it on the console.

**Syntax**

```
RECEIVE filename
```

### Explanation

The "filename" argument specifies the FIFO to be read. The RECEIVE command is useful where FIFOs are used as message mailboxes in a multi-user system.

Note that RECEIVE displays only one record. To display or print the entire contents of a FIFO, use the TYPE command instead.

**Example**

```
0A}RECEIVE_MAILBOX.RWR
RONNIE: NEED TO MEET WITH YOU...TEDDY
0A}
```

**Error Messages**

```
No FIFO file name specified
FIFO file not found
File not FIFO
FIFO file empty
```

### RENAME Command

The RENAME command lets you rename individual disk files or groups of files.

**Syntax**

```
RENAME oldname newname {;options}
RENAME {;options}
```

### Explanation

The RENAME command changes the name of the file specified by "oldname" to the new name specified by "newname". The "oldname" argument may have a drive letter and/or user number prefix.

You may use wild-card characters (? and *) in the "oldname" argument to indicate that multiple files are to be renamed. Wild-card characters may also be used in the "newname" argument to indicate that the corresponding characters of the old filename are to be used in the new filename.

If you omit both "oldname" and "newname" from the command (second form), then the RENAME command operates in an interactive mode. You are prompted by an asterisk * to enter a series of directives from the console. The syntax of each directive is:

```
oldname newname {;options}
```

Options specified within a directive take precedence over options specified in the RENAME command itself. A null directive (RETURN only) terminates the RENAME command.

**Options**

| Option | Explanation |
|---|---|
| ;N | If "oldname" contains wild cards, RENAME does not ask you for confirmation before renaming each file. |
| ;Y | If "oldname" contains wild cards, RENAME asks you for confirmation before renaming each file. |

> **Correction (Second Edition):** If "oldname" contains wild cards and you give neither ;N nor ;Y, RENAME first asks "Ambiguous filename: confirm individual files (y/n)?". N does not cancel: all matching files are processed without asking again. Answer Y to be asked about each file.

> **Update (TurboDOS-Zig):** RENAME also renames directories, and moves a file to another directory of the same drive if "newname" has a path. A "newname" without a path is in the current directory. RENAME never replaces a file. See "Long File Names" in Chapter 2.

**Examples**

```
0A}RENAME_B:*.BAK_*.PRV_;N
 0B:REFERENC.BAK renamed 0B:REFERENC.PRV
 0B:USERGUID.BAK renamed 0B:USERGUID.PRV
0A}RENAME
* LETTER.TXT_*.BAK
 0A:LETTER  .TXT renamed 0A:LETTER.  BAK
* MAXIMUMS.COM_OPT*.*
 0A:MAXIMUMS.COM renamed 0A:OPTIMUMS.COM
* [RETURN]
0A}
```

**Error Messages**

```
Invalid drive letter usage
Invalid user number usage
Destination drive read only
<filename> rename to same filename
<filename> read only
File not found
Invalid filename 1
Invalid filename 2
Insufficient memory
Network error
```

### RMDIR Command

The RMDIR command removes an empty directory.

> **Update (TurboDOS86):** This command was added by the TurboDOS86 project. It is not in release 1.43. It works on FAT drives and on the drives of the Linux file server tdfsd. See "Subdirectories" in Chapter 2.

**Syntax**

```
RMDIR {d:}path
```

### Explanation

The directory specified by "path" is removed. It must not contain any files or directories. See the CD command for the rules for "path".

On a FAT drive, a directory that is the current directory of any processor, including your own, is in use, and RMDIR refuses to remove it. That processor must go to another directory first, for example with "CD \\". On a tdfsd drive RMDIR does not check this: a processor whose current directory was removed finds no files there until it goes to another directory.

**Examples**

```
A\LETTERS}RMDIR_OLD
A\LETTERS}CD_\
A}RMDIR_LETTERS
A}
```

**Error Messages**

```
Usage: RMDIR [d:]path
Directory not found.
Unable to remove directory (not empty, in use or access denied).
Directory operations not supported on this drive.
```

### SEND Command

The SEND command lets you write a message to a FIFO.

**Syntax**

```
SEND filename message
```

### Explanation

The "filename" argument specifies the FIFO to be read, and "message" is any text you wish. The SEND command is useful where FIFOs are used as batch queues or message mailboxes in a multi-user system.

**Any  occurrence of the vertical bar**

```
in  the
```

"message" argument is replaced by the character backslant \, which is helpful if you are sending a command string to a batch queue.

**Examples**

```
0A}SEND_BATCH.DO_DELETE_*.BAK_;N
Message sent to FIFO
0A}SEND_MAILBOX.EMK_TED:_NO_DICE...RON
Message sent to FIFO
0A}
```

**Error Messages**

```
No FIFO file name specified
FIFO file not found
File not FIFO
FIFO file full
```

**Patch Points**

| Z80 | 8086 | Val | Description |
|---|---|---|---|
| 103H | CS+4 | "\|" | Special delimiter |
| 104H | CS+5 | "\" | Normal delimiter |

### SET Command

The SET command lets you set and clear file attributes.

**Syntax**

```
SET filename ;options
SET {;options}
```

### Explanation

The SET command changes the attributes of the file specified by the "filename" argument as requested in "options".

You may use wild-card characters (? and *) in the "filename" argument to indicate that attributes of multiple files are to changed.

SET may also be used to set a drive read-only or read/write by specifying a "filename" consisting of a drive letter "d:" only.

If you omit "filename" from the command (second form), then the SET command operates in an interactive mode. You are prompted by an asterisk * to enter a series of directives from the console. The syntax of each directive is:

```
filename {;options}
```

Options specified within a directive take precedence over options specified in the SET command itself. A null directive (RETURN only) terminates the SET command.

**Options**

| Option | Explanation |
|---|---|
| ;+A | Set "archived" attribute |
| ;+F | Set "FIFO" attribute |
| ;+G | Set "global" attribute |
| ;+R | Set "read-only" attribute |
| ;-A | Clear "archived" attribute |
| ;-F | Clear "FIFO" attribute |
| ;-G | Clear "global" attribute |
| ;-R | Clear "read-only" attribute |
| ;N | If "filename" contains wild cards, SET does not ask you for confirmation before changing attributes of each file. |
| ;Y | If "filename" contains wild cards, SET asks you for confirmation before changing attributes of each file. |

> **Correction (Second Edition):** If "filename" contains wild cards and you give neither ;N nor ;Y, SET first asks "Ambiguous filename: confirm individual files (y/n)?". N does not cancel: all matching files are processed without asking again. Answer Y to be asked about each file.

**Examples**

```
0A}SET_*.COM_;N_+RG_-A
 0A:COPY    .COM set to   RG
 0A:DELETE  .COM set to   RG
 0A:RENAME  .COM set to   RG
0A}SET_B:_;+R
Drive B set to read-only
0A}SET_B:_;-R
Drive B set to read/write
0A}
```

**Error Messages**

```
Destination drive read only
File not found
Invalid filename
Insufficient memory
Network error
```

> **Update (TurboDOS 1.43 release bulletin):** SET now accepts a "D" option to set or clear the "Directory" (F2) attribute, which TurboDOS/PC uses to identify MS-DOS directories (presumably ;+D to set and ;-D to clear, following the other attribute options).

### SHOW Command

The SHOW command lets you display the settings of file attributes.

**Syntax**

```
SHOW filename ;options
SHOW {;options}
```

### Explanation

The SHOW command displays the attributes of the file specified by the "filename" argument.

You may use wild-card characters (? and *) in the "filename" argument to indicate that attributes of multiple files are to be displayed.

SHOW may also be used to display the status of a drive (read-only or read/write) by specifying a "filename" consisting of a drive letter "d:" only.

If you omit "filename" from the command (second form), then the SHOW command operates in an interactive mode. You are prompted by an asterisk * to enter a series of directives from the console. The syntax of each directive is:

```
filename {;options}
```

Options specified within a directive take precedence over options specified in the SHOW command itself. A null directive (RETURN only) terminates the SHOW command.

**Options**

| Option | Explanation |
|---|---|
| ;L | SHOW prints the file attributes (rather than displaying them on the console). |
| ;N | If "filename" contains wild cards, SHOW does not ask you for confirmation before displaying attributes of each file. |
| ;Y | If "filename" contains wild cards, SHOW asks you for confirmation before displaying the attributes of each file. |

> **Correction (Second Edition):** If "filename" contains wild cards and you give neither ;N nor ;Y, SHOW first asks "Ambiguous filename: confirm individual files (y/n)?". N displays all matching files without stopping. With Y, or with option ;Y, SHOW does not ask before each file: it displays the file's attributes and then waits at "Enter \<CR\> to continue".

> **Update (TurboDOS 1.43 release bulletin):** SHOW now displays the "Directory" (F2) attribute, which TurboDOS/PC uses to identify MS-DOS directories.

**Examples**

```
0A}SHOW_*.COM_;N
 0A:COPY    .COM has attributes: AGR
 0A:DELETE  .COM has attributes: AG
 0A:RENAME  .COM has attributes: A
0A}SHOW_B:
Drive B is read-only
0A}SHOW_A:
Drive A is read/write
0A}
```

**Error Messages**

```
File not found
Invalid filename
Insufficient memory
```

### TCPIP Command

The TCPIP command connects the computer to a TCP/IP network. Other machines can then test the connection with "ping", log on with Telnet and transfer files with FTP.

> **Update (TurboDOS86):** This command was added by the TurboDOS86 project. It is not in release 1.43. It is the program TCPIP.386, which runs on a PC with several processors (TurboDOS86 "pcsmp") started from a FAT disk, with a virtio-net network card, such as a virtual machine under QEMU or Proxmox.

**Syntax**

```
TCPIP {filename}
```

### Explanation

The TCPIP command reads its settings from the text file specified by "filename". If "filename" is omitted, the file is A:TCPIP.CFG. The command then occupies its processor until you end it, so run it on a processor that nobody needs. These keys work on its console:

| Key | Explanation |
|---|---|
| S | Shows counts of packets, connections and log-ons, and who uses which processor. |
| Q | Ends the command. All connections are closed. |

**Settings**

Each line of the file has one setting. The rest of a line after a semicolon is a comment.

| Setting | Explanation |
|---|---|
| ADDRESS a.b.c.d | The network address of this computer. No other machine may have it. TCPIP does not check that. |
| MASK a.b.c.d | The network mask, such as 255.255.255.0. |
| GATEWAY a.b.c.d | The router to other networks. Without this line, the computer answers only its own network. |
| TELNET n ... | Turns on Telnet (port 23) for the processors with these numbers. |
| FTP {port {a.b.c.d}} | Turns on FTP (port 21). File data uses the two ports from "port" on, 50021 and 50022 if it is omitted. The address is needed only behind port forwarding. |
| USERS d:filename | The file of authorized users. It is A:USERID.SYS if this line is omitted. |
| ATTENTION ^x {^y} | The attention key of the processors, such as ^S for CTRL-S, and the key that resumes a program after it. Typing the attention key and then D disconnects. If the line is omitted, they are CTRL-S and CTRL-Q. ATTENTION OFF means that no key disconnects. The keys must be those of the processors (ATNCHR and RESCHR in their .PAR file). |
| TIMEZONE n {US} | The difference between the clock of this computer and UTC, in hours, such as -5 or +5:30. US or EU adds an hour in summer. FTP and SFTP programs need it to show the right times of files. If the line is omitted, the clock is taken to be in UTC. |
| AGENT COMn | Turns on the guest agent for Proxmox on this serial port, COM1 to COM4. It is ignored on a computer that is not a virtual machine. |

Telnet and FTP are off unless their lines are present. Both need the file of users, which has the format described under the LOGON command. For Telnet and FTP, only the user-id, the password and the "P" for a privileged user have a meaning. The user number, drive and command line are not used: every session is user 0.

**CAUTION:** Telnet and FTP do not encrypt anything. Whoever can listen on the network can see user-ids, passwords and files. Everyone who logs on has full privileges and can reach the files on all drives, including USERID.SYS. Use them only on a network that you trust.

**Telnet**

After the log-on, a menu shows the processors, which it calls AP 2, AP 3 and so on. Type the number of one to connect to its console, and press RETURN for the prompt.

To disconnect, type CTRL-S and then D, or the key of the ATTENTION setting and then D. You can do this at any time, also while a program runs. Closing the window of your Telnet program has the same effect.

Disconnecting does not end the session. Its program goes on, but what it displays meanwhile is lost. To return to it, log on again and choose the same processor. Only the user who started a session, or a privileged one, can do that. Type R and the number to give the processor back to the computer's own console.

**FTP**

The drives appear as the directories /A, /B and so on. File names must have the usual form of up to 8 characters and a type of up to 3. Two users can be logged on at a time, so set your FTP program to use no more than two connections. It must use passive mode. A new file takes the place of the old one only when it has arrived completely.

**Guest Agent**

Proxmox can show the network address of a virtual machine and shut it down cleanly if the machine answers its questions. In Proxmox, set the option agent to "enabled=1,type=isa,freeze-fs=0", then stop the virtual machine and start it again. Use the setting AGENT COM1, or AGENT COM2 if the computer has its consoles on serial ports.

When Proxmox shuts the computer down, TCPIP closes all connections, and everything that programs have written to the disks is saved. Programs that are still running are not asked to end, so finish important work first.

**Example**

The file A:TCPIP.CFG:

```
ADDRESS 192.168.0.36
MASK    255.255.255.0
TELNET  2 3
FTP
```

Starting the command, on processor 1:

```
0A}TCPIP
TCPIP: address 192.168.0.36 mask 255.255.255.0 gateway none
TCPIP: Telnet on port 23 for the users in A:USERID.SYS, AP 2 3
...
TCPIP: ready, Q ends it, S shows counts
```

Logging on from another machine:

```
System log on
Enter user id: barbara
Enter password:

  AP 2   free
  AP 3   detached, BARBARA

Number = connect to that AP, R number = give a detached AP back to the
machine's own console, Q = quit: 2

Connected to AP 2. Ctrl-S D or closing the connection detaches it.
```

To start the command each time the computer starts, use the AUTOLOAD command and give the file the name that belongs to the processor, WARMST01.AUT for processor 1:

```
0A}AUTOLOAD_TCPIP
0A}RENAME_AUTOLOAD.AUT_WARMST01.AUT
```

**Error Messages**

On the console of TCPIP:

```
no virtio-net card (or a PXE boot)
AP n already uses the card
cannot open
expected ADDRESS, MASK, GATEWAY, TELNET, FTP, USERS, ATTENTION, TIMEZONE or AGENT
expected one address like 192.168.0.36
expected hours from UTC like TIMEZONE -5, and US or EU for summer time
expected ATNCHR of the APs like ATTENTION ^S, or with RESCHR like ATTENTION ^S ^Q, or OFF
expected one port like AGENT COM1
AGENT is only for virtual machines of QEMU, left off
the agent is OFF: there is no COMn, or it is the console
```

For the user who logs on:

```
Invalid user id
Incorrect password
Unable to log on
All connections are in use. Try again later.
That AP is in use.
That session belongs to another user.
```

### TCPIPS Command

The TCPIPS command does the same as the TCPIP command, and adds SSH and SFTP: a log-on and file transfer over the network with encryption.

> **Update (TurboDOS86):** This command was added by the TurboDOS86 project. It is not in release 1.43. It is the program TCPIPS.386. It needs the same computer as the TCPIP command, and a Pentium or later processor.

**Syntax**

```
TCPIPS {filename}
```

### Explanation

Use either TCPIP or TCPIPS, not both at a time. If "filename" is omitted, TCPIPS reads A:TCPIPS.CFG. All settings of the TCPIP command are valid, and these are added:

| Setting | Explanation |
|---|---|
| SSH {port} n ... | Turns on SSH for the processors with these numbers. The port is 22 if it is omitted, or else a number from 1024 to 65534. |
| SFTP {port} | Turns on SFTP, the transfer of files, on the port of SSH. If there are SSH and SFTP lines, the port may be in either of them. |
| HOSTKEY d:filename | The file with the host key. SSH and SFTP need this line. |
| AUTHKEYS d:filename | A file with the keys of users who can log on without a password. If this line is omitted, everyone needs a password. |
| EXEC n ... | Turns on single commands over SSH and gives them the processors with these numbers. If this line is omitted, single commands are refused. |
| SEED d:filename | A file that helps to make good random numbers soon after each start. |

SSH uses the same file of users, the same menu and the same sessions as Telnet. You can leave a session with one and return to it with the other. CTRL-S and then D disconnects, as with Telnet. If you want only encrypted log-ons, leave out the TELNET and FTP lines, because these are not encrypted with TCPIPS either.

SSH gives you a terminal, and single commands if there is an EXEC line. It does not forward ports.

**SFTP**

SFTP gives you the files of all drives, as the FTP setting of the TCPIP command does, but with encryption. Use it with programs such as WinSCP, sftp or scp. It needs no SSH line and uses no processor of its own. Four users can be connected at the same time.

- The drives are the directories /A, /B and so on. File names have 8 and 3 characters.
- A new file takes the place of the old one only when all of it has arrived. If the connection is lost, the old file remains.
- The date of a file is that of the transfer. If a program sets another date, or permissions, TCPIPS accepts this but does nothing.
- WinSCP shows a large file under the name NAME.EXT.filepart while it is sent. This is normal. After a lost connection it sends the file again from the start.

**CAUTION:** Every user can read, replace and delete the files on all drives.

**Single Commands**

With an EXEC line, SSH programs can run one TurboDOS command and show its output. This is useful for programs that work while nobody is there to type:

```
ssh barbara@192.168.0.36 "DIR A:"
```

- A command starts on drive A: and can have 120 characters. The character \ separates several commands.
- The command gets no input. Do not use commands that ask questions.
- Each processor of the EXEC line runs one command at a time.
- If the SSH program ends before the command, the command is stopped.
- The SSH program gets the status 0 if the command has ended, 1 if it was stopped, 126 if no processor was free and 127 if TurboDOS did not know the command. The status 0 does not mean that the command was successful. Look at its output.

**CAUTION:** Every user can run every command, with full privileges.

**Logging On With a Key**

An SSH program can prove who you are with a key instead of a password. This is useful for programs that work while nobody is there to type. Make a key of the type Ed25519 on your own computer:

```
ssh-keygen -t ed25519
```

Then write a line into the file of the AUTHKEYS setting: the user-id, a space, and the line from the file with the name ending in ".pub".

```
barbara ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIMfV0bL1pyUrVXyxFLx+gLhnDyEYVdqMBYBtKSlMXlUX barbara@work
```

- The user must also be in the file of users. The password still works.
- One user can have several lines. Lines that start with # or ; are comments.
- A change of the file is valid from the next log-on.

**CAUTION:** The other file that ssh-keygen makes, without ".pub", is the private key. Whoever has it can log on. Never copy it to the TurboDOS computer.

**The Host Key**

The host key proves to an SSH program that it talks to the right computer. TCPIPS makes the key at the first start and displays its fingerprint. When you connect for the first time, compare that with the fingerprint that your SSH program shows. If the program warns you later that the key has changed, find out why before you type a password.

- The files for HOSTKEY and SEED must be in the root directory of a FAT drive that keeps what is written to it. If a virtual machine forgets the changes to drive A when it stops, use another drive.
- TCPIPS never replaces a host key. If the file is damaged, it says so and SSH does not work until you repair or delete the file.
- Do not copy the two files to another computer.

**CAUTION:** Everyone who can log on can read the host key with the TYPE command.

**Example**

The file A:TCPIPS.CFG:

```
ADDRESS 192.168.0.36
MASK    255.255.255.0
HOSTKEY A:TCPIPS.KEY
SEED    A:TCPIPS.SED
SSH     2 3
SFTP
```

Starting the command for the first time:

```
0A}TCPIPS
TCPIP: address 192.168.0.36 mask 255.255.255.0 gateway none
TCPIP: SSH on port 22 for the users in A:USERID.SYS, AP 2 3
TCPIP: SFTP on port 22 for the users in A:USERID.SYS, 4 at once
...
TCPIP: ready, Q ends it, S shows counts
TCPIPS: random numbers ready after 2180 ms: events 256 bits, seed file 0, CPU 0
TCPIPS: made a new host key
TCPIPS: host key 256 SHA256:S8oXhCakhKKsC+kvBgcXvkjSYkd3ZXIrNksT6SowBt4 (ED25519) in A:TCPIPS.KEY
```

Connecting from another machine:

```
ssh barbara@192.168.0.36
sftp barbara@192.168.0.36
```

**Error Messages**

In addition to those of the TCPIP command:

```
TCPIPS needs a Pentium or later
SSH is OFF: it needs a HOSTKEY line
SSH and SFTP have the same port
expected one file like A:AUTHKEYS.TXT
expected AP numbers like EXEC 3
SSH keys: A:AUTHKEYS.TXT cannot be read, so there are none
cannot use the host key
cannot write the host key
cannot write the seed file
SSH is not ready yet. Try again later.
No processor is free for commands now. Try again later.
```

### TYPE Command

The TYPE command displays the contents of a text file on the console or printer.

**Syntax**

```
TYPE filename {;options}
```

### Explanation

The TYPE command displays the contents of the text file specified by "filename". The result may be directed to either the console or printer.

**Options**

| Option | Explanation |
|---|---|
| ;L | The file is printed, rather than displayed on the console. |

**Example**

```
0A}TYPE_B:UPDATE.DOC
...(display of B:UPDATE.DOC)...
0A}
```

**Error Messages**

```
File not found
```

### VER Command

The VER command shows which system you are using: the version of TurboDOS, the processor and its place in the network.

> **Update (TurboDOS86, TurboDOS_Z80):** This command was added in December 2026, after release 1.45. TurboDOS-Zig has a VER command that displays the same kind of line.

**Syntax**

```
VER
```

### Explanation

VER displays one line and ends. It has no options.

| Item | Meaning |
|---|---|
| TurboDOS 1.45 | The release. A system made with the modules of release 1.45 itself, or with older ones, shows 1.4: it does not report its release to programs. The sign-on message shows it. |
| Processor | 8086, 80186, 80286 or 80386; Z80, Z180 or eZ80. The name 8086 also stands for the 8088, and 80386 for all later processors. |
| BDOS | The version of CP/M that TurboDOS reports to programs. 0x0031 is version 3.1. |
| node | The network address of the processor, on its first circuit. It is 0x0000 if the system has no network. |

The numbers after 0x are hexadecimal. The first two digits of the node are the number of the circuit, and the last two are the processor on that circuit.

**Examples**

On a PC, and on a Z80 computer:

```
0A}VER
TurboDOS 1.45 (80386, BDOS=0x0031, node=0x0201)
0A}
```

```
0A}VER
TurboDOS 1.45 (Z80, BDOS=0x0031, node=0x0102)
0A}
```

### VERIFY Command

The VERIFY command scans a disk for bad blocks, and (optionally) marks them so that TurboDOS will avoid using them.

**Syntax**

```
VERIFY d: {;options}
```

### Explanation

The VERIFY command reads every block on the disk identified by "d:", which must be attached to the processor in which the command is executed. If bad blocks are detected, VERIFY will tell you how many of them were encountered, and will ask you whether you want them marked. If you answer "yes", then VERIFY will create a read-only directory entry under the name BLOCKS.BAD to reserve the defective blocks and prevent their subsequent use by TurboDOS. Use of the VERIFY command is restricted to privileged log-ons only.

**Options**

| Option | Explanation |
|---|---|
| ;R | VERIFY repeats continuously (allowing multiple disks to be verified) until terminated by typing CTRL-C. |

**Example**

```
0A}VERIFY_B:
Insert disk to be verified in drive B
Enter <CR> to begin verifying: [RETURN]
Verifying blocks on drive: B
.......................................
Verify completed - 3 bad blocks found
Mark bad blocks in directory (y/n)? Y
Marking bad blocks in directory
0A}
```

**Error Messages**

```
Non-privileged user
Unable to execute from bank 1
No verify drive specified
Unable to lockout verify drive
Verify drive not ready
Insufficient memory to verify
Excessive bad blocks
Error marking bad blocks
Bad directory block
```

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
