#!/usr/bin/env python3
"""fix_sources.py DIR   Correct the defects found in the disassembled STDMASTR
sources (copies in DIR; the originals are never touched).  Each changed line
is tagged [fixed]."""
import re, sys, os
os.chdir(sys.argv[1])
def sub(f, old, new):
    if not os.path.exists(f): return
    s = open(f).read()
    if s.count(old) == 0 or '[fixed]' in new and new in s: return   # already fixed
    assert s.count(old) == 1, (f, old[:40], s.count(old))
    open(f, 'w').write(s.replace(old, new))
# BIOS: dispatch table = 19 code-relative stub addresses; FCB image misaligned
sub('BIOS.A', """	WORD	COLDST#,WARMST#,BCST,BCRDR,BCPUN,0x2400,0x2000,0x3300	;0000
	WORD	0x2C00,0x3600,0x3B00,0x4100,0x4500,0x4900	;0010
	BYTE	0x9D,0xA0,0xA4,0xA8,0xAE,0xB2,"!\\0\\0\\0$   "	;001C
""", """	WORD	COLDST#,WARMST#,BCST,BCRDR,BCPUN,BCST+0x0C,BCPUN,BCRDR	;0000 [fixed]
	WORD	BCST+0x17,BCST+0x10,BCST+0x1A,BCST+0x1F,BCST+0x25	;0010 [fixed]
	WORD	BCST+0x29,BCST+0x2D,BCST+0x81,BCST+0x84,BCST+0x88	;001A [fixed]
	WORD	BCST+0x8C,BCST+0x92,BCST+0x96				;0024 [fixed]
""")
sub('BIOS.A', """BTRACK:
	BYTE	0x20,0x20		;002A
BSECT:
	BYTE	0x20,0x20		;002C
BFCB:
	BYTE	"DSK"			;002E
	RES	0x1E			;0031
""", """BTRACK:
	WORD	0			;002A [fixed]
BSECT:
	WORD	0			;002C [fixed]
BFCB:
	BYTE	0,"$       DSK"		;002E [fixed]
	RES	0x15			;003A [fixed]
""")
# BUFMGR, FILMGR: shipped encoding 85 D3 is TEST BX,DX
for f in ('BUFMGR.A', 'FILMGR.A'):
    sub(f, "\tTEST\tDX,BX\t\t\t;", "\tTEST\tBX,DX\t\t\t;")
# LCLMSG, SPLMSG: answer letters are read from inside the prompt strings
sub('LCLMSG.A', "LCLDES::\n", "LCLDES::\nL00A6:\tEQU\tLCLDES+0xA6\t\t;[fixed]\nL00B7:\tEQU\tLCLDES+0xB7\t\t;[fixed]\nL00C3:\tEQU\tLCLDES+0xC3\t\t;[fixed]\n")
sub('SPLMSG.A', "SPLERR::\n", "SPLERR::\nL001A:\tEQU\tSPLERR+0x1A\t\t;[fixed]\nL0022:\tEQU\tSPLERR+0x22\t\t;[fixed]\n")
# NONFIL: Origin#/Unit# are external references (supplied at serialization)
sub('NONFIL.A', "Origin::\tEQU\t2\nUnit::\tEQU\t0x5DE\n", ";Origin/Unit supplied by serialization [fixed]\n")
# MSGFMT: "\08" is not \0 followed by '8' in TASM (it gives 0x08 and drops a byte)
sub('MSGFMT.A', r'\0\0h8((\0\0\08\0((', r'\0\0h8((\0\0\0\070\0((')
if os.path.exists('MSGFMT.A'):
    s = open('MSGFMT.A').read(); open('MSGFMT.A', 'w').write(s.replace(';000D C-fn 13..46', ';000D [fixed] C-fn 13..46', 1))
# NETTBL: shipped 1.43 table has 4 circuits and a 9-byte forwarding table
if not os.path.exists('NETTBL.A'): sys.exit(0)
s = open('NETTBL.A').read()
s, n1 = re.subn(r"CKTAST::\n.*?;0032  circuits 12..15\n", "CKTAST::\n\tWORD\t0,CKTDRA#,0x100,CKTDRB#,0x200,CKTDRC#,0x300,CKTDRD#\t;0002  circuits 0..3 [fixed]\n", s, flags=re.S)
s, n2 = re.subn(r"FWDTBL::\n.*?;0062 forwarding pairs: empty \(0xFF\)\n", "FWDTBL::\n\tBYTE\t0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF\t;0012 [fixed]\n", s, flags=re.S)
assert n1 == n2 and n1 <= 1
open('NETTBL.A', 'w').write(s)
