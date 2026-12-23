[TurboDOS 1.4 Z80 Programmer's Guide](README.md)

# Appendix B: C-Function Summary

| C = | C-Function Name | Arguments Passed | Values Returned |
|---|---|---|---|
| 0 | System Reset | - | - |
| 1 | Console Input | - | A = char |
| 2 | Console Output | E = char | - |
| 3 | Raw Console Input | - | A = char |
| 4 | Raw Console Output | E = char | - |
| 5 | List Output | E = char | - |
| 6 | Direct Console I/O | E = -1 (inp/sta)<br>E = -2 (status)<br>E = -3 (input)<br>E = char (output) | A = 0/char<br>A = 0/-1<br>A = char<br>- |
| 7 | Get I/O Byte | - | A = I/O byte |
| 8 | Set I/O Byte | E = I/O byte | - |
| 9 | Print String | DE = &string | - |
| 10 | Read Console Buffer | DE = &buffer | - |
| 11 | Get Console Status | - | A = 0/-1 |
| 12 | Return Version | - | HL = 0031H<br>DE = net addr |
| 13 | Reset Disk System | - | - |
| 14 | Select Disk | E = drive (0=A) | - |
| 15 | Open File | DE = &FCB | A = (-1 if err) |
| 16 | Close File | DE = &FCB | A = (-1 if err) |
| 17 | Search for First | DE = &FCB | A = (-1 if err) |
| 18 | Search for Next | - | A = (-1 if err) |
| 19 | Delete File | DE = &FCB | A = (-1 if err) |
| 20 | Read Sequential | DE = &FCB | A = (NZ if err) |
| 21 | Write Sequential | DE = &FCB | A = (NZ if err) |
| 22 | Make File | DE = &FCB | A = (-1 if err) |
| 23 | Rename File | DE = &FCB | A = (-1 if err) |
| 24 | Return Login Vector | - | HL = vector |
| 25 | Return Current Disk | - | A = drive (0=A) |
| 26 | Set DMA Address | DE = &DMA | - |
| 27 | Get ALV Address | (not supported) | HL = 0 |
| 28 | Write Protect Disk | - | - |
| 29 | Get R/O Vector | - | HL = vector |
| 30 | Set File Attributes | DE = &FCB | A = (-1 if err) |
| 31 | Get DPB Address | - | HL = &DPB |
| 32 | Get/Set User Number | E = -1<br>E = user number | A = user number<br>- |
| 33 | Read Random | DE = &FCB | A = (NZ if err) |
| 34 | Write Random | DE = &FCB | A = (NZ if err) |
| 35 | Compute File Size | DE = &FCB | A = (-1 if err) |
| 36 | Set Random Record | DE = &FCB | - |
| 37 | Reset Drive | DE = vector | - |
| 40 | Write Random 0-Fill | DE = &FCB | A = (NZ if err) |
| 42 | Lock Record | DE = &FCB | A = (NZ if err) |
| 43 | Unlock Record | DE = &FCB | A = (NZ if err) |
| 44 | Set Multi-Sector Ct | E = record count | A = 0 |
| 46 | Get Disk Free Space | E = drive (0=A) | A = 0 |
| 47 | Chain to Program | (Cmd at 0080H) | - |
| 104 | Set Date and Time | DE = &DTP | - |
| 105 | Get Date and Time | DE = &DTP | A = seconds/BCD |
| 107 | Return Serial Nbr | DE = &SN | - |
| 108 | Get/Set Return Code | DE = 0FFFFH<br>DE = retcode | HL = retcode<br>- |
| 110 | Get/Set Delimiter | DE = 0FFFFH<br>E = delimiter | A = delimiter<br>- |
| 111 | Print Block | DE = &CCB | - |
| 112 | List Block | DE = &CCB | - |
| 134 | Make Queue | DE = &QD | A = (NZ if err) |
| 135 | Open Queue | DE = &QPB | A = (NZ if err) |
| 136 | Delete Queue | DE = &QPB | A = (NZ if err) |
| 137 | Read Queue | DE = &QPB | A = (NZ if err) |
| 138 | Cond'l Read Queue | DE = &QPB | A = (NZ if err) |
| 139 | Write Queue | DE = &QPB | A = (NZ if err) |
| 140 | Cond'l Write Queue | DE = &QPB | A = (NZ if err) |
| 141 | Delay | DE = tick count | - |
| 142 | Dispatch | - | - |
| 143 | Terminate | - | - |
| 152 | Parse Filename | DE = &PFCB | HL = 0 if EOL<br>-1 if error else &delim<br>DE = &delim |
| 153 | Get Console Number | - | A = console no. |
| 155 | Get Date and Time | DE = &DTP | - |
| 159 | Detach List Device | - | - |
| 160 | Set List | E = list dev. no. | - |
| 161 | Cond'l Attach List | - | A = 0 |

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
