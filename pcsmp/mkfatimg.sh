#!/bin/bash
# mkfatimg.sh - Build a standalone bootable FAT16 MBR hard-disk/USB image
# with a SYSLINUX dual-boot menu for:
#   1. TurboDOS 86 SMP (standalone FAT16: TDOSBOOT.BIN + OSSLAVEF.SYS)
#   2. FreeDOS 1.4 (KERNEL.SYS + COMMAND.COM via chain.c32)
#   3. TurboDOS 86 SMP with serial consoles (TDOSBOOT.BIN + OSSLAVFC.SYS)
# The APs load OSSLAVES.SYS (OSSLAVSF.SYS of build.sh) from the same partition, A: of TurboDOS.
#
# Requires: syslinux, syslinux-common, mtools, dosfstools (mkfs.vfat), python3.
# Runs completely unprivileged (no sudo / no loop mount needed!).
#
# Usage:
#   ./pcsmp/mkfatimg.sh [output.img] [size_mb]
#   CONSOLE=serial ./pcsmp/mkfatimg.sh ...   make entry 3 the default
set -euo pipefail

PC=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
REPO=$(cd "$PC/.." && pwd)
WORK="$REPO/work/pcsmpbuild"
OUT="${1:-$REPO/work/pcsmp-fat.img}"
SIZE_MB="${2:-64}"
LAB="${LAB:-$HOME/src/turbodos-lab}"
DIST86="${DIST86:-$HOME/src/turbodos86}"
FD14="${FD14:-$LAB/images/fd14.img}"

case "${CONSOLE:-pc}" in
    pc)     PCDEF="  MENU DEFAULT"; SERDEF="" ;;
    serial) PCDEF=""; SERDEF="  MENU DEFAULT" ;;
    *) echo "CONSOLE must be pc or serial" >&2; exit 1 ;;
esac

SYSLINUX_MBR="${SYSLINUX_MBR:-/usr/lib/syslinux/mbr/mbr.bin}"
SYSLINUX_MOD="${SYSLINUX_MOD:-/usr/lib/syslinux/modules/bios}"

for bin in syslinux mcopy mmd mattrib; do
    command -v "$bin" >/dev/null || { echo "Missing required tool: $bin (apt install syslinux syslinux-common mtools dosfstools)" >&2; exit 1; }
done
MKFS_VFAT=$(command -v mkfs.vfat 2>/dev/null || echo /sbin/mkfs.vfat)
[ -x "$MKFS_VFAT" ] || { echo "Missing mkfs.vfat (apt install dosfstools)" >&2; exit 1; }
[ -f "$WORK/OSSLAVSF.SYS" ] && [ -f "$WORK/OSSLAVEF.SYS" ] && [ -f "$WORK/OSSLAVFC.SYS" ] && [ -f "$WORK/TDOSBOOT.BIN" ] || { echo "Run pcsmp/build.sh first to build OSSLAVSF.SYS, OSSLAVEF.SYS, OSSLAVFC.SYS and TDOSBOOT.BIN" >&2; exit 1; }
[ -f "$SYSLINUX_MBR" ] || { echo "Missing $SYSLINUX_MBR" >&2; exit 1; }

PART_START=2048
TOTAL_SECS=$((SIZE_MB * 2048))
PART_SECS=$((TOTAL_SECS - PART_START))
PART_OFF=$((PART_START * 512))

mkdir -p "$(dirname "$OUT")"
TMP_OUT=$(mktemp "$(dirname "$OUT")/.tmp.XXXXXX")
TMP_PART=$(mktemp /tmp/tdos_fat16.XXXXXX.img)
TMP_STAGE=$(mktemp -d /tmp/tdos_stage.XXXXXX)
trap 'rm -rf "$TMP_OUT" "$TMP_PART" "$TMP_STAGE"' EXIT

# 1. Create empty disk image and install SYSLINUX MBR + single active FAT16 LBA (0x0E) partition
truncate -s $((TOTAL_SECS * 512)) "$TMP_OUT"
dd if="$SYSLINUX_MBR" of="$TMP_OUT" bs=440 count=1 conv=notrunc status=none
python3 - "$TMP_OUT" "$PART_START" "$PART_SECS" <<'EOF'
import struct, sys
path, start, count = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
with open(path, "r+b") as f:
    f.seek(446)
    # Active (0x80), CHS dummy (0xFE,0xFF,0xFF), type 0x0E (FAT16 LBA), start LBA, sector count
    entry = struct.pack("<BBBBBBBBII", 0x80, 0x20, 0x21, 0x00, 0x0E, 0xFE, 0xFF, 0xFF, start, count)
    f.write(entry + b"\x00" * 48)
    f.write(b"\x55\xAA")
EOF

# 2. Format standalone FAT16 partition image and install SYSLINUX VBR
truncate -s $((PART_SECS * 512)) "$TMP_PART"
"$MKFS_VFAT" -F 16 -n "TURBODOS" "$TMP_PART" >/dev/null
syslinux --install "$TMP_PART"

# 3. Stage SYSLINUX modules and SYSLINUX.CFG
for mod in menu.c32 chain.c32 libcom32.c32 libutil.c32; do
    [ -f "$SYSLINUX_MOD/$mod" ] && mcopy -i "$TMP_PART" "$SYSLINUX_MOD/$mod" "::/$mod"
done

cat > "$TMP_STAGE/SYSLINUX.CFG" <<EOF
DEFAULT menu.c32
PROMPT 0
TIMEOUT 50

