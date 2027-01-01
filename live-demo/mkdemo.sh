#!/bin/bash
# mkdemo.sh - Build the full self-hosting TurboDOS 86 SMP + FreeDOS Live Demo
#             FAT16 HD/USB image (unprivileged, no sudo/mount required).
#
# Contents on A: (shared FAT16 partition with FreeDOS C:):
#   A:\           SYSLINUX boot menu, TDOSBOOT.BIN, OSSLAVEF.SYS and OSSLAVFC.SYS
#                 (master), OSSLAVES.SYS (APs: CMDINT38 + LOD386 + MPMSUP), all
#                 stock TurboDOS 86 .CMD utilities + PCSMP tools + TLINK86
#                 (.386 & .CMD) + FASM.386 + TCPIP.386 and TCPIPS.386 (no
#                 server with TCPIP.CFG and TCPIPS.CFG; TELNET.CFG: Telnet,
#                 SSH.CFG: SSH and SFTP, once there is a USERID.SYS; the
#                 demo has none) + FreeDOS
#                 OSSLAVDF.SYS: a master that lets AP 3 run FreeDOS, with
#                 OSSLAVED.SYS and the diskette image FREEDOS.IMG
#   A:\INC\, A:\LIB\  C headers, CRT0_386.O and LIBC386.A
#   A:\BUILD\     Full self-hosting PC SMP build kit (.O, .PKG, .A/.GEN/.PAR)
#   A:\SRC\       All TurboDOS 86 OS .A sources (+ board subdirs & SMP)
#   A:\DEMO\      On-disk README.TXT, HELLO.A, TPC3 tests, STRES386 (.386/.C),
#                 TDOS386.H, HELLO386.ASM, C library and Zig programs, and the
#                 guides (GUIDE386, FASM386, LIBC386, TCPIP, TPC3, FREEDOS
#                 .TXT) and BULLETIN.TXT, the release bulletin
#   A:\FDOS\      FreeDOS 1.4 tools + NE2000Q.COM, TPCRDR.COM, TDFSD.BAT
#
# Usage:
#   ./live-demo/mkdemo.sh [output.img] [size_mb]
#   CONSOLE=serial ./live-demo/mkdemo.sh ...   make the serial-console entry the
#                                              default (for pcsmp/tests/smptest.py)
#
# FASM.386, TCPIP.386, TCPIPS.386 and the Zig demo are built beforehand (see
# README.md); a program that is not there is left out, with a note.
#
# DIST86  folder with the stock .CMD files (default: TOOLS, as for pcsmp/build.sh)
# LAB     folder with drives/A/TPA.CMD and images/fd14.img (or FD14=IMAGE)
# TPCNET  clone of TurboDOS/tpcnet, for the FreeDOS AP
set -euo pipefail

DEMO=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
REPO=$(cd "$DEMO/.." && pwd)
PC="$REPO/pcsmp"
WORK="$REPO/work/pcsmpbuild"
OUT="${1:-$REPO/work/turbodos86-demo.img}"
SIZE_MB="${2:-64}"
LAB="${LAB:-$HOME/src/turbodos-lab}"
DIST86="${DIST86:-${TOOLS:-$HOME/src/turbodos86}}"
TPCNET="${TPCNET:-$HOME/src/tpcnet}"
FD14="${FD14:-$LAB/images/fd14.img}"
TOOLS="$REPO/tools"

case "${CONSOLE:-pc}" in
    pc)     PCDEF="  MENU DEFAULT"; SERDEF="" ;;
    serial) PCDEF=""; SERDEF="  MENU DEFAULT" ;;
    *) echo "CONSOLE must be pc or serial" >&2; exit 1 ;;
esac

SYSLINUX_MBR="${SYSLINUX_MBR:-/usr/lib/syslinux/mbr/mbr.bin}"
SYSLINUX_MOD="${SYSLINUX_MOD:-/usr/lib/syslinux/modules/bios}"
IPXE_LKRN="${IPXE_LKRN:-/usr/lib/ipxe/ipxe.lkrn}"

for bin in syslinux mcopy mmd mattrib; do
    command -v "$bin" >/dev/null || { echo "Missing required tool: $bin (apt install syslinux syslinux-common mtools dosfstools)" >&2; exit 1; }
