#!/bin/bash
# The shared sources here are the master; TurboDOS_Z80 and TurboDOS-Zig have copies.
#
#   cmds/copies.sh FOLDER...         compare: TurboDOS_Z80/cmds, TurboDOS-Zig/src/user/cmds
#   cmds/copies.sh --copy FOLDER...  copy them there
set -eu
src=$(cd "$(dirname "$0")" && pwd)
copy=
[ "${1:-}" != --copy ] || { copy=1; shift; }
[ $# != 0 ] || { sed -n '2,/^set/p' "$0" | sed '$d'; exit 2; }
bad=0
for d; do
    for f in tdos.h dir.c mount.c; do
        [ -z "$copy" ] || cp "$src/$f" "$d/$f"
        cmp "$src/$f" "$d/$f" || bad=1
    done
done
exit $bad
