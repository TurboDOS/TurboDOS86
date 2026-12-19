#!/usr/bin/env python3
"""serialize.py IN.O OUT.O ORIGIN UNIT

Stamp a TASM object with a TurboDOS serial number the way the shipped
distribution objects are stamped: any Origin/Unit public records are removed
and two absolute publics 'Origin' and 'Unit' are placed first, right after the
module-name record.  ORIGIN and UNIT accept 0x.. hex.  The rest of the file
(including 128-byte zero padding) is rebuilt unchanged."""
import sys, os
sys.path.insert(0, os.path.dirname(__file__))
import tobj
src, dst, org, unit = sys.argv[1], sys.argv[2], int(sys.argv[3], 0), int(sys.argv[4], 0)
b = open(src, 'rb').read()
mods = tobj.module_bytes(b)
out = b''.join(tobj.canon(mb, org, unit) for n, mb in mods) + b'\xff'
out += b'\0' * (-len(out) % 128)
open(dst, 'wb').write(out)
