[TurboDOS 1.4 Z80 Programmer's Guide](README.md)

# Appendix D: Application Notes

### Access Manager

Digital Research's Access Manager package runs under TurboDOS versions 1.40 and later. The modules MPMSUP and QUEMGR must be included in the system generation. In addition, certain special procedures must be followed.

The 8080 Access Manager background server is distributed in page-relocatable form as the file AM80.PRL. TurboDOS requires that it must be converted to an executable .COM file. We have included a utility PRLTOCOM.COM that converts programs from .PRL to .COM format. To create AM80.COM from AM80.PRL, do this:

```
0A}PRLTOCOM_AM80
Conversion complete.
0A}
```

Several queues must be created before AM80 is run: a common queue AM80 and some number of user queues AM8USR1 through AM8USRn. We have included another utility AM80INIT.COM for this purpose. To start up Access Manager for a five-user configuration, do this:

```
0A}AM80INIT_5
Queues created.
0A}AM80
```

One problem is that AM80 does not provide any means of terminating itself. Since AM80 keeps queues open, it interferes with the use of the BUFFERS and CHANGE commands. One solution is to run AM80 in a slave, and to intentionally reset (crash) the slave when AM80 is no longer wanted. Even then, it may be necessary to manually delete the FIFOs if they were non-empty when AM80 was terminated.

The QUEMGR module of TurboDOS contains a patchable symbol QUEDLY that determines the delay interval (in "ticks") between sampling of queues when they have become empty or full. QUEDLY defaults to zero (no delay). If an RTC driver is available, QUEDLY should be patched to the largest value that provides satisfactory performance. This will reduce dispatch overhead and network traffic load.

### WordStar

MicroPro's WordStar word processing package runs under TurboDOS versions 1.30 and later without modification. Operation in banked- memory systems is particularly attractive, since WordStar works best with lots of TPA.

Concurrent editing and printing works best with spooled printing. The Attention/CTRL-L sequence is useful for initiating de-spooled printing without having to exit WordStar.

Since WordStar calls the MP/M Delay function (C-function 141) which is supported by the TurboDOS MPMSUP module, it is essential to include either an RTC driver or RTCNUL in the system generation; otherwise, WordStar will hang.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
