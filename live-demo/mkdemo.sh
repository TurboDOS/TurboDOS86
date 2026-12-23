#!/bin/bash
# mkdemo.sh - Build the full self-hosting TurboDOS 86 SMP + FreeDOS Live Demo
#             FAT16 HD/USB image (unprivileged, no sudo/mount required).
#
# Contents on A: (shared FAT16 partition with FreeDOS C:):
#   A:\           SYSLINUX boot menu, TDOSBOOT.BIN, OSSLAVEF.SYS (master),
#                 OSSLAVES.SYS (APs: CMDINT38 + LOD386 + MPMSUP), all stock TurboDOS 86 .CMD
#                 utilities + PCSMP tools + TLINK86 (.386 & .CMD) + FreeDOS
#   A:\BUILD\     Full self-hosting PC SMP build kit (.O, .PKG, .A/.GEN/.PAR)
#   A:\SRC\       All 114 core TurboDOS 86 OS .A sources (+ board subdirs & SMP)
#   A:\DEMO\      On-disk README.TXT, HELLO.A, TPC3 tests, STRES386 (.386/.C),
#                 TDOS386.H, and GUIDE386.TXT (32-bit Programmer's Guide)
#   A:\FDOS\      FreeDOS 1.4 tools + NE2000Q.COM, TPCRDR.COM, TDFSD.BAT
#
# Usage:
#   ./live-demo/mkdemo.sh [output.img] [size_mb]
set -euo pipefail

DEMO=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
REPO=$(cd "$DEMO/.." && pwd)
PC="$REPO/pcsmp"
WORK="$REPO/work/pcsmpbuild"
OUT="${1:-$REPO/work/turbodos86-demo.img}"
SIZE_MB="${2:-64}"
LAB="${LAB:-$HOME/src/turbodos-lab}"
DIST86="${DIST86:-$HOME/src/turbodos86}"
FD14="${FD14:-$LAB/images/fd14.img}"
RESERIAL="${RESERIAL:-$REPO/build/tools/reserial16.py}"
[ -f "$RESERIAL" ] || RESERIAL="$LAB/tools/bin/reserial16.py"

SYSLINUX_MBR="${SYSLINUX_MBR:-/usr/lib/syslinux/mbr/mbr.bin}"
SYSLINUX_MOD="${SYSLINUX_MOD:-/usr/lib/syslinux/modules/bios}"
IPXE_LKRN="${IPXE_LKRN:-/usr/lib/ipxe/ipxe.lkrn}"

for bin in syslinux mcopy mmd mattrib; do
    command -v "$bin" >/dev/null || { echo "Missing required tool: $bin (apt install syslinux syslinux-common mtools dosfstools)" >&2; exit 1; }
done
MKFS_VFAT=$(command -v mkfs.vfat 2>/dev/null || echo /sbin/mkfs.vfat)
[ -x "$MKFS_VFAT" ] || { echo "Missing mkfs.vfat (apt install dosfstools)" >&2; exit 1; }
[ -f "$WORK/OSSLAVES.SYS" ] && [ -f "$WORK/OSSLAVEF.SYS" ] && [ -f "$WORK/TDOSBOOT.BIN" ] || { echo "Run pcsmp/build.sh first" >&2; exit 1; }
[ -f "$SYSLINUX_MBR" ] || { echo "Missing $SYSLINUX_MBR" >&2; exit 1; }

PART_START=2048
TOTAL_SECS=$((SIZE_MB * 2048))
PART_SECS=$((TOTAL_SECS - PART_START))
PART_OFF=$((PART_START * 512))

mkdir -p "$(dirname "$OUT")"
TMP_OUT=$(mktemp "$(dirname "$OUT")/.tmp.XXXXXX")
TMP_PART=$(mktemp /tmp/tdos_demo_fat16.XXXXXX.img)
TMP_STAGE=$(mktemp -d /tmp/tdos_demo_stage.XXXXXX)
trap 'rm -rf "$TMP_OUT" "$TMP_PART" "$TMP_STAGE"' EXIT

