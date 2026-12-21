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
ls -la "$OUT/TPC3TEST.COM" "$OUT/TPC3CHLD.EXE" "$OUT/TPC3TEST.BAT"
