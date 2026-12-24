#!/usr/bin/env python3
"""Compare freshly assembled .o modules against shipped modules.
usage: compare.py <builddir> <shippeddir> MOD...

Modules listed in ../changed-1.44.txt differ on purpose: they are reported as
CHANGED IN 1.44 with the reason, not as DIFFERS.
"""
import sys, os
sys.path.insert(0, os.path.dirname(__file__))
import tobj

def load(path):
    return tobj.module_bytes(open(path, 'rb').read())[0][1]

def find(d, m):
    for n in (m + '.O', m.lower() + '.o', m + '.o'):
        if os.path.exists(os.path.join(d, n)): return os.path.join(d, n)

def img_diff(a, b):
    na, sa, pa, ia = tobj.summary(a); nb, sb, pb, ib = tobj.summary(b)
    notes = []
    sa2 = {v[0]: v[1] for v in sa.values()}; sb2 = {v[0]: v[1] for v in sb.values()}
    for k in sorted(set(sa2) | set(sb2)):
        if sa2.get(k) != sb2.get(k): notes.append('sym %s size/ext %s vs %s' % (k, sa2.get(k), sb2.get(k)))
    for k in sorted(set(pa) | set(pb)):
        if k in tobj.SERIAL: continue
        if pa.get(k) != pb.get(k): notes.append('pub %s %s vs %s' % (k, pa.get(k), pb.get(k)))
    # flatten segment images to byte maps
    def flat(img, syms):
        out = {}
        for idx, ents in img.items():
            seg = syms[idx][0]
            for off, kind, d in ents:
                for j, x in enumerate(d): out[(seg, off + j)] = (x, kind)
        return out
    fa = flat(ia, sa); fb = flat(ib, sb)
    diffs = [k for k in sorted(set(fa) | set(fb)) if fa.get(k) != fb.get(k)]
    if diffs:
        segs = {}
        for s, o in diffs: segs.setdefault(s, []).append(o)
        for s, offs in segs.items():
            notes.append('%s: %d byte(s) differ, first at %04X' % (s, len(offs), offs[0]))
    return notes

def main():
    bdir, sdir, mods = sys.argv[1], sys.argv[2], sys.argv[3:]
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'changed-1.44.txt')) as f:
        changed = dict(line.rstrip().split(None, 1) for line in f if line.strip())
    res = {}
    for m in mods:
        bp = find(bdir, m); sp = find(sdir, m)
        if not bp: res[m] = ('NO BUILD', []); continue
        a = load(bp); b = load(sp)
        sb = tobj.summary(b)[2]
        if a == b: res[m] = ('EXACT', []); continue
        ca = tobj.canon(a, sb['Origin'][0], sb['Unit'][0]) if 'Origin' in sb else a
        bj = b
        mods_b, _ = tobj.parse(b + b'\xff')
        junk = []
        if junk: bj = b[len(junk[0]):]
        if ca == b: res[m] = ('MATCH (serial only)', []); continue
        if ca == bj: res[m] = ('MATCH (serial + 4-byte prefix %s in shipped)' % junk[0].hex(' '), []); continue
        notes = img_diff(a, bj)
        if not notes:
            la = [d for o, k, d in tobj.parse(ca + b'\xff')[0][0] if k == 'loc']
            lb = [d for o, k, d in tobj.parse(bj + b'\xff')[0][0] if k == 'loc']
            extra = len(lb) - len(la)
            pre = ' + 4-byte prefix in shipped' if junk else ''
            res[m] = ('SAME CODE/DATA (serial%s; shipped has %d extra LOC switch records)' % (pre, extra), [])
        else:
            res[m] = ('CHANGED IN 1.44 (%s)' % changed[m] if m in changed else 'DIFFERS', notes)
    for m in mods:
        st, notes = res[m]
        print('%-8s %s' % (m, st))
        for n in notes[:8]: print('           ' + n)
    print()
    from collections import Counter
    print(Counter(r[0].split(' (')[0] for r in res.values()))

main()
