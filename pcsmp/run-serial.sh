#!/bin/bash
# run-serial.sh - boot PC SMP with serial consoles in QEMU, no screen:
#   master (BSP)  COM1                  telnet 127.0.0.1 2351
#   AP 1..11      virtio-serial port n  telnet 127.0.0.1 2352..2362
#
# Usage:
#   pcsmp/run-serial.sh fat IMG   FAT16 disk from CONSOLE=serial mkfatimg.sh
#                                 (OSSLAVFC.SYS: A:-D: local, E:-J: tdfsd)
#   pcsmp/run-serial.sh pxe [HD]  PXE with bootsmc.0 (OSSLAVEC.SYS, which must
#                                 be in tdfsd's sysdir, and OSSLAVES.SYS on
#                                 its drive A:; A:-J: tdfsd); HD is an
#                                 optional disk with CP/M or FAT partitions
# Environment: CPUS (4), CPU (QEMU's -cpu, such as pentium), MEM (64), BIND (127.0.0.1), BASE (2350, the console
#   port base), TDFSD_ETHER (7011), NET_PORT (TDFSD_ETHER + 110), MAC (the card,
#   different for each VM on one tdfsd), TFTP (PXE directory, work/tftp-serial),
#   PEER (fat only: UDP port of a second host on the same network, such as
#   tests/netpeer.py; QEMU's own port for it is PEER_NET, PEER - 1),
#   TELNET (fat only: TCP port on BIND that QEMU forwards to port 23 of
#   TELNET_IP, 192.168.0.36, on the VM's network; nothing else gets out or in),
#   TELNET_PEER (with TELNET: UDP port of the peer that passes the frames
#   between the forwarding and the network; QEMU's own port is TELNET_PEER - 1),
#   FTP (with TELNET: TCP port on BIND that is forwarded to port 21),
#   FTP_DATA (with FTP, 50021: this port and the next are forwarded to the same
#   ones, the FTP line of TCPIP.CFG must have them),
#   SSH_PORT (with TELNET: TCP port on BIND that is forwarded to port 22),
#   MACHINE (more options of -machine; ",x-oem-id=REALPC": the ACPI tables do not
#   say that this is QEMU, as on a real PC),
#   HOSTPORT (path of a socket that is the other end of COM2, comm channel 1),
#   SNAPSHOT (on: what the machine writes to IMG is lost when QEMU ends),
#   QMP (path of a socket for QEMU's machine protocol), RAMFILE (path of a file
#   that holds the memory of the machine, to look at it from outside)
set -euo pipefail

PC=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
MODE=${1:-}; DISK=${2:-}
CPUS=${CPUS:-4}; MEM=${MEM:-64}; BIND=${BIND:-127.0.0.1}; BASE=${BASE:-2350}
TDFSD_ETHER=${TDFSD_ETHER:-7011}
NET_PORT=${NET_PORT:-$((TDFSD_ETHER + 110))}
LINK="local.type=inet,local.host=127.0.0.1,local.port=$NET_PORT,remote.type=inet,remote.host=127.0.0.1,remote.port=$TDFSD_ETHER"

APS=$((CPUS - 1)); [ "$APS" -le 11 ] || APS=11
ARGS=(-machine "pc${MACHINE:-}" -m "$MEM" -smp "$CPUS" -display none
      -serial "telnet:$BIND:$((BASE + 1)),server=on,wait=off")
[ -z "${CPU:-}" ] || ARGS+=(-cpu "$CPU")
if [ "$APS" -ge 1 ]; then
    ARGS+=(-device "virtio-serial-pci,id=vs0,disable-modern=on,max_ports=$((APS + 1))")
    for p in $(seq 1 "$APS"); do
        ARGS+=(-chardev "socket,id=ap$p,host=$BIND,port=$((BASE + 1 + p)),server=on,wait=off,telnet=on"
               -device "virtserialport,bus=vs0.0,nr=$p,chardev=ap$p,name=ap$p")
    done
fi
[ -z "${RAMFILE:-}" ] || ARGS+=(-object "memory-backend-file,id=ram0,size=${MEM}M,mem-path=$RAMFILE,share=on" -machine memory-backend=ram0)
[ -z "${HOSTPORT:-}" ] || ARGS+=(-chardev "socket,id=qga0,path=$HOSTPORT,server=on,wait=off" -device isa-serial,chardev=qga0)
[ -z "${QMP:-}" ] || ARGS+=(-qmp "unix:$QMP,server=on,wait=off")
[ -z "$DISK" ] || ARGS+=(-drive "file=$DISK,format=raw,if=ide,snapshot=${SNAPSHOT:-on}")

case $MODE in
    fat)
        [ -s "$DISK" ] || { echo "usage: $0 fat IMG" >&2; exit 1; }
        ARGS+=(-boot c -netdev "dgram,id=m0,$LINK")
        NIC=m0
        if [ -n "${PEER:-}${TELNET:-}" ]; then      # a hub: the card, tdfsd and the others
            NIC=hpn
            ARGS+=(-netdev hubport,id=hpn,hubid=0 -netdev hubport,id=hpm,hubid=0,netdev=m0)
        fi
        [ -z "${PEER:-}" ] ||
            ARGS+=(-netdev "dgram,id=p0,local.type=inet,local.host=127.0.0.1,local.port=${PEER_NET:-$((PEER - 1))},remote.type=inet,remote.host=127.0.0.1,remote.port=$PEER"
                   -netdev hubport,id=hpp,hubid=0,netdev=p0)
        # QEMU's user network answers TCP between other hosts with resets, so with
        # a peer that makes TCP connections it must be on a hub of its own
        HUB=0
        [ -z "${TELNET_PEER:-}" ] || { HUB=1
            ARGS+=(-netdev "dgram,id=q0,local.type=inet,local.host=127.0.0.1,local.port=$((TELNET_PEER - 1)),remote.type=inet,remote.host=127.0.0.1,remote.port=$TELNET_PEER"
                   -netdev hubport,id=hpq,hubid=1,netdev=q0); }
        MORE= IP=${TELNET_IP:-192.168.0.36} DATA=${FTP_DATA:-50021}
        [ -z "${FTP:-}" ] ||
            MORE=",hostfwd=tcp:$BIND:$FTP-$IP:21,hostfwd=tcp:$BIND:$DATA-$IP:$DATA,hostfwd=tcp:$BIND:$((DATA + 1))-$IP:$((DATA + 1))"
        [ -z "${SSH_PORT:-}" ] || MORE+=",hostfwd=tcp:$BIND:$SSH_PORT-$IP:22"
        [ -z "${TELNET:-}" ] ||
            ARGS+=(-netdev "user,id=t0,restrict=on,ipv6=off,net=192.168.0.0/24,host=192.168.0.2,dns=192.168.0.3,dhcpstart=192.168.0.200,hostfwd=tcp:$BIND:$TELNET-$IP:23$MORE"
                   -netdev hubport,id=hpt,hubid=$HUB,netdev=t0)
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
    *)  sed -n '2,24p' "$0" >&2; exit 1 ;;
esac

echo "Consoles: master telnet $BIND $((BASE + 1)), AP 1..$APS telnet $BIND $((BASE + 2))..$((BASE + 1 + APS))"
exec qemu-system-i386 "${ARGS[@]}"
