#!/bin/sh
# Fetch the sources of wolfSSL 5.9.6 and wolfSSH 1.6.0 for TCPIPS.386. Both are under
# the GNU General Public License, version 3: see README.md before you pass on a binary.
# wolfSSH is not used yet.
# Usage: ./fetch-wolf.sh [DEST]    (default: wolf-source next to this script)
set -eu

SSL=e45c9bb894c69176b7c1b8c45aa04fbe258a3370    # tag v5.9.6-stable
SSH=8221e4ee48c93da6cea3325a91de2ecc00ae5f56    # tag v1.6.0-stable
DIR=$(cd "$(dirname "$0")" && pwd)
DEST=${1:-$DIR/wolf-source}

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

fetch() {       # name, commit
    curl -fsSL -o "$TMP/$1.tar.gz" "https://github.com/wolfSSL/$1/archive/$2.tar.gz"
    tar -xzf "$TMP/$1.tar.gz" -C "$TMP"
    (cd "$TMP/$1-$2" && sha256sum -c --quiet "$DIR/$1-source.sha256")
    while read -r _ name; do
        mkdir -p "$DEST/$1/$(dirname "$name")"
        cp "$TMP/$1-$2/$name" "$DEST/$1/$name"
    done < "$DIR/$1-source.sha256"
}

fetch wolfssl $SSL
fetch wolfssh $SSH
echo "wolfSSL 5.9.6 and wolfSSH 1.6.0 sources are in $DEST"