# 1. Create disk image with SYSLINUX MBR + single active FAT16 LBA (0x0E) partition
truncate -s $((TOTAL_SECS * 512)) "$TMP_OUT"
dd if="$SYSLINUX_MBR" of="$TMP_OUT" bs=440 count=1 conv=notrunc status=none
python3 - "$TMP_OUT" "$PART_START" "$PART_SECS" <<'EOF'
import struct, sys
path, start, count = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
with open(path, "r+b") as f:
    f.seek(446)
    entry = struct.pack("<BBBBBBBBII", 0x80, 0x20, 0x21, 0x00, 0x0E, 0xFE, 0xFF, 0xFF, start, count)
    f.write(entry + b"\x00" * 48)
    f.write(b"\x55\xAA")
EOF

# 2. Format FAT16 partition and install SYSLINUX VBR
truncate -s $((PART_SECS * 512)) "$TMP_PART"
"$MKFS_VFAT" -F 16 -n "TURBODOS" "$TMP_PART" >/dev/null
syslinux --install "$TMP_PART"

# 3. Install SYSLINUX modules & boot menu
for mod in menu.c32 chain.c32 libcom32.c32 libutil.c32; do
    [ -f "$SYSLINUX_MOD/$mod" ] && mcopy -i "$TMP_PART" "$SYSLINUX_MOD/$mod" "::/$mod"
done

HAVE_IPXE=0
if [ -f "$IPXE_LKRN" ]; then
    mcopy -i "$TMP_PART" "$IPXE_LKRN" "::/IPXE.KRN"
    HAVE_IPXE=1
fi

cat > "$TMP_STAGE/SYSLINUX.CFG" <<'EOF'
DEFAULT menu.c32
PROMPT 0
TIMEOUT 50

MENU TITLE TurboDOS 86 1.43 SMP Live Demo

LABEL turbodos
  MENU LABEL ^1. TurboDOS 86 SMP (FAT16 + Auto Network)
  MENU DEFAULT
  LINUX /TDOSBOOT.BIN
  INITRD /OSSLAVEF.SYS

LABEL freedos
  MENU LABEL ^2. FreeDOS 1.4 (Shared FAT16 Partition)
  COM32 chain.c32
  APPEND freedos=/KERNEL.SYS
EOF
if [ "$HAVE_IPXE" = 1 ]; then
cat >> "$TMP_STAGE/SYSLINUX.CFG" <<'EOF'

LABEL ipxe
  MENU LABEL ^3. iPXE Network Boot (PXE UNDI -> LAN/tdfsd)
  LINUX /IPXE.KRN
EOF
fi
mcopy -i "$TMP_PART" "$TMP_STAGE/SYSLINUX.CFG" "::/SYSLINUX.CFG"

# 4. Copy TurboDOS 86 SMP boot files + ALL stock TurboDOS 86 .CMD utilities + PCSMP tools
mcopy -i "$TMP_PART" "$WORK/TDOSBOOT.BIN" "::/TDOSBOOT.BIN"
mcopy -i "$TMP_PART" "$WORK/OSSLAVEF.SYS" "::/OSSLAVEF.SYS"
mcopy -i "$TMP_PART" "$WORK/OSSLAVES.SYS" "::/OSSLAVES.SYS"   # every AP loads it from here

