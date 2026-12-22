#!/bin/sh
# Fetch the lwIP 2.2.1 sources that TCPIP.386 is built from.
# Usage: ./fetch-lwip.sh [DEST]    (default: lwip-source next to this script)
set -eu

COMMIT=77dcd25a72509eb83f72b033d219b1d40cd8eb95   # tag STABLE-2_2_1_RELEASE
DIR=$(cd "$(dirname "$0")" && pwd)
DEST=${1:-$DIR/lwip-source}

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

curl -fsSL -o "$TMP/lwip.tar.gz" "https://github.com/lwip-tcpip/lwip/archive/$COMMIT.tar.gz"
tar -xzf "$TMP/lwip.tar.gz" -C "$TMP"
SRC=$TMP/lwip-$COMMIT
(cd "$SRC" && sha256sum -c --quiet "$DIR/lwip-source.sha256")

while read -r _ name; do
    mkdir -p "$DEST/$(dirname "$name")"
    cp "$SRC/$name" "$DEST/$name"
done < "$DIR/lwip-source.sha256"
echo "lwIP 2.2.1 sources are in $DEST"
