[TurboDOS 1.4 8086 Implementor's Guide](README.md)

# Appendix A: OTOASM Command

Some TurboDOS implementations require that a Z80 master processor download 8086-family slave processors. In writing the network circuit driver for the Z80 master processor, it is often necessary to embed a download bootstrap routine written in 8086 code. The utility program OTOASM.CMD is designed to simplify this process.

OTOASM converts an 8086 object file (type .O) produced by TASM into a Z80 source file (type .ASM) acceptable to either the PASM or M80 assemblers. The output file contains a sequence of data definition statements (.BYTE and .WORD, or DB and DW) representing 8086 machine-language.

**Syntax**

```
OTOASM  filename  {-M}
```

### Explanation

The "filename" argument must not have an explicit type, and specifies the name of both the input file "filename.O" and the output file "filename.ASM" to be used. The "-M" option causes the output to be formatted for the M80 assembler rather than the PASM assembler.

The input file (type .O) must not contain any relocatable tokens. Consequently, the 8086 source module (type .A) must define only absolute location counter values (LOC) and must make no external references (# suffix). Public symbols may be defined as long as they do not have relocatable values.

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
