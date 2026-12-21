#!/bin/bash
# Build the PC SMP TurboDOS 86 (PXE boot, BSP master + one V86 slave per AP,
# virtual consoles Alt-F1..F12). Uses ONLY TurboDOS TASM.CMD, PACKAGE.CMD and
# TLINK.CMD under emu2 for TurboDOS code; NASM only for the PXE loader and the
# BYTE lines of blobs.asm.
#
# Outputs (work/pcsmpbuild):
#   OSSLAVEP.SYS  boot image fetched by bootsmp.0 from tdfsd:
#                   +0x0000 SMPMAIN.SYS  (<= 8 KB, relocates itself to 6000:0)
#                   +0x2000 OSSLAVES.SYS (<= 24 KB, copied to every AP slice)
#                   +0x8000 OSMASTRS.SYS (<= 60 KB, moved to 0050:0 for the BSP)
#   bootsmp.0     PXE NBP (bootser.asm -DUNDI, suffix P)
#   PCSLIST.CMD, PCSRESET.CMD  status / AP reset tools for this system
set -euo pipefail
PC=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
LAB=$(cd "$PC/.." && pwd)
EMU=$LAB/emu2-cpm86-TurboDOS/emu2
NASM=$LAB/tools/bin/nasm
DIST86=${DIST86:-$HOME/src/turbodos86}
PKGSLV=${PKGSLV:-$HOME/src/TurboDOS86/pkg/STDSLAVE.PKG}
PKGMST=${PKGMST:-$HOME/src/TurboDOS86/pkg/STDMASTR.PKG}
WORK=$LAB/work/pcsmpbuild
rm -rf "$WORK" && mkdir -p "$WORK"

emu() { EMU2_CPM_LIST=- script -qec "$EMU $*" /dev/null < /dev/null | tr -d '\r'; }

# Generated sources: SMPMAIN.A (from the QEMU SMPMAIN + blobs) and CONVC.A
"$NASM" -f bin -o "$WORK/blobs.bin" -l "$WORK/blobs.lst" "$PC/blobs.asm"
tr -d '\r' < "$LAB/smp/SMPMAIN.A" > "$WORK/SMPMAIN.qemu.A"
python3 "$PC/mksmpmain.py" "$WORK/SMPMAIN.qemu.A" "$WORK/blobs.bin" "$WORK/blobs.lst" "$PC/SMPMAIN.A"
python3 "$PC/mkconvc.py" "$LAB/tdfsd/turbodos/CONANS.A" "$PC/CONVC.A" > /dev/null

cp "$DIST86"/*.O "$DIST86"/TASM.CMD "$DIST86"/TLINK.CMD "$DIST86"/PACKAGE.CMD "$PKGSLV" "$PKGMST" "$WORK"/
cp "$DIST86"/DSKTBLS.O "$WORK"/DSKTBL.O
cp "$DIST86"/LSTTBLS.O "$WORK"/LSTTBL.O
cp "$LAB/src86/DSPCHRID.A" "$LAB/src86/IDLEPC.A" "$LAB/tdfsd/turbodos/CKTUND.A" "$WORK"/
cp "$PC"/*.A "$PC"/*.GEN "$PC"/*.PAR "$WORK"/

cd "$WORK"
for m in DSPCHRID IDLEPC CKTUND CKTSMPM DSKBIO FATMGR FILMGR TPCSUP CONVC NITSMU MSTSMU CKTSMP CONSMP NITSMP MSTSMP SMPMAIN SMPLIST SMPRESET TDFDISK CD TPC3 TPC3FS; do
    out=$(emu TASM.CMD $m.A)
    echo "$out" | grep -q "No errors" || { echo "TASM FAILED on $m.A"; echo "$out" | grep -B2 -A1 "\^" | head -n 40; echo "$out" | tail -n 5; exit 1; }
    o=$(ls | grep -i "^${m}\.o$" | head -n 1)
    [ "$o" = "$m.O" ] || mv "$o" "$m.O"
done
echo "TASM: all modules assembled"
"$LAB/tools/bin/reserial16.py" 18 "$WORK"/*.O > /dev/null

for p in STDSLAVE STDMASTR; do
    tr -d '\r' < $p.PKG | sed 's/NETTBL,DSPCHR,/NETTBL,DSPCHRID,/;s/,DSPCHR,/,DSPCHRID,/' > pkg && mv pkg $p.PKG
    emu PACKAGE.CMD $p > /dev/null
    [ -f $p.O ] || mv $(echo $p | tr A-Z a-z).o $p.O
done

echo "SMPMAIN" > SMPMAIN.GEN
for s in SMPMAIN OSSLAVES OSMASTRS; do
    tout=$(emu TLINK.CMD $s.SYS)
    if echo "$tout" | grep -qiE "rror|undefined|violation"; then echo "$tout" | grep -iE "rror|undefined|violation|\^"; fi
    sf=$(ls | grep -i "^${s}\.sys$" | head -n 1)
    [ -n "$sf" ] || { echo "TLINK FAILED on $s.SYS"; echo "$tout"; exit 1; }
    [ "$sf" = "$s.SYS" ] || mv "$sf" "$s.SYS"
done
for u in SMPLIST SMPRESET TDFDISK CD; do
    echo "$u" > $u.GEN
    tout=$(emu TLINK.CMD $u.CMD)
    uc=$(ls | grep -i "^${u}\.cmd$" | head -n 1)
    [ -n "$uc" ] || { echo "TLINK FAILED on $u.CMD"; echo "$tout"; exit 1; }
    [ "$uc" = "$u.CMD" ] || mv "$uc" "$u.CMD"
done
echo "TPC3,TPC3FS" > TPC3.GEN
tout=$(emu TLINK.CMD TPC3.CMD)
if echo "$tout" | grep -qiE "rror|undefined|violation"; then echo "$tout" | grep -iE "rror|undefined|violation|\^"; fi
uc=$(ls | grep -i "^tpc3\.cmd$" | head -n 1)
[ -n "$uc" ] || { echo "TLINK FAILED on TPC3.CMD"; echo "$tout"; exit 1; }
[ "$uc" = "TPC3.CMD" ] || mv "$uc" "TPC3.CMD"
cp SMPLIST.CMD PCSLIST.CMD
cp SMPRESET.CMD PCSRESET.CMD

chk() { local n; n=$(stat -c %s "$1"); [ "$n" -le "$2" ] || { echo "$1 is $n bytes, limit $2"; exit 1; }; echo "$1: $n bytes (limit $2)"; }
chk SMPMAIN.SYS 8192
chk OSSLAVES.SYS 24576
chk OSMASTRS.SYS 61440

python3 - <<'EOF'
img = bytearray(0x8000)
for off, name in ((0, "SMPMAIN.SYS"), (0x2000, "OSSLAVES.SYS")):
    d = open(name, "rb").read()
    img[off:off + len(d)] = d
img += open("OSMASTRS.SYS", "rb").read()
img += bytes(-len(img) % 128)
open("OSSLAVEP.SYS", "wb").write(img)
print(f"OSSLAVEP.SYS: {len(img)} bytes")
EOF

(cd "$LAB/tdfsd" && "$NASM" -f bin -DUNDI -DSUFX="'P'" -o "$WORK/bootsmp.0" boot/bootser.asm)
echo "bootsmp.0: $(stat -c %s bootsmp.0) bytes"
