#!/bin/bash
# Sample: Standalone 8-CPU TurboDOS 86 SMP/V86 with optional tdfsd Linux access.
#   A:-D: = local virtio-blk RomWBW wbw_hd1k slices 0..3 (boots WITHOUT tdfsd!)
#   E:-J: = tdfsd Linux drives/A-F over virtio-net (CKTVIO) when tdfsd is running
#   Consoles: BSP=127.0.0.1:2351, AP1..AP7=127.0.0.1:2352..2358 (virtio-serial)
set -euo pipefail

IMG=${SMP_IMG:-smp-sa.img}
HD=${SMP_HD:-smp-hd.img}
CPUS=${SMP_CPUS:-8}
BIND=${BIND:-127.0.0.1}
BASE=${SMP_CONSOLE_BASE:-2350}
TDFSD_ETHER=${TDFSD_ETHER:-7011}
NET_PORT=${SMP_NET_PORT:-$((TDFSD_ETHER + 110))}

APS=$((CPUS - 1))
[ "$APS" -gt 7 ] && APS=7

ARGS=(
    -machine pc -m 16 -smp "$CPUS" -display none
    -drive "file=$IMG,format=raw,if=floppy,snapshot=on" -boot a
    -drive "file=$HD,format=raw,if=none,id=hd0,snapshot=on"
    -device "virtio-blk-pci,drive=hd0,disable-modern=on"
    -netdev "dgram,id=n0,local.type=inet,local.host=127.0.0.1,local.port=$NET_PORT,remote.type=inet,remote.host=127.0.0.1,remote.port=$TDFSD_ETHER"
    -device "virtio-net-pci,netdev=n0,disable-modern=on,mac=52:54:00:00:09:01"
    -serial "telnet:$BIND:$((BASE + 1)),server=on,wait=off"
)

if [ "$APS" -ge 1 ]; then
    ARGS+=(-device "virtio-serial-pci,id=vs0,disable-modern=on,max_ports=8")
    for p in $(seq 1 "$APS"); do
        ARGS+=(
            -chardev "socket,id=ap$p,host=$BIND,port=$((BASE + 1 + p)),server=on,wait=off,telnet=on"
            -device "virtserialport,bus=vs0.0,nr=$p,chardev=ap$p,name=ap$p"
        )
    done
fi

echo "Booting standalone SMP TurboDOS 86 ($CPUS CPUs, img=$IMG)"
echo "  virtio-blk: $HD (drives A:-D:, snapshot)"
echo "  tdfsd UDP:  127.0.0.1:$TDFSD_ETHER (drives E:-J: Linux access via virtio-net)"
echo "  Consoles: BSP=:$((BASE + 1)) AP1..AP$APS=:$((BASE + 2))..:$((BASE + 1 + APS))"
exec qemu-system-i386 "${ARGS[@]}"
