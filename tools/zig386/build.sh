#!/bin/bash
set -euo pipefail

DIR=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
# ZIG is a compiler path or a command with arguments ("python3 -m ziglang").
ZIG=${ZIG:-zig}
if [ -x "$ZIG" ]; then
    ZIG_CMD=("$ZIG")
else
    read -r -a ZIG_CMD <<<"$ZIG"
fi
TLINK="$DIR/../tlink86/tlink86"

if ! "${ZIG_CMD[@]}" version >/dev/null 2>&1; then
    echo "error: cannot run '$ZIG' (set ZIG=/path/to/zig or ZIG=\"python3 -m ziglang\")" >&2
    exit 1
fi

if [ ! -x "$TLINK" ]; then
    echo "error: $TLINK not found or not executable; run 'make -C ../tlink86 tlink86' first" >&2
    exit 1
fi

cd "$DIR"

"${ZIG_CMD[@]}" build-obj -target x86-freestanding -mcpu=i386 -OReleaseSmall -fno-PIC -fno-PIE -fno-stack-check -fstrip hello.zig -femit-bin=hello.o
../tlink86/tlink86 -o HELLO.386 hello.o

ls -la HELLO.386
