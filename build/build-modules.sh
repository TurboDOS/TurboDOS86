#!/bin/bash
# Assemble TurboDOS-src modules with TASM under emu2 and compare with shipped .O files.
# Usage: build-modules.sh OUTDIR "MOD MOD ..."
#   Shipped reference for each module: $SHIPDIR/MOD.O (default ~/16bit/turbodos).
# Stages: asis (sources unchanged), fixed (tools/fix_sources.py),
#         exact (fixed + label joins + LOC records found automatically).
set -e
HERE=$(cd "$(dirname "$0")" && pwd); SRC=$(dirname "$HERE")
EMU=${EMU:-/home/jrl/src/emu2-cpm86/emu2}; TOOLS=${TOOLS:-/home/jrl/src/turbodos86}
SHIPDIR=${SHIPDIR:-/home/jrl/16bit/turbodos}; ORIGIN=21; UNIT=1118
OUT=$1; MODS=$2
mkdir -p "$OUT/shipped"
for m in $MODS; do python3 -c "
import sys; sys.path.insert(0,'$HERE/tools'); import tobj
mb=tobj.module_bytes(open('$SHIPDIR/$m.O','rb').read())[0][1]; open('$OUT/shipped/$m.O','wb').write(mb+b'\xff')"; done
asm() { # dir
  for m in $MODS; do
    (cd "$1" && timeout 120 "$EMU" TASM.CMD $m -C </dev/null > lst/$m.LST 2>&1)
    r=$(grep -a 'End of' "$1/lst/$m.LST" | tr -d '\r'); case "$r" in *"No errors"*) ;; *) echo "  $(basename $1) $m: $r";; esac
    python3 "$HERE/tools/serialize.py" "$1/$(echo $m | tr A-Z a-z).o" "$1/serial/$m.O" $ORIGIN $UNIT
  done
  python3 "$HERE/tools/compare.py" "$1" "$OUT/shipped" $MODS > "$1/compare.txt"
  echo "$(basename $1): $(tail -1 "$1/compare.txt")"
}
for v in asis fixed exact; do
  D=$OUT/$v; mkdir -p "$D/lst" "$D/serial"
  for m in $MODS; do cp "$SRC/$m.A" "$D/"; done
  cp "$TOOLS/TASM.CMD" "$TOOLS/PACKAGE.CMD" "$D/"
  [ $v != asis ] && python3 "$HERE/tools/fix_sources.py" "$D"
  if [ $v = exact ]; then
    for m in $MODS; do
      python3 "$HERE/tools/joinlabels.py" "$D/$m.A" "$D/$m.A.tmp" "$OUT/shipped/$m.O" >/dev/null; mv "$D/$m.A.tmp" "$D/$m.A"
      offs=$(python3 "$HERE/tools/findlocs.py" "$OUT/fixed/$(echo $m | tr A-Z a-z).o" "$OUT/shipped/$m.O")
      [ -n "$offs" ] && python3 "$HERE/tools/addloc.py" "$D/$m.A" $offs
    done
  fi
  [ $v = exact ] && python3 "$HERE/tools/exact_tweaks.py" "$D"
  asm "$D"
done
