#!/bin/bash
# Rebuild STDMASTR.O from the TurboDOS-src .A files and compare with the shipped one.
# Usage: build-stdmastr.sh [outdir]   (default: build/run-<timestamp>)
# Original sources in .. are only read.  Three variants are built:
#   asis  : sources exactly as they are
#   fixed : + tools/fix_sources.py (6 real source defects)
#   exact : + label joins and LOC records that reproduce the shipped record layout
set -e
HERE=$(cd "$(dirname "$0")" && pwd); SRC=$(dirname "$HERE")
EMU=${EMU:-/home/jrl/src/emu2-cpm86/emu2}
TOOLS=${TOOLS:-/home/jrl/src/turbodos86}
SHIP=${SHIP:-/home/jrl/16bit/turbodos/STDMASTR.O}
OUT=${1:-$HERE/run-$(date +%Y%m%d-%H%M%S)}
ORIGIN=21; UNIT=1118
ORDER="LCLUSR LCLMSG LCLTBL CMDINT AUTLOD AUTLOG DSPOOL NETSVC PGMLOD FLUSHR OSNTRY FILMGR FILSUP FILCOM FILLOK FFOMGR DRVLOK BUFMGR DSKMGR DSKTBL NONFIL BIOS CONMGR CONTBL DOMGR INPLN LSTMGR LSTTBL SPOOLR SPLMSG COMMGR NETMGR NETTBL RTCMGR DSPCHR MEMMGR COMSUB SYSNIT"
mkdir -p "$OUT/shipped"
python3 -c "
import sys; sys.path.insert(0,'$HERE/tools'); import tobj
b=open('$SHIP','rb').read()
for n,mb in tobj.module_bytes(b): open('$OUT/shipped/%s.O'%n,'wb').write(mb+b'\xff')"
for v in asis fixed exact; do
  D=$OUT/$v; mkdir -p "$D/lst" "$D/serial"
  for m in $ORDER; do cp "$SRC/$m.A" "$D/"; done
  [ $v != asis ] && python3 "$HERE/tools/fix_sources.py" "$D"
  if [ $v = exact ]; then
    for m in $ORDER; do python3 "$HERE/tools/joinlabels.py" "$D/$m.A" "$D/$m.A.tmp" "$OUT/shipped/$m.O" >/dev/null; mv "$D/$m.A.tmp" "$D/$m.A"; done
    for x in CMDINT:15 DSKMGR:42 DSPOOL:51 FLUSHR:0F MEMMGR:60 NETMGR:4E NETSVC:19; do python3 "$HERE/tools/addloc.py" "$D/${x%:*}.A" "${x#*:}"; done
  fi
  cp "$TOOLS/TASM.CMD" "$TOOLS/PACKAGE.CMD" "$D/"
  for m in $ORDER; do
    (cd "$D" && timeout 120 "$EMU" TASM.CMD $m -C </dev/null > lst/$m.LST 2>&1)
    r=$(grep -a 'End of' "$D/lst/$m.LST" | tr -d '\r'); case "$r" in *"No errors"*) ;; *) echo "$v $m: $r";; esac
    python3 "$HERE/tools/serialize.py" "$D/$(echo $m | tr A-Z a-z).o" "$D/serial/$m.O" $ORIGIN $UNIT
  done
  python3 -c "
o='$ORDER'.split(); f=open('$D/serial/STDMASTR.PKG','w')
f.write('; STDMASTR.PKG standard master package\r\n')
for i in range(0,len(o),6): f.write(','.join(o[i:i+6])+'\r\n')"
  cp "$D/PACKAGE.CMD" "$D/serial/"
  (cd "$D/serial" && timeout 120 "$EMU" PACKAGE.CMD STDMASTR </dev/null > package.log 2>&1)
  python3 "$HERE/tools/compare.py" "$D" "$OUT/shipped" $ORDER > "$D/compare.txt"
  if cmp -s "$D/serial/stdmastr.o" "$SHIP"; then pk="STDMASTR.O BYTE-IDENTICAL to shipped"; else pk="STDMASTR.O differs ($(cmp -l "$D/serial/stdmastr.o" "$SHIP" 2>/dev/null | wc -l) bytes)"; fi
  echo "$v: $(tail -1 "$D/compare.txt") ; $pk"
done