MENU TITLE TurboDOS 86 SMP / FreeDOS Boot Menu

LABEL turbodos
  MENU LABEL ^1. TurboDOS 86 SMP (Standalone FAT16)
$PCDEF
  LINUX /TDOSBOOT.BIN
  INITRD /OSSLAVEF.SYS

LABEL freedos
  MENU LABEL ^2. FreeDOS 1.4
  COM32 chain.c32
  APPEND freedos=/KERNEL.SYS

LABEL serial
  MENU LABEL ^3. TurboDOS 86 SMP (Serial consoles: COM1 + virtio-serial)
$SERDEF
  LINUX /TDOSBOOT.BIN
  INITRD /OSSLAVFC.SYS
EOF
mcopy -i "$TMP_PART" "$TMP_STAGE/SYSLINUX.CFG" "::/SYSLINUX.CFG"

# 4. Copy TurboDOS 86 SMP boot files & utilities
mcopy -i "$TMP_PART" "$WORK/TDOSBOOT.BIN" "::/TDOSBOOT.BIN"
mcopy -i "$TMP_PART" "$WORK/OSSLAVEF.SYS" "::/OSSLAVEF.SYS"
mcopy -i "$TMP_PART" "$WORK/OSSLAVFC.SYS" "::/OSSLAVFC.SYS"
mcopy -i "$TMP_PART" "$WORK/OSSLAVSF.SYS" "::/OSSLAVES.SYS"   # every AP loads it from here
for u in PCSLIST.CMD PCSRESET.CMD TDFDISK.CMD CD.CMD MKDIR.CMD RMDIR.CMD DATE.CMD DIR.CMD VER.CMD CPM386.CMD TPC3.CMD; do
    [ -f "$WORK/$u" ] && mcopy -i "$TMP_PART" "$WORK/$u" "::/$u"
done

# Copy standard TurboDOS 86 utilities (.CMD) from DIST86 or LAB/drives/A
for u in COPY.CMD TYPE.CMD DELETE.CMD RENAME.CMD SET.CMD SHOW.CMD USER.CMD DRIVE.CMD DUMP.CMD CHANGE.CMD VERIFY.CMD LOGON.CMD LOGOFF.CMD DO.CMD BATCH.CMD AUTOLOAD.CMD TPA.CMD; do
    if [ -f "$DIST86/$u" ]; then
        mcopy -o -i "$TMP_PART" "$DIST86/$u" "::/$u"
    elif [ -f "$LAB/drives/A/$u" ]; then
        mcopy -o -i "$TMP_PART" "$LAB/drives/A/$u" "::/$u"
    fi
done

# 5. Copy FreeDOS 1.4 files (if fd14.img is available)
if [ -f "$FD14" ]; then
    mmd -i "$TMP_PART" "::/FDOS"
    for f in KERNEL.SYS COMMAND.COM; do
        mcopy -i "$FD14" "::/$f" "$TMP_STAGE/$f" 2>/dev/null && mcopy -o -i "$TMP_PART" "$TMP_STAGE/$f" "::/$f"
    done
    for f in ATTRIB.COM DELTREE.COM EDIT.EXE FC.EXE MEM.EXE MORE.EXE XCOPY.EXE NE2000Q.COM TPCRDR.COM; do
        mcopy -i "$FD14" "::/$f" "$TMP_STAGE/$f" 2>/dev/null && mcopy -o -i "$TMP_PART" "$TMP_STAGE/$f" "::/FDOS/$f"
    done
    printf 'DOS=HIGH\r\nLASTDRIVE=Z\r\nFILES=20\r\nBUFFERS=20\r\nSHELL=C:\\COMMAND.COM C:\\ /P\r\n' > "$TMP_STAGE/FDCONFIG.SYS"
    printf '@ECHO OFF\r\nPROMPT $P$G\r\nPATH C:\\;C:\\FDOS\r\nECHO FreeDOS 1.4 ready (shared FAT16 partition with TurboDOS 86 SMP).\r\nECHO Run TDFSD to connect to lab tdfsd drives over NE2000 (if present).\r\n' > "$TMP_STAGE/AUTOEXEC.BAT"
    printf '@ECHO OFF\r\nNE2000Q 0x60 5 0x300\r\nIF NOT ERRORLEVEL 1 TPCRDR\r\n' > "$TMP_STAGE/TDFSD.BAT"
    mcopy -o -i "$TMP_PART" "$TMP_STAGE/FDCONFIG.SYS" "::/FDCONFIG.SYS"
    mcopy -o -i "$TMP_PART" "$TMP_STAGE/AUTOEXEC.BAT" "::/AUTOEXEC.BAT"
    mcopy -o -i "$TMP_PART" "$TMP_STAGE/TDFSD.BAT" "::/FDOS/TDFSD.BAT"
    echo "Installed FreeDOS 1.4 from $FD14"
else
    echo "Note: $FD14 not found; FreeDOS files not copied (add KERNEL.SYS & COMMAND.COM to root)."
fi

# 6. Write formatted FAT16 partition into disk image and atomically move into place
dd if="$TMP_PART" of="$TMP_OUT" bs=512 seek="$PART_START" conv=notrunc status=none
mv -f "$TMP_OUT" "$OUT"

echo "=== Built bootable SYSLINUX dual-boot FAT16 image: $OUT (${SIZE_MB} MB) ==="
mdir -i "$OUT@@$PART_OFF" ::/
