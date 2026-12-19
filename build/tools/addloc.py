#!/usr/bin/env python3
"""addloc.py FILE.A OFFSET...  Insert an empty 'LOC Data# / LOC Code#' pair
before the code statement at each hex OFFSET (located by its ;XXXX comment,
searching after the first LOC Code#).  TASM then emits a LOC record there,
as the shipped object has (the original source declared RES-only data at
that point)."""
import re, sys
f = sys.argv[1]; offs = [int(x, 16) for x in sys.argv[2:]]
lines = open(f, newline='').read().split('\n')
start = next(i for i, l in enumerate(lines) if re.match(r'\s+LOC\s+Code#', l))
for off in offs:
    pat = re.compile(r'^[^;]*\S[^;]*;%04X\b' % off, re.I)
    i = next(i for i in range(start, len(lines)) if pat.match(lines[i]) and not re.match(r'\s*(;|$)', lines[i]))
    # keep any label-only lines immediately above with the statement
    j = i
    while j > start and re.match(r'^[A-Za-z_]\w*::?\s*(;.*)?$', lines[j - 1]): j -= 1
    lines[j:j] = ['\tLOC\tData#\t\t\t;[exact: original had RES-only data here]', '\tLOC\tCode#']
open(f, 'w', newline='').write('\n'.join(lines))
