# TurboDOS/PC 1.0 Guide

[All manuals](../README.md)

_March 1985_

_Second Edition, with Release 1.44 updates, 2026 by Lodden Services, LLC_

TurboDOS® is a registered trademark of Software 2000, Inc.

## Notices

### Edition Notice

This is the Second Edition, with Release 1.44 updates, 2026 by Lodden Services, LLC. It is a reformatted and updated version of the original Software 2000, Inc. manual, not the original publication. It was converted from the original WordStar files, and the changes from the TurboDOS 1.43 release bulletin (May 1986) were added; those changes are marked "Update (TurboDOS 1.43 release bulletin)". Chapters 5 and 6 and the notes marked "Update (TurboDOS86)" are new. They describe the tpcnet programs and FreeDOS on TurboDOS86, which are not part of TurboDOS/PC. The original text remains copyright Software 2000, Inc. The Second Edition formatting and additions are © 2026 Lodden Services, LLC.

### Copyright Notice

Copyright 1985 by Software 2000, Inc. All rights reserved. No part of this publication may be reproduced, transmitted, transcribed, stored in a retrieval system, or translated into any language or computer language, in any form or by any means, electronic, mechanical, magnetic, optical, chemical, manual or otherwise, without the prior written permission of Software 2000, Inc., 1127 Hetrick Avenue, Arroyo Grande, California 93420, U.S.A.

### Trademark Notice

TurboDOS is a registered trademark of Software 2000, Inc., and has been registered in the United States and in most major countries of the free world.

IBM is a trademark of International Business Machines Corporation.

### Disclaimer

Software 2000, Inc., makes no representations or warranties with respect to the contents of this publication, and specifically disclaims any implied warranties of merchantability or fitness for any particular purpose. Software 2000, Inc., shall under no circumstances be liable for consequential damages or related expenses, even if it has been notified of the possibility of such damages.

Software 2000, Inc., reserves the right to revise this publication from time to time without obligation to notify any person of such revision.

```
First Edition: March 1985
Second Edition: 2026, with Release 1.44 updates
                (Lodden Services, LLC)
```

## About This Guide

### Purpose

We've designed this _Guide_ to provide the information you need to use TurboDOS/PC. This document tells you what TurboDOS/PC does, how to load it into your computer, and how to use its various facilities. It describes the various TurboDOS/PC commands. It explains the use of the TurboDOS/PC program interface, and discusses various limitations. Finally, it gives details about how to implement the network drivers required to install TurboDOS/PC on a new hardware configuration.

### Organization

This guide is organized into four sections. The first section explains some of the fundamentals: what TurboDOS/PC is, what it does, how to start it running, and how to use its basic facilities. The second section describes the various TurboDOS/PC commands in detail. Both are of interest to all users.

The third section is intended for assembly- language programmers writing application programs, and explains the TurboDOS/PC program interface in detail. The fourth section is intended for OEMs and other implementors, and provides information about how to implement hardware-dependent network drivers and bootstrap ROMs.

> **Update (TurboDOS86):** A fifth section describes tpcnet: the program TPCRDR, and a network driver that lets TurboDOS/PC use an Ethernet card. It is of interest to all users of a PC with an Ethernet card. A sixth section describes how to run FreeDOS on one processor of a TurboDOS86 PC.

### Assumptions

In writing this guide, we've assumed that you are thoroughly familiar with the use of the MS-DOS or PC-DOS operating system provided with your computer. The last two sections (program interface and driver implementation) also assume you are an experienced assembly- language programmer with in-depth familiarity with the TurboDOS operating system. There has been no attempt to duplicate material covered in the MS-DOS or TurboDOS manuals.

## Contents

### [User's Guide](PCG1-users-guide.md)

- Overview of TurboDOS/PC
  - Remote Disks
  - Remote Printing
  - Mostly Invisible
- Hardware Required
- Getting Started
  - MS-DOS 1.xx Startup
  - MS-DOS 2.xx Startup
  - MS-DOS 3.0x Startup
  - Automatic Startup
  - Startup Errors
- Drives and Files
  - Drive Letters
  - Remote Drives vs. Local Drives
  - Sub-Directories
  - Remote Disk Changes
  - Disk Errors
- Printing
  - Local Printing
  - Direct Printing
  - Spooled Printing
  - Print Jobs
  - Print Queues
  - Queue Assignment
  - Print Job Control
  - Spooler Errors

### [Command Reference](PCG2-command-reference.md)

- Presentation
- CHANGE Command
- MASTER Command
- NET Command
- PRINT Command
- PRINTER Command
- REASSIGN Command
- RESET Command
- TPCNAME Command
- TPCRDR Command
- TURBOPC Command
- TURBOPRN Command

### [Programmer's Guide](PCG3-programmers-guide.md)

- Program Interface
  - C-Function Summary
  - T-Function Summary
- Implementation of Sub-Directories
- Known Limitations
- Programs and TPCRDR
- MS-DOS 3.1 File Sharing and Record Locks

### [Implementor's Guide](PCG4-implementors-guide.md)

- Network Driver
  - Driver Calling Conventions
  - Network Parameter Block
  - Message Structure
  - The tpcnet Network Driver
- Print Filter
- Bootstrap ROM
- Distribution Disks

### [Networking with tpcnet](PCG5-tpcnet.md)

- Overview of tpcnet
- Which One to Use
- What Is New in TPCRDR
- Hardware Required
- Preparing the File Server
- Making the Programs
- Loading the Packet Driver
- Starting TPCRDR
- Loading TPCRDR Automatically
- Changing the Drives Later
- Working with Remote Drives
- Drives on Several Servers
- Starting TurboDOS/PC
- Printing with TurboDOS/PC
- Sub-Directories and Mixed Networks
- If the Server Does Not Answer
- Known Limitations

### [FreeDOS on a TurboDOS86 PC](PCG6-freedos-on-an-ap.md)

- Overview of FreeDOS on an AP
- Making the Files
- Installing FreeDOS on an AP
- Using the Drives of the Network
- Replacing Drive A:
- Restarting the AP
- What Stops a Program
- Console and Keyboard
- Known Limitations

### Appendices

- Sample Network Driver Source
- Sample Print Filter Source
- Sample Bootstrap ROM Source

---

_Copyright 1985 Software 2000, Inc. All rights reserved._

_Software 2000, Inc., 1127 Hetrick Avenue, Arroyo Grande, CA 93420, U.S.A._
