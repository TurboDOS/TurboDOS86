#!/bin/bash
# run-qemu.sh - Launch the TurboDOS 86 SMP Live Demo (.img or .iso) in QEMU.
#
# Usage:
#   ./live-demo/run-qemu.sh [img|iso] [--tdfsd [port]] [--telnet [port]] [--ssh [port]] [--cpus N] [--mem MB] [--snapshot]
#
# --telnet passes 127.0.0.1:port (default 2323) on to the Telnet server of the
# machine, port 23 of 192.168.0.36. It answers once "TCPIP TELNET.CFG" runs on
# an AP and A:\USERID.SYS has a user (README.md, "TCP/IP, Telnet and SSH").
# --ssh does the same for port 22, SSH and SFTP: 127.0.0.1:port (default 2222),
# once "TCPIPS SSH.CFG" runs.
# QEMU_ARGS: more arguments for QEMU.
set -euo pipefail

DEMO=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
REPO=$(cd "$DEMO/.." && pwd)
MODE="img"
TDFSD_PORT=""
TELNET_PORT=""
SSH_PORT=""
CPUS=4
MEM=64
SNAP=""

while [ $# -gt 0 ]; do
    case "$1" in
        img|iso) MODE="$1" ;;
        --tdfsd)
            if [ "${2:-}" != "" ] && [[ "${2:-}" =~ ^[0-9]+$ ]]; then
                TDFSD_PORT="$2"; shift
            else
                TDFSD_PORT="7011"
            fi ;;
        --telnet)
            if [[ "${2:-}" =~ ^[0-9]+$ ]]; then
                TELNET_PORT="$2"; shift
            else
                TELNET_PORT="2323"
            fi ;;
        --ssh)
            if [[ "${2:-}" =~ ^[0-9]+$ ]]; then
                SSH_PORT="$2"; shift
            else
                SSH_PORT="2222"
            fi ;;
        --cpus) CPUS="$2"; shift ;;
        --mem) MEM="$2"; shift ;;
        --snapshot) SNAP=",snapshot=on" ;;
        -h|--help)
            echo "Usage: $0 [img|iso] [--tdfsd [udp_port]] [--telnet [tcp_port]] [--ssh [tcp_port]] [--cpus N] [--mem MB] [--snapshot]"
            exit 0 ;;
        *) echo "Unknown argument: $1" >&2; exit 1 ;;
    esac
    shift
done

if [ "$MODE" = "iso" ]; then
    FILE="$REPO/work/turbodos86-demo.iso"
    [ -f "$FILE" ] || { echo "Missing $FILE (run ./live-demo/mkiso.sh first)" >&2; exit 1; }
    DRV=(-cdrom "$FILE" -boot d)
else
    FILE="$REPO/work/turbodos86-demo.img"
    [ -f "$FILE" ] || { echo "Missing $FILE (run ./live-demo/mkdemo.sh first)" >&2; exit 1; }
    DRV=(-drive "file=$FILE,format=raw,if=ide$SNAP" -boot c)
fi

NET=(-net none)
NIC=n0
FWD=""
[ -z "$TELNET_PORT" ] || FWD+=",hostfwd=tcp:127.0.0.1:$TELNET_PORT-192.168.0.36:23"
[ -z "$SSH_PORT" ] || FWD+=",hostfwd=tcp:127.0.0.1:$SSH_PORT-192.168.0.36:22"
[ -z "$TDFSD_PORT$FWD" ] || NET=()
if [ -n "$FWD" ]; then      # a hub: the card, the forwarding and tdfsd
    NIC=hpn
    NET+=(
        -netdev "user,id=t0,restrict=on,ipv6=off,net=192.168.0.0/24,host=192.168.0.2,dns=192.168.0.3,dhcpstart=192.168.0.200$FWD"
        -netdev hubport,id=hpt,hubid=0,netdev=t0
        -netdev hubport,id=hpn,hubid=0
    )
fi
if [ -n "$TDFSD_PORT" ]; then
    NET+=(
        -netdev "dgram,id=n0,local.type=inet,local.host=127.0.0.1,local.port=$((TDFSD_PORT + 150)),remote.type=inet,remote.host=127.0.0.1,remote.port=$TDFSD_PORT"
        -netdev "dgram,id=n1,local.type=inet,local.host=127.0.0.1,local.port=$((TDFSD_PORT + 151)),remote.type=inet,remote.host=127.0.0.1,remote.port=$TDFSD_PORT"
        -device "ne2k_isa,netdev=n1,iobase=0x300,irq=5,mac=52:54:00:12:34:61"
    )
    [ -z "$FWD" ] || NET+=(-netdev hubport,id=hpd,hubid=0,netdev=n0)
fi
[ -z "$TDFSD_PORT$FWD" ] || NET+=(-device "virtio-net-pci,netdev=$NIC,disable-modern=on,mac=52:54:00:12:34:60")

exec qemu-system-i386 -machine pc -smp "$CPUS" -m "$MEM" "${DRV[@]}" "${NET[@]}" ${QEMU_ARGS:-}
