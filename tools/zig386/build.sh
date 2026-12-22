#!/bin/bash
set -euo pipefail

DIR=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
ZIG=${ZIG:-zig}
TLINK="$DIR/../tlink86/tlink86"

if ! command -v "$ZIG" >/dev/null 2>&1 && [ ! -x "$ZIG" ]; then
    echo "error: '$ZIG' compiler not found on PATH (set ZIG=/path/to/zig)" >&2
    exit 1
fi

if [ ! -x "$TLINK" ]; then
    echo "error: $TLINK not found or not executable; run 'make -C ../tlink86 tlink86' first" >&2
    exit 1
fi

cd "$DIR"

"$ZIG" build-obj -target x86-freestanding -mcpu=i386 -OReleaseSmall -fno-PIC -fno-PIE -fno-stack-check -fstrip hello.zig -femit-bin=hello.o
../tlink86/tlink86 -o HELLO.386 hello.o

ls -la HELLO.386
