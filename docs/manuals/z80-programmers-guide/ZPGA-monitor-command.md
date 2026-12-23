[TurboDOS 1.4 Z80 Programmer's Guide](README.md)

# Appendix A: MONITOR Command

The MONITOR command provides various facilities under Z80 TurboDOS useful to programmers who have the need to debug or patch programs and files.

**Syntax**

```
MONITOR
```

### Explanation

The MONITOR command operates in an interactive mode. You are prompted by an asterisk * to enter a series of directives from the console. The Q directive (quit) terminates the MONITOR command.

In the directive descriptions that follow, all addresses and other numeric arguments are in hexadecimal, and all file names ("fn") are entered as {d:}filename{.typ}:

**Directives**

| Directive | Explanation |
|---|---|
| C v1,v2 | Calculates the sum and diference of two hex values. |
| D a1,a2 | Dumps the area of memory between the two given addresses in hex. Pause with space, resume with RETURN. |
| E a | Examines memory starting at the given address. You may substitute a new hex value for each displayed byte of memory. Enter space or RE-<br>TURN to go on to the next byte, or ESC to exit examine mode. |

**Directives**

| Directive | Explanation |
|---|---|
| F a1,a2{,v{,r}} | Fills the area of memory between the two given addresses with the given value v (or 0 if no value is given). If a repetition factor r is given, the operation is repeated r times (useful with some PROM programmers). |
| G a | Goes (jumps) to the instruction at the given address. |
| H | Help menu is displayed, listing all MONITOR directives. |
| I p | Inputs a byte from I/O port p and displays its hex value. |
| L fn {a} | Loads the named file into memory starting at the given address (or 0100H if no address is given). |
| M a1,a2,a3{,r} | Moves the block of memory between a1 and a2 into the area starting at a3. If a repetition factor r is given, the operation is repeated r times (useful with some PROM programmers). |
| O p,v | Outputs the hex value v to<br>I/O port p. |
| P a | Puts succeeding typed ASCII data into memory starting at the given address. Terminate by typing CTRL-D (ASCII EOT). |

**Directives**

| Directive | Explanation |
|---|---|
| Q | Quits the monitor command. |
| R a1,a2 | RAM area between a1 and a2 is tested, and memory errors are diagnosed. Typing ESC aborts the test early. |
| S fn {a1,a2} | Saves the area of memory between the given addresses in the named file. If no memory addresses are given, then the bounds from the last L (load) directive are used. |
| T a1,a2 | Types the area of memory between the given addresses in<br>ASCII. Pause with space, resume with RETURN. |
| V a1,a2,a3 | Verifies that the block of memory from a1 to a2 is identical to the area starting at a3. Any descrepancies are diagnosed. |
| W v1,...,vN | Scans all of memory for occurrences of the given byte string, and displays Where each occurrence is found. |
| Y | Displays the highest available address in memory (below<br>TurboDOS and the MONITOR command code). |

**Examples**

```
0A}MONITOR
TurboDOS Monitor -- Copyright etc.
* Y
E7FF
* C_E7FF_100
E8FF E6FF
* F_100,E7FF,E5
* D_100,11F
0100 E5 E5 E5 E5 E5 E5 E5 E5 E5 E5 etc.
0110 E5 E5 E5 E5 E5 E5 E5 E5 E5 E5 etc.
* Q
0A}
```

---

_Copyright 1984 Software 2000, Inc. All rights reserved._

_Second Edition © 2026 Lodden Services, LLC. Not an original Software 2000 publication._
