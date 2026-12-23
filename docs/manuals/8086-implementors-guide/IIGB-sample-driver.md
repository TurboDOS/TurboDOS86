[TurboDOS 1.4 8086 Implementor's Guide](README.md)

# Appendix B: Sample Driver

### SAMPLE DRIVER SOURCE LISTINGS

The remainder of this document consists of assembler source listings of actual drivers. The listings comprise the drivers for a working TurboDOS system for the IBM Personal Computer with 256K of RAM.

The listings appear in the following order:

| Module | Description |
|---|---|
| DREQUATE | common symbolic equates |
| MPBIPC | IBM PC bootstrap driver |
| NITIPC | IBM PC driver initialization |
| CONIPC | IBM PC TTY-mode console driver |
| LSTPPA | IBM PC parallel printer driver |
| LSTACA | IBM PC serial printer driver |
| RTCIPC | IBM PC real-time clock driver |
| DSKIPC | IBM PC floppy disk driver |
| MSTIPC | IBM PC memory spec table (256K) |

Network circuit drivers will be furnished in the next edition of this document. In the meantime, refer to the _Z80 Implementor's Guide_ for circuit driver examples.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
