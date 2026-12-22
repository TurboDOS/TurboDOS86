#!/bin/sh
# Fetch the flat assembler 1.73.32 core sources used by fasm.asm.
# Usage: ./fetch-fasm.sh [DEST]    (default: fasm-source next to this script)
set -eu

COMMIT=825d63c3c0982ae0d459faa430c8d21b8e604777   # upstream "release 1.73.32"
DIR=$(cd "$(dirname "$0")" && pwd)
DEST=${1:-$DIR/fasm-source}

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

curl -fsSL -o "$TMP/fasm.tar.gz" "https://github.com/tgrysztar/fasm/archive/$COMMIT.tar.gz"
tar -xzf "$TMP/fasm.tar.gz" -C "$TMP"
SRC=$TMP/fasm-$COMMIT/SOURCE
(cd "$SRC" && sha256sum -c --quiet "$DIR/fasm-source.sha256")

# Upstream names are upper case; fasm.asm includes lower-case names.
mkdir -p "$DEST"
while read -r _ name; do
    cp "$SRC/$name" "$DEST/$(echo "$name" | tr 'A-Z' 'a-z')"
done < "$DIR/fasm-source.sha256"
cp "$TMP/fasm-$COMMIT/LICENSE.TXT" "$DEST/LICENSE.TXT"
echo "fasm 1.73.32 sources are in $DEST"
