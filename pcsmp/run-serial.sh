#!/bin/bash
# run-serial.sh - boot PC SMP with serial consoles in QEMU, no screen:
#   master (BSP)  COM1                  telnet 127.0.0.1 2351
#   AP 1..11      virtio-serial port n  telnet 127.0.0.1 2352..2362
#
# Usage:
#   pcsmp/run-serial.sh fat IMG   FAT16 disk from CONSOLE=serial mkfatimg.sh
#                                 (OSSLAVFC.SYS: A:-D: local, E:-J: tdfsd)
#   pcsmp/run-serial.sh pxe [HD]  PXE with bootsmc.0 (OSSLAVEC.SYS, which must
#                                 be in tdfsd's sysdir: A:-J: tdfsd); HD is an
#                                 optional disk with CP/M or FAT partitions
# Environment: CPUS (4), MEM (64), BIND (127.0.0.1), BASE (2350, the console
#   port base), TDFSD_ETHER (7011), NET_PORT (TDFSD_ETHER + 110), MAC (the card,
#   different for each VM on one tdfsd), TFTP (PXE directory, work/tftp-serial),
#   PEER (fat only: UDP port of a second host on the same network, such as
#   tests/netpeer.py; QEMU's own port for it is PEER_NET, PEER - 1)
set -euo pipefail

PC=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
MODE=${1:-}; DISK=${2:-}
CPUS=${CPUS:-4}; MEM=${MEM:-64}; BIND=${BIND:-127.0.0.1}; BASE=${BASE:-2350}
TDFSD_ETHER=${TDFSD_ETHER:-7011}
NET_PORT=${NET_PORT:-$((TDFSD_ETHER + 110))}
LINK="local.type=inet,local.host=127.0.0.1,local.port=$NET_PORT,remote.type=inet,remote.host=127.0.0.1,remote.port=$TDFSD_ETHER"

APS=$((CPUS - 1)); [ "$APS" -le 11 ] || APS=11
ARGS=(-machine pc -m "$MEM" -smp "$CPUS" -display none
      -serial "telnet:$BIND:$((BASE + 1)),server=on,wait=off")
if [ "$APS" -ge 1 ]; then
    ARGS+=(-device "virtio-serial-pci,id=vs0,disable-modern=on,max_ports=$((APS + 1))")
    for p in $(seq 1 "$APS"); do
        ARGS+=(-chardev "socket,id=ap$p,host=$BIND,port=$((BASE + 1 + p)),server=on,wait=off,telnet=on"
               -device "virtserialport,bus=vs0.0,nr=$p,chardev=ap$p,name=ap$p")
    done
fi
[ -z "$DISK" ] || ARGS+=(-drive "file=$DISK,format=raw,if=ide,snapshot=on")

case $MODE in
    fat)
        [ -s "$DISK" ] || { echo "usage: $0 fat IMG" >&2; exit 1; }
        ARGS+=(-boot c -netdev "dgram,id=m0,$LINK")
        NIC=m0
        if [ -n "${PEER:-}" ]; then     # a hub: the card, tdfsd and the peer
            NIC=hpn
            ARGS+=(-netdev "dgram,id=p0,local.type=inet,local.host=127.0.0.1,local.port=${PEER_NET:-$((PEER - 1))},remote.type=inet,remote.host=127.0.0.1,remote.port=$PEER"
                   -netdev hubport,id=hpn,hubid=0 -netdev hubport,id=hpm,hubid=0,netdev=m0
                   -netdev hubport,id=hpp,hubid=0,netdev=p0)
        fi
        ARGS+=(-device "virtio-net-pci,netdev=$NIC,disable-modern=on,mac=${MAC:-52:54:00:12:34:5a}") ;;
    pxe)
        NBP=${NBP:-$PC/../work/pcsmpbuild/bootsmc.0}
        [ -s "$NBP" ] || { echo "missing $NBP: run pcsmp/build.sh" >&2; exit 1; }
        TFTP=${TFTP:-$PC/../work/tftp-serial}
        mkdir -p "$TFTP"; cp "$NBP" "$TFTP/bootsmc.0"
        printf '#!ipxe\nchain bootsmc.0\n' > "$TFTP/boot.ipxe"
        ARGS+=(-boot n -netdev "user,id=u0,tftp=$TFTP,bootfile=boot.ipxe" -netdev "dgram,id=m0,$LINK"
               -netdev hubport,id=hpu,hubid=0,netdev=u0 -netdev hubport,id=hpm,hubid=0,netdev=m0
               -netdev hubport,id=hpn,hubid=0 -device e1000e,netdev=hpn,mac=${MAC:-52:54:00:12:34:5b}) ;;
    *)  sed -n '2,15p' "$0" >&2; exit 1 ;;
esac

echo "Consoles: master telnet $BIND $((BASE + 1)), AP 1..$APS telnet $BIND $((BASE + 2))..$((BASE + 1 + APS))"
exec qemu-system-i386 "${ARGS[@]}"
