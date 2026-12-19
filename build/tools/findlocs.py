#!/usr/bin/env python3
"""findlocs.py OURS.o SHIPPED.O -> hex Code offsets where the shipped object has
a LOC record (re-selecting the segment at the current position) that ours lacks."""
import sys, os
sys.path.insert(0, os.path.dirname(__file__))
import tobj
def locs(p):
    mb = tobj.module_bytes(open(p, 'rb').read())[0][1]
    out = []; cur = None
    for o, k, d in tobj.parse(mb + b'\xff')[0][0]:
        if k == 'loc': out.append((d, tuple(cur) if cur else None)); cur = list(d)
        elif cur and (k == 'lit' or k[0] == 'w'): cur[0] += len(d)
    return out
a = locs(sys.argv[1]); b = locs(sys.argv[2])
extra = [x for x in b if x not in a or b.count(x) > a.count(x)]
print(' '.join('%02X' % d[0] for d, prev in extra if prev == d and d[1] != 1))
