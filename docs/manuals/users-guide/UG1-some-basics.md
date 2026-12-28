[TurboDOS 1.4 User's Guide](README.md)

# Chapter 1: Some Basics

In this section you will learn what TurboDOS does, what kind of hardware it runs on, how to start it up, and how to enter commands and correct errors.

Let's start with the obvious question...

### What is TurboDOS?

TurboDOS is a collection of programs designed to make your computer run more efficiently, and to make it easier for you to run other programs, create and manage files, and use the peripheral devices (such as the console, printer, and disk drives) attached to your computer.

TurboDOS is an "operating system", the technical term for a program which supervises the operation of other programs. TurboDOS itself is not specialized for any particular application (such as word processing, accounting, or statistics). Instead, TurboDOS works together with whatever specialized application program you care to run, and takes care of whatever file and device management functions your particular application program requests.

Now let's examine what makes TurboDOS different from other operating systems.

### Why Use TurboDOS?

Compared to other microcomputer operating systems, TurboDOS is distinguished by:

- Networking Capability
- CP/M and PC-DOS Compatibility
- Superior Performance
- Increased Disk Capacity
- Enhanced Reliability
- Print Spooling

We'll begin with networking.

### Networking

Compared with other operating systems, TurboDOS perhaps is most distinguished by its ability to coordinate a "network" of interconnected microcomputers. Generally, a separate microcomputer supports each user's video console. One or more additional microcomputers manage the disks, printers, and other shared devices of the system.

Since this approach provides a microcomputer dedicated to each user, TurboDOS is able to support a large number of simultaneous users with excellent performance and minimal interaction. You will discover this networking approach offers far better performance and reliability than does any system that relies on "time-sharing" one processor among many users.

### CP/M and PC-DOS Compatibility

TurboDOS lets you run any program designed to operate with the popular CP/M and MP/M operating systems from Digital Research. This means that you can choose from a vast library of available software packages: financial applications, word processors, spelling checkers, spreadsheets, language processors, and programming tools.

TurboDOS runs virtually any CP/M program without modification, and accepts standard CP/M-format disks. TurboDOS is fully compatible with CP/M-80 2.2 and CP/M-86 1.1. In addition, TurboDOS provides compatibility with CP/M Plus, MP/M II, Concurrent CP/M-86, and MP/M-86 in file and record locks, queues, system date and time, and many other functions.

8086 TurboDOS also includes an emulator for IBM Personal Computer DOS that allows many programs written for PC-DOS to be run under TurboDOS.

### Performance

Independent benchmark comparisons have shown that file-intensive applications perform much better with TurboDOS than with CP/M or MP/M. You'll benefit from this performance improvement with virtually any business application. File processing averages at least three times as fast, sometimes much more. The more users on your system, the greater the performance advantage becomes.

### Disk Capacity

Business applications are often limited by the available disk capacity of your computer. TurboDOS lets you store 25% to 35% more data on each floppy disk, compared to most CP/M systems. This is achieved by using a more efficient format for storing data on disk. Standard-format CP/M disks are also accomodated by TurboDOS, of course, but they hold less data and run quite a bit slower.

For bigger requirements, TurboDOS is designed to handle big hard disks and big files. CP/M has internal limitations which prevent it from supporting disks or files larger than 8 megabytes. Disk drives larger than 8 megabytes have to be partitioned into segments, making them awkward to use. In contrast, TurboDOS supports disk drives to 1,000+ megabytes without partitioning, and supports files up to 134 megabytes.

### Reliability

Integrity of data and graceful recovery from errors are critical to any serious data processing activity. TurboDOS offers vital improvements in these important areas.

TurboDOS does read-after-write of all disk updates. In other words, whenever it writes information out to disk, it immediately reads it back to make sure it got recorded okay. (Most microcomputers don't do this!)

Whenever errors are detected, TurboDOS gives you meaningful diagnostic messages, and lets you chose from a variety of recovery options. In the event of a disk error, for example, you can choose one of these alternatives:

- Retry the disk operation again
- Ignore the error and continue processing
- Abort the program

In multi-user networking systems, TurboDOS incorporates an advanced failure detection and recovery facility that makes your system virtually crashproof. Even a malicious user cannot compromise the processing or files belonging to another user.

### Print Spooling

The slowest component of your computer system is undoubtedly the printer. If your applications involve much printing, you may find that the printer is the bottleneck that limits how much work you can get done on your system. To help solve this problem, TurboDOS includes an automatic "print spooling" facility that lets you get on with the next processing task without having to wait for printing from the previous task to finish.

Here's how it works. When your application program tries to send characters to the printer, TurboDOS intercepts them and saves them in a disk file instead. (This is called "spooling".) When the program is done, TurboDOS automatically starts printing the contents of the file. (This is called "de- spooling".) At the same time, it lets you go ahead and run your next program.

In a multi-user system, several users may try to print at the same time. In this case, TurboDOS automatically queues the print files on a first-come first-served basis.

### Hardware Needed

At this point, let's take a look at what kind of hardware TurboDOS can support, both multi- processor and single-processor.

### Multi-Processor

You can mix any combination of Z80 (8-bit) and 8086-family (16-bit) microcomputers into a TurboDOS network. (The 8086-family includes the 8086, 8088, 80186 and 80286 microprocessors.)

Since today's microcomputers fit on a single small circuit board, an elaborate networking system with five or ten processors can be housed in a small desk-top enclosure. Alternatively, the processors can be built into the user consoles and connected together with some sort of electrical cable. We call these "tightly-coupled" and "loosely-coupled" networks, respectively. TurboDOS supports both.

### Single-Processor

Single-user versions of TurboDOS are also available, both with and without print spooling capability. You'll find TurboDOS to be faster and more capable than other single- user operating systems.

TurboDOS is not available in a "time-sharing" version (multiple users sharing a single processor).

### Memory Size

The 8-bit processors should have 64K (kilobytes) of random access memory (RAM). Two banks of 64K (a total of 128K) is very desirable for applications which require a lot of memory.

The 16-bit processors should have at least 128K of RAM, preferably more (up to the maximum of one megabyte). The memory need not be contiguously addressed.

### Getting Started

To get TurboDOS started, it is necessary to read a copy of the operating system from your TurboDOS system disk into your computer's memory. This process is variously known as "cold start".

### Cold Start

The exact cold-start procedure depends on the kind of hardware you are using.

Usually, all you need to do is turn on the computer's power switch, or press the computer's "reset" button (if the power is already on). If your TurboDOS system disk is a floppy disk or other type of removable media, you need to load it into the disk drive. At this point, TurboDOS will load into memory automatically, and sign on.

### Sign On

On a single-user system (or a multi-user system with no log-on required), you will see the following display on your console as soon as TurboDOS is loaded:

```
TurboDOS 1.4x, Copyright 1984 etc.
0A}
```

The "sign-on" message tells you which version of TurboDOS you are using. The "0A}" is the "command prompt" that tells you TurboDOS is ready to accept a command from your keyboard. It also tells you that user number zero and drive A are currently selected (more about this later).

> **Update (TurboDOS 1.44):** Release 1.44 and later sign on without a serial number: "TurboDOS 1.45, (c) 1986 Software 2000, Inc., 2026 Lodden Services, LLC".

> **Update (TurboDOS86):** The systems for PCs of TurboDOS86 leave out the user number on FAT drives, and show the current directory after the drive letter if it is not the root, as in "A\LETTERS}". See "Subdirectories" in the next chapter.

Multi-user systems usually require you to identify yourself before you may proceed. Let's see how this is done.

### Log On

On most multi-user systems, you must "log on" by entering a valid user identification, password, and possibly other information:

```
TurboDOS 1.4x, Copyright 1984 etc.
System log on
Enter user id: BARBARA
Enter password: SHAZAM
Enter date: 15_APR_84
Enter time: 14:25:30
Enter activity: PAYROLL
5A}
```

In the example above (and throughout the remainder of this document), underlines are used to indicate the items you need to key in. The rest is displayed by TurboDOS. After you have typed each response, you have to press the RETURN (or ENTER) key on your keyboard before TurboDOS will process the item.

The way TurboDOS validates user id's and passwords is described later on (see the details of the LOGON command). The date and time are not requested if the system clock was previously set. The activity description is requested only if a system log file has been set up.

As soon as you get through the log-on procedure successfully, TurboDOS displays its "command prompt" to let you know it's ready to accept your first command. Remember that the "5A}" prompt tells you that user number 5 and drive A are currently selected.

Next, we'll learn how to enter commands.

### Entering Commands

TurboDOS does only what you tell it to do. The way you tell it what to do is by entering commands on your console keyboard.

Whenever you enter a command, you are actually asking TurboDOS to load a particular program from disk into your computer's memory and run it. TurboDOS comes with more than 30 standard commands (programs) that are described in detail in a later section of this guide. You can also enter commands to run application programs, or programs you have written yourself.

### Command Format

A TurboDOS command always contains a command name which specifies the program to be run. The simplest commands consist only of the command name, followed by the RETURN (or ENTER) key. For example:

```
0A}DIR
```

is a commonly-used command which displays a directory of the files on the currently- selected user number (zero) and disk drive (drive A). Remember that the command name "DIR" is actually the name of a program on disk. Don't forget the RETURN key at the end of each command.

Frequently, the command name is followed by additional command information (drive letter, file name, option, etc.) to be passed to the command program. For example:

```
0A}DIR_B:
```

displays the directory for drive B.

Another example:

```
0A}COPY_A:ANYFILE_B:
```

is a command to copy a file named "ANYFILE" from drive A to drive B. "COPY" is the name of another command program.

### Multiple Commands

You may enter several TurboDOS commands at one time. To do this, separate the commands with the character \ (backslant), and press RETURN after the last command. For example:

```
0A}DIR_B:\DIR_C:\DIR_D:
```

is a string of three commands to display the directories of drives B, C and D in sequence.

You can string as many commands together as you like, limited only by the size of the TurboDOS command buffer. Normally, the command buffer is big enough for you to type a command string two lines long.

When you enter a string of commands, TurboDOS executes each command in sequence, one after another. Each command but the first is displayed on your console as it is executed.

### Correcting Errors

As you type characters on the keyboard, they appear on the screen of your console. An indicator called the "cursor" (usually a box or underline) shows you where the next character will appear.

If you make a typing mistake and you notice it before you press RETURN, you can correct it easily. Use the BACKSPACE or DEL key to delete the incorrect character(s) and move the cursor left. Then continue typing.

If your keyboard doesn't have a BACKSPACE or DEL key, you can accomplish the same thing by typing CTRL-H. To type CTRL-H, you hold down the CTRL key while typing the letter H.

If you want to delete the entire line you've typed, you could keep typing BACKSPACE until it's all gone. An easier way is to type CTRL-X or CTRL-U (hold down CTRL while typing X or U), which accomplishes the same thing.

> **Update (TurboDOS86):** TurboDOS86 systems for PCs, and since release 1.45 also Z80 systems, have a better line editor. You can call back your last command, move the cursor within the line and change any part of it. The cursor keys work on the PC's own screen and on ANSI terminals, also over Telnet.
>
> | Key | What it does |
> |---|---|
> | CTRL-R or up | Calls back your last command line. The line must still be empty. |
> | CTRL-B or left | Moves the cursor back one character. |
> | CTRL-F or right | Moves the cursor forward one character. |
> | CTRL-A or HOME | Moves the cursor to the beginning of the line. |
> | CTRL-E or END | Moves the cursor to the end of the line. |
> | CTRL-H, BACKSPACE | Deletes the character before the cursor. |
> | CTRL-D or DEL | Deletes the character at the cursor. (A terminal whose DEL key sends the DEL character deletes the one before it.) |
> | CTRL-K | Deletes from the cursor to the end of the line. |
> | CTRL-X | Deletes from the beginning of the line to the cursor. |
> | CTRL-U | Deletes the entire line. |
> | CTRL-Y | Inserts what CTRL-K, CTRL-X or CTRL-U deleted last. |
> | CTRL-Q | Inserts the next key you type as it is, even one of these. |
>
> What you type is inserted at the cursor. You can press RETURN wherever the cursor is, and the whole line is used. For example, to correct the last command, press the up key, change it and press RETURN.
>
> The same keys work in every program that asks for a line of input in the usual way (C-function 10). Your answers to programs do not replace the last command line.

If you accidentally misspell the name of a command, and hit RETURN before realizing your mistake, TurboDOS will tell you that it can't find a command with that name:

```
0A}DIT_B:
DIT B: <-- Command not found
0A}
```

and you can then retype the intended command. Likewise, if you enter a command TurboDOS can't figure out, it will let you know:

```
0A}DIRB:
DIRB: <-- Invalid command
0A}
```

### Attention Requests

You can suspend the execution of a program or command at any time by typing the "attention" character on your console keyboard. In most installations, this is either CTRL-S or BREAK. TurboDOS will "beep" to acknowledge that it has received your attention request and suspended execution of your program.

After an attention request, your program will remain suspended until you type one of the following attention responses:

CTRL-Q (resume) simply restarts execution of your program at the point it was interrupted. You will find this attention/resume sequence useful to prevent displayed information from scrolling off the top of your console screen before you have time to read it.

CTRL-C (abort) cancels program execution, and returns you to the TurboDOS command prompt.

CTRL-P (echo-print) restarts program execution and causes all subsequent console output also to be echoed on the printer. A second attention/echo sequence turns off echoing of console output to the printer. This feature is useful for getting hardcopy of your console interactions with the system.

CTRL-L (end-print) restarts program execution after signalling the end of the current print job. This is useful primarily when spooling, because it causes all accumulated print output to be immediately queued for printing.

### Summary

This section has covered some of the basics you need to know about TurboDOS. You've learned what an operating system is, how TurboDOS compares with other microcomputer operating systems, and what kind of hardware it runs on. You've also learned how to load TurboDOS from a cold start, log on, enter commands and command strings, correct typing errors, and make attention requests.

Our next topic is one of the most important in this guide: files and disks.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
