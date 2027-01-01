#!/bin/bash
# Assemble the TurboDOS 86 distribution from the sources: every OS module
# (.O), the six standard packages, the .PKG lists, and DATE.CMD, DIR.CMD and
# MOUNT.CMD.
#
#   build/build-dist.sh OUTDIR
#
# OUTDIR can be used wherever a script asks for the 8086 distribution, as
# DIST86 for pcsmp/build.sh and as TOOLDIR for scripts/sysgen.sh of tdfsd.
# It needs no .O file from 1986, only the tools:
#
# EMU    the emu2 emulator (TurboDOS/emu2-cpm86-TurboDOS)
# TOOLS  folder with TASM.CMD, TLINK.CMD and PACKAGE.CMD
# WATCOM folder of Open Watcom v2, for DIR and MOUNT (cmds/README.md). Without it
#        DIR.CMD is the older one, pcsmp/DIR.A, and there is no MOUNT.CMD
#
# Drivers are not built here: the sources BOARD_MODULE.A are not verified.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
src=$(dirname "$here")
export EMU=${EMU:-$HOME/src/emu2-cpm86/emu2}
TOOLS=${TOOLS:-$HOME/src/turbodos86}
[ $# = 1 ] || { sed -n '2,/^set/p' "$0" | sed '$d'; exit 2; }
# VER takes the release from T-function 12, so it must be that of the sign-on line
signon=$(sed -n 's/.*"TurboDOS \([0-9]\)\.\([0-9][0-9]\), .*/0\1\2/p' "$src/LCLUSR.A")
number=$(sed -n 's/^\tMOV\tWORD 0x55\[SI\],=0x\([0-9]*\).*release.*/\1/p' "$src/NONFIL.A")
[ -n "$signon" ] && [ "$signon" = "$number" ] ||
    { echo "LCLUSR.A says release '$signon', NONFIL.A '$number'" >&2; exit 1; }
mkdir -p "$1"
out=$(cd "$1" && pwd)
[ -z "$(ls -A "$out")" ] || { echo "$out is not empty" >&2; exit 2; }

packages=$(cd "$src/pkg" && ls STD*.PKG | sed 's/\.PKG$//')
# In no package: named one by one in a .GEN file
optional="CMDHDR CONREM CPMSUP DRVTBL MPMSUP MSGFMT NETFWD NETLOD NETREQ NETSVC
    OSBOOT PATCH QUEMGR RTCMGR RTCNUL SUBMIT TPCSUP USRSUP DSKTBLML LSTTBLM"
modules=$( { sed 's/;.*//' "$src"/pkg/STD*.PKG | tr -d ' \r' | tr ',' '\n'
             printf '%s\n' $optional; } | grep . | sort -u)

for m in $modules; do cp "$src/$m.A" "$out/"; done
cp "$TOOLS/TASM.CMD" "$TOOLS/TLINK.CMD" "$TOOLS/PACKAGE.CMD" "$src"/pkg/STD*.PKG "$out/"
cd "$out"

run() { EMU2_CPM_LIST=- timeout 120 script -qec "$EMU $*" /dev/null < /dev/null | tr -d '\r'; }
export -f run
asm() {
    run TASM.CMD "$1.A" > "$1.log"
    if ! grep -aq 'No errors' "$1.log"; then
        echo "$1.A does not assemble:"; grep -a -B2 -A1 '\^' "$1.log" || tail -3 "$1.log"
        return 1
    fi
    # emu2 creates files with lower-case names
    [ -f "$1.O" ] || mv "$(echo "$1" | tr A-Z a-z).o" "$1.O"
    rm "$1.A" "$1.log"
}
export -f asm
printf '%s\n' $modules | xargs -P "$(nproc)" -I{} bash -c 'asm {}'

for p in $packages; do
    run PACKAGE.CMD "$p" > "$p.log"
    [ -f "$p.O" ] || mv "$(echo "$p" | tr A-Z a-z).o" "$p.O" || { cat "$p.log"; exit 1; }
    rm "$p.log"
done
# The commands that replace those of 1.43, and MOUNT
old="DATE DIR"
if "$src/cmds/build.sh" --have; then
    "$src/cmds/build.sh" "$out"
    old=DATE
else
    echo "No Open Watcom (WATCOM): DIR.CMD is the older one, without MOUNT.CMD" >&2
fi
mkdir cmds
cp TASM.CMD TLINK.CMD cmds/
for c in $old; do cp "$src/pcsmp/$c.A" cmds/; done
cd cmds
for c in $old; do
    asm $c
    echo $c > $c.GEN
    opt=; [ $c != DIR ] || opt=-D       # DIR sorts in memory: a data group of up to 64 KB
    run TLINK.CMD $c.CMD $opt > $c.log
    mv "$(echo $c | tr A-Z a-z).cmd" ../$c.CMD || { cat $c.log; exit 1; }
done
cd ..
rm -r cmds
echo "$(printf '%s\n' $modules | wc -l) modules and $(echo $packages | wc -w) packages in $out"
