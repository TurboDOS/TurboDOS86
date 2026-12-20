# TurboDOS 86 SMP / V86 Cheatsheet

Quick reference for building, booting, connecting to, and managing the 8-CPU
(`BSP` + `AP 1..7`) TurboDOS 86 SMP/V86 system.

- Full internals: [ARCHITECTURE.md](file:///home/jrl/src/turbodos-lab/smp/ARCHITECTURE.md)
- Overview: [README.md](file:///home/jrl/src/turbodos-lab/smp/README.md)

---

## Build

```bash
./lab build smp          # builds smp.img, smp-sa.img, smp-hd.img,
                         # SMPLIST.CMD, and SMPRESET.CMD (100% pure TASM)
```

Outputs:
- `images/smp.img` — network-first (`A:`–`J:` `tdfsd`, `K:`–`N:` local `virtio-blk`)
- `images/smp-sa.img` — standalone (`A:`–`D:` local `virtio-blk`, `E:`–`J:` `tdfsd`)
- `images/smp-hd.img` — RomWBW `wbw_hd1k` disk seeded with all 8086 `.CMD` tools
- `drives/A/SMPLIST.CMD` & `drives/A/SMPRESET.CMD` (marked global `0x10`)

---

## Boot

```bash
./lab smp                # 8 CPUs, network-first (tdfsd on A:-J:, hd1k on K:-N:)
./lab smp-sa             # 8 CPUs, standalone   (hd1k on A:-D:, tdfsd on E:-J:)
```

Optional environment overrides:

| Variable | Default | Purpose |
|---|---|---|
| `SMP_CPUS` | `8` | Total CPUs (`1` BSP + `1..7` APs) |
| `SMP_HD` | `images/z80-base.img` (`smp`) / `images/smp-hd.img` (`smp-sa`) | RomWBW `wbw_hd1k` backing image (`snapshot=on`) |
| `SMP_CONSOLE_BASE` | `2350` | TCP port base (`BSP = +1`, `AP k = +1+k`) |
| `SMP_NET_PORT` | `TDFSD_ETHER + 110` | Local UDP port for `virtio-net` |

Example — boot 4 CPUs with a custom disk image:
```bash
SMP_CPUS=4 SMP_HD=state/my-hd.img ./lab smp-sa
```

---

## Consoles (TCP)

| CPU | Node | Transport | Default Port | Connect |
|---|---|---|---|---|
| CPU 0 (BSP) | `0200` | `COM1` (`0x3F8`) | `2351` | `telnet 127.0.0.1 2351` |
| CPU 1 (AP 1) | `0201` | `virtio-serial nr=1` (`CONSMP`) | `2352` | `telnet 127.0.0.1 2352` |
| CPU 2 (AP 2) | `0202` | `virtio-serial nr=2` (`CONSMP`) | `2353` | `telnet 127.0.0.1 2353` |
| CPU 3 (AP 3) | `0203` | `virtio-serial nr=3` (`CONSMP`) | `2354` | `telnet 127.0.0.1 2354` |
| CPU 4 (AP 4) | `0204` | `virtio-serial nr=4` (`CONSMP`) | `2355` | `telnet 127.0.0.1 2355` |
| CPU 5 (AP 5) | `0205` | `virtio-serial nr=5` (`CONSMP`) | `2356` | `telnet 127.0.0.1 2356` |
| CPU 6 (AP 6) | `0206` | `virtio-serial nr=6` (`CONSMP`) | `2357` | `telnet 127.0.0.1 2357` |
| CPU 7 (AP 7) | `0207` | `virtio-serial nr=7` (`CONSMP`) | `2358` | `telnet 127.0.0.1 2358` |

---

## Drive Maps

| Drives | `./lab smp` (network-first) | `./lab smp-sa` (standalone) |
|---|---|---|
| `A:`–`D:` | `tdfsd` Linux `drives/A`–`D` (`virtio-net`) | Local `virtio-blk` RomWBW `hd1k` slices `0..3` |
| `E:`–`J:` | `tdfsd` Linux `drives/E`–`J` (`virtio-net`) | `tdfsd` Linux `drives/A`–`F` (`virtio-net`) |
| `K:`–`N:` | Local `virtio-blk` RomWBW `hd1k` slices `0..3` | Unassigned |
| `O:`–`P:` | Unassigned | Unassigned |

Every AP (`0201`–`0207`) sees the exact same drive map transparently through
the BSP master (`CKTSMP` → `CKTSMPM` → `NETFWD`).

---

## Everyday Commands (Inside TurboDOS)

### Inspect all APs (works on BSP or any AP)
```text
0A}SMPLIST
AP  STATE  NODE  COM   TICKS  AP_RX  AP_TX  BSP_TX  BSP_RX
--  -----  ----  ----  -----  -----  -----  ------  ------
1   UP     0201  02F8     27     14     11      14      11
2   UP     0202  03E8     28      3      3       3       3
3   UP     0203  02E8     29      3      3       3       3
```

### Hot-reset a single hung AP (run on BSP)
```text
0A}SMPRESET 3
AP reset sent (INIT-SIPI-SIPI).
```
Halts AP 3, clears its status/SPSC/`CONSMP` rings, restores pristine
`OSSLAVES.SYS` from `0x001E8000`, and reboots it to a fresh `0A}` without
affecting the BSP or any other AP.

### Copy files between Linux (`tdfsd`) and local `hd1k` disk
In **standalone** mode (`./lab smp-sa`):
```text
0A}DIR E:                ; list Linux drives/A
0A}DIR F:                ; list Linux drives/B
0A}COPY E:MYAPP.CMD A:   ; Linux -> local virtio-blk slice 0
0A}COPY B:WORK.TXT F:    ; local virtio-blk slice 1 -> Linux drives/B
```

In **network** mode (`./lab smp`):
```text
0A}DIR K:                ; list local virtio-blk slice 0
0A}COPY A:MYAPP.CMD K:   ; Linux drives/A -> local virtio-blk slice 0
```

---

## Key Addresses (Quick Debug Reference)

| Physical Address | What's There |
|---|---|
| `0x00077000–0x0007FFFF` | `DSKVIO` (`virtio-blk`) queue + buffer (36 KB) |
| `0x00080000–0x00087FFF` | Shared IPC (BSP `0x8000:0000`, AP `0xF000:0000`) |
| `0x00080006` | `ap_count` (`WORD`) |
| `0x0008001C` | `reset_slot` (`WORD`, used by `SMPRESET`) |
| `0x00080020 + k*64` | `MON32` slot table (byte `+0` = APIC ID) |
| `0x00080240 + (k-1)*16` | TurboDOS AP status table (`SMPLIST`) |
| `0x00080400 + (k-1)*0x1000` | AP *k* SPSC RX/TX rings (2 KB each) |
| `0x00087400 + (k-1)*0x100` | AP *k* `CONSMP` `IN`/`OUT` rings (64 B FIFOs) |
| `0x00088000–0x0009E7FF` | `CKTVIO` (`virtio-net`) rings & buffers |
| `0x0009F000` | `TRMP0` AP trampoline (SIPI vector `0x9F`) |
| `0x00100000` | `MON32` 32-bit V86 monitor (`CR4.VME=1`, blocked IOPB) |
| `0x00150000–0x001DFFFF` | `VSERSMP` (`virtio-serial`) queues `0..17` (32 KB each) |
| `0x001E0000–0x001E07FF` | `VSERSMP` control & RX/TX buffers |
| `0x001E8000–0x001EDFFF` | Pristine `OSSLAVES.SYS` backup for `SMPRESET` |
| `0x00200000 + (k-1)*0x100000` | AP *k* private 1 MB slice (`AP_SLOT` at `+0x04F0`) |

---

## Troubleshooting

- **AP console blank or silent**: Confirm you connected to the right TCP port
  (`2351` = BSP, `2352..2358` = AP `1..7`) and run `SMPLIST` on BSP to confirm
  all APs show `UP` with climbing `TICKS`.
- **Linux drives (`E:`–`J:` in `smp-sa`, `A:`–`J:` in `smp`) not answering**:
  Check `tdfsd` is running on `$TDFSD_ETHER` (`./lab status` or `./lab log tdfsd`).
- **One AP is hung**: Run `SMPRESET <1..7>` on the BSP console to reboot just
  that AP.
- **Changes to `smp-hd.img` aren't persisting**: `./lab smp` / `./lab smp-sa`
  pass `snapshot=on` by default so your base image stays clean.
