#!/bin/bash
# Build the PC SMP TurboDOS 86 (PXE boot, BSP master + one V86 slave per AP,
# PC screen or serial consoles). Uses ONLY TurboDOS TASM.CMD, PACKAGE.CMD and
# TLINK.CMD under emu2 for TurboDOS code; NASM only for the PXE loader and the
# BYTE lines of blobs.asm.
#
# The standard modules are assembled from the sources in this repository
# (build/build-dist.sh, into work/dist86). TOOLS is the folder with the three
# .CMD files. With DIST86=DIR the modules (.O) and the tools of DIR are used
# instead, for example those of the 1986 distribution. Their serial number is
# then changed to the origin that TLINK wants; our own modules have none.
#
# Outputs (work/pcsmpbuild):
#   OSSLAVEP.SYS  boot image fetched by bootsmp.0 from tdfsd:
#                   SMPMAIN.SYS, whole records (relocates itself to 6000:0)
#                   OSMASTRS.SYS (<= 64 KB, moved to 0050:0 for the BSP)
#   OSSLAVES.SYS  system of the APs: install it on A: of the master, from where
#                   every AP loads it (CKTSMPM, DLCSMP)
#   OSSLAVSF.SYS  the same for the FAT16 systems (spools to F:): mkfatimg.sh puts
#                   it on the disk as OSSLAVES.SYS
#   OSSLAVEF.SYS  the same for booting from FAT16 (OSMASTFT, see mkfatimg.sh)
#   OSSLAVEC.SYS, OSSLAVFC.SYS  the same two with serial consoles (OSMASTRC,
#                   OSMASTFC): master on COM1, APs on virtio-serial ports
#   bootsmp.0, bootsmc.0  PXE NBPs (bootser.asm -DUNDI, suffix P and C)
#   PCSLIST.CMD, PCSRESET.CMD  status / AP reset tools for this system
set -euo pipefail
PC=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
REPO=$(cd "$PC/.." && pwd)
if [ -x "$REPO/emu2-cpm86-TurboDOS/emu2" ]; then
    LAB=$REPO
else
    LAB=${LAB:-$HOME/src/turbodos-lab}
fi
EMU=${EMU:-$(command -v emu2 2>/dev/null || echo "$LAB/emu2-cpm86-TurboDOS/emu2")}
[ -x "$EMU" ] || EMU="$LAB/emu2-cpm86-TurboDOS/emu2"
NASM=${NASM:-$(command -v nasm 2>/dev/null || echo "$LAB/tools/bin/nasm")}
[ -x "$NASM" ] || NASM="$LAB/tools/bin/nasm"
TOOLS=${TOOLS:-${DIST86:-$HOME/src/turbodos86}}
PKGSLV=${PKGSLV:-$REPO/pkg/STDSLAVE.PKG}
[ -f "$PKGSLV" ] || PKGSLV="$HOME/src/TurboDOS86/pkg/STDSLAVE.PKG"
PKGMST=${PKGMST:-$REPO/pkg/STDMASTR.PKG}
[ -f "$PKGMST" ] || PKGMST="$HOME/src/TurboDOS86/pkg/STDMASTR.PKG"
RESERIAL=${RESERIAL:-$REPO/build/tools/reserial16.py}
[ -f "$RESERIAL" ] || RESERIAL="$LAB/tools/bin/reserial16.py"
# Packages with FANLED, the line editor with recall, in the place of INPLN.
# Not in the masters: FANLED=STDSLAVE
FANLED=${FANLED-STDSLAVE STDMASTR}
WORK=$REPO/work/pcsmpbuild
rm -rf "$WORK" && mkdir -p "$WORK"
OLDOBJ=${DIST86:+yes}
if [ -z "$OLDOBJ" ]; then
    DIST86=$REPO/work/dist86
    rm -rf "$DIST86"
    EMU=$EMU TOOLS=$TOOLS "$REPO/build/build-dist.sh" "$DIST86"
fi

emu() { EMU2_CPM_LIST=- script -qec "$EMU $*" /dev/null < /dev/null | tr -d '\r'; }

