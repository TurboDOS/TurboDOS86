#!/bin/bash
# Package the six standard STDxxxx.O files from stamped modules built by
# build-stdmastr.sh / build-modules.sh, and compare with the shipped packages.
# Usage: build-packages.sh  (expects stdmastr/ others/ tables/ already built)
set -e
HERE=$(cd "$(dirname "$0")" && pwd); cd "$HERE"
EMU=${EMU:-/home/jrl/src/emu2-cpm86/emu2}; SHIPDIR=${SHIPDIR:-/home/jrl/16bit/turbodos}
for v in asis fixed exact; do
  P=packages/$v; mkdir -p $P
  cp stdmastr/$v/serial/*.O others/$v/serial/*.O tables/$v/serial/*.O $P/; rm -f $P/STD*.O
  cp /home/jrl/src/turbodos86/PACKAGE.CMD $P/
  res=""
  for p in STDLOADR STDSINGL STDSPOOL STDMASTR STDSLAVE STDSLAVX; do
    python3 - "$SHIPDIR/$p.O" "$P/$p.PKG" $p <<'PY'
import sys, os; sys.path.insert(0, 'tools'); import tobj
shp, pkg, p = sys.argv[1:4]
o = [n for n, _ in tobj.module_bytes(open(shp, 'rb').read())]
if p in ('STDSLAVE', 'STDSLAVX'):   # slave packages carry the slave tables
    o = [{'DSKTBL': 'DSKTBLS', 'LSTTBL': 'LSTTBLS'}.get(n, n) for n in o]
f = open(pkg, 'w'); f.write('; %s.PKG (module order as in the shipped %s.O)\r\n' % (p, p))
for i in range(0, len(o), 6): f.write(','.join(o[i:i+6]) + '\r\n')
PY
    (cd $P && timeout 120 "$EMU" PACKAGE.CMD $p </dev/null > $p.log 2>&1)
    f=$P/$(echo $p | tr A-Z a-z).o
    if cmp -s $f $SHIPDIR/$p.O; then res="$res $p=IDENTICAL"; else res="$res $p=differs($(cmp -l $f $SHIPDIR/$p.O 2>/dev/null | wc -l)B)"; fi
  done
  echo "$v:$res" | tee $P/result.txt
done
