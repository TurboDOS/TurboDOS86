[TurboDOS 1.4 Z80 Implementor's Guide](README.md)

# Appendix B: Min-eZ eZ80F91 Port and Drivers

> **Update (TurboDOS 1.45):** This appendix describes the drivers and systems for the Min-eZ V1.1M (eZ80F91) in the directory `Min-Ez/` of the repository TurboDOS_Z80. Its README.md has the details. The systems MINEZSGL, MINEZNET and MINEZBNK of release 1.44 are gone.

## Hardware Overview

The Min-eZ V1.1M is a single-board computer with an eZ80F91 processor at 50 MHz. TurboDOS runs in the Z80 mode of the processor, and the drivers use its 24-bit instructions to reach the rest of the memory.

| Resource | Address / Interface | TurboDOS Role |
|---|---|---|
| External SRAM | From `20,0000h`, 2 MB (512 KB to 4 MB) | Bank 0 at `20,0000h`: TurboDOS. Last 64 KB: programs. Between them: CP/M's RAM disk, drive `A:` |
| Internal SRAM | `FF,E000h-FF,FFFFh` (8 KB) | Common memory `E000h-FFFFh` |
| Internal flash | 224 KB of it | ROM disk, drive `B:`, read-only |
| microSD card | SPI | CP/M partition, drive `C:`, and RomWBW hd1k slices, drives `J:`, `K:`, `L:` and `N:` |
| Parallel MRAM | `D0,0000h-EF,FFFFh` (2 MB) | Drive `M:` |
| UART0 | 115,200 bps, RTS/CTS | Console |
| UART1 | 460,800 bps | Circuit to tdfsd, or the console of a second session |
| Timer 1 and clock chip | On the processor | 60 Hz tick, date and time |

The BIOS of the board must place the external SRAM at `20,0000h`, as V1.4 does. The drive letters are those of CP/M on the same board.

## Driver Modules

Each type of device has its own driver, as Chapter 5 describes. The names start with EZ.

| Module | Function |
|---|---|
| EZCON | Console on UART0. A receive interrupt fills a buffer |
| EZRTC | Interrupt vectors, 60 Hz clock interrupt, start-up date and time from the clock chip |
| EZDSKRAM | RAM disk and MRAM |
| EZDSKROM | ROM disk |
| EZDSKSD | microSD card |
| EZDSKSF | Serial flash. In none of the systems, but ready to be added |
| EZMEMDSK | Routines that the memory disk drivers share. Not a driver |
| EZBNK | Bank-select driver |
| EZCKTU1 | Circuit driver for tdfsd on UART1 |
| EZCKTEMC, EZCONTEL | Circuit driver and Telnet console for Ethernet. They have not run on a board |
| EZNITSGL, EZNITNET, EZNITLDR | HDWNIT for the single-user system, the network system and the loader |
| EZBKMGR, EZBNK2 | Bank manager and bank driver without common memory. Programs get 63 KB |
| EZSES, EZTSL, EZCON2, EZATT, EZCONTBL | Several user sessions: the state of the user, a time slice, consoles, and consoles to attach to over the network |
| EZNITSES, EZNITATT | HDWNIT for the systems with sessions |

## Systems

| System | Contents | Link with |
|---|---|---|
| TDSGL | Single user, no network | `GEN TDSGL.SYS ;KE000;UF8D0` |
| TDBPI | One user, network to tdfsd on UART1 | `GEN TDBPI.SYS ;KE000;UF8D0` |
| TDMUL | Two sessions, on UART0 and UART1, no network | `GEN TDMUL.SYS` |
| TDATT | A terminal, the network, and four sessions to attach to with tdattach | `GEN TDATT.SYS` |
| TDLOAD | Loader, made from STDLOADR | `GEN TDLOAD.COM` |

BNKMGR provides LCLLOD, so these systems have no FASLOD, and BNKREQ takes the place of NETLOD.

## Starting from CP/M

TDLOAD is the standard TurboDOS loader. It is named TDLOAD because the CP/M of the board has an OSLOAD already. Without an argument it loads `M:TDSGL.SYS`:

```text
TDLOAD
TDLOAD M:TDBPI
TDLOAD C:TDSGL
```

The drive that the system is loaded from becomes the system disk. TDLOAD asks the BIOS for the size of the RAM disk, so files on `A:` are the same under CP/M and TurboDOS. Do not fill `A:` to the end under CP/M, because TurboDOS runs programs in the last 64 KB of the memory. RESET goes back to CP/M.

---

_© 2026 Lodden Services, LLC. Not an original Software 2000 publication._
