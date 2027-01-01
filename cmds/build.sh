#!/bin/bash
# Build the commands that are written in C, for TurboDOS-86: DIR.CMD and MOUNT.CMD.
#
#   cmds/build.sh OUTDIR
#   cmds/build.sh --have     no output: is the compiler there?
#
# WATCOM  folder of Open Watcom v2 for Linux (with binl64, h, lib286). Needs nasm too.
set -eu
src=$(cd "$(dirname "$0")" && pwd)
export WATCOM=${WATCOM:-$HOME/src/watcom}
w=$WATCOM/binl64
have() { [ -x "$w/wcc" ] && [ -x "$w/wlink" ] && command -v nasm > /dev/null; }
[ "${1:-}" != --have ] || { have; exit; }
[ $# = 1 ] || { sed -n '2,/^set/p' "$0" | sed '$d'; exit 2; }
have || { echo "no Open Watcom in WATCOM=$WATCOM, or no nasm (see cmds/README.md)" >&2; exit 1; }
mkdir -p "$1"
out=$(cd "$1" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
nasm -f obj "$src/crt.asm" -o crt.obj
for c in dir mount; do
    "$w/wcc" -q -0 -ms -os -s -zl -za99 -wx -we -wcd=202 -wcd=101 -i="$src" -fo=$c.obj "$src/$c.c"
    # W1087: the stack is part of the one group of the program, as it should be
    "$w/wlink" op q,map=$c.map,nod,start=_cstart_ disable 1087 format dos com name $c.com \
        file crt.obj,$c.obj library "$WATCOM/lib286/dos/clibs.lib"
    python3 -I "$src/cmdhdr.py" $c.com $c.map "$out/${c^^}.CMD"
done
