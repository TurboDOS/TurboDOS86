#!/bin/bash
# Build TPC3TEST.COM + TPC3CHLD.EXE, stage TPC3TEST.BAT, build FPUV86.COM
# RINGFUL.CMD, DEADAP.CMD, SPFOPEN.CMD, TFN12.CMD, REWRITE.CMD, STAMPS.CMD, READBUF.CMD, COMIO.CMD, SPIN86.CMD and SPINDOS.COM and, with gcc and
# tlink86, STRES386.386, FPU386.386, HOLDFAT.386, BIGFAT.386, FARFAT.386,
# HOLDDEL.386, HOLD386.386, SPIN386.386, NETECHO.386, CONTAKE.386, COMTEST.386 and POWER.386
set -euo pipefail
DIR=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
REPO=$(cd "$DIR/../.." && pwd)
NASM=${NASM:-$(command -v nasm 2>/dev/null || echo "$HOME/src/turbodos-lab/tools/bin/nasm")}
OUT=${1:-$REPO/work/tpc3test}
mkdir -p "$OUT"
"$NASM" -f bin -o "$OUT/TPC3TEST.COM" "$DIR/tpc3test.asm"
"$NASM" -f bin -o "$OUT/TPC3CHLD.EXE" "$DIR/tpc3chld.asm"
cp "$DIR/TPC3TEST.BAT" "$OUT/TPC3TEST.BAT"
"$NASM" -f bin -o "$OUT/FPUV86.COM" "$DIR/fpuv86.asm"
"$NASM" -f bin -o "$OUT/RINGFUL.CMD" "$DIR/ringful.asm"
"$NASM" -f bin -o "$OUT/DEADAP.CMD" "$DIR/deadap.asm"
"$NASM" -f bin -o "$OUT/SPFOPEN.CMD" "$DIR/spfopen.asm"
"$NASM" -f bin -o "$OUT/TFN12.CMD" "$DIR/tfn12.asm"
"$NASM" -f bin -o "$OUT/READBUF.CMD" "$DIR/readbuf.asm"
"$NASM" -f bin -o "$OUT/COMIO.CMD" "$DIR/comio.asm"
"$NASM" -f bin -o "$OUT/REWRITE.CMD" "$DIR/rewrite.asm"
"$NASM" -f bin -o "$OUT/STAMPS.CMD" "$DIR/stamps.asm"
"$NASM" -f bin -DCMD -o "$OUT/SPIN86.CMD" "$DIR/spin.asm"
"$NASM" -f bin -o "$OUT/SPINDOS.COM" "$DIR/spin.asm"
if [ -x "$REPO/tools/tlink86/tlink86" ] && command -v gcc >/dev/null 2>&1; then
    gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin -fno-pic -fno-pie \
        -fno-stack-protector -nostdlib -Wall -Wextra \
        -I"$REPO/tools/tlink86" -c "$DIR/stress386.c" -o "$OUT/stress386.o"
    "$REPO/tools/tlink86/tlink86" -m 1024 -o "$OUT/STRES386.386" "$OUT/stress386.o"
    rm -f "$OUT/stress386.o"
    gcc -Os -m32 -march=i386 -mhard-float -ffreestanding -fno-builtin -fno-pic -fno-pie \
        -fno-stack-protector -nostdlib -Wall -Wextra \
        -I"$REPO/tools/tlink86" -c "$DIR/fpu386.c" -o "$OUT/fpu386.o"
    "$REPO/tools/tlink86/tlink86" -m 64 -o "$OUT/FPU386.386" "$OUT/fpu386.o"
    rm -f "$OUT/fpu386.o"
    gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin -fno-pic -fno-pie \
        -fno-stack-protector -nostdlib -Wall -Wextra \
        -I"$REPO/tools/tlink86" -c "$DIR/holdfat.c" -o "$OUT/holdfat.o"
    "$REPO/tools/tlink86/tlink86" -m 64 -o "$OUT/HOLDFAT.386" "$OUT/holdfat.o"
    rm -f "$OUT/holdfat.o"
    gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin -fno-pic -fno-pie \
        -fno-stack-protector -nostdlib -Wall -Wextra \
        -I"$REPO/tools/tlink86" -c "$DIR/hold386.c" -o "$OUT/hold386.o"
    "$REPO/tools/tlink86/tlink86" -m 64 -o "$OUT/HOLD386.386" "$OUT/hold386.o"
    rm -f "$OUT/hold386.o"
    gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin -fno-pic -fno-pie \
        -fno-stack-protector -nostdlib -Wall -Wextra \
        -I"$REPO/tools/tlink86" -c "$DIR/spin386.c" -o "$OUT/spin386.o"
    "$REPO/tools/tlink86/tlink86" -m 64 -o "$OUT/SPIN386.386" "$OUT/spin386.o"
    rm -f "$OUT/spin386.o"
    gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin -fno-pic -fno-pie \
        -fno-stack-protector -nostdlib -Wall -Wextra \
        -I"$REPO/tools/tlink86" -c "$DIR/bigfat.c" -o "$OUT/bigfat.o"
    "$REPO/tools/tlink86/tlink86" -m 64 -o "$OUT/BIGFAT.386" "$OUT/bigfat.o"
    rm -f "$OUT/bigfat.o"
    gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin -fno-pic -fno-pie \
        -fno-stack-protector -nostdlib -Wall -Wextra \
        -I"$REPO/tools/tlink86" -c "$DIR/farfat.c" -o "$OUT/farfat.o"
    "$REPO/tools/tlink86/tlink86" -m 64 -o "$OUT/FARFAT.386" "$OUT/farfat.o"
    rm -f "$OUT/farfat.o"
    gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin -fno-pic -fno-pie \
        -fno-stack-protector -nostdlib -Wall -Wextra \
        -I"$REPO/tools/tlink86" -c "$DIR/holddel.c" -o "$OUT/holddel.o"
    "$REPO/tools/tlink86/tlink86" -m 64 -o "$OUT/HOLDDEL.386" "$OUT/holddel.o"
    rm -f "$OUT/holddel.o"
    gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin -fno-pic -fno-pie \
        -fno-stack-protector -nostdlib -Wall -Wextra \
        -I"$REPO/tools/tlink86" -c "$DIR/netecho.c" -o "$OUT/netecho.o"
    "$REPO/tools/tlink86/tlink86" -m 64 -o "$OUT/NETECHO.386" "$OUT/netecho.o"
    rm -f "$OUT/netecho.o"
    gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin -fno-pic -fno-pie \
        -fno-stack-protector -nostdlib -Wall -Wextra \
        -I"$REPO/tools/tlink86" -c "$DIR/contake.c" -o "$OUT/contake.o"
    "$REPO/tools/tlink86/tlink86" -m 64 -o "$OUT/CONTAKE.386" "$OUT/contake.o"
    rm -f "$OUT/contake.o"
    gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin -fno-pic -fno-pie \
        -fno-stack-protector -nostdlib -Wall -Wextra \
        -I"$REPO/tools/tlink86" -c "$DIR/comtest.c" -o "$OUT/comtest.o"
    "$REPO/tools/tlink86/tlink86" -m 64 -o "$OUT/COMTEST.386" "$OUT/comtest.o"
    rm -f "$OUT/comtest.o"
    gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin -fno-pic -fno-pie \
        -fno-stack-protector -nostdlib -Wall -Wextra \
        -I"$REPO/tools/tlink86" -c "$DIR/power.c" -o "$OUT/power.o"
    "$REPO/tools/tlink86/tlink86" -m 64 -o "$OUT/POWER.386" "$OUT/power.o"
    rm -f "$OUT/power.o"
fi
ls -la "$OUT"/*.COM "$OUT"/*.EXE "$OUT"/*.BAT
ls -la "$OUT"/*.386 2>/dev/null || true
