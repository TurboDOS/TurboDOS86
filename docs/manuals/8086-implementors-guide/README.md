# TurboDOS 1.4 8086 Implementor's Guide

[All manuals](../README.md)

_June 1984_

_Second Edition, with Release 1.44 updates, 2026 by Lodden Services, LLC_

TurboDOS® is a registered trademark of Software 2000, Inc.

## Notices

### Edition Notice

This is the Second Edition, with Release 1.44 updates, 2026 by Lodden Services, LLC. It is a reformatted and updated version of the original Software 2000, Inc. manual, not the original publication. It was converted from the original WordStar files, and the changes from the TurboDOS 1.43 release bulletin (May 1986) were added; those changes are marked "Update (TurboDOS 1.43 release bulletin)". Changes of release 1.44 are marked "Update (TurboDOS 1.44)". The original text remains copyright Software 2000, Inc. The Second Edition formatting and additions are © 2026 Lodden Services, LLC.

### Copyright Notice

Copyright 1984 by Software 2000, Inc. All rights reserved. No part of this publication may be reproduced, transmitted, transcribed, stored in a retrieval system, or translated into any language or computer language, in any form or by any means, electronic, mechanical, magnetic, optical, chemical, manual or otherwise, without the prior written permission of Software 2000, Inc., 1127 Hetrick Avenue, Arroyo Grande, California 93420, U.S.A.

### Trademark Notice

TurboDOS is a registered trademark of Software 2000, Inc., and has been registered in the United States and in most major countries of the free world.

IBM is a trademark of International Business Machines Corporation. CP/M, Concurrent CP/M and MP/M are trademarks of Digital Research.

### Disclaimer

Software 2000, Inc., makes no representations or warranties with respect to the contents of this publication, and specifically disclaims any implied warranties of merchantability or fitness for any particular purpose. Software 2000, Inc., shall under no circumstances be liable for consequential damages or related expenses, even if it has been notified of the possibility of such damages.

Software 2000, Inc., reserves the right to revise this publication from time to time without obligation to notify any person of such revision.

```
First Edition: June 1984
Second Edition: 2026, with Release 1.44 updates
                (Lodden Services, LLC)
```

## About This Guide

### Purpose

We've designed this _8086 Implementor's Guide_ to provide the information you need to know in order to generate various TurboDOS configurations for 8086-family microcomputers, and to write the driver modules for various peripheral devices. This document describes the modular architecture and internal programming conventions of TurboDOS, and explains the procedures for system generation, serialization, and distribution. It also provides detailed interface specifications for hardware-dependent driver modules, and includes assembler source listings of sample drivers.

### Assumptions

In writing this guide, we've assumed that you are an OEM, dealer, or sophisticated TurboDOS user, knowledgable in 8086-family microcomputer hardware and assembly-language programming. We've also assumed you have read both the _User's Guide_ and the _8086 Programmer's Guide_, and are therefore familiar with the commands, external features, and internal functions of 8086 TurboDOS.

### Organization

This guide starts with a section that describes the architecture of TurboDOS. It explains the function of each internal module of the operating system, and how these modules may be combined to create the various configurations of TurboDOS.

The next section explains the system generation procedure in detail, and describes each TurboDOS parameter which can be modified during system generation.

The third section of this guide explains the TurboDOS distribution procedure, including licensing, serialization, and support.

The fourth section is devoted to an in-depth discussion of internal programming conventions, aimed at the programmer writing drivers or resident processes for TurboDOS.

The fifth section presents formal interface specifications for implementing hardware- dependent driver modules.

This guide concludes with a large appendix containing assembler source listings of actual driver modules. The sample drivers cover a wide range of peripheral devices, and provide an excellent starting point for programmers involved in driver development.

### Related Documents

In addition to this guide, you might be interested in four other related documents:

- _TurboDOS 1.4 User's Guide_
- _TurboDOS 1.4 8086 Programmer's Guide_
- _TurboDOS 1.4 Z80 Programmer's Guide_
- _TurboDOS 1.4 Z80 Implementor's Guide_

You should read the first two volumes before start into this document. The _User's Guide_ introduces the external features and facilities of TurboDOS, and describes each TurboDOS command. The _8086 Programmer's Guide_ explains the internal workings of TurboDOS, and describes each operating system function in detail.

You'll need the Z80 guides if you are programming or configuring a TurboDOS system that uses Z80 microprocessors.

## Contents

### [Architecture](IIG1-architecture.md)

- Module Hierarchy
  - Process Level
  - Kernel Level
  - Driver Level
  - TurboDOS Loader
  - Module Flow Diagram
- Process Modules
- Kernel Modules
- Driver Modules
- Standard Packages
  - Package Contents Table
  - Supplementary Modules
- Memory Required
- Other Languages

### [System Generation](IIG2-system-generation.md)

- Introduction
- TLINK Command
- Patch Points
- Network Operation
  - Network Model
  - Network Tables
  - Message Forwarding
- A Complex Example
- Sysgen Procedure

### [Distribution](IIG3-distribution.md)

- TurboDOS Licensing
  - Legal Protection
  - User Obligations
  - Dealer Obligations
  - Distributor Obligations
  - Serialization
  - Technical Support
- SERIAL Command
- PACKAGE Command
- Distribution Procedure

### [Coding Conventions](IIG4-coding-conventions.md)

- Undefined External References
- Memory Allocation
- List Processing
- Task Dispatching
- Interrupt Service
- Poll Routines
- Mutual Exclusion
- Sample Driver Using Interrupts
- Sample Driver Using Polling
- Inter-Process Messages
- Console Routines
- Sign-On Message
- Resident Process
- User-Defined Function

### [Driver Interface](IIG5-driver-interface.md)

- General Notes
- Initialization
- Memory Table
- Console Driver
- Printer Driver
- Disk Driver
- Network Driver
- Comm Driver
- Clock Driver
- Bootstrap

### Appendices

- OTOASM Command
- Sample Driver Source Listings

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Software 2000, Inc., 1127 Hetrick Avenue, Arroyo Grande, CA 93420, U.S.A._
