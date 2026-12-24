[TurboDOS 1.4 Z80 Implementor's Guide](README.md)

# Appendix B: Min-eZ eZ80F91 Port and Drivers

> **Update (TurboDOS_Z80):** This appendix documents the Min-eZ V1.1M (eZ80F91 AcclaimPlus!) port and driver set in the `Min-Ez/` directory of the `TurboDOS_Z80` repository.

## Hardware Overview

The Min-eZ V1.1M is an eZ80F91 single-board computer running at 50 MHz with:

| Resource | Address / Interface | TurboDOS Role |
|---|---|---|
| External SRAM | `04,0000h–23,FFFFh` (2 MB) | Z80 Bank 0 OS (`MBASE = 04h`) / Bank 1 TPA (`MBASE = 05h`) |
| Internal GP SRAM | `FF,E000h–FF,FFFFh` (8 KB) | Common memory `E000h–FFFFh` (`RAM_CTL = 80h`, `GPRM_EN` only) |
| Parallel MRAM (`MDRIVE`) | `D0,0000h–EF,FFFFh` (2 MB, `CS2`) | Local non-volatile drive `A:` |
| `UART0` (CP2105) | Ports `0C0h–0C6h`, 115,200 8N1 RTS/CTS | Primary console (`CONEZ`) |
| `UART1` (CP2105) | Ports `0D0h–0D6h`, 460,800 8N1 | `tdfsd` network circuit (`CKTU1`) |
| Timer 1 & RTC | `065h–069h`, `0E0h–0EFh` | 60 Hz tick + BCD wall clock (`RTCEZ`) |
| Internal Flash | `00,0000h–00,7FFFh` | Untouched (`eZ_RESET` + CP/M 2.2) |

## Driver Modules

- **`MINEZ.INC`** — eZ80F91 internal I/O port equates (`IN0` / `OUT0`), `MDRIVE` geometry, and mixed-mode Z80/ADL macros (`JP_LIL`, `JP_SIS`, `CALL_IL`).
- **`CONEZ.MAC`** — Polled `UART0` console driver implementing `E=0` (1-byte look-ahead cache), `E=1` (`HALT` on idle when interrupts enabled), `E=2` (CTS-checked transmit), and `E=10`.
- **`RTCEZ.MAC`** — Enables mixed-memory mode (`STMIX` / `MADL = 1`), installs a 512-byte-aligned eZ80F91 IVT, runs the 60 Hz Timer 1 ISR in ADL mode (`RETI.L` exit), and seeds `RTCMGR` from the battery-backed RTC in BCD mode (avoiding AcclaimPlus! errata UP0139).
- **`DSKMRM.MAC`** — `MDRIVE` (`A:`) disk driver copying 128-byte sectors to/from `D0,0000h–EF,FFFFh` in ADL mode via `LDIR.LIL`, using CP/M 2.2-compatible 2 KB blocks.
- **`NITMEZ.MAC` / `NITNET.MAC` / `NITBNK.MAC`** — `HDWNIT` initialization routines for standalone `STDSINGL` (`MINEZSGL`), non-banked `STDMASTR` (`MINEZNET`), and banked `STDMASTR` (`MINEZBNK`).
- **`BNKEZ.MAC`** — Bank-select driver (`SELBNK` / `BNKINA`) switching `MBASE` (`04h`/`05h`) and `RAM_ADDR_U` in ADL mode while keeping the 8 KB internal GP SRAM mapped as common memory at `E000h–FFFFh` (`RAM_CTL = 80h`, `GPRM_EN` only; `ERAM_EN` must remain `0` so EMAC SRAM does not shadow `C000h–DFFFh`).
- **`CKTU1.MAC`** — Serial circuit driver over `UART1` (`460,800` bps via `CKTBRG = 7`, `RXSPIN = 35`) using `7Eh`/`7Dh` byte-stuffed framing, CRC-16, and piggybacked ACKs compatible with `tdfsd`.
- **`CKTEMAC.MAC` / `CONTEL.MAC`** — eZ80F91 EMAC + `KSZ8081MNX` ARP/IPv4/UDP circuit driver and TCP/Telnet console driver for boards with working Ethernet hardware.

## Configurations and Building

Three configurations are provided in `Min-Ez/`:

- **`MINEZSGL.GEN` / `MINEZSGL.PAR`** — Standalone `STDSINGL` with local `A:` (`MDRIVE`).
- **`MINEZNET.GEN` / `MINEZNET.PAR`** — Non-banked `STDMASTR` with local `A:` (`MDRIVE`) and remote `tdfsd` drives `B:`–`E:` (`A:`–`D:` on node `0101h`) via `CKTU1`.
- **`MINEZBNK.GEN` / `MINEZBNK.PAR`** — Banked `STDMASTR` + `BNKMGR` + `BNKREQ` + `BNKEZ`, expanding the User TPA in Bank 1 (`MBASE = 05h`) to ~56 KB (`0100h–DFFFh`) while keeping the OS in Bank 0 (`MBASE = 04h`) and `/?BANK?/` in 8 KB GP SRAM common (`E000h–FFFFh`). Link with `GEN MINEZBNK.SYS ;KE000;UF8D0` (omit `FASLOD`, as `BNKMGR` provides `LCLLOD`).

Build with `M80` and `GEN`:

```text
M80 =NITNET
M80 =RTCEZ
M80 =CONEZ
M80 =DSKMRM
M80 =CKTU1
GEN MINEZNET.SYS ;UF8D0
```

## Booting via CP/M 2.2

Because CP/M 2.2 maps the 8 KB internal GP SRAM at `04,E000h–04,FFFFh`, a transient RAM loader (`TDLOAD.COM`) must execute `DI`, set `RAM_ADDR_U = 0FFh` (`0B5h`) and `RAM_CTL = 40h` (`0B4h`, `GPRM_EN = 0`) before relocating the system image with `LDDR`, ensuring `E000h–FFFFh` stays backed by external SRAM bank `04h` when TurboDOS starts.

---

_© 2026 Lodden Services, LLC. Not an original Software 2000 publication._