done
MKFS_VFAT=$(command -v mkfs.vfat 2>/dev/null || echo /sbin/mkfs.vfat)
[ -x "$MKFS_VFAT" ] || { echo "Missing mkfs.vfat (apt install dosfstools)" >&2; exit 1; }
[ -f "$WORK/OSSLAVSF.SYS" ] && [ -f "$WORK/OSSLAVEF.SYS" ] && [ -f "$WORK/OSSLAVFC.SYS" ] && [ -f "$WORK/TDOSBOOT.BIN" ] || { echo "Run pcsmp/build.sh first" >&2; exit 1; }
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

# put FILE NAME: copy FILE to ::/NAME, or say that it is left out
put() {
    if [ -f "$1" ]; then mcopy -o -i "$TMP_PART" "$1" "::/$2"
    else echo "Note: $1 not found, $2 is left out" >&2; fi
}
# puttext FILE NAME: the same for a text: plain ASCII, CR LF
puttext() {
    if [ -f "$1" ]; then
        iconv -f UTF-8 -t ASCII//TRANSLIT "$1" | sed 's/\r*$/\r/' > "$TMP_STAGE/text"
        put "$TMP_STAGE/text" "$2"
    else put "$1" "$2"; fi
}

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

cat > "$TMP_STAGE/SYSLINUX.CFG" <<EOF
DEFAULT menu.c32
PROMPT 0
TIMEOUT 50

MENU TITLE TurboDOS 86 1.45 SMP Live Demo

LABEL turbodos
  MENU LABEL ^1. TurboDOS 86 SMP (FAT16 + Auto Network)
$PCDEF
  LINUX /TDOSBOOT.BIN
  INITRD /OSSLAVEF.SYS

LABEL freedos
  MENU LABEL ^2. FreeDOS 1.4 (Shared FAT16 Partition)
  COM32 chain.c32
  APPEND freedos=/KERNEL.SYS

LABEL serial
  MENU LABEL ^3. TurboDOS 86 SMP (Serial consoles)
$SERDEF
  LINUX /TDOSBOOT.BIN
  INITRD /OSSLAVFC.SYS
EOF
# FreeDOS on AP 3: the master of entry 1 with "D" for AP 3 in SSTCSB, the letter of
# the system that each AP loads, as .PAR would set it (pcsmp/freedos-ap/README.md)
HAVE_FDAP=0
if [ -f "$FD14" ] && [ -f "$TPCNET/src/net.asm" ] && command -v nasm >/dev/null; then
    nasm -f bin -o "$TMP_STAGE/OSSLAVED.SYS" "$PC/freedos-ap/freedos_bios.asm"
    nasm -f bin -i "$TPCNET/src/" -i "$PC/freedos-ap/" -o "$TMP_STAGE/CKTRDR.COM" "$PC/freedos-ap/cktrdr.asm"
    nasm -f bin -i "$TPCNET/src/" -o "$TMP_STAGE/NET.COM" "$TPCNET/src/net.asm"
    python3 - "$WORK/OSSLAVEF.SYS" "$TMP_STAGE/OSSLAVDF.SYS" <<'EOF'
import sys
d = open(sys.argv[1], "rb").read()
assert d.count(b"S" * 11) == 1, "SSTCSB not found in OSSLAVEF.SYS"
open(sys.argv[2], "wb").write(d.replace(b"S" * 11, b"SSD" + b"S" * 8))
EOF
    cp "$FD14" "$TMP_STAGE/FREEDOS.IMG"
    printf '@ECHO OFF\r\nPROMPT $P$G\r\nECHO FreeDOS on a CPU of TurboDOS. To use the disk of TurboDOS as C: enter\r\nECHO CKTRDR C:=A\r\n' > "$TMP_STAGE/AUTOEXEC.BAT"
    mdel -i "$TMP_STAGE/FREEDOS.IMG" ::/NE2000Q.COM ::/TPCRDR.COM
    mcopy -o -i "$TMP_STAGE/FREEDOS.IMG" "$TMP_STAGE/AUTOEXEC.BAT" "$TMP_STAGE/CKTRDR.COM" "$TMP_STAGE/NET.COM" ::
    for f in OSSLAVED.SYS OSSLAVDF.SYS FREEDOS.IMG; do put "$TMP_STAGE/$f" "$f"; done
    HAVE_FDAP=1
cat >> "$TMP_STAGE/SYSLINUX.CFG" <<'EOF'

LABEL freedosap
  MENU LABEL ^4. TurboDOS 86 SMP with FreeDOS on CPU 3 (needs 4 CPUs)
  LINUX /TDOSBOOT.BIN
  INITRD /OSSLAVDF.SYS
