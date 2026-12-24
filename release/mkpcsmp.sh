#!/bin/bash
# Build the standalone PC release: TurboDOS 86 for PCs with several CPUs, with
# every source inside, and the Z80 version with it.
#
#   release/mkpcsmp.sh [OUT.img]       (default: work/release/turbodos-pcsmp.img)
#
# The disk has two partitions: the FAT16 one of live-demo/mkdemo.sh (A:, boot
# menu, commands, FreeDOS), and a RomWBW hd1k one with four CP/M drives, where
# the sources have a user area each:
#   K:  1 TurboDOS 86    2 pcsmp       L:  3 TurboDOS Z80   4 RomWBW drivers
#   M:  5, 6 the files of 1986 (Z80, 8086)   7-13 board drivers    N:  empty
#
# The systems and programs are built here with the commands of the DO files,
# run under emu2, and must equal those of pcsmp/build.sh.
#
# First: pcsmp/build.sh, and what live-demo/README.md asks for before mkdemo.sh.
# LAB, DIST86, EMU as for those two. Also:
# ROMWBW  clone of RomWBW (release/mkz80.sh)
# Z80SRC, DISTZ80, TZ80   see release/mkz80.sh there
set -euo pipefail
HERE=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
REPO=$(dirname "$HERE")
PC=$REPO/pcsmp
BUILT=$REPO/work/pcsmpbuild
OUT=$(realpath -m "${1:-$REPO/work/release/turbodos-pcsmp.img}")
export LAB=${LAB:-$HOME/src/turbodos-lab}
export DIST86=${DIST86:-$HOME/src/turbodos86}
export EMU=${EMU:-$LAB/emu2-cpm86-TurboDOS/emu2}
export TZ80=${TZ80:-$DIST86/TZ80.CMD}
ROMWBW=${ROMWBW:-$HOME/src/RomWBW}
FAT_MB=64
for f in "$BUILT/OSSLAVEF.SYS" "$DIST86/TASM.CMD" "$EMU" "$ROMWBW/release/mkz80.sh"; do
    [ -f "$f" ] || { echo "missing: $f (see $0)" >&2; exit 1; }
done
mkdir -p "$(dirname "$OUT")"
W=$(mktemp -d)
trap 'rm -rf "${W:?}"' EXIT

text() {        # text FILE DEST: CR LF line ends, 1AH to the end of the record
    python3 - "$1" "$2" <<'PY'
import sys
d = open(sys.argv[1], 'rb').read().rstrip(b'\x1a\0').replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
if d and not d.endswith(b'\n'):
    d += b'\r\n'
open(sys.argv[2], 'wb').write(d + b'\x1a' * (-len(d) % 128))
PY
}
# TLINK takes only one serial number: origin 18 (its own) and one unit number.
# The sources of 1.43 have several.
source86() {    # source86 FILE DEST
    sed -E 's/^(Origin::[[:space:]]+EQU[[:space:]]+)[0-9A-Fa-fx]+/\10x18/
            s/^(Unit::[[:space:]]+EQU[[:space:]]+)[0-9A-Fa-fx]+/\10x45E/' "$1" > "$W/src"
    text "$W/src" "$2"
}
mkdir "$W"/{1,2,6}

# User 1: the operating system. BUILDOS makes the modules that a package
# names, and the optional ones. The other sources are board drivers.
optional="CMDHDR CONREM CPMSUP MPMSUP MSGFMT NETFWD NETLOD NETREQ NETSVC
    OSBOOT PATCH QUEMGR RTCMGR RTCNUL SUBMIT TPCSUP USRSUP DSKTBLML LSTTBLM"
for f in "$REPO"/*.A; do
    n=$(basename "$f")
    case $n in *_*) ;; *) source86 "$f" "$W/1/$n" ;; esac
done
for f in "$REPO"/pkg/STD*.PKG; do text "$f" "$W/1/$(basename "$f")"; done
{   { sed 's/;.*//' "$REPO"/pkg/STD*.PKG | tr -d ' \r' | tr ',' '\n'; printf '%s\n' $optional; } |
        grep . | sort -u | sed 's/.*/TASM &.A -X/'
    for f in "$REPO"/pkg/STD*.PKG; do echo "PACKAGE $(basename "$f" .PKG)"; done
} > "$W/do"
text "$W/do" "$W/1/BUILDOS.DO"
text "$HERE/REBUILD.DO" "$W/1/REBUILD.DO"