if [ -d "$DIST86" ]; then
    for f in "$DIST86"/*.CMD; do
        [ -f "$f" ] || continue
        b=$(basename "$f")
        mcopy -o -i "$TMP_PART" "$f" "::/$b"
    done
fi
for u in TPA.CMD USER.CMD; do
    [ -f "$LAB/drives/A/$u" ] && mcopy -o -i "$TMP_PART" "$LAB/drives/A/$u" "::/$u"
done
for u in PCSLIST.CMD PCSRESET.CMD TDFDISK.CMD CD.CMD MKDIR.CMD RMDIR.CMD CPM386.CMD TPC3.CMD; do
    [ -f "$WORK/$u" ] && mcopy -o -i "$TMP_PART" "$WORK/$u" "::/$u"
done
# Native TLINK86 linker: TLINK86.386 (picked automatically on 386 APs by CMDINT38)
# and TLINK86.CMD (16-bit fallback for BSP / 16-bit nodes, with 386+ CPU guard).
TLINK_DIR="$REPO/tools/tlink86"
if [ -f "$TLINK_DIR/Makefile" ] && { [ ! -f "$TLINK_DIR/TLINK86.386" ] || [ ! -f "$TLINK_DIR/TLINK86.CMD" ]; }; then
    command -v gcc >/dev/null 2>&1 && make -C "$TLINK_DIR" >/dev/null
fi
for u in TLINK86.386 TLINK86.CMD; do
    [ -f "$TLINK_DIR/$u" ] && mcopy -o -i "$TMP_PART" "$TLINK_DIR/$u" "::/$u"
done

# 5. Populate A:\DEMO\ (README, HELLO.A, TPC3 tests, 32-bit STRES386 + docs)
mmd -i "$TMP_PART" "::/DEMO"
if [ -x "$PC/tests/build.sh" ]; then
    if [ ! -f "$REPO/work/tpc3test/STRES386.386" ] || [ ! -f "$REPO/work/tpc3test/TPC3TEST.COM" ] || \
       [ "$PC/tests/stress386.c" -nt "$REPO/work/tpc3test/STRES386.386" ] || \
       [ "$PC/tests/tpc3test.asm" -nt "$REPO/work/tpc3test/TPC3TEST.COM" ]; then
        "$PC/tests/build.sh" "$REPO/work/tpc3test" >/dev/null
    fi
fi
sed 's/$/\r/' "$DEMO/DEMO_README.TXT" > "$TMP_STAGE/README.TXT"
sed 's/$/\r/' "$DEMO/HELLO.A" > "$TMP_STAGE/HELLO.A"
printf 'HELLO\r\n' > "$TMP_STAGE/HELLO.GEN"
mcopy -o -i "$TMP_PART" "$TMP_STAGE/README.TXT" "::/DEMO/README.TXT"
mcopy -o -i "$TMP_PART" "$TMP_STAGE/HELLO.A" "::/DEMO/HELLO.A"
mcopy -o -i "$TMP_PART" "$TMP_STAGE/HELLO.GEN" "::/DEMO/HELLO.GEN"
for f in TPC3TEST.COM TPC3CHLD.EXE TPC3TEST.BAT STRES386.386; do
    if [ -f "$REPO/work/tpc3test/$f" ]; then
        mcopy -o -i "$TMP_PART" "$REPO/work/tpc3test/$f" "::/DEMO/$f"
    elif [ -f "$PC/tests/$f" ]; then
        mcopy -o -i "$TMP_PART" "$PC/tests/$f" "::/DEMO/$f"
    fi
done
if [ -f "$PC/tests/stress386.c" ]; then
    sed 's/$/\r/' "$PC/tests/stress386.c" > "$TMP_STAGE/STRES386.C"
    mcopy -o -i "$TMP_PART" "$TMP_STAGE/STRES386.C" "::/DEMO/STRES386.C"
fi
if [ -f "$TLINK_DIR/tdos386.h" ]; then
    sed 's/$/\r/' "$TLINK_DIR/tdos386.h" > "$TMP_STAGE/TDOS386.H"
    mcopy -o -i "$TMP_PART" "$TMP_STAGE/TDOS386.H" "::/DEMO/TDOS386.H"
fi
if [ -f "$PC/PROGRAMMERS_GUIDE_386.md" ]; then
    sed 's/$/\r/' "$PC/PROGRAMMERS_GUIDE_386.md" > "$TMP_STAGE/GUIDE386.TXT"
    mcopy -o -i "$TMP_PART" "$TMP_STAGE/GUIDE386.TXT" "::/DEMO/GUIDE386.TXT"
fi

# 6. Populate A:\BUILD\ (full self-hosting TurboDOS 86 SMP build kit!)
mmd -i "$TMP_PART" "::/BUILD"
mkdir -p "$TMP_STAGE/build"
if [ -d "$DIST86" ]; then
    cp "$DIST86"/*.O "$TMP_STAGE/build/"
    cp "$DIST86"/DSKTBLS.O "$TMP_STAGE/build/DSKTBL.O"
    cp "$DIST86"/LSTTBLS.O "$TMP_STAGE/build/LSTTBL.O"
    python3 "$RESERIAL" 18 "$TMP_STAGE/build"/*.O > /dev/null
fi
for p in STDSLAVE STDMASTR; do
    if [ -f "$REPO/pkg/$p.PKG" ]; then
        tr -d '\r' < "$REPO/pkg/$p.PKG" | sed 's/NETTBL,DSPCHR,/NETTBL,DSPCHRID,/;s/,DSPCHR,/,DSPCHRID,/;s/,CMDINT,/,CMDINT38,/;s/$/\r/' > "$TMP_STAGE/build/$p.PKG"
    fi
done
for f in "$PC"/*.A "$PC"/*.GEN "$PC"/*.PAR "$REPO/NETREQ.A"; do
    [ -f "$f" ] || continue
    b=$(basename "$f")
    # Only include 8.3 filenames
    if echo "$b" | grep -qE '^[A-Za-z0-9_-]{1,8}\.[A-Za-z0-9]{1,3}$'; then
        cp "$f" "$TMP_STAGE/build/$b"
    fi
done
# Pre-create .GEN files for rebuilding utilities natively inside TurboDOS 86
for u in CD MKDIR RMDIR CPM386 SMPLIST SMPRESET TDFDISK; do
    printf '%s\r\n' "$u" > "$TMP_STAGE/build/$u.GEN"
done
printf 'TPC3,TPC3FS,TPC3SH\r\n' > "$TMP_STAGE/build/TPC3.GEN"
printf 'TASM CD.A -X\r\nTLINK CD.CMD\r\nTASM MKDIR.A -X\r\nTLINK MKDIR.CMD\r\nTASM RMDIR.A -X\r\nTLINK RMDIR.CMD\r\n' > "$TMP_STAGE/build/BLDUTIL.DO"
cat > "$TMP_STAGE/build/README.TXT" <<'EOF'
Self-Hosting TurboDOS 86 SMP Build Kit (A:\BUILD\)
==================================================

All distribution .O files (pre-serialized for TLINK), STDSLAVE.PKG,
STDMASTR.PKG, and PC SMP .A/.GEN/.PAR sources are included here.

Examples (run right inside TurboDOS 86):
  CD /BUILD
  DO BLDUTIL               Rebuild CD.CMD, MKDIR.CMD, RMDIR.CMD
  TASM TPC3.A -X           Assemble a TPC3 module (-X = no printer listing)
  TLINK TPC3.CMD           Link TPC3.CMD (uses TPC3.GEN)
  TLINK86 -o TPC3.CMD ...  Or link with native TLINK86 (.386 on APs, .CMD on BSP)
  PACKAGE STDMASTR         Build STDMASTR.O (includes CMDINT38 + DSPCHRID)
  TLINK OSMASTFT.SYS       Link standalone master OSMASTFT.SYS (includes MPMSUP)
EOF
sed -i 's/$/\r/' "$TMP_STAGE/build/README.TXT"
for f in "$TMP_STAGE/build"/*; do
    b=$(basename "$f")
    mcopy -o -i "$TMP_PART" "$f" "::/BUILD/$b"
done

# 6b. Populate A:\SRC\ (all 114 core TurboDOS 86 OS .A sources + board subdirs + SMP)
mmd -i "$TMP_PART" "::/SRC"
mkdir -p "$TMP_STAGE/src/SMP"
for f in "$REPO"/*.A; do
    [ -f "$f" ] || continue
    b=$(basename "$f")
    if echo "$b" | grep -qE '^[A-Za-z0-9_-]{1,8}\.[A-Za-z0-9]{1,3}$'; then
        cp "$f" "$TMP_STAGE/src/$b"
    elif echo "$b" | grep -q '_'; then
        board="${b%%_*}"
        rest="${b#*_}"
        mkdir -p "$TMP_STAGE/src/$board"
        cp "$f" "$TMP_STAGE/src/$board/$rest"
    fi
done
for f in "$PC"/*.A "$PC"/*.GEN "$PC"/*.PAR; do
    [ -f "$f" ] || continue
    b=$(basename "$f")
    if echo "$b" | grep -qE '^[A-Za-z0-9_-]{1,8}\.[A-Za-z0-9]{1,3}$'; then
        cp "$f" "$TMP_STAGE/src/SMP/$b"
    fi
done
for f in "$TMP_STAGE/src"/*.A; do
    [ -f "$f" ] && mcopy -o -i "$TMP_PART" "$f" "::/SRC/$(basename "$f")"
done
for d in "$TMP_STAGE/src"/*/; do
    [ -d "$d" ] || continue
    dn=$(basename "$d")
    mmd -i "$TMP_PART" "::/SRC/$dn"
    for f in "$d"*; do
        [ -f "$f" ] && mcopy -o -i "$TMP_PART" "$f" "::/SRC/$dn/$(basename "$f")"
    done
