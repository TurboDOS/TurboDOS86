#!/bin/bash
# run-qemu.sh - Launch the TurboDOS 86 SMP Live Demo (.img or .iso) in QEMU.
#
# Usage:
#   ./live-demo/run-qemu.sh [img|iso] [--tdfsd [port]] [--cpus N] [--mem MB] [--snapshot]
set -euo pipefail

DEMO=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
REPO=$(cd "$DEMO/.." && pwd)
MODE="img"
TDFSD_PORT=""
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
        --cpus) CPUS="$2"; shift ;;
        --mem) MEM="$2"; shift ;;
        --snapshot) SNAP=",snapshot=on" ;;
        -h|--help)
            echo "Usage: $0 [img|iso] [--tdfsd [udp_port]] [--cpus N] [--mem MB] [--snapshot]"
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
if [ -n "$TDFSD_PORT" ]; then
    NET=(
        -netdev "dgram,id=n0,local.type=inet,local.host=127.0.0.1,local.port=$((TDFSD_PORT + 150)),remote.type=inet,remote.host=127.0.0.1,remote.port=$TDFSD_PORT"
        -device "virtio-net-pci,netdev=n0,disable-modern=on,mac=52:54:00:12:34:60"
        -netdev "dgram,id=n1,local.type=inet,local.host=127.0.0.1,local.port=$((TDFSD_PORT + 151)),remote.type=inet,remote.host=127.0.0.1,remote.port=$TDFSD_PORT"
        -device "ne2k_isa,netdev=n1,iobase=0x300,irq=5,mac=52:54:00:12:34:61"
    )
fi

exec qemu-system-i386 -machine pc -smp "$CPUS" -m "$MEM" "${DRV[@]}" "${NET[@]}"