# User 2: PC SMP. The packages are the ones pcsmp/build.sh made.
for f in "$PC"/*.A "$HERE"/*.A; do source86 "$f" "$W/2/$(basename "$f")"; done
for f in "$PC"/*.{GEN,PAR} "$HERE"/*.GEN "$BUILT"/STD{SLAVE,MASTR}.PKG "$HERE"/{BUILDSMP,INSTALL}.DO; do
    text "$f" "$W/2/$(basename "$f")"
done
for f in SMPMAIN SMPLIST SMPRESET TDFDISK CD MKDIR RMDIR DATE DIR CPM386 TPC3; do
    text "$BUILT/$f.GEN" "$W/2/$f.GEN"
done
for f in blobs mon32 tdosboot; do text "$PC/$f.asm" "$W/2/$(echo $f | tr a-z A-Z).ASM"; done

run() {         # run USER DOFILE: the commands of a DO file, under emu2
    local d=$W/run line f
    rm -rf "${d:?}"
    mkdir "$d"
    cp "$W/$1"/* "$DIST86"/{TASM,TLINK,PACKAGE}.CMD "$d/"
    [ "$1" != 2 ] || cp "$W"/1/*.O "$d/"            # COPY 1:*.O 2: ;N
    while read -r line; do
        line=${line%%$'\r'*}
        case $line in
            ''|*$'\x1a'*|COPY\ 1:*) continue ;;
            COPY*) set -- "$1" "$2" $line; cp "$d/$4" "$d/$5"; continue ;;
        esac
        (cd "$d" && EMU2_CPM_LIST=- timeout 60 script -qec "$EMU ${line/ /.CMD }" /dev/null < /dev/null) \
            | tr -d '\r' > "$d/log"
        case $line in
            TASM*) grep -aq 'No errors' "$d/log" ;;
            SYSJOIN*) grep -aq 'files joined' "$d/log" ;;
            *) ! grep -aqiE 'rror|undefined|violation|not found' "$d/log" ;;
        esac || { echo "failed: $line" >&2; cat "$d/log" >&2; exit 1; }
        for f in "$d"/*.{o,sys,cmd}; do         # emu2 makes lower-case names
            [ ! -e "$f" ] || mv "$f" "$d/$(basename "$f" | tr a-z A-Z)"
        done
    done < "$W/$1/$2"
    rm "${d:?}"/{TASM,TLINK,PACKAGE}.CMD
    cp "$d"/*.O "$W/$1/"
    [ "$1" != 2 ] || cp "$d"/*.SYS "$d"/*.CMD "$W/2/"
}
run 1 BUILDOS.DO
run 2 BUILDSMP.DO
echo "8086 kit: $(ls "$W"/1/*.O | wc -l) objects in user 1, $(ls "$W"/2/*.SYS | wc -l) systems in user 2"
for f in OSSLAVE{F,P,C,S} OSSLAVFC; do cmp "$W/2/$f.SYS" "$BUILT/$f.SYS"; done
for f in SMPLIST SMPRESET TDFDISK CD MKDIR RMDIR DATE DIR CPM386 TPC3; do cmp "$W/2/$f.CMD" "$BUILT/$f.CMD"; done

# User 6: the files of 1986 that are not commands
for f in "$DIST86"/*; do
    n=$(basename "$f" | tr a-z A-Z)
    case $n in *.CMD) ;; *.O|*.SEC|*.CPM) cp "$f" "$W/6/$n" ;; *.A|*.DO|*.GEN|*.PAR) text "$f" "$W/6/$n" ;; esac
done
# Users 7-13: BOARD_MODULE.A
BOARDS="CPS16X CPS186 CPZ186 CPZ186B CTVI925 MCDCPS MTVI925"
u=7 areas=
for b in $BOARDS; do
    mkdir "$W/$u"
    for f in "$REPO/${b}"_*.A; do n=${f##*/}; text "$f" "$W/$u/${n#*_}"; done
    areas="$areas $u=$W/$u"
    u=$((u + 1))
done
for f in "$REPO"/*_*.A; do
    n=${f##*/}
    case " $BOARDS " in *" ${n%%_*} "*) ;; *) echo "$n: no user area for this board" >&2; exit 1 ;; esac
done

# Users 3, 4 and 5: the Z80 version, with TZ80 in front of its commands
"$ROMWBW/release/mkz80.sh" kit "$W/z80" "TZ80 "
Z=$W/z80/kit
rm "$Z/4/INSTALL.DO"                    # for the drives of the Z80 computer
SL="python3 $ROMWBW/release/hd1k.py slice"
$SL "$W/k" 1="$W/1" 2="$W/2"
$SL "$W/l" 0="$Z/0" 3="$Z/3" 4="$Z/4"
$SL "$W/m" 5="$Z/5" 6="$W/6" $areas
mkdir "$W/none"
$SL "$W/n" 0="$W/none"

# The FAT16 partition. The kit takes the place of its A:\BUILD and A:\SRC.
"$REPO/live-demo/mkdemo.sh" "$W/img" $FAT_MB
FAT="$W/img@@1M"
mdeltree -i "$FAT" ::/BUILD ::/SRC
mtype -i "$FAT" ::/DEMO/README.TXT | tr -d '\r' |
    sed '/^FULL SELF-HOSTING/,/^MS-DOS 3.30/{/^MS-DOS 3.30/!d}' > "$W/demo.txt"
text "$W/demo.txt" "$W/DEMO.TXT"
text "$HERE/README.TXT" "$W/README.TXT"
mcopy -o -i "$FAT" "$W/DEMO.TXT" ::/DEMO/README.TXT
mcopy -o -i "$FAT" "$W/README.TXT" "$W/2/SYSJOIN.CMD" ::/
python3 - "$W/img" "$W"/{k,l,m,n} <<'PY'
import struct, sys
img, slices = sys.argv[1], [open(f, 'rb').read() for f in sys.argv[2:]]
with open(img, 'r+b') as f:
    start = f.seek(0, 2) // 512
    assert start % 2048 == 0
    for s in slices:
        f.write(s)
    f.seek(446 + 16)
    f.write(struct.pack('<B3sB3sII', 0, b'\xfe\xff\xff', 0x2E, b'\xfe\xff\xff', start,
                        sum(map(len, slices)) // 512))
PY
mv "$W/img" "$OUT"
chmod 664 "$OUT"
echo "$OUT: $(($(stat -c %s "$OUT") >> 20)) MB"
