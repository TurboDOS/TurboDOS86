#!/bin/bash
# mkiso.sh - Build a bootable Live ISO image for TurboDOS 86 SMP + FreeDOS.
#
# Uses ISOLINUX + SYSLINUX memdisk to boot a compact 16 MB self-hosting FAT16
# disk image directly in RAM, giving any VM or real PC booted from CD/ISO a
# fully writable FAT16 A: drive without touching the host hard disk.
#
# Requires: isolinux, syslinux-common (memdisk, menu.c32, libutil.c32, ldlinux.c32),
#           xorriso, plus mkdemo.sh requirements (syslinux, mtools, dosfstools).
#
# Usage:
#   ./live-demo/mkiso.sh [output.iso] [ramdisk_mb]
set -euo pipefail

DEMO=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
REPO=$(cd "$DEMO/.." && pwd)
OUT="${1:-$REPO/work/turbodos86-demo.iso}"
DISK_MB="${2:-16}"

ISOLINUX_BIN="${ISOLINUX_BIN:-/usr/lib/ISOLINUX/isolinux.bin}"
MEMDISK="${MEMDISK:-/usr/lib/syslinux/memdisk}"
SYSLINUX_MOD="${SYSLINUX_MOD:-/usr/lib/syslinux/modules/bios}"

command -v xorriso >/dev/null || { echo "Missing xorriso (apt install xorriso)" >&2; exit 1; }
[ -f "$ISOLINUX_BIN" ] || { echo "Missing $ISOLINUX_BIN (apt install isolinux)" >&2; exit 1; }
[ -f "$MEMDISK" ] || { echo "Missing $MEMDISK (apt install syslinux-common)" >&2; exit 1; }

TMP_ISO=$(mktemp -d /tmp/tdos_iso.XXXXXX)
trap 'rm -rf "$TMP_ISO"' EXIT
mkdir -p "$TMP_ISO/isolinux" "$(dirname "$OUT")"

# Build compact self-hosting FAT16 image to embed in the Live ISO
"$DEMO/mkdemo.sh" "$TMP_ISO/isolinux/tdosdemo.img" "$DISK_MB"

cp "$ISOLINUX_BIN" "$TMP_ISO/isolinux/"
cp "$MEMDISK" "$TMP_ISO/isolinux/memdisk"
for mod in ldlinux.c32 menu.c32 libutil.c32; do
    [ -f "$SYSLINUX_MOD/$mod" ] && cp "$SYSLINUX_MOD/$mod" "$TMP_ISO/isolinux/"
done

cat > "$TMP_ISO/isolinux/isolinux.cfg" <<'EOF'
DEFAULT tdoslive
PROMPT 0
TIMEOUT 10

LABEL tdoslive
  MENU LABEL TurboDOS 86 1.44 SMP Live Demo (RAM-backed FAT16)
  KERNEL /isolinux/memdisk
  INITRD /isolinux/tdosdemo.img
  APPEND harddisk raw
EOF

xorriso -as mkisofs \
    -o "$OUT" \
    -V "TURBODOS86_SMP" \
    -b isolinux/isolinux.bin \
    -c isolinux/boot.cat \
    -no-emul-boot \
    -boot-load-size 4 \
    -boot-info-table \
    "$TMP_ISO" >/dev/null 2>&1

echo "=== Built bootable Live ISO: $OUT ($(du -h "$OUT" | awk '{print $1}')) ==="
