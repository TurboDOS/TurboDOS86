[TurboDOS 1.4 Z80 Programmer's Guide](README.md)

# Appendix C: T-Function Summary

| C = | T-Function Name | Arguments Passed | Values Returned |
|---|---|---|---|
| 0 | Reset O/S | - | - |
| 1 | Create Process | DE = &entrypoint<br>HL = &workspace | A = 0/-1 |
| 2 | Delay Process | DE = tick count | - |
| 3 | Allocate Memory | DE = length | A = 0/-1<br>HL = &memory |
| 4 | Deallocate Memory | DE = &memory | - |
| 5 | Send I/P Message | DE = &msgnode<br>HL = &message | - |
| 6 | Receive I/P Message | DE = &msgnode | HL = &message |
| 7 | Set Error Address | DE = 0/&errorcode | - |
| 8 | Set Abort Address | DE = 0/&abortcode | - |
| 9 | Set Date and Time | HL = Julian date<br>D = hours<br>E = minutes<br>B = seconds | - |
| 10 | Get Date and Time | - | HL = Julian Date<br>D = hours<br>E = minutes<br>B = seconds<br>A = tick count |
| 11 | Rebuild Disk Map | E = drive (A=0) | A = 0/-1 |
| 12 | Return Serial Nbr | - | HL = origin # (1.44: 0)<br>DE = unit # (1.44: 0,<br>later: release)<br>B = 80H if priv<br>C = 14H version |
| 13 | Set Compatability | E = compatflags | - |
| 14 | Log-On/Log-Off | DE = 0FFFFH (off)<br>D = -1/drive (on)<br>E = user nbr (on) | A = 0/-1 |
| 15 | Load File | DE = &FCB | A = 0/1/-1 |
| 16 | Activate Do-File | DE = 0/&FCB | A = 0/-1 |
| 17 | Dis/Enable Autoload | E = 0 (disable)<br>E = 1 (enable) | - |
| 18 | Send Command Line | DE = 0/&buffer | - |
| 19 | Get Alloc Info | E = drive (0=A) | A = block size<br>C = dir blocks<br>DE = free blocks<br>HL = tot. blocks |
| 20 | Get Physical Info | E = drive (0=A) | A = sector size<br>BC = res. tracks<br>DE = tot. tracks<br>HL = sectors/trk |
| 21 | Get/Set Drv Status | E = drive (0=A)<br>D = 0 (set R/W)<br>D = 1 (set R/O)<br>D = -1 (get) | A = 0/-1<br>L = -1 if ready<br>H = -1 if R/O |
| 22 | Phys. Disk Access | DE = &PDR | A = 0/-1 |
| 23 | Set Buffer Params | D = # of buffers<br>E = buffer size | - |
| 24 | Get Buffer Params | - | A = mem. size<br>H = # of buffers<br>L = buffer size |
| 25 | Lock/Unlock Drive | E = drive (0=A)<br>D = 0 (unlock)<br>D = -1 (lock) | A = 0/-1 |
| 26 | Flush/Free Buffers | E = drive (0=A)<br>D = subfunctions | - |
| 27 | Get/Set Print Mode | E = print mode<br>D = printer/queue<br>B = spool drive | A = spool drive<br>H = prntr/queue<br>L = print mode |
| 28 | Signal End-of-Print | - | - |
| 29 | Get/Set Despool Mod | E = despool mode<br>D = queue assgnmt<br>B = printer | A = 0/-1 |
| 30 | Queue a Print File | DE = &FCB<br>H = print queue<br>L = user#/delete | A = 0/-1 |
| 31 | Flush List Buffer | - | - |
| 32 | Network List Out | E = char | - |
| 33 | Remote Console I/O | E = 0/char<br>D = -1 to attach | A = 0/1/-1 |
| 34 | Get Comm Status | D = channel/rmt | A = 0/-1 |
| 35 | Comm Channel Input | D = channel/rmt | A = char |
| 36 | Comm Channel Output | D = channel/rmt<br>E = char | - |
| 37 | Set Comm Baud Rate | D = channel/rmt<br>E = baudrate | - |
| 38 | Get Comm Baud Rate | D = channel/rmt | A = baudrate |
| 39 | Set Modem Controls | D = channel/rmt<br>E = vector | - |
| 40 | Get Modem Status | D = channel/rmt | A = vector |
| 41 | User-Defined Fcn | B = net routing<br>DEHL userdef | ABCDEHL userdef |
| 42 | Reorg Disk Dir | E = drive (0=A) | A = 0/-1 |
| 43 | Select Memory Bank | E = -1 (interrog)<br>E = 0 (bank 0)<br>E = 1 (bank 1) | A = bank # |
| 44 | Open File (sharing) | B = sharing vector<br>DE = &FCB<br>L = 0/1/-1 | A = 0/-1 |
| 45 | Make File (sharing) | B = sharing vector<br>DE = &FCB | A = 0/-1 |
| 46 | Lock Region | DE = &FCB<br>DMA = offset, length | A = 0/-1 |
| 47 | Unlock Region | DE = &FCB<br>DMA = offset, length | A = 0/-1 |
| 48 | Set File Length | DE = &FCB<br>DMA = length | A = 0/-1 |
| 49 | Return File Length | DE = &FCB | A = 0/-1<br>DMA = length |

> **Update (TurboDOS 1.43 release bulletin):** T-functions 44-49 support TurboDOS/PC file sharing and are not recommended for application programs.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
