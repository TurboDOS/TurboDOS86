[TDFSD File Server Guide](README.md)

# Chapter 2: Getting Started

This section is a complete example. At its end, a diskless TurboDOS slave runs in the PC emulator QEMU, and works with files on your Linux computer.

### What You Need

- A Linux computer with "git", "make", a C compiler, "nasm" and QEMU. On Debian or Ubuntu:

```
sudo apt install git build-essential nasm qemu-system-x86
```

- The TurboDOS commands for the 8086 (.CMD files), among them TASM.CMD, TLINK.CMD and PACKAGE.CMD.
- The repository [TurboDOS86](https://github.com/TurboDOS/TurboDOS86) with the sources of the operating system.
- The CP/M-86 emulator "emu2" from the repository [emu2-cpm86-TurboDOS](https://github.com/TurboDOS/emu2-cpm86-TurboDOS). It runs the TurboDOS assembler and linker on Linux.

### Building tdfsd

```
git clone https://github.com/TurboDOS/tdfsd
cd tdfsd
make
```

This makes the program "tdfsd" in the same directory. It needs no libraries besides the C library. "make test" checks it, without TurboDOS and without QEMU.

### Making the TurboDOS System

The slave loads its operating system from tdfsd. The script "sysgen.sh" assembles the drivers in the directory "turbodos" and links them with the modules of the distribution:

```
EMU=/path/to/emu2 scripts/sysgen.sh /path/to/tools build Q
```

The directory "tools" is made by the script "build/build-dist.sh" of the TurboDOS86 repository. It assembles the modules (.O files) from their sources and copies TASM.CMD, TLINK.CMD, PACKAGE.CMD and STDSLAVE.PKG. TOOLS is the directory with the three .CMD files:

```
EMU=/path/to/emu2 TOOLS=/path/to/commands build/build-dist.sh /path/to/tools
```

The result is the file build/OSSLAVEQ.SYS. The last letter of its name, Q, is the _download suffix_. It tells the systems for the different connections apart: Q stands for the serial line.

The slave also needs a diskette with a small start-up program:

```
scripts/build-boot.sh build Q
```

This makes the diskette image build/tdosboot.img.

### Making the Drives

Every drive is a directory. Here, A will hold the commands and B your own files. The directory "sys" is for the operating systems.

```
sudo mkdir -p /srv/tdos
sudo chown $USER /srv/tdos
mkdir -p /srv/tdos/sys /srv/tdos/A /srv/tdos/B
cp build/OSSLAVEQ.SYS /srv/tdos/sys/
cp /path/to/commands/*.CMD /srv/tdos/A/
chmod u+w /srv/tdos/A/*
printf 'Hello from Linux.\r\n' > /srv/tdos/B/hello.txt
```

TurboDOS shows a file without write permission as read-only. This is why "chmod" is useful after you have copied files from a CD or an archive.

### Writing the Configuration File

Write these lines to the file /srv/tdos/tdfsd.conf:

```
listen   = 127.0.0.1:7010
node     = 0x0101
sysdir   = /srv/tdos/sys
sysdrive = A
drive A  = /srv/tdos/A
drive B  = /srv/tdos/B
spooldir = /srv/tdos/spool
```

Appendix A describes all settings.

### Starting tdfsd

```
./tdfsd -c /srv/tdos/tdfsd.conf -v
```

tdfsd stays in the foreground and writes its log to the terminal. Option -v makes it log every request.

```
01:17:09 tdfsd listening on 127.0.0.1:7010, node 0x0101, slave images in /srv/tdos/sys
```

Leave it running, and use a second terminal for the next step. Control-C stops tdfsd.

### Starting TurboDOS

```
scripts/run-qemu.sh
```

The script starts QEMU with the diskette and connects the second serial port of the emulated PC to tdfsd. The first serial port is the console, in your terminal:

```
TurboDOS serial boot...........................................................
TurboDOS 1.45, (c) 1986 Software 2000, Inc., 2026 Lodden Services, LLC
QEMU PC slave, drives A-O served by tdfsd
0A}
```

Each dot is a record of the operating system. Meanwhile, tdfsd has logged the start:

```
01:09:57 link 1: connection from 127.0.0.1:33864
01:09:57 link 1: peer node 0x0100 up (boot id 211A5709, protocol 1)
01:09:57 link 1: download of /srv/tdos/sys/OSSLAVEQ.SYS started
01:09:57 link 1: download of OSSLAVEQ.SYS complete, 150 records, system drive A:
01:09:57 link 1: peer node 0x0100 restarted (boot id 09000000, protocol 3)
01:09:57 link 1: sessions dropped (peer restarted)
01:09:57 link 1: 127.0.0.1:33864 is node 0x0120 (assigned)
```

"Restarted" is normal here. The start-up program has ended, and the operating system has taken its place.

### The First Commands

The file that you have made on Linux is there, in upper case:

```
0A}DIR B:

Directory of B:/          TDFSD  remote 0101 B:
2027-01-04 01:18
HELLO   .TXT    2K
1 FILE 2K, 54,167,244K free

0A}TYPE B:HELLO.TXT

Hello from Linux.
```

"remote 0101 B:" means that the drive is drive B of the computer with the network address 0x0101, which is tdfsd. The DIR commands of the releases up to 1.45 have another display, and that of release 1.43 shows the year 2026 as "<6". The script "build/build-dist.sh" of TurboDOS86 makes the new one if the compiler Open Watcom is there.

A file that you make under TurboDOS appears on Linux at once:

```
0A}B:
0B}COPY HELLO.TXT WORK.TXT

 0B:HELLO   .TXT   copied to    0B:WORK    .TXT
```

```
$ ls /srv/tdos/B
hello.txt  WORK.TXT
```

Type Control-A and then X to switch the emulated PC off.

### Commands for All User Numbers

Under another user number, the commands are not found at first:

```
0B}5:
5B}DIR
DIR <-- Command not found
```

As on any TurboDOS disk, the commands on drive A belong to user 0. Give them the global attribute once:

```
0A}SET *.CMD ;NG

 0A:COPY    .CMD   set to   G
 0A:DELETE  .CMD   set to   G
 0A:DIR     .CMD   set to   G
```

SET lists every file that it changes. Now all user numbers can use them. If you replace a command later, set the attribute for the new file again: neither COPY nor Linux programs such as "cp" give it to the new file.

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