done

# 7. Copy FreeDOS 1.4 files (if fd14.img is available)
if [ -f "$FD14" ]; then
    mmd -i "$TMP_PART" "::/FDOS"
    for f in KERNEL.SYS COMMAND.COM; do
        mcopy -i "$FD14" "::/$f" "$TMP_STAGE/$f" 2>/dev/null && mcopy -o -i "$TMP_PART" "$TMP_STAGE/$f" "::/$f"
    done
    for f in ATTRIB.COM DELTREE.COM EDIT.EXE FC.EXE MEM.EXE MORE.EXE XCOPY.EXE NE2000Q.COM TPCRDR.COM; do
        mcopy -i "$FD14" "::/$f" "$TMP_STAGE/$f" 2>/dev/null && mcopy -o -i "$TMP_PART" "$TMP_STAGE/$f" "::/FDOS/$f"
    done
    printf 'DOS=HIGH\r\nLASTDRIVE=Z\r\nFILES=20\r\nBUFFERS=20\r\nSHELL=C:\\COMMAND.COM C:\\ /P\r\n' > "$TMP_STAGE/FDCONFIG.SYS"
    printf '@ECHO OFF\r\nPROMPT $P$G\r\nPATH C:\\;C:\\FDOS\r\nECHO FreeDOS 1.4 ready (shared FAT16 partition with TurboDOS 86 SMP).\r\nECHO Run TDFSD to connect to tdfsd drives over NE2000 (if present).\r\n' > "$TMP_STAGE/AUTOEXEC.BAT"
    printf '@ECHO OFF\r\nNE2000Q 0x60 5 0x300\r\nIF NOT ERRORLEVEL 1 TPCRDR\r\n' > "$TMP_STAGE/TDFSD.BAT"
    mcopy -o -i "$TMP_PART" "$TMP_STAGE/FDCONFIG.SYS" "::/FDCONFIG.SYS"
    mcopy -o -i "$TMP_PART" "$TMP_STAGE/AUTOEXEC.BAT" "::/AUTOEXEC.BAT"
    mcopy -o -i "$TMP_PART" "$TMP_STAGE/TDFSD.BAT" "::/FDOS/TDFSD.BAT"
fi

# 8. Write formatted FAT16 partition into disk image and atomically move into place
dd if="$TMP_PART" of="$TMP_OUT" bs=512 seek="$PART_START" conv=notrunc status=none
mv -f "$TMP_OUT" "$OUT"
chmod 664 "$OUT"

echo "=== Built TurboDOS 86 SMP Live Demo HD/USB image: $OUT (${SIZE_MB} MB) ==="
echo "Root files: $(mdir -b -i "$OUT@@$PART_OFF" ::/ | wc -l), BUILD files: $(mdir -b -i "$OUT@@$PART_OFF" ::/BUILD | wc -l), SRC entries: $(mdir -b -i "$OUT@@$PART_OFF" ::/SRC | wc -l), DEMO files: $(mdir -b -i "$OUT@@$PART_OFF" ::/DEMO | wc -l)"
