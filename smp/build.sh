#!/bin/bash
# Build the pure-TASM TurboDOS 86 SMP/V86 (1 MB/CPU) Step 3 floppy image.
# Uses ONLY TurboDOS TASM.CMD, PACKAGE.CMD, and TLINK.CMD under emu2.
set -euo pipefail
SMP=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
REPO=$(cd "$SMP/.." && pwd)
if [ -x "$REPO/emu2-cpm86-TurboDOS/emu2" ]; then
    LAB=$REPO
else
    LAB=${LAB:-$HOME/src/turbodos-lab}
fi
EMU=${EMU:-$(command -v emu2 2>/dev/null || echo "$LAB/emu2-cpm86-TurboDOS/emu2")}
[ -x "$EMU" ] || EMU="$LAB/emu2-cpm86-TurboDOS/emu2"
DIST86=${DIST86:-$HOME/src/turbodos86}
PKGSLV=${PKGSLV:-$REPO/pkg/STDSLAVE.PKG}
[ -f "$PKGSLV" ] || PKGSLV="$HOME/src/TurboDOS86/pkg/STDSLAVE.PKG"
PKGMST=${PKGMST:-$REPO/pkg/STDMASTR.PKG}
[ -f "$PKGMST" ] || PKGMST="$HOME/src/TurboDOS86/pkg/STDMASTR.PKG"
RESERIAL=${RESERIAL:-$REPO/build/tools/reserial16.py}
[ -f "$RESERIAL" ] || RESERIAL="$LAB/tools/bin/reserial16.py"
WORK=$REPO/work/smpbuild
rm -rf "$WORK" && mkdir -p "$WORK"

emu() { EMU2_CPM_LIST=- script -qec "$EMU $*" /dev/null < /dev/null | tr -d '\r'; }

