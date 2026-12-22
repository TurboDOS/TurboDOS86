#!/bin/bash
# Build TPC3TEST.COM + TPC3CHLD.EXE and stage TPC3TEST.BAT
set -euo pipefail
DIR=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
REPO=$(cd "$DIR/../.." && pwd)
NASM=${NASM:-$(command -v nasm 2>/dev/null || echo "$HOME/src/turbodos-lab/tools/bin/nasm")}
OUT=${1:-$REPO/work/tpc3test}
mkdir -p "$OUT"
"$NASM" -f bin -o "$OUT/TPC3TEST.COM" "$DIR/tpc3test.asm"
"$NASM" -f bin -o "$OUT/TPC3CHLD.EXE" "$DIR/tpc3chld.asm"
cp "$DIR/TPC3TEST.BAT" "$OUT/TPC3TEST.BAT"
if [ -x "$REPO/tools/tlink86/tlink86" ] && command -v gcc >/dev/null 2>&1; then
    gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin -fno-pic -fno-pie \
        -fno-stack-protector -nostdlib -Wall -Wextra \
        -I"$REPO/tools/tlink86" -c "$DIR/stress386.c" -o "$OUT/stress386.o"
    "$REPO/tools/tlink86/tlink86" -m 1024 -o "$OUT/STRES386.386" "$OUT/stress386.o"
    rm -f "$OUT/stress386.o"
fi
ls -la "$OUT/TPC3TEST.COM" "$OUT/TPC3CHLD.EXE" "$OUT/TPC3TEST.BAT" "$OUT/STRES386.386" 2>/dev/null || ls -la "$OUT/TPC3TEST.COM" "$OUT/TPC3CHLD.EXE" "$OUT/TPC3TEST.BAT"
