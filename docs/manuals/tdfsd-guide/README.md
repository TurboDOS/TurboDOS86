# TDFSD File Server Guide

[All manuals](../README.md)

_December 2026_

_First Edition, 2026 by Lodden Services, LLC_

## Notices

### Edition Notice

This guide is new. It describes tdfsd, a file server for TurboDOS that runs on Linux. tdfsd is not part of TurboDOS release 1.43, and this guide is not based on a Software 2000, Inc. manual. It has the same form as the other TurboDOS manuals so that they can be used together.

### Trademark Notice

TurboDOS is a registered trademark of Software 2000, Inc. CP/M is a trademark of Digital Research. Linux is a registered trademark of Linus Torvalds. Other names are trademarks of their owners.

## About This Guide

### Purpose

We've designed this _TDFSD File Server Guide_ to provide the information you need to run tdfsd and to connect TurboDOS computers to it. It explains what tdfsd does, takes you through a first start, and shows with examples how to connect each kind of computer, how drives, files, printers and queues work, and how to join several computers and servers in one network.

### Assumptions

In writing this guide, we've assumed that you know how to use a Linux command line, and that you have read the _TurboDOS 1.4 User's Guide_. The sections about ".GEN" and ".PAR" files assume that you know system generation, as described in the _TurboDOS 1.4 8086 Implementor's Guide_.

### Organization

The first section introduces tdfsd. The next one is a complete example, from the source to the first TurboDOS command.

The following sections describe how to connect computers, drives and files, printing and queues, and networks with several computers and servers.

The last section describes daily operation: starting tdfsd automatically, reading its log, backups, and what to do when something does not work.

Appendices describe the configuration file, the command line and the link protocol for reference.

### Examples

In the examples, lines that start with a prompt such as "0A}" are typed on a TurboDOS console. Other commands are typed on Linux. Type Control-A and then X to leave QEMU.

The addresses, names and directories are examples. Replace them by your own.

### Related Documents

- _TurboDOS 1.4 User's Guide_
- _TurboDOS 1.4 8086 Programmer's Guide_
- _TurboDOS 1.4 8086 Implementor's Guide_
- _TurboDOS/PC 1.0 Guide_, for MS-DOS computers that use the drives of tdfsd

The source of tdfsd is the repository [TurboDOS/tdfsd](https://github.com/TurboDOS/tdfsd). Its file docs/link-protocol.md describes the protocol completely, for those who write drivers.

## Contents

### [Introduction](FSG1-introduction.md)

- What tdfsd Is
- What tdfsd Serves
- Which Computers Can Use It
- Limits
- Security

### [Getting Started](FSG2-getting-started.md)

- What You Need
- Building tdfsd
- Making the TurboDOS System
- Making the Drives
- Writing the Configuration File
- Starting tdfsd
- Starting TurboDOS
- The First Commands
- Commands for All User Numbers

### [Connecting Computers](FSG3-connecting-computers.md)

- Choosing a Connection
- Serial Line
- NE2000 Ethernet Card
- Virtio-Net
- Network Boot (PXE)
- Computers with Several Processors
- Z80 Computers
- MS-DOS Computers
- Serving All of Them

### [Drives and Files](FSG4-drives-and-files.md)

- Defining Drives
- File Names
- User Numbers
- Directories
- File Attributes
- Text Files
- File Lengths, Dates and the Clock
- Sharing Files and Locking Records

### [Printing and Queues](FSG5-printing-and-queues.md)

- How Printing Works
- Printer Commands
- Queues and Printers
- Direct Printing
- FIFO Files

### [Building a Network](FSG6-building-a-network.md)

- Network Addresses
- Fixed Addresses
- Using Drives of Another Computer
- Several Servers
- Computers behind a Second Server

### [Operation](FSG7-operation.md)

- Starting tdfsd Automatically
- Reading the Log
- Restarts and Pauses
- Backups
- When Something Does Not Work

### Appendices

- [Configuration File](FSGA-configuration-file.md)
- [Command Line](FSGB-command-line.md)
- [Link Protocol](FSGC-link-protocol.md)

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
