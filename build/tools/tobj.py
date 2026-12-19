#!/usr/bin/env python3
"""Parse / compare TurboDOS 8086 TASM .O relocatable object files.

Record format (reverse-engineered):
  0x00-0x1F n             : n+1 literal bytes follow
  0xF8 idx:1 / 0xF9 idx:2 : select symbol for following relocated words
  0xFA off:2 idx:2        : set location counter in segment idx
  0xFB name\\0             : module name
  0xFC val:2 idx:2 name\\0 : public symbol (idx 0 = absolute)
  0xFD size:2 idx:2 name\\0: segment / external symbol definition
  0xF7 text\\0             : TLINK directive (precedes FB), from TASM 'TLINK "..."'
  0x20-0xF6               : (t&0x1F)+1 words follow; t>>5 = 1 absolute,
                            3 segment/symbol-relative, 5 IP-relative, ...
  0xFE a:2 b:2            : end of module
  0xFF                    : end of file
"""
import sys, struct

def cstr(b, i):
    j = b.index(0, i)
    return b[i:j].decode('latin1'), j + 1

def parse(b, start=0):
    """Yield modules; each is list of (offset, kind, data) records."""
    i = start; mods = []; cur = None; pending = None
    while i < len(b):
        if (cur is None or (cur and cur[-1][1] == 'end')) and b[i] == 0xF7:
            # TLINK "..." directive record (e.g. SYSNIT: TLINK "HB"); it is
            # written before the module's FB record
            name, j = cstr(b, i + 1)
            pending = (i, 'tlink', bytes(b[i:j])); i = j
            continue
        t = b[i]; o = i; i += 1
        if t <= 0x1F:
            n = t + 1; rec = ('lit', bytes(b[i:i+n])); i += n
        elif t <= 0xF7:
            n = 2 * ((t & 0x1F) + 1)
            rec = ('w%x' % (t >> 5), bytes(b[i:i+n])); i += n
        elif t == 0xF8:
            rec = ('sel', b[i]); i += 1
        elif t == 0xF9:
            rec = ('sel', b[i] | b[i+1] << 8); i += 2
        elif t == 0xFA:
            off, idx = struct.unpack_from('<HH', b, i); i += 4; rec = ('loc', (off, idx))
        elif t == 0xFB:
            name, i = cstr(b, i); rec = ('mod', name); cur = []; mods.append(cur)
            if pending: cur.append(pending); pending = None
        elif t == 0xFC:
            v, idx = struct.unpack_from('<HH', b, i); i += 4
            name, i = cstr(b, i); rec = ('pub', (name, v, idx))
        elif t == 0xFD:
            v, idx = struct.unpack_from('<HH', b, i); i += 4
            name, i = cstr(b, i); rec = ('sym', (name, v, idx))
        elif t == 0xFE:
            rec = ('end', bytes(b[i:i+4])); i += 4
        elif t == 0xFF:
            if cur is not None: cur.append((o, 'eof', None))
            break
        if cur is None:
            raise ValueError('record before module at %d' % o)
        cur.append((o, rec[0], rec[1]))
    return mods, i

def module_bytes(b):
    """Split a (possibly packaged) .O into per-module byte strings (from FB to FE+4)."""
    out = []; i = 0
    mods, _ = parse(b)
    for m in mods:
        s = m[0][0]
        name = [d for o, k, d in m if k == 'mod'][0]
        e = [o for o, k, d in m if k == 'end'][-1] + 5
        out.append((name, b[s:e]))
    return out

SERIAL = {'Origin', 'Unit'}

def canon(modbytes, origin=None, unit=None):
    """Return module bytes with Origin/Unit public records moved to the front and
    optionally given new values (mimics shipped/serialized layout)."""
    mods, _ = parse(modbytes + b'\xff')
    m = mods[0]
    recs = []
    for k, (o, kind, data) in enumerate(m):
        nxt = m[k+1][0] if k + 1 < len(m) else len(modbytes)
        recs.append((kind, data, modbytes[o:nxt]))
    head = [r for r in recs if r[0] in ('tlink', 'mod')]
    ser = [r for r in recs if r[0] == 'pub' and r[1][0] in SERIAL]
    rest = [r for r in recs if r[0] not in ('tlink', 'mod') and not (r[0] == 'pub' and r[1][0] in SERIAL)]
    have = {r[1][0] for r in ser}
    for nm in ('Origin', 'Unit'):
        if nm not in have and origin is not None:
            ser.append(('pub', (nm, 0, 0), b''))
    ser.sort(key=lambda r: ['Origin', 'Unit'].index(r[1][0]))
    out = b''.join(r[2] for r in head)
    for kind, (name, v, idx), raw in ser:
        if name == 'Origin' and origin is not None: v = origin
        if name == 'Unit' and unit is not None: v = unit
        out += b'\xfc' + struct.pack('<HH', v, idx) + name.encode() + b'\0'
    out += b''.join(r[2] for r in rest)
    return out

def summary(modbytes):
    mods, _ = parse(modbytes + b'\xff')
    m = mods[0]
    name = [d for o, k, d in m if k == 'mod'][0]
    syms = {}; pubs = {}; segimg = {}; loc = None; sel = None
    for o, kind, d in m:
        if kind == 'sel': sel = d
        if kind == 'sym': syms[d[2]] = (d[0], d[1])
        elif kind == 'pub': pubs[d[0]] = (d[1], d[2])
        elif kind == 'loc': loc = list(d)
        elif kind == 'lit':
            segimg.setdefault(loc[1], []).append((loc[0], 'B', d)); loc[0] += len(d)
        elif kind[0] == 'w':
            k2 = kind if kind == 'w1' else '%s@%s' % (kind, syms.get(sel, (sel,))[0])
            segimg.setdefault(loc[1], []).append((loc[0], k2, d)); loc[0] += len(d)
    return name, syms, pubs, segimg

if __name__ == '__main__':
    for f in sys.argv[1:]:
        b = open(f, 'rb').read()
        for name, mb in module_bytes(b):
            n, syms, pubs, img = summary(mb)
            print(f, name, len(mb), 'syms', syms, 'pubs', pubs)
