[TurboDOS/PC 1.0 Guide](README.md)

# Chapter 6: FreeDOS on a TurboDOS86 PC

> **Update (TurboDOS86):** This chapter is new. It describes a part of TurboDOS86 "pcsmp", which is not part of TurboDOS release 1.43 or TurboDOS/PC 1.08.

A PC that runs TurboDOS86 "pcsmp" has one master processor and up to 11 _application processors_, or APs. Each AP normally runs TurboDOS for one user. This section explains how to let an AP run FreeDOS instead, at the same time as the others run TurboDOS.

### Overview of FreeDOS on an AP

This is a real FreeDOS kernel, with its own COMMAND.COM and 640K of memory. It is not an emulator such as TPC3. There are three parts:

| Name | Description |
|---|---|
| OSSLAVED.SYS | The system file of the AP. It takes the place of the ROM BIOS that a PC has, and starts FreeDOS from a diskette image. |
| FREEDOS.IMG | An image of a bootable FreeDOS diskette. FreeDOS sees it as drive A:, and cannot write to it. |
| CKTRDR.COM | TPCRDR (see Chapter 5) for this AP. It gives FreeDOS access to the drives of the master and of tdfsd. It reaches them through the memory it shares with the master, and needs no packet driver. |

Nothing changes in the master, in tdfsd or on the other APs, except for one letter in the parameter file of the master.

TPC3 is simpler if you only want to run a single MS-DOS program from TurboDOS now and then. Use FreeDOS on an AP for programs that need a real DOS, such as compilers, or that load other programs.

### Making the Files

You need the assembler NASM, and the repositories "TurboDOS86" and "tpcnet" of the TurboDOS project. In the directory pcsmp/freedos-ap of TurboDOS86, enter:

```
make OSSLAVED.SYS
nasm -f bin -i /path/to/tpcnet/src/ -i . -o CKTRDR.COM cktrdr.asm
nasm -f bin -i /path/to/tpcnet/src/ -o NET.COM /path/to/tpcnet/src/net.asm
```

The slash after "src" is necessary. CKTRDR is made from the same source file as TPCRDR, so "tpcnet" must be the version of December 25, 2026 or later. NET.COM needs a later version, which has the file "net.asm".

FREEDOS.IMG is not in the repository. Make it from any bootable FreeDOS 1.4 diskette image of 1.44 megabytes:

1. Copy CKTRDR.COM to the image.
2. Put LASTDRIVE=Z in its CONFIG.SYS or FDCONFIG.SYS.
3. Replace its AUTOEXEC.BAT. It must not load a packet driver or anything else that works directly with the hardware. This is enough:

```
@ECHO OFF
PROMPT $P$G
```

With the mtools programs of Linux, this puts the two files on the image:

```
mcopy -o -i FREEDOS.IMG CKTRDR.COM AUTOEXEC.BAT ::
```

### Installing FreeDOS on an AP

1. Copy OSSLAVED.SYS to the root of drive A: of the master, where OSSLAVES.SYS is.

2. Copy FREEDOS.IMG to user 0 of any drive from A: to P:, in the root. The AP searches the drives in this order and takes the first one it finds. If there is none, it looks for PCIMAGE.DSK in the same way. Several APs can use the same image at once.

3. Choose the AP. In the .PAR file of the master, the symbol SSTCSB holds one letter for each AP, starting with AP 1. "S" stands for OSSLAVES.SYS, which is TurboDOS, and "D" for OSSLAVED.SYS. This line puts FreeDOS on AP 2 only:

   ```
   SSTCSB = "SDSSSSSSSSS"
   ```

4. Make the boot image of the master again and restart the PC.

Do not choose an AP that has other work, such as the one that runs TCPIP or TCPIPS.

The console of that AP then shows:

```
OSSLAVED FreeDOS-on-AP mini-BIOS (AP 2)
Booting E:FREEDOS.IMG (80/2/18 CHS)...
     :
A:\>
```

PCSLIST shows the AP as UP, like any other.

To go back to TurboDOS on this AP, change the letter to "S" again.

### Using the Drives of the Network

At first FreeDOS has only drive A:, the image. CKTRDR adds the others. How to name a drive depends on where it is:

| Drive | Enter | Example |
|---|---|---|
| Local FAT or CP/M drive of the master | the letter of TurboDOS | CKTRDR C:=B |
| Drive of tdfsd | 0101, a colon, and the letter that _tdfsd_ gives the drive | CKTRDR E:=0101:A |

Put all drives in one command. For example, on a master that starts from its own FAT disk, B: is the second FAT partition, and E: is drive A of tdfsd:

```
A:\>CKTRDR C:=B E:=0101:A
TPCRDR 1.0 tdfsd drives through the DOS network redirector
CKTSMP node 0202
C: = B
E: = A
A:\>
```

You should know these facts:

**Always use the 0101 form for a drive of tdfsd.** CKTRDR also accepts E:=E, which goes through the master. FreeDOS then sees no Linux directories and no dates, and MD makes a sub-directory in the way of TurboDOS/PC (see Chapter 5), which other programs cannot use.

CAUTION: Never give FreeDOS the same tdfsd drive in both forms. After a directory was used under one letter, the other letter showed the files of that directory as if they were in the root. You could change or delete the wrong files.

**The NET command changes the drives** after loading CKTRDR (see Chapter 2). Copy NET.COM to the image first. For example, NET USE H: 0101:B connects drive B of tdfsd, and NET USE H: /D disconnects it. CKTRDR itself cannot be removed, except by restarting the AP.

Files that you write to these drives get the date and time of the master or of tdfsd, not those of FreeDOS.

### Replacing Drive A:

CKTRDR can also put a drive of the network in the place of the image:

```
A:\>CKTRDR A:=A E:=0101:A
```

A: is then drive A: of the master, with all files, and you can write to it. Read this first:

- The root of that drive must contain the COMMAND.COM of the same FreeDOS version. FreeDOS reads it again while it runs. Without it, every command ends in "Failed to load the strings resource into memory", and you must restart the AP.
- Drive A: of the master holds the system files of all APs. Anyone at this console can delete them.

It is safer to leave the image as A: and give drive A: of the master another letter. FreeDOS then keeps its own COMMAND.COM:

```
A:\>CKTRDR C:=A E:=0101:A
```

The second point applies here, too.

### Printing and Other TurboDOS/PC Programs

As with TPCRDR, these programs of TurboDOS/PC work after CKTRDR. Copy them to the image or to a drive of the network, and enter for example:

```
A:\>TURBOPRN
A:\>PRINT PRINTER=A
A:\>DATETIME
```

TURBOPRN is loaded once. PRINT then sends the output of LPT1 to a printer or to a queue, and DATETIME sets the clock of FreeDOS from the server. Printers and queues are those of the master. To use those of tdfsd, make it the default server: with /N:0101 every drive without a number in front is one of tdfsd, and a drive of the master needs 0200:

```
A:\>CKTRDR /N:0101 E:=A C:=0200:B
```

A print job ends when a program ends, not after TYPE or COPY.

### Restarting the AP

An AP is restarted with PCSRESET, from the master or from another AP:

```
A}PCSRESET 2
```

FreeDOS starts from the beginning. The files it had open are closed.

The AP begins in the root directory of every drive again. The master and tdfsd forget its current directories when it is restarted.

### What Stops a Program

An AP has no access to the hardware of the PC. FreeDOS cannot catch the errors in this table. Each of them restarts the whole AP, and all unsaved work on it is lost:

| Cause | Examples |
|---|---|
| Use of an I/O port | packet drivers, the speaker, direct access to the video card, timer or COM port |
| Division by zero or overflow | On a PC, DOS would end the program with "Divide error" |
| Breakpoint instruction (INT 3) | debuggers |

The master then says "AP 2 stopped: fatal error. Starting it again." The other APs go on. After three such restarts, the AP stays stopped until you enter PCSRESET.

Many programs of the 1980s and 1990s do one of these things. Try a new program with nothing important open on that AP.

### Console and Keyboard

The console of the AP is used as with TurboDOS: a PC screen, a serial console, Telnet or SSH. Set the window of a terminal to 80 columns and 25 lines.

- Text programs that write directly to the screen memory work. Changes are sent to the console up to 10 times a second, and a full screen may take a few seconds.
- There are no graphics modes and no modes with more than 25 lines.
- The cursor keys, Home, End, Page Up, Page Down, Ins, Del and F1 to F12 work. Alt with another key does not. In EDIT, press F10 and Return to open the menu.
- Frame and accented characters are sent in the PC character set (code page 437). In a terminal set to UTF-8 they look wrong.

### Known Limitations

This list is for the version of December 25, 2026.

1. FreeDOS does not get the time from the master. It starts at midnight on January 1, 1980. Enter DATE and TIME if a program needs them, or run NET TIME or DATETIME (see above). MAKE and similar programs compare the dates of files, which come from the server, and are not affected.

2. There is no extended memory (XMS or EMS), so programs for protected mode do not run. After loading CKTRDR, about 498K is free for a program.

3. Record locks work as with TPCRDR: they keep out other locks, but not a program that reads or writes without locking first. A restart of tdfsd drops the locks on its drives.

4. The image can only be read. Use a drive of the network for your files and for temporary files.

5. If tdfsd does not answer, DOS asks "Abort, Retry, Fail" after a few seconds, as TPCRDR does. Start tdfsd and press R. If FREEDOS.IMG is on tdfsd, a disk error on A: can appear too.

6. It has been tested in QEMU, with FreeDOS 1.4, on masters with serial consoles that start from a FAT disk or over the network. It has not been tested on a real PC.

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
