[TurboDOS 1.4 8086 Programmer's Guide](README.md)

# Appendix F: T-Function Summary

| CL= | T-Function Name | Arguments Passed | Values Returned |
|---|---|---|---|
| 0 | Reset O/S | - | - |
| 1 | Create Process | DX = &entrypoint<br>BX = &workspace | AL = 0/-1 |
| 2 | Delay Process | DX = tick count | - |
| 3 | Allocate Memory | DX = length | AL = 0/-1<br>BX = &memory |
| 4 | Deallocate Memory | DX = &memory | - |
| 5 | Send I/P Message | DX = &msgnode<br>BX = &message | - |
| 6 | Receive I/P Message | DX = &msgnode | BX = &message |
| 7 | Set Error Address | BX:DX = &errorcode | - |
| 8 | Set Abort Address | BX:DX = &abortcode | - |
| 9 | Set Date and Time | BX = Julian date<br>DH = hours<br>DL = minutes<br>CH = seconds | - |
| 10 | Get Date and Time | - | BX = Julian Date<br>DH = hours<br>DL = minutes<br>CH = seconds<br>CL = tick count |
| 11 | Rebuild Disk Map | DL = drive (A=0) | AL = 0/-1 |
| 12 | Return Serial Nbr | - | BX = origin # (1.44: 0)<br>DX = unit # (1.44: 0,<br>later: release)<br>CH = 0x80 (priv)<br>CL = 0x13 vers'n |
| 13 | Set Compatability | DL = compatflags | - |
| 14 | Log-On/Log-Off | DX = 0FFFFH (off)<br>DH = -1/drive (on)<br>DL = user nbr (on) | AL = 0/-1 |
| 15 | Load File | (not supported) | AL = 0 |
| 16 | Activate Do-File | DS:DX = &FCB | AL = 0/-1 |
| 17 | Dis/Enable Autoload | DL = 0 (disable)<br>DL = 1 (enable) | - |
| 18 | Send Command Line | DSLDX = &buffer | - |
| 19 | Get Alloc Info | DL = drive (0=A) | AL = block size<br>CL = dir blocks<br>DX = free blocks<br>BX = tot. blocks |
| 20 | Get Physical Info | DL = drive (0=A) | AL = sector size<br>CX = res. tracks<br>DX = tot. tracks<br>BX = sectors/trk |
| 21 | Get/Set Drv Status | DL = drive (0=A)<br>DH = 0 (set R/W)<br>DH = 1 (set R/O)<br>DH = -1 (get) | AL = 0/-1<br>BL = -1 if ready<br>BH = -1 if R/O |
| 22 | Phys. Disk Access | DS:DX = &PDR | AL = 0/-1 |
| 23 | Set Buffer Params | DH = # of buffers<br>DL = buffer size | - |
| 24 | Get Buffer Params | - | AL = mem. size<br>BH = # buffers<br>BL = buffer size |
| 25 | Lock/Unlock Drive | DL = drive (0=A)<br>DH = 0 (unlock)<br>DH = -1 (lock) | AL = 0/-1 |
| 26 | Flush/Free Buffers | DL = drive (0=A)<br>DH = subfunctions | - |
| 27 | Get/Set Print Mode | DL = print mode<br>DH = printer/queue<br>CH = spool drive | AL = spool drive<br>BH = prntr/queue<br>BL = print mode |
| 28 | Signal End-of-Print | - | - |
| 29 | Get/Set Despool Mod | DL = despool mode<br>DH = queue assgnmt<br>CH = printer | AL = 0/-1 |
| 30 | Queue a Print File | DS:DX = &FCB<br>BH = print queue<br>BL = user#/delete | AL = 0/-1 |
| 31 | Flush List Buffer | - | - |
| 32 | Network List Out | DL = char | - |
| 33 | Remote Console I/O | DL = 0/char<br>DH = -1 to attach | AL = 0/1/-1 |
| 34 | Get Comm Status | DH = channel/rmt | AL = 0/-1 |
| 35 | Comm Channel Input | DH = channel/rmt | AL = char |
| 36 | Comm Channel Output | DH = channel/rmt<br>DL = char | - |
| 37 | Set Comm Baud Rate | DH = channel/rmt<br>DL = baudrate | - |
| 38 | Get Comm Baud Rate | DH = channel/rmt | AL = baudrate |
| 39 | Set Modem Controls | DH = channel/rmt<br>DL = vector | - |
| 40 | Get Modem Status | DH = channel/rmt | AL = vector |
| 41 | User-Defined Fcn | CH = net routing<br>BX & DX userdef | AL,BX-DX userdef |
| 42 | Reorg Disk Dir | DL = drive (0=A) | AL = 0/-1 |
| 44 | Open File (sharing) | CH = sharing vector<br>DX = &FCB<br>BL = 0/1/-1 | AL = 0/-1 |
| 45 | Make File (sharing) | CH = sharing vector<br>DX = &FCB | AL = 0/-1 |
| 46 | Lock Region | DX = &FCB<br>DMA = offset, length | AL = 0/-1 |
| 47 | Unlock Region | DX = &FCB<br>DMA = offset, length | AL = 0/-1 |
| 48 | Set File Length | DX = &FCB<br>DMA = length | AL = 0/-1 |
| 49 | Return File Length | DX = &FCB | AL = 0/-1<br>DMA = length |

> **Update (TurboDOS 1.43 release bulletin):** T-functions 44-49 support TurboDOS/PC file sharing and are not recommended for application programs.

> **Update (TurboDOS86):** The functions of the FATDIR module, called through T-function 41, are listed under "FATDIR Module" in Chapter 5.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