EOF
else
    echo "Note: no $FD14, $TPCNET/src/net.asm or nasm, FreeDOS on CPU 3 is left out" >&2
fi
if [ "$HAVE_IPXE" = 1 ]; then
cat >> "$TMP_STAGE/SYSLINUX.CFG" <<'EOF'

LABEL ipxe
  MENU LABEL ^5. iPXE Network Boot (PXE UNDI -> LAN/tdfsd)
  LINUX /IPXE.KRN
EOF
fi
mcopy -i "$TMP_PART" "$TMP_STAGE/SYSLINUX.CFG" "::/SYSLINUX.CFG"

# 4. Copy TurboDOS 86 SMP boot files + ALL stock TurboDOS 86 .CMD utilities + PCSMP tools
mcopy -i "$TMP_PART" "$WORK/TDOSBOOT.BIN" "::/TDOSBOOT.BIN"
mcopy -i "$TMP_PART" "$WORK/OSSLAVEF.SYS" "::/OSSLAVEF.SYS"
mcopy -i "$TMP_PART" "$WORK/OSSLAVFC.SYS" "::/OSSLAVFC.SYS"
mcopy -i "$TMP_PART" "$WORK/OSSLAVSF.SYS" "::/OSSLAVES.SYS"   # every AP loads it from here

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
for u in PCSLIST.CMD PCSRESET.CMD TDFDISK.CMD CD.CMD MKDIR.CMD RMDIR.CMD DATE.CMD DIR.CMD VER.CMD CPM386.CMD TPC3.CMD; do
    [ -f "$WORK/$u" ] && mcopy -o -i "$TMP_PART" "$WORK/$u" "::/$u"
done
# Native TLINK86 linker: TLINK86.386 (picked automatically on 386 APs by CMDINT38)
# and TLINK86.CMD (16-bit fallback for BSP / 16-bit nodes, with 386+ CPU guard).
TLINK_DIR="$TOOLS/tlink86"
if [ -f "$TLINK_DIR/Makefile" ] && { [ ! -f "$TLINK_DIR/TLINK86.386" ] || [ ! -f "$TLINK_DIR/TLINK86.CMD" ]; }; then
    command -v gcc >/dev/null 2>&1 && make -C "$TLINK_DIR" >/dev/null
fi
for u in TLINK86.386 TLINK86.CMD; do
    [ -f "$TLINK_DIR/$u" ] && mcopy -o -i "$TMP_PART" "$TLINK_DIR/$u" "::/$u"
done
# Flat assembler, TCP/IP, and the C library: headers in A:\INC, objects in A:\LIB
put "$TOOLS/fasm386/FASM.386" FASM.386
put "$TOOLS/tcpip386/TCPIP.386" TCPIP.386
puttext "$TOOLS/tcpip386/TCPIP.CFG" TCPIP.CFG
sed 's/^; A:\\TCPIP.CFG.*/; A:\\TELNET.CFG - TCPIP.CFG with Telnet on. Start it with: TCPIP TELNET.CFG/; s/^;TELNET/TELNET/' \
    "$TOOLS/tcpip386/TCPIP.CFG" > "$TMP_STAGE/TELNET.CFG"
puttext "$TMP_STAGE/TELNET.CFG" TELNET.CFG
if [ -f "$TOOLS/tcpip386/TCPIPS.386" ]; then
    put "$TOOLS/tcpip386/TCPIPS.386" TCPIPS.386
    puttext "$TOOLS/tcpip386/TCPIPS.CFG" TCPIPS.CFG
    sed 's/^; A:\\TCPIPS.CFG.*/; A:\\SSH.CFG - TCPIPS.CFG with SSH and SFTP on. Start it with: TCPIPS SSH.CFG/; s/^;SSH 2 3/SSH 2 3/; s/^;SFTP/SFTP/' \
        "$TOOLS/tcpip386/TCPIPS.CFG" > "$TMP_STAGE/SSH.CFG"
    puttext "$TMP_STAGE/SSH.CFG" SSH.CFG
else
    echo "Note: $TOOLS/tcpip386/TCPIPS.386 not found, SSH and SFTP are left out" >&2
