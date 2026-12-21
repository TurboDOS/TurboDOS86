#!/usr/bin/env python3
"""Adapt the QEMU SMP modules (copied into pcsmp/) to the PC SMP layout:
IPC block 64 KB at phys 0x70000 (BSP 7000:0000, APs F000:0000), status table
at +0x0340, console rings 256 B at +0xC000 + (k-1)*0x400, up to 11 APs,
SIPI trampoline at 0x6F000."""
import sys, os

D = sys.argv[1]

def edit(name, pairs):
    p = os.path.join(D, name)
    s = open(p).read()
    for old, new, n in pairs:
        c = s.count(old)
        assert c == n, f"{name}: expected {n} x {old!r}, found {c}"
        s = s.replace(old, new)
    open(p, "w").write(s)
    print("edited", name)

edit("CKTSMP.A", [
    ("STBASE:\tWORD\t0x0240", "STBASE:\tWORD\t0x0340", 1),
    ("\t; STBASE = 0x0240 + (k - 1) * 16", "\t; STBASE = 0x0340 + (k - 1) * 16", 1),
    ("\tADD\tAX,=0x0240\n", "\tADD\tAX,=0x0340\n", 1),
    ("its private RAM at 0x0000:04F0 by the BSP before boot.",
     "its private RAM at 0x0000:04F0 by the BSP before boot. PC SMP: IPC at\n;  phys 0x00070000 (64 KB), status table at +0x0340, up to 11 APs.", 1),
])

edit("CKTSMPM.A", [
    ("IPCSEG\t==\t0x8000", "IPCSEG\t==\t0x7000\t\t\t; PC SMP: IPC at phys 0x70000 (64 KB)", 1),
    ("\tADD\tBX,=0x0240\n", "\tADD\tBX,=0x0340\n", 2),
])

edit("NITSMP.A", [
    ("\tADD\tSI,=0x0244\t\t; +0x0240 + 0x04 (com)", "\tADD\tSI,=0x0344\t\t; +0x0340 + 0x04 (com)", 1),
    ("\tADD\tAX,=0x0246\t\t; +0x0240 + 0x06 (ticks)", "\tADD\tAX,=0x0346\t\t; +0x0340 + 0x06 (ticks)", 1),
])

edit("CONSMP.A", [
    ("CONOFF\t==\t0x7400\t\t\t; start of per-AP console rings", "CONOFF\t==\t0xC000\t\t\t; start of per-AP console rings (PC SMP)", 1),
    ("RINGSH\t==\t6\t\t\t; 64 bytes per ring", "RINGSH\t==\t8\t\t\t; 256 bytes per ring", 1),
    ("RINGMK\t==\t63\t\t\t; wrap mask (0..63)", "RINGMK\t==\t255\t\t\t; wrap mask (0..255)", 1),
    ("INBASE:\tWORD\t0x7400", "INBASE:\tWORD\t0xC000", 1),
    ("OUBASE:\tWORD\t0x7480", "OUBASE:\tWORD\t0xC200", 1),
    ("\tBYTE\t0xC1,0xE0,0x08\t\t; SHL AX, 8 (* 0x100)", "\tBYTE\t0xC1,0xE0,0x0A\t\t; SHL AX, 10 (* 0x400)", 1),
    ("\tADD\tAX,=0x0080\n\tMOV\tOUBASE,AX", "\tADD\tAX,=0x0200\n\tMOV\tOUBASE,AX", 1),
    (";    Per AP k (1..7), base = 0x7400 + (k - 1) * 0x100:\n;      IN  ring (host/BSP -> AP): base + 0x0000 (head, tail, buf[64])\n;      OUT ring (AP -> host/BSP): base + 0x0080 (head, tail, buf[64])",
     ";    PC SMP: per AP k (1..11), base = 0xC000 + (k - 1) * 0x400:\n;      IN  ring (host/BSP -> AP): base + 0x0000 (head, tail, buf[256])\n;      OUT ring (AP -> host/BSP): base + 0x0200 (head, tail, buf[256])", 1),
])

edit("SMPLIST.A", [
    ("\tMOV\tAX,=0x8000\n", "\tMOV\tAX,=0x7000\n", 1),
    ("\tMOV\tBX,=0x0240", "\tMOV\tBX,=0x0340", 1),
])

edit("SMPRESET.A", [
    ("IPCSEG\t==\t0x8000", "IPCSEG\t==\t0x7000\t\t\t; PC SMP: IPC at phys 0x70000", 1),
    ("USAGE:\tBYTE\t\"Usage: SMPRESET <1..7>\",13,10,\"$\"", "USAGE:\tBYTE\t\"Usage: SMPRESET <1..11>\",13,10,\"$\"", 1),
    ("NOIPC:\tBYTE\t\"Must run on BSP master (IPC at 0x8000).\",13,10,\"$\"", "NOIPC:\tBYTE\t\"Must run on BSP master (IPC at 0x7000).\",13,10,\"$\"", 1),
    # decimal AP number, 1..11
    ("__DG:\tSUB\tAL,='0'\n\tCMP\tAL,=1\n\tJB\t__USG\n\tCMP\tAL,=7\n\tJA\t__USG\n\tXOR\tAH,AH\n\tMOV\tAPNUM,AX\n",
     "__DG:\tXOR\tDX,DX\t\t\t; decimal AP number\n__DN:\tMOV\tAL,[SI]\n\tSUB\tAL,='0'\n\tCMP\tAL,=9\n\tJA\t__DE\n\tXOR\tAH,AH\n\tXCHG\tAX,DX\n\tMOV\tBL,=10\n\tMUL\tBL\n\tADD\tDX,AX\n\tINC\tSI\n\tLOOP\t__DN\n__DE:\tCMP\tDX,=1\n\tJB\t__USG\n\tCMP\tDX,=11\n\tJA\t__USG\n\tMOV\tAPNUM,DX\n", 1),
    ("\tADD\tDI,=0x0240\n", "\tADD\tDI,=0x0340\n", 1),
    ("\t; 3. Zero AP k CONSMP IN/OUT rings (0x8000:7400 + (k-1)*0x100, 256 B)\n\tMOV\tDI,APNUM\n\tDEC\tDI\n\tBYTE\t0xC1,0xE7,0x08\n\tADD\tDI,=0x7400\n\tMOV\tCX,=128\n",
     "\t; 3. Zero AP k CONSMP IN/OUT rings (0x7000:C000 + (k-1)*0x400, 1 KB)\n\tMOV\tDI,APNUM\n\tDEC\tDI\n\tBYTE\t0xC1,0xE7,0x0A\n\tADD\tDI,=0xC000\n\tMOV\tCX,=512\n", 1),
    ("\tBYTE\t0x66,0xB8,0x9F,0x46,0x00,0x00\t; ICR lo = 0x0000469F (SIPI vec 0x9F)",
     "\tBYTE\t0x66,0xB8,0x6F,0x46,0x00,0x00\t; ICR lo = 0x0000466F (SIPI vec 0x6F)", 1),
])
print("ok")
