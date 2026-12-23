[TurboDOS 1.4 8086 Programmer's Guide](README.md)

# Appendix E: C-Function Summary

| CL= | C-Function Name | Arguments Passed | Values Returned |
|---|---|---|---|
| 0 | System Reset | - | - |
| 1 | Console Input | - | AL = char |
| 2 | Console Output | DL = char | - |
| 3 | Raw Console Input | - | AL = char |
| 4 | Raw Console Output | DL = char | - |
| 5 | List Output | DL = char | - |
| 6 | Direct Console I/O | DL = -1 (inp/sta)<br>DL = -2 (status)<br>DL = -3 (input)<br>DL = char (output) | AL = 0/char<br>AL = 0/-1<br>AL = char<br>- |
| 7 | Get I/O Byte | - | AL = I/O byte |
| 8 | Set I/O Byte | DL = I/O byte | - |
| 9 | Print String | DS:DX = &string | - |
| 10 | Read Console Buffer | DS:DX = &buffer | - |
| 11 | Get Console Status | - | AL = 0/-1 |
| 12 | Return Version | - | BX = 0x0031<br>DX = net addr<br>ES = base of OS |
| 13 | Reset Disk System | - | - |
| 14 | Select Disk | DL = drive (0=A) | - |
| 15 | Open File | DS:DX = &FCB | AL = (-1 if err) |
| 16 | Close File | DS:DX = &FCB | AL = (-1 if err) |
| 17 | Search for First | DS:DX = &FCB | AL = (-1 if err) |
| 18 | Search for Next | - | AL = (-1 if err) |
| 19 | Delete File | DS:DX = &FCB | AL = (-1 if err) |
| 20 | Read Sequential | DS:DX = &FCB | AL = (NZ if err) |
| 21 | Write Sequential | DS:DX = &FCB | AL = (NZ if err) |
| 22 | Make File | DS:DX = &FCB | AL = (-1 if err) |
| 23 | Rename File | DS:DX = &FCB | AL = (-1 if err) |
| 24 | Return Login Vector | - | BX = vector |
| 25 | Return Current Disk | - | AL = drive (0=A) |
| 26 | Set DMA Address | DS:DX = &DMA | - |
| 27 | Get ALV Address | (not supported) | BX = 0 |
| 28 | Write Protect Disk | - | - |
| 29 | Get R/O Vector | - | BX = vector |
| 30 | Set File Attributes | DS:DX = &FCB | AL = (-1 if err) |
| 31 | Get DPB Address | - | BX = &DPB |
| 32 | Get/Set User Number | DL = -1<br>DL = user number | AL = user number<br>- |
| 33 | Read Random | DS:DX = &FCB | AL = (NZ if err) |
| 34 | Write Random | DS:DX = &FCB | AL = (NZ if err) |
| 35 | Compute File Size | DS:DX = &FCB | AL = (-1 if err) |
| 36 | Set Random Record | DS:DX = &FCB | - |
| 37 | Reset Drive | DX = vector | - |
| 40 | Write Random 0-Fill | DS:DX = &FCB | AL = (NZ if err) |
| 42 | Lock Record | DS:DX = &FCB | AL = (NZ if err) |
| 43 | Unlock Record | DS:DX = &FCB | AL = (NZ if err) |
| 44 | Set Multi-Sector Ct | DL = record count | AL = 0 |
| 46 | Get Disk Free Space | DL = drive (0=A) | AL = 0 |
| 47 | Chain to Program | (Cmd at 0x0080) | - |
| 50 | Direct BIOS Call | DS:DX = &BIOS Desc | AX = BX = return |
| 51 | Set DMA Base | DX = DMA base para | - |
| 52 | Get DMA Address | - | ES:BX = DMA addr |
| 53 | Alloc Max Memory | DS:DX = &MCB | AL = (-1 if err) |
| 54 | Alloc Abs Max Mem | DS:DX = &MCB | AL = (-1 if err) |
| 55 | Allocate Memory | DS:DX = &MCB | AL = (-1 if err) |
| 56 | Alloc Abs Memory | DS:DX = &MCB | AL = (-1 if err) |
| 57 | Free Memory | DS:DX = &MCB | AL = (-1 if err) |
| 58 | Free All Memory | - | - |
| 59 | Program Load | DS:DX = &FCB | BX = BP para/-1 |
| 102 | Read File Dates | DS:DX = &FCB | AL = (-1 if err)<br>FCB+28 = date/time |
| 104 | Set Date and Time | DS:DX = &DTP | - |
| 105 | Get Date and Time | DS:DX = &DTP | AL = seconds/BCD |
| 107 | Return Serial Nbr | DS:DX = &SN | - |
| 108 | Get/Set Return Code | DX = 0xFFFF<br>DX = retcode | BX = retcode<br>- |
| 110 | Get/Set Delimiter | DX = 0xFFFF<br>DL = delimiter | AL = delimiter<br>- |
| 111 | Print Block | DS:DX = &CCB | - |
| 112 | List Block | DS:DX = &CCB | - |
| 134 | Make Queue | DS:DX = &QD | AL = (NZ if err) |
| 135 | Open Queue | DS:DX = &QPB | AL = (NZ if err) |
| 136 | Delete Queue | DS:DX = &QPB | AL = (NZ if err) |
| 137 | Read Queue | DS:DX = &QPB | AL = (NZ if err) |
| 138 | Cond'l Read Queue | DS:DX = &QPB | AL = (NZ if err) |
| 139 | Write Queue | DS:DX = &QPB | AL = (NZ if err) |
| 140 | Cond'l Write Queue | DS:DX = &QPB | AL = (NZ if err) |
| 141 | Delay | DX = tick count | - |
| 142 | Dispatch | - | - |
| 143 | Terminate | - | - |
| 152 | Parse Filename | DS:DX = &PFCB | BX = 0 if EOL<br>-1 if error else &delim<br>DX = &delim |
| 153 | Get Console Number | - | AL = console no. |
| 155 | Get Date and Time | DS:DX = &DTP | - |
| 159 | Detach List Device | - | - |
| 160 | Set List | DL = list dev. no. | - |
| 161 | Cond'l Attach List | - | AL = 0 |

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