fi
make -C "$TOOLS/libc386" >/dev/null
mmd -i "$TMP_PART" ::/INC ::/LIB
for f in "$TOOLS"/libc386/include/*.h; do
    puttext "$f" "INC/$(basename "$f" | tr a-z A-Z)"
done
put "$TOOLS/libc386/crt0_386.o" LIB/CRT0_386.O
put "$TOOLS/libc386/libc386.a" LIB/LIBC386.A
# A program to link there: TLINK86 takes files from the current directory only
put "$TOOLS/libc386/test_libc.o" LIB/TSTLIBC.O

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
puttext "$PC/tests/stress386.c" DEMO/STRES386.C
puttext "$TLINK_DIR/tdos386.h" DEMO/TDOS386.H
puttext "$TOOLS/fasm386/hello386.asm" DEMO/HELLO386.ASM
"$TLINK_DIR/tlink86" -m 512 -o "$TMP_STAGE/TSTLIBC.386" "$TOOLS/libc386/crt0_386.o" \
    "$TOOLS/libc386/test_libc.o" "$TOOLS/libc386/libc386.a" >/dev/null
put "$TMP_STAGE/TSTLIBC.386" DEMO/TSTLIBC.386
puttext "$TOOLS/libc386/test_libc.c" DEMO/TSTLIBC.C
put "$TOOLS/zig386/HELLO.386" DEMO/ZIGHELLO.386
puttext "$TOOLS/zig386/hello.zig" DEMO/ZIGHELLO.ZIG
puttext "$PC/PROGRAMMERS_GUIDE_386.md" DEMO/GUIDE386.TXT
puttext "$TOOLS/libc386/PROGRAMMERS_GUIDE.md" DEMO/LIBC386.TXT
puttext "$TOOLS/fasm386/PROGRAMMERS_GUIDE.md" DEMO/FASM386.TXT
puttext "$TOOLS/tcpip386/README.md" DEMO/TCPIP.TXT
puttext "$PC/TPC3.md" DEMO/TPC3.TXT
puttext "$REPO/docs/manuals/release-1.45-bulletin.md" DEMO/BULLETIN.TXT
[ "$HAVE_FDAP" = 0 ] || puttext "$REPO/docs/manuals/turbodos-pc-guide/PCG6-freedos-on-an-ap.md" DEMO/FREEDOS.TXT
# The licences go with the binaries
puttext "$TOOLS/fasm386/LICENSE.TXT" DEMO/FASMLIC.TXT
puttext "$TOOLS/tcpip386/lwip-source/COPYING" DEMO/LWIPLIC.TXT
if [ -f "$TOOLS/tcpip386/TCPIPS.386" ]; then
    puttext "$TOOLS/tcpip386/wolf-source/wolfssl/COPYING" DEMO/GPL3.TXT
    # The GPL wants the way to the sources next to the program
    ssl=$(sed -n 's/^SSL=\([0-9a-f]*\).*/\1/p' "$TOOLS/tcpip386/fetch-wolf.sh")
    ssh=$(sed -n 's/^SSH=\([0-9a-f]*\).*/\1/p' "$TOOLS/tcpip386/fetch-wolf.sh")
    rev=$(git -C "$REPO" rev-parse HEAD 2>/dev/null || echo main)
    cat > "$TMP_STAGE/SOURCES.TXT" <<EOF
TCPIPS.386 contains wolfSSL and wolfSSH. The whole program is under the GNU
General Public License, version 3 (GPL3.TXT), and comes without any warranty.
Its complete sources, at no charge:

  https://github.com/TurboDOS/TurboDOS86/tree/$rev
    tools/tcpip386, tools/libc386, tools/tlink86. "make" in tools/tcpip386
    builds it. The README.md there says how.
  https://github.com/wolfSSL/wolfssl/tree/$ssl
  https://github.com/wolfSSL/wolfssh/tree/$ssh
  lwIP: tools/tcpip386/fetch-lwip.sh in the first of these

TCPIP.386 contains nothing of wolfSSL or wolfSSH.
EOF
    puttext "$TMP_STAGE/SOURCES.TXT" DEMO/SOURCES.TXT
fi

