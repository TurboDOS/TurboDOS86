# Sample Setups: Standalone & Networked with `tdfsd`

These ready-to-use sample files demonstrate both 8-CPU TurboDOS 86 SMP/V86
configurations:

| File | Purpose |
|---|---|
| `tdfsd.conf.example` | Sample `tdfsd` config exposing Linux directories (`drives/A`–`J`) on UDP `:7011` |
| `run-network.sh` | Network-first setup (`smp.img`): `A:`–`J:` = `tdfsd`, `K:`–`N:` = local RomWBW `hd1k` |
| `run-standalone.sh` | Standalone setup (`smp-sa.img` + `smp-hd.img`): `A:`–`D:` = local RomWBW `hd1k`, `E:`–`J:` = `tdfsd` Linux access |

## 1. Network-first with `tdfsd`

```bash
# Terminal 1: start tdfsd
tdfsd -c smp/samples/tdfsd.conf.example

# Terminal 2: boot 8-CPU SMP TurboDOS 86
SMP_IMG=work/smpbuild/smp.img SMP_HD=images/smp-hd.img ./smp/samples/run-network.sh
```

## 2. Standalone (with `virtio-net` kept live for Linux file transfer)

```bash
# Works even with NO tdfsd running!
SMP_IMG=work/smpbuild/smp-sa.img SMP_HD=images/smp-hd.img ./smp/samples/run-standalone.sh

# Optionally start tdfsd in another terminal to access Linux drives E:-J:
tdfsd -c smp/samples/tdfsd.conf.example
```

Connect to consoles:
- BSP (`COM1`): `telnet 127.0.0.1 2351`
- AP `1..7` (`virtio-serial`): `telnet 127.0.0.1 2352` .. `2358`

Move files between Linux and the local RomWBW `hd1k` disk in standalone mode:
```text
0A}DIR E:                ; Linux drives/A over virtio-net
0A}COPY E:MYAPP.CMD A:   ; copy into local virtio-blk slice 0
```