# Copy TurboDOS tools & distribution .O files (re-serialized to origin 0x18 for TLINK)
cp "$DIST86"/*.O "$DIST86"/TASM.CMD "$DIST86"/TLINK.CMD "$DIST86"/PACKAGE.CMD "$PKGSLV" "$PKGMST" "$WORK"/
cp "$DIST86"/DSKTBLS.O "$WORK"/DSKTBL.O
cp "$DIST86"/LSTTBLS.O "$WORK"/LSTTBL.O
for f in DSPCHRID.A IDLEPC.A CONPC.A NITPC.A CKTVIO.A NETREQ.A; do
    if [ -f "$SMP/$f" ]; then cp "$SMP/$f" "$WORK/"
    elif [ -f "$REPO/$f" ]; then cp "$REPO/$f" "$WORK/"
    elif [ -f "$HOME/src/TurboDOS86/$f" ]; then cp "$HOME/src/TurboDOS86/$f" "$WORK/"
    elif [ -f "$LAB/src86/$f" ]; then cp "$LAB/src86/$f" "$WORK/"
    elif [ -f "$LAB/tdfsd/turbodos/$f" ]; then cp "$LAB/tdfsd/turbodos/$f" "$WORK/"
    else echo "Missing required source: $f" >&2; exit 1
    fi
done
cp "$SMP"/*.A "$SMP"/*.GEN "$SMP"/*.PAR "$WORK"/

cd "$WORK"

# Assemble all TurboDOS 86 modules with TASM.CMD
for m in DSPCHRID IDLEPC CONPC CONBSM CONSMP NITPC NITSMM CKTVIO NETREQ DSKVIO VSERSMP MSTSMP NITSMP CKTSMP MSTSMM CKTSMPM BOOTSEC SMPMAIN SMPLIST SMPRESET; do
    echo "=== TASM $m.A ==="
    out=$(emu TASM.CMD $m.A)
    echo "$out" | grep -E "End of|error|\^" || true
    echo "$out" | grep -q "No errors" || { echo "TASM FAILED on $m.A"; echo "$out" | tail -n 30; exit 1; }
    o=$(ls | grep -i "^${m}\.o$" | head -n 1)
    [ "$o" = "$m.O" ] || mv "$o" "$m.O"
done
python3 "$RESERIAL" 18 "$WORK"/*.O > /dev/null

# Package STDSLAVE and STDMASTR with DSPCHRID replacing DSPCHR
for p in STDSLAVE STDMASTR; do
    tr -d '\r' < $p.PKG | sed 's/NETTBL,DSPCHR,/NETTBL,DSPCHRID,/;s/,DSPCHR,/,DSPCHRID,/' > pkg && mv pkg $p.PKG
    emu PACKAGE.CMD $p | grep -E "End|rror|Writing" || true
    [ -f $p.O ] || mv $(echo $p | tr A-Z a-z).o $p.O
done

# Link BOOTSEC.SYS, SMPMAIN.SYS, OSSLAVES.SYS, and OSMASTRS.SYS with TLINK.CMD
echo "BOOTSEC" > BOOTSEC.GEN
echo "SMPMAIN" > SMPMAIN.GEN
for s in BOOTSEC SMPMAIN OSSLAVES OSMASTRS; do
    echo "=== TLINK $s.SYS ==="
    tout=$(emu TLINK.CMD $s.SYS)
    echo "$tout" | grep -E "Writing|rror|violation|^\s*\^" || true
    sf=$(ls | grep -i "^${s}\.sys$" | head -n 1)
    [ -n "$sf" ] || { echo "TLINK FAILED on $s.SYS"; echo "$tout"; exit 1; }
    ls -la "$sf"
done

# Link SMPLIST.CMD and SMPRESET.CMD (CP/M-86 / TurboDOS 86 executables)
for u in SMPLIST SMPRESET; do
    echo "$u" > $u.GEN
    echo "=== TLINK $u.CMD ==="
    tout=$(emu TLINK.CMD $u.CMD)
    echo "$tout" | grep -E "Writing|rror|violation|^\s*\^" || true
    uc=$(ls | grep -i "^${u}\.cmd$" | head -n 1)
    [ -n "$uc" ] && ls -la "$uc" || { echo "TLINK FAILED on $u.CMD"; echo "$tout"; exit 1; }
done

# Build standalone variants (A:-D: = local virtio-blk RomWBW hd1k, E:-J: = tdfsd over virtio-net)
cp "$WORK/OSMASTRS.GEN" "$WORK/OSMASTSA.GEN"
cp "$WORK/OSSLAVES.GEN" "$WORK/OSSLAVSA.GEN"
for s in OSSLAVSA OSMASTSA; do
    echo "=== TLINK $s.SYS ==="
    tout=$(emu TLINK.CMD $s.SYS)
    echo "$tout" | grep -E "Writing|rror|violation|^\s*\^" || true
    sf=$(ls | grep -i "^${s}\.sys$" | head -n 1)
    [ -n "$sf" ] || { echo "TLINK FAILED on $s.SYS"; echo "$tout"; exit 1; }
    ls -la "$sf"
done

bsec=$(ls | grep -i '^bootsec\.sys$')
smain=$(ls | grep -i '^smpmain\.sys$')
osslv=$(ls | grep -i '^osslaves\.sys$')
osmst=$(ls | grep -i '^osmastrs\.sys$')
osslvsa=$(ls | grep -i '^osslavsa\.sys$')
osmstsa=$(ls | grep -i '^osmastsa\.sys$')

# Floppy layout:
#   LBA 0       (sector 1):       BOOTSEC.SYS  (512 B)
#   LBA 1..16   (sectors 2..17):  SMPMAIN.SYS  (up to 8 KB)  -> 0x6000:0000
#   LBA 17..64  (sectors 18..65): OSSLAVES.SYS (up to 24 KB) -> AP 1..N 0x0050:0000
#   LBA 65..144 (sectors 66..145): OSMASTRS.SYS (up to 40 KB) -> BSP 0x0050:0000
dd if=/dev/zero of="$WORK/smp.img" bs=1024 count=1440 2>/dev/null
dd if="$bsec" of="$WORK/smp.img" conv=notrunc 2>/dev/null
dd if="$smain" of="$WORK/smp.img" bs=512 seek=1 conv=notrunc 2>/dev/null
dd if="$osslv" of="$WORK/smp.img" bs=512 seek=17 conv=notrunc 2>/dev/null
dd if="$osmst" of="$WORK/smp.img" bs=512 seek=65 conv=notrunc 2>/dev/null
echo "Built: $WORK/smp.img (bootsec=$(wc -c < "$bsec") B, smpmain=$(wc -c < "$smain") B, osslaves=$(wc -c < "$osslv") B, osmastrs=$(wc -c < "$osmst") B)"

dd if=/dev/zero of="$WORK/smp-sa.img" bs=1024 count=1440 2>/dev/null
dd if="$bsec" of="$WORK/smp-sa.img" conv=notrunc 2>/dev/null
dd if="$smain" of="$WORK/smp-sa.img" bs=512 seek=1 conv=notrunc 2>/dev/null
dd if="$osslvsa" of="$WORK/smp-sa.img" bs=512 seek=17 conv=notrunc 2>/dev/null
dd if="$osmstsa" of="$WORK/smp-sa.img" bs=512 seek=65 conv=notrunc 2>/dev/null
echo "Built: $WORK/smp-sa.img (standalone: A:-D: virtio-blk, E:-J: tdfsd virtio-net)"
