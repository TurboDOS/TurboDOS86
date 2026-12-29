[TDFSD File Server Guide](README.md)

# Chapter 1: Introduction

This section explains what tdfsd is, what it can do for TurboDOS computers, and what its limits are.

### What tdfsd Is

tdfsd is a program that runs on Linux and serves files to TurboDOS computers. Its name is short for TurboDOS file server daemon. Directories of the Linux computer appear under TurboDOS as drives, with ordinary commands such as DIR and COPY.

To TurboDOS, tdfsd is simply another network master. The TurboDOS computer sends it the same network messages that a slave sends to its master, and the standard modules NETREQ and MSGFMT do this without any change. Only the circuit driver, which moves the messages, is new. Programs do not notice the difference.

```
  TurboDOS computer                            Linux computer
 +-----------------------+                    +------------------------+
 | program, command      |                    |                        |
 | NETREQ, NETMGR        |  network messages  |  tdfsd                 |
 | circuit driver        |<------------------>|   drive A = /srv/tdos/A|
 +-----------------------+  serial line or    |   drive B = /srv/tdos/B|
                            Ethernet          +------------------------+
```

A TurboDOS computer can also start from tdfsd. It then needs no disk of its own, except for a small start-up program on a diskette or in the network card.

### What tdfsd Serves

- **System files.** A diskless slave loads its operating system, OSSLAVEx.SYS, from tdfsd.
- **Drives.** Up to 16 drives, A through P, each a Linux directory. User numbers 0 through 31 are supported, and user 0 also has subdirectories.
- **File sharing.** The open modes, record locks and region locks of TurboDOS work between all computers that tdfsd serves.
- **Printers and queues.** Up to 16 printers and 16 print queues. A finished print job becomes a Linux file, or goes to a Linux command such as "lpr".
- **FIFO files**, for messages and jobs between computers.
- **Date and time**, from the Linux clock.
- **Messages between computers.** tdfsd passes on messages from one TurboDOS computer to another, so that they can use each other's drives and printers.

### Which Computers Can Use It

| Computer | Connection | Starts from |
|---|---|---|
| 8086 slave in QEMU | serial line, NE2000 or virtio-net | tdfsd |
| PC with an 8086 slave | serial line, NE2000, or any card with network boot (PXE) | tdfsd |
| PC with several processors ("pcsmp") | network boot (PXE) or virtio-net | tdfsd or its own disk |
| Z80 computer with RomWBW | serial line, or W5500 Ethernet on the SC126 | its own disk |
| MS-DOS computer | Ethernet card with a packet driver | its own disk |

Chapter 3 describes each of them. One tdfsd can serve all of them at the same time.

### Limits

- 16 connections at the same time. Each TurboDOS or MS-DOS computer, and each serial line, takes one of them.
- 8 serial lines and 4 Ethernet lines in the configuration file.
- 512 open files, counted over all computers.
- 128 megabytes for a file, as in any TurboDOS. The free space can be larger: DIR shows up to 4 terabytes. The DIR command of release 1.43 never shows more than 131,068K.
- Linux programs should not change a file while a TurboDOS computer has it open.
- Locks are kept in the memory of tdfsd. They are lost if you restart tdfsd.

### Security

tdfsd has no passwords of its own, and nothing it sends is encrypted. **Any computer that can reach tdfsd can read, change and delete all files on its drives,** except on drives that you make read-only. The LOGON command of TurboDOS does not change this.

- Run tdfsd under a Linux user of its own, not as root. This user needs access to the directories of the drives and to nothing else.
- Leave the address in "listen" at 127.0.0.1 unless you need more. Then only programs on the same Linux computer can connect.
- Use raw Ethernet only in a network where you trust every computer.
- Serve a drive that nobody has to change as read-only ("ro").

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