# Generated sources: SMPMAIN.A (blobs + trampoline + mon32) and CONVC.A
"$NASM" -f bin -o "$WORK/blobs.bin" -l "$WORK/blobs.lst" "$PC/blobs.asm"
"$NASM" -f bin -o "$WORK/mon32.bin" -l "$WORK/mon32.lst" "$PC/mon32.asm"
python3 "$PC/mksmpmain.py" "$WORK/blobs.bin" "$WORK/blobs.lst" "$WORK/mon32.bin" "$PC/SMPMAIN.A"
CONANS_SRC="$PC/CONANS.A"
[ -f "$CONANS_SRC" ] || CONANS_SRC="$LAB/tdfsd/turbodos/CONANS.A"
python3 "$PC/mkconvc.py" "$CONANS_SRC" "$PC/CONVC.A" > /dev/null

cp "$DIST86"/*.O "$DIST86"/TASM.CMD "$DIST86"/TLINK.CMD "$DIST86"/PACKAGE.CMD "$PKGSLV" "$PKGMST" "$WORK"/
rm -f "$WORK"/STD*.O        # packages are made again below
cp "$DIST86"/DSKTBLS.O "$WORK"/DSKTBL.O
cp "$DIST86"/LSTTBLS.O "$WORK"/LSTTBL.O
for f in DSPCHRID.A IDLEPC.A CKTUND.A CKTVIO.A NETREQ.A DOMGR.A; do
    if [ -f "$PC/$f" ]; then cp "$PC/$f" "$WORK/"
    elif [ -f "$REPO/$f" ]; then cp "$REPO/$f" "$WORK/"
    elif [ -f "$HOME/src/TurboDOS86/$f" ]; then cp "$HOME/src/TurboDOS86/$f" "$WORK/"
    elif [ -f "$LAB/src86/$f" ]; then cp "$LAB/src86/$f" "$WORK/"
    elif [ -f "$LAB/tdfsd/turbodos/$f" ]; then cp "$LAB/tdfsd/turbodos/$f" "$WORK/"
    else echo "Missing required source: $f" >&2; exit 1
    fi
done
cp "$PC"/*.A "$PC"/*.GEN "$PC"/*.PAR "$WORK"/

cd "$WORK"
for m in DSPCHRID IDLEPC IDLSMU CKTUND CKTVIO CKTANY NETREQ OSNTRY FILDAT CKTSMPM DLCSMP SLVHDR DSKBIO FATMGR PWRPC FILMGR DOMGR FFOMGR TPCSUP CONVC CONBSM COMPC VSERSMP NITSMU RTCPC MSTSMU CKTSMP CONSMP NITSMP MSTSMP CMDINT38 FANLED LOD386 SMPMAIN SMPLIST SMPRESET TDFDISK CD MKDIR RMDIR DATE DIR VER CPM386 TPC3 TPC3FS TPC3SH; do
    out=$(emu TASM.CMD $m.A)
    echo "$out" | grep -q "No errors" || { echo "TASM FAILED on $m.A"; echo "$out" | grep -B2 -A1 "\^" | head -n 40; echo "$out" | tail -n 5; exit 1; }
    o=$(ls | grep -i "^${m}\.o$" | head -n 1)
    [ "$o" = "$m.O" ] || mv "$o" "$m.O"
done
echo "TASM: all modules assembled"
[ -z "$OLDOBJ" ] || python3 "$RESERIAL" 18 "$WORK"/*.O > /dev/null

for p in STDSLAVE STDMASTR; do
    tr -d '\r' < $p.PKG | sed 's/NETTBL,DSPCHR,/NETTBL,DSPCHRID,/;s/,DSPCHR,/,DSPCHRID,/;s/,CMDINT,/,CMDINT38,/' > pkg && mv pkg $p.PKG
    case " $FANLED " in *" $p "*) sed -i 's/INPLN/FANLED/' $p.PKG ;; esac
    emu PACKAGE.CMD $p > /dev/null
    [ -f $p.O ] || mv $(echo $p | tr A-Z a-z).o $p.O
done

echo "SMPMAIN" > SMPMAIN.GEN
for s in SMPMAIN OSSLAVES OSSLAVSF OSMASTRS OSMASTFT OSMASTRC OSMASTFC; do
    tout=$(emu TLINK.CMD $s.SYS)
    if echo "$tout" | grep -qiE "rror|undefined|violation"; then echo "$tout" | grep -iE "rror|undefined|violation|\^"; fi
    sf=$(ls | grep -i "^${s}\.sys$" | head -n 1)
    [ -n "$sf" ] || { echo "TLINK FAILED on $s.SYS"; echo "$tout"; exit 1; }
    [ "$sf" = "$s.SYS" ] || mv "$sf" "$s.SYS"
done
for u in SMPLIST SMPRESET TDFDISK CD MKDIR RMDIR DATE DIR VER CPM386; do
    echo "$u" > $u.GEN
    opt=; [ $u != DIR ] || opt=-D       # DIR sorts in memory: a data group of up to 64 KB
    tout=$(emu TLINK.CMD $u.CMD $opt)
    uc=$(ls | grep -i "^${u}\.cmd$" | head -n 1)
    [ -n "$uc" ] || { echo "TLINK FAILED on $u.CMD"; echo "$tout"; exit 1; }
    [ "$uc" = "$u.CMD" ] || mv "$uc" "$u.CMD"
done
# DIR from the C source (cmds/). Without Open Watcom it stays the one of DIR.A
if "$REPO/cmds/build.sh" --have; then "$REPO/cmds/build.sh" "$WORK/c" && mv "$WORK/c/DIR.CMD" . && rm -r "$WORK/c"
else echo "DIR.CMD: the older one from DIR.A, because there is no Open Watcom (WATCOM, see cmds/README.md)"
fi
echo "TPC3,TPC3FS,TPC3SH" > TPC3.GEN
tout=$(emu TLINK.CMD TPC3.CMD)
if echo "$tout" | grep -qiE "rror|undefined|violation"; then echo "$tout" | grep -iE "rror|undefined|violation|\^"; fi
uc=$(ls | grep -i "^tpc3\.cmd$" | head -n 1)
[ -n "$uc" ] || { echo "TLINK FAILED on TPC3.CMD"; echo "$tout"; exit 1; }
[ "$uc" = "TPC3.CMD" ] || mv "$uc" "TPC3.CMD"
cp SMPLIST.CMD PCSLIST.CMD
cp SMPRESET.CMD PCSRESET.CMD

chk() { local n; n=$(stat -c %s "$1"); [ "$n" -le "$2" ] || { echo "$1 is $n bytes, limit $2"; exit 1; }; echo "$1: $n bytes (limit $2)"; }
chk SMPMAIN.SYS 57344          # runs at 0x60000: its stack, then the AP start code at 0x6F000
chk OSSLAVSF.SYS 131072
chk OSSLAVES.SYS 131072         # DLCSMP: 64 KB code and 64 KB data
chk OSMASTRS.SYS 65536
chk OSMASTFT.SYS 65536
chk OSMASTRC.SYS 65536
chk OSMASTFC.SYS 65536

python3 - <<'EOF'
for outname, mst in (("OSSLAVEP.SYS", "OSMASTRS.SYS"), ("OSSLAVEF.SYS", "OSMASTFT.SYS"),
                     ("OSSLAVEC.SYS", "OSMASTRC.SYS"), ("OSSLAVFC.SYS", "OSMASTFC.SYS")):
    img = open("SMPMAIN.SYS", "rb").read()
    assert len(img) % 128 == 0          # SMPMAIN looks for the master there
    img += open(mst, "rb").read()
    img += bytes(-len(img) % 128)
    open(outname, "wb").write(img)
    print(f"{outname}: {len(img)} bytes")
EOF

"$NASM" -f bin -o "$WORK/TDOSBOOT.BIN" "$PC/tdosboot.asm"
echo "TDOSBOOT.BIN: $(stat -c %s "$WORK/TDOSBOOT.BIN") bytes"

if [ -f "$LAB/tdfsd/boot/bootser.asm" ]; then
    (cd "$LAB/tdfsd" && "$NASM" -f bin -DUNDI -DSUFX="'P'" -o "$WORK/bootsmp.0" boot/bootser.asm \
        && "$NASM" -f bin -DUNDI -DSUFX="'C'" -o "$WORK/bootsmc.0" boot/bootser.asm)
    echo "bootsmp.0, bootsmc.0: $(stat -c %s bootsmp.0) bytes each"
else
    echo "bootsmp.0, bootsmc.0: skipped (tdfsd/boot/bootser.asm not found; set LAB=... if needed)"
fi
