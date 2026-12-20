# TurboDOS 86 SMP / V86 (8 CPUs, 1 MB/CPU, virtio-net + virtio-blk + virtio-serial)

Pure **TurboDOS `TASM.CMD` + `PACKAGE.CMD` + `TLINK.CMD`** multi-CPU TurboDOS 86
1.43 system running inside a single SMP QEMU VM (`-smp 8`):

- **CPU 0 (BSP)**: runs `OSMAST*.SYS` (`~474 KB` RAM) with:
  - Circuit 01 (`CKTDRA`): `CKTVIO` (**virtio-net** → `tdfsd` Linux filesystem)
  - Circuit 02 (`CKTDRB`): `CKTSMPM` (shared-memory SPSC rings → AP `1..7`)
  - Local disk (`DSKDRA`): `DSKVIO` (**virtio-blk**, RomWBW `wbw_hd1k` slices `0..3`)
  - Multiport console (`VSERSMP`): above-1 MB unreal-mode **virtio-serial-pci** → AP `CONSMP` rings
  - `NMBSVC = 7` (one dedicated BSP server process per AP slave)
- **CPU 1..7 (APs)**: run `OSSLAV*.SYS` in **Virtual 8086 mode (`VM=1`, `IOPL=3`,
  `CR4.VME=1`)** with per-CPU paging (`CR3`), **blocked TSS IOPB (`0xFF`)**,
  `CONSMP` virtual consoles, and **`~958 KB` private RAM** each.

No NASM, gcc, or external assembler is used — all **18 modules** build directly
with TurboDOS 86's own `TASM.CMD`, `PACKAGE.CMD`, and `TLINK.CMD`.

- **Quick commands & reference**: [CHEATSHEET.md](file:///home/jrl/src/turbodos-lab/smp/CHEATSHEET.md)
- **Architecture & roadmap**: [ARCHITECTURE.md](file:///home/jrl/src/turbodos-lab/smp/ARCHITECTURE.md)

## Quick Start

```bash
./lab build smp          # builds smp.img, smp-sa.img, smp-hd.img, SMPLIST/SMPRESET
./lab smp                # network-first: A:-J: tdfsd, K:-N: local virtio-blk
./lab smp-sa             # standalone:    A:-D: local virtio-blk, E:-J: tdfsd Linux
```

Connect to any CPU console over TCP:
- **BSP (`COM1`)**: `telnet 127.0.0.1 2351`
- **AP `1..7` (`virtio-serial`)**: `telnet 127.0.0.1 2352` .. `2358`

## Utilities

- **`SMPLIST.CMD`** (runs on BSP or any AP): live table of `STATE`, `NODE`, `COM`, `TICKS`, `AP_RX`, `AP_TX`, `BSP_TX`, `BSP_RX` for all APs.
- **`SMPRESET.CMD <1..7>`** (runs on BSP): hot-resets a single hung AP (directed `INIT–SIPI–SIPI`, clears rings/status, restores pristine `OSSLAVES.SYS` from `0x001E8000`) without affecting any other CPU.

## Files

| File | Description |
|---|---|
| `BOOTSEC.A` | 512-byte floppy boot sector (`TLINK "HB"`). Loads `SMPMAIN.SYS` to `0x6000:0000`. |
| `SMPMAIN.A` | BSP startup, Fast A20, unreal mode, INIT–SIPI–SIPI, `TRMP0` (`0x0009F000`), `MON32` (`0x00100000`, `CR4.VME=1`, blocked IOPB `0xFF`, `reset_slot`), pristine `OSSLAVES.SYS` stash (`0x001E8000`). |
| `NITSMM.A` | BSP init (50 Hz PIT tick; calls `DSKINA#`, `VSERIN#`, `CKTINA#`, `CKTINB#`). |
| `MSTSMM.A` | BSP `MEMTBL`: `0x0050–0x7700` (~474 KB RAM, below `DSKVIO` `0x77000–0x7FFFF`). |
| `CKTSMPM.A` | BSP master-side SPSC ring driver (`CKTINB`/`CKTDRB`, `0x8000:0000`). |
| `DSKVIO.A` | BSP legacy `virtio-blk-pci` driver (`DSKDRA`) for RomWBW `wbw_hd1k` slices `0..3`. |
| `VSERSMP.A` | BSP above-1 MB unreal-mode legacy `virtio-serial-pci` multiport driver (`0x00150000+`). |
| `OSMASTRS.GEN` / `.PAR` | Network-first BSP master (`A:`–`J:` `tdfsd`, `K:`–`N:` `virtio-blk`, `NMBSVC = 7`). |
| `OSMASTSA.PAR` | Standalone BSP master (`A:`–`D:` `virtio-blk`, `E:`–`J:` `tdfsd` Linux, `NMBSVC = 7`). |
| `MSTSMP.A` | AP slave `MEMTBL`: `0x0050–0xF000` (~958 KB private RAM). |
| `NITSMP.A` | AP init (IVT vector `0x08`, 50 Hz heartbeat tick in IPC status table). |
| `CKTSMP.A` | AP SPSC ring driver (`0xF000:0000`, node `0x0200 + k`, status counters). |
| `CONSMP.A` | AP virtual console ring driver (`0xF000:7400–7AFF`, zero UART I/O). |
| `OSSLAVES.GEN` / `.PAR` | Network-first AP slave (`CONSMP`, `A:`–`N:` via BSP `0x0200`). |
| `OSSLAVSA.PAR` | Standalone AP slave (`CONSMP`, `A:`–`D:` local via BSP, `E:`–`J:` Linux via BSP). |
| `SMPLIST.A` | Pure-TASM status utility (`SMPLIST.CMD`). |
| `SMPRESET.A` | Pure-TASM AP hot-reset utility (`SMPRESET.CMD <1..7>`). |
| `build.sh` | Builds all 18 modules, `smp.img`, `smp-sa.img`, `SMPLIST.CMD`, and `SMPRESET.CMD`. |
