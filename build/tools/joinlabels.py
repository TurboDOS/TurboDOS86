#!/usr/bin/env python3
"""joinlabels.py SRC.A OUT.A SHIPPED.O

TASM records symbols in the order it first meets them, and on a line such as
"LABEL::  CALL  OTHER" it meets OTHER before LABEL.  The shipped objects show
that some labels were written on the same line as the following statement.
Join a label onto its next statement only where the shipped object's symbol
order says the operand symbol was seen first.  Nothing else is changed."""
import re, sys, os
sys.path.insert(0, os.path.dirname(__file__))
import tobj
LAB = re.compile(r'^([A-Za-z_][A-Za-z0-9_]*)(::?)\s*(;.*)?$')
NAME = re.compile(r'[A-Za-z_][A-Za-z0-9_]*')
src, out, shipped = sys.argv[1:4]
mb = tobj.module_bytes(open(shipped, 'rb').read())[0][1]
order = [d[0] for o, k, d in tobj.parse(mb + b'\xff')[0][0] if k in ('sym', 'pub')]
pos = {n: i for i, n in enumerate(order)}
lines = open(src, newline='').read().split('\n')
seen = set(); res = []; i = 0; joined = []
while i < len(lines):
    ln = lines[i]
    m = LAB.match(ln.rstrip('\r'))
    if m and i + 1 < len(lines) and m.group(1) in pos:
        nxt = lines[i + 1]; st = nxt.lstrip()
        code = st.split(';')[0]
        if nxt[:1] in ('\t', ' ') and code and not re.match(r'(EQU|END|LOC|MODULE|RES|BYTE|WORD)\b', code):
            refs = [n for n in NAME.findall(code) if n in pos and n not in seen]
            if any(pos[n] < pos[m.group(1)] for n in refs):
                res.append(m.group(1) + m.group(2) + nxt); joined.append(m.group(1))
                for n in refs: seen.add(n)
                seen.add(m.group(1)); i += 2; continue
    code = ln.split(';')[0]
    for n in NAME.findall(code): seen.add(n)
    res.append(ln); i += 1
open(out, 'w', newline='').write('\n'.join(res))
if joined: print(os.path.basename(src), 'joined:', ' '.join(joined))
