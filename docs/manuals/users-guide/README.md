# TurboDOS 1.4 User's Guide

[All manuals](../README.md)

_June 1984_

_Second Edition, with Release 1.45 updates, 2026 by Lodden Services, LLC_

TurboDOS® is a registered trademark of Software 2000, Inc.

## Notices

### Edition Notice

This is the Second Edition, with Release 1.45 updates, 2026 by Lodden Services, LLC. It is a reformatted and updated version of the original Software 2000, Inc. manual, not the original publication. It was converted from the original WordStar files, and the changes from the TurboDOS 1.43 release bulletin (May 1986) were added; those changes are marked "Update (TurboDOS 1.43 release bulletin)". Changes of release 1.44 are marked "Update (TurboDOS 1.44)". The original text remains copyright Software 2000, Inc. The Second Edition formatting and additions are © 2026 Lodden Services, LLC.

### Copyright Notice

Copyright 1984 by Software 2000, Inc. All rights reserved. No part of this publication may be reproduced, transmitted, transcribed, stored in a retrieval system, or translated into any language or computer language, in any form or by any means, electronic, mechanical, magnetic, optical, chemical, manual or otherwise, without the prior written permission of Software 2000, Inc., 1127 Hetrick Avenue, Arroyo Grande, California 93420, U.S.A.

### Trademark Notice

TurboDOS is a registered trademark of Software 2000, Inc., and has been registered in the United States and in most major countries of the free world.

IBM is a trademark of International Business Machines Corporation. CP/M, MP/M, CP/M Plus and Concurrent CP/M are trademarks of Digital Research, Inc.

### Disclaimer

Software 2000, Inc., makes no representations or warranties with respect to the contents of this publication, and specifically disclaims any implied warranties of merchantability or fitness for any particular purpose. Software 2000, Inc., shall under no circumstances be liable for consequential damages or related expenses, even if it has been notified of the possibility of such damages.

Software 2000, Inc., reserves the right to revise this publication from time to time without obligation to notify any person of such revision.

```
First Edition: June 1984
Second Edition: 2026, with Release 1.45 updates
                (Lodden Services, LLC)
```

## About This Guide

### Purpose

We've designed this _User's Guide_ to make it easy for you to learn how to use the TurboDOS operating system. This document tells you what TurboDOS does, how to use its various facilities, and what to do in case of errors. It also describes each TurboDOS command in detail. The information presented applies to both Z80 and 8086 TurboDOS.

### Assumptions

In writing this guide, we've assumed that you have a pre-configured copy of TurboDOS all ready to run on your computer. Also, you need to know some basic things about your computer equipment: how to hook it up and start it running, and how to handle the disks it uses. We haven't assumed you are a programmer or an experienced computer user, however.

### Organization

This guide starts with a section that explains some of the basics: what TurboDOS is, what it does, how to get it started, enter commands, and correct errors.

The next three sections explain the principal concepts of TurboDOS in more detail. There are sections on files and disks, printing, and processing.

There is a reference section that describes each TurboDOS command in detail. This section is organized alphabetically for easy reference.

Finally, there is a glossary and an index.

### Related Documents

In addition to this guide, you might be interested in four other related documents:

- _TurboDOS 1.4 Z80 Programmer's Guide_
- _TurboDOS 1.4 Z80 Implementor's Guide_
- _TurboDOS 1.4 8086 Programmer's Guide_
- _TurboDOS 1.4 8086 Implementor's Guide_

You'll need the _Programmer's Guide_ if you are writing applications programs to run under TurboDOS, especially if you are programming in assembly language. It explains the internal workings of TurboDOS in much more detail than this document does, and describes each TurboDOS function in detail.

You'll need the _Implementor's Guide_ if you are adapting TurboDOS to a new hardware configuration. It explains the system generation and OEM distribution procedures, and also describes how to implement hardware- dependent driver modules.

## Contents

### [Some Basics](UG1-some-basics.md)

- What is TurboDOS?
- Why Use TurboDOS?
  - Networking
  - CP/M and PC-DOS Compatibility
  - Performance
  - Disk Capacity
  - Reliability
  - Print Spooling
- Hardware Needed
  - Multi-Processor
  - Single-Processor
- Getting Started
  - Cold Start
  - Sign On
  - Log On
- Entering Commands
  - Command Format
  - Multiple Commands
  - Correcting Errors
- Summary

### [Files and Disks](UG2-files-and-disks.md)

- What is a File?
- Identifying Files
  - Names and Types
  - Directories
  - Wild-Cards
  - Drive Selection
- Working with Files
  - Creating Files
  - Copying Files
  - Renaming Files
  - Deleting Files
- Backing Up
  - Using BACKUP
  - Using COPY
- Working with Disks
  - Kinds of Disks
  - Disk Formats
  - Disk Organization
  - Directory Formats
  - Changing Disks
  - Disk Errors

- User Numbers
- Subdirectories
- File Attributes
  - Read-Only File
  - Global File
  - Archived File
  - FIFO File
  - Read-Only Drive
- File Searches
- File Sharing
  - File Locks
  - Record Locks
- Summary

### [Printing](UG3-printing.md)

- Printing Methods
  - Direct Printing
  - Spooled Printing
  - Print Jobs
  - Using Print Queues
  - Manual Spooling
  - De-Spooling
- Routing Control
  - Direct Printing
  - Automatic Spooling
  - Manual Spooling
  - Other Options
- Queuing Manually
- De-Spool Control
  - Queue Assignment
  - Print Job Control
- Spooler Errors
- Summary

### [Processing](UG4-processing.md)

- Command Processing
  - Simple Commands
  - Command Strings
- Batch Processing
  - Simple Do-Files
  - Do-File Parameters
  - Nested Do-Files

- Automatic Loading
  - Program Autoload
  - Command Autoload
- Networking
  - Local Commands
  - Remote Console
- Memory Management
  - Non-Banked Z80
  - Banked Z80
  - 8086-Family
- Summary

### [Commands](UG5-commands.md)

- Presentation
- AUTOLOAD Command
- BACKUP Command
- BANK Command
- BATCH Command
- BOOT Command
- BUFFERS Command
- CD Command
- CHANGE Command
- COPY Command
- DATE Command
- DELETE Command
- DIR Command
- DO Command
- DRIVE Command
- DUMP Command
- ERASEDIR Command
- FIFO Command
- FIXDIR Command
- FIXMAP Command
- FORMAT Command
- LABEL Command
- LOGOFF Command
- LOGON Command
- MASTER Command
- MKDIR Command
- MOUNT Command
- PRINT Command
- PRINTER Command
- QUEUE Command
- RECEIVE Command
- RENAME Command
- RMDIR Command

- SEND Command
- SET Command
- SHOW Command
- TCPIP Command
- TCPIPS Command
- TYPE Command
- VER Command
- VERIFY Command

### Appendices

- Glossary
- Index

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Software 2000, Inc., 1127 Hetrick Avenue, Arroyo Grande, CA 93420, U.S.A._