# 6. Populate A:\BUILD\ (full self-hosting TurboDOS 86 SMP build kit!)
mmd -i "$TMP_PART" "::/BUILD"
mkdir -p "$TMP_STAGE/build"
# The objects of pcsmp/build.sh: the distribution set, with the
# modules that PC SMP changes (FILMGR, TPCSUP...) and adds in their place
cp "$WORK"/*.O "$TMP_STAGE/build/"
for p in STDSLAVE STDMASTR; do
    tr -d '\r' < "$WORK/$p.PKG" | sed 's/$/\r/' > "$TMP_STAGE/build/$p.PKG"
done
for f in "$PC"/*.A "$PC"/*.GEN "$PC"/*.PAR "$REPO"/{NETREQ,DOMGR}.A "$REPO"/release/SYSJOIN.{A,GEN}; do
    [ -f "$f" ] || continue
    b=$(basename "$f")
    # Only include 8.3 filenames
    if echo "$b" | grep -qE '^[A-Za-z0-9_-]{1,8}\.[A-Za-z0-9]{1,3}$'; then
        cp "$f" "$TMP_STAGE/build/$b"
    fi
done
# DIR is C, built on Linux (cmds/README.md): its source, not the older DIR.A
rm "$TMP_STAGE/build/DIR.A"
for f in dir.c tdos.h sys.h crt.asm; do
    sed 's/$/\r/' "$REPO/cmds/$f" > "$TMP_STAGE/build/$(echo $f | tr a-z A-Z)"
done
# Pre-create .GEN files for rebuilding utilities natively inside TurboDOS 86
for u in SMPMAIN CD MKDIR RMDIR DATE VER CPM386 SMPLIST SMPRESET TDFDISK; do
    printf '%s\r\n' "$u" > "$TMP_STAGE/build/$u.GEN"
done
printf 'TPC3,TPC3FS,TPC3SH\r\n' > "$TMP_STAGE/build/TPC3.GEN"
printf 'TASM CD.A -X\r\nTLINK CD.CMD\r\nTASM MKDIR.A -X\r\nTLINK MKDIR.CMD\r\nTASM RMDIR.A -X\r\nTLINK RMDIR.CMD\r\nTASM DATE.A -X\r\nTLINK DATE.CMD\r\nTASM VER.A -X\r\nTLINK VER.CMD\r\nTASM SYSJOIN.A -X\r\nTLINK SYSJOIN.CMD\r\n' > "$TMP_STAGE/build/BLDUTIL.DO"
cat > "$TMP_STAGE/build/README.TXT" <<'EOF'
Self-Hosting TurboDOS 86 SMP Build Kit (A:\BUILD\)
==================================================

All .O files (the distribution modules and the PC SMP modules), STDSLAVE.PKG,
STDMASTR.PKG, and the PC SMP .A/.GEN/.PAR sources are included here.

Examples (run right inside TurboDOS 86):
  CD /BUILD
  DO BLDUTIL               Rebuild CD.CMD, MKDIR.CMD, RMDIR.CMD, DATE.CMD, VER.CMD
                           and SYSJOIN.CMD
  TASM TPC3.A -X           Assemble a TPC3 module (-X = no printer listing)
  TLINK TPC3.CMD           Link TPC3.CMD (uses TPC3.GEN)
  TLINK86 -o TPC3.CMD ...  Or link with native TLINK86 (.386 on APs, .CMD on BSP)
  PACKAGE STDMASTR         Build STDMASTR.O (includes CMDINT38 + DSPCHRID)
  TLINK OSMASTFT.SYS       Link the FAT16 master, PC screen
  TLINK OSMASTFC.SYS       Link the FAT16 master, serial consoles
  TLINK OSSLAVSF.SYS       Link the AP slave, A:\OSSLAVES.SYS
  TASM SMPMAIN.A -X, TLINK SMPMAIN.SYS   Make the start code of the PC

To make the boot file of the PC screen system and use it at the next start
(DO BLDUTIL makes SYSJOIN.CMD; COPY of TurboDOS takes no directories, that of
the DOS shell does; the two .SYS files must come from the same build):
  SYSJOIN SMPMAIN.SYS OSMASTFT.SYS OSSLAVEF.SYS
  TPC3
  COPY \OSSLAVEF.SYS \OSSLAVEF.BAK
  COPY \OSSLAVES.SYS \OSSLAVES.BAK
  COPY OSSLAVEF.SYS \OSSLAVEF.SYS
  COPY OSSLAVSF.SYS \OSSLAVES.SYS
  EXIT
If the new system does not start, choose FreeDOS in the boot menu and copy the
.BAK files back.
EOF
sed -i 's/$/\r/' "$TMP_STAGE/build/README.TXT"
for f in "$TMP_STAGE/build"/*; do
    b=$(basename "$f")
    mcopy -o -i "$TMP_PART" "$f" "::/BUILD/$b"
done

# 6b. Populate A:\SRC\ (all TurboDOS 86 OS .A sources + board subdirs + SMP)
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
