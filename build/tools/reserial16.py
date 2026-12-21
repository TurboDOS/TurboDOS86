#!/usr/bin/env python3
"""Set the serial origin (and optionally unit) of TurboDOS 8086 .O files in place.
   reserial16.py ORIGIN_HEX [UNIT_HEX] FILE...   (what RS16.COM does)
   Public record: FC <value16> <idx> <name>\\0, for the names Origin and Unit."""
import sys, re
org = int(sys.argv[1], 16); args = sys.argv[2:]
unit = None
if args and re.fullmatch(r'[0-9A-Fa-f]{1,4}', args[0]) and not args[0].upper().endswith('.O'):
    unit = int(args.pop(0), 16)
for f in args:
    d = bytearray(open(f, 'rb').read()); n = 0
    for name, val in ((b'Origin', org), (b'Unit', unit)):
        if val is None: continue
        pat = b'\xfc' + b'....' + name + b'\x00'
        for m in re.finditer(re.escape(b'\xfc') + b'(....)' + re.escape(name + b'\x00'), d, re.S):
            s = m.start() + 1
            d[s:s+2] = val.to_bytes(2, 'little'); n += 1
            break
    open(f, 'wb').write(d)
    print(f, 'records changed:', n)
