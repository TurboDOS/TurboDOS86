[TurboDOS 1.4 Z80 Implementor's Guide](README.md)

# Appendix A: Sample Driver Source Listings

The remainder of this document consists of assembler source listings of actual drivers. The listings comprise the drivers for a networking TurboDOS system. The master processor is an S-100 single board computer, which incorporates 128K of banked memory, a floppy disk controller (supporting both 5" and 8" drivers), and a pair of RS232 serial ports on-board. The master also has a hard disk controller board connected to a pair of winchester drives. The slave processors are S-100 single-board computers with 128K of banked memory and a pair of RS232 serial ports.

The listings appear in the following order:

| Module | Description |
|---|---|
| EQUATE | common symbolic equates |
| MPBMAS | master bootstrap driver |
| NITMAS | master driver initialization |
| INTMAS | master interrupt handler |
| BNKMAS | master bank-select driver |
| CON192 | serial console driver, 19.2KB |
| LSTCTS | serial printer driver, CTS |
| LSTETX | serial printer driver, ETX/ACK |
| LSTXON | serial printer driver, XON/XOFF |
| SPDMAS | master serial/parallel driver |
| RTCMAS | master clock driver |
| DSKFDC | master floppy disk driver |
| DSTFDC | DSTs for 5" and 8" floppy disks |
| DSKHDC | Winchester hard disk driver |
| MCDMAS | master circuit driver |
| NITSLV | slave driver initialization |
| BNKSLV | slave bank-select driver |
| SCDSLV | slave circuit driver |
| RTCSLV | slave clock driver |
| SPDSLV | slave serial/parallel driver |
| SLVRES | general slave-reset subroutine |

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
