#!/usr/bin/env python3
"""Generate pcsmp/SMPMAIN.A: new real-mode boot code for a PXE-booted PC,
the NASM-assembled leaf routines (blobs.asm) as BYTE lines, and the
trampoline + 32-bit V86 monitor from the QEMU SMPMAIN with the IPC block
moved to 0x70000 and an AP-count cap."""
import re, subprocess, sys

src_smpmain, blobs_bin, blobs_lst, out = sys.argv[1:5]
old = open(src_smpmain).read()

# --- trampoline + monitor from the QEMU SMPMAIN -----------------------------
tail = old[old.index(";==============================================================================\n;  TRMP0"):]
tail = tail.replace("\tEND\tSTART", "")

def rep(s, a, b, n=1):
    c = s.count(a)
    assert c == n, f"expected {n} x {a!r}, found {c}"
    return s.replace(a, b)

tail = rep(tail, ";  TRMP0 - 16-bit AP real-mode trampoline, copied to linear 0x00008000",
                 ";  TRMP0 - 16-bit AP real-mode trampoline, copied to linear 0x0006F000")
tail = rep(tail, "\tMOV\tAX,=0x9F00\n", "\tMOV\tAX,=0x6F00\n")
tail = rep(tail, "\tBYTE\t0x0F,0x01,0x16,0x20,0x00\t; LGDT [0x9F00:0x0020]", "\tBYTE\t0x0F,0x01,0x16,0x20,0x00\t; LGDT [0x6F00:0x0020]")
tail = rep(tail, "\tWORD\t0xF028,0x0009\n", "\tWORD\t0xF028,0x0006\n")
# IPC block 0x00080000 -> 0x00070000
tail = rep(tail, "__LK:\tBYTE\t0x86,0x05,0x10,0x00,0x08,0x00", "__LK:\tBYTE\t0x86,0x05,0x10,0x00,0x07,0x00")
tail = rep(tail, "\t; Acquire spinlock at 0x00080010", "\t; Acquire spinlock at 0x00070010")
tail = rep(tail, "0x0F,0xB7,0x0D,0x1C,0x00,0x08,0x00\t; MOVZX ECX, WORD [0x0008001C]", "0x0F,0xB7,0x0D,0x1C,0x00,0x07,0x00\t; MOVZX ECX, WORD [0x0007001C]")
tail = rep(tail, "0x66,0xC7,0x05,0x1C,0x00,0x08,0x00,0x00,0x00 ; WORD [0x0008001C] = 0", "0x66,0xC7,0x05,0x1C,0x00,0x07,0x00,0x00,0x00 ; WORD [0x0007001C] = 0")
tail = rep(tail, "0x0F,0xB7,0x0D,0x06,0x00,0x08,0x00\t; MOVZX ECX, WORD [0x00080006]", "0x0F,0xB7,0x0D,0x06,0x00,0x07,0x00\t; MOVZX ECX, WORD [0x00070006]")
tail = rep(tail, "0x66,0x89,0x0D,0x06,0x00,0x08,0x00\t; WORD [0x00080006] = CX", "0x66,0x89,0x0D,0x06,0x00,0x07,0x00\t; WORD [0x00070006] = CX")
tail = rep(tail, "\tBYTE\t0xC6,0x05,0x10,0x00,0x08,0x00,0x00\t; release spinlock\n",
    "\tBYTE\t0xC6,0x05,0x10,0x00,0x07,0x00,0x00\t; release spinlock\n"
    "\t; More CPUs woke than SMPMAIN listed (ap_max at 0x00070008): park this one\n"
    "\tBYTE\t0x3B,0x0D,0x08,0x00,0x07,0x00\t; CMP ECX, [0x00070008]\n"
    "\tBYTE\t0x76,0x04\t\t\t; JBE +4\n"
    "\tBYTE\t0xFA\t\t\t\t; CLI\n"
    "\tBYTE\t0xF4\t\t\t\t; HLT\n"
    "\tBYTE\t0xEB,0xFD\t\t\t; JMP $-1 (HLT)\n")
tail = rep(tail, "\t; slot_ptr = 0x00080020 + k * 64", "\t; slot_ptr = 0x00070020 + k * 64")
tail = rep(tail, "\tBYTE\t0x81,0xC7,0x20,0x00,0x08,0x00\n", "\tBYTE\t0x81,0xC7,0x20,0x00,0x07,0x00\n")
tail = rep(tail, "\t; Alias 0xF0000..0xF7FFF -> shared IPC phys 0x00080000\n\tBYTE\t0x8D,0xBE,0xC0,0x13,0x00,0x00\n\tBYTE\t0xB8,0x07,0x00,0x08,0x00\n\tBYTE\t0xB9,0x08,0x00,0x00,0x00\n",
                 "\t; Alias 0xF0000..0xFFFFF -> shared IPC phys 0x00070000 (64 KB)\n\tBYTE\t0x8D,0xBE,0xC0,0x13,0x00,0x00\n\tBYTE\t0xB8,0x07,0x00,0x07,0x00\n\tBYTE\t0xB9,0x10,0x00,0x00,0x00\n")
# timer initial count calibrated by the BSP (IPC + 0x0C) instead of a constant
tail = rep(tail, "\tBYTE\t0xC7,0x05,0x80,0x03,0xE0,0xFE,0x00,0x00,0x10,0x00\n",
                 "\tBYTE\t0xA1,0x0C,0x00,0x0F,0x00\t\t; MOV EAX, [0x000F000C] (calibrated; paging on: IPC alias)\n\tBYTE\t0xA3,0x80,0x03,0xE0,0xFE\t\t; MOV [0xFEE00380], EAX\n")
tail = rep(tail, "\t; Enable Local APIC (SVR = 0x1FF) + periodic timer (vec 0x40, div 16, ~50 Hz)",
                 "\t; Enable Local APIC (SVR = 0x1FF) + periodic timer (vec 0x40, div 16, 50 Hz from\n\t; the count SMPMAIN calibrated against the BIOS tick)")

# --- the NASM leaf routines as BYTE lines -----------------------------------
blob = open(blobs_bin, "rb").read()
lst = open(blobs_lst).read().splitlines()
labels = {}
for i, line in enumerate(lst):
    m = re.match(r"\s*\d+\s+(findap|calib|startap):", line)
    if m:
        for nxt in lst[i + 1:]:
            mm = re.match(r"\s*\d+\s+([0-9A-F]{8})\s", nxt)
            if mm:
                labels[int(mm.group(1), 16)] = m.group(1).upper()
                break
assert sorted(labels.values()) == ["CALIB", "FINDAP", "STARTAP"], labels
blines = []
off = 0
bounds = sorted(labels) + [len(blob)]
for i, start in enumerate(sorted(labels)):
    end = bounds[i + 1]
    blines.append(f"{labels[start]}:")
    for j in range(start, end, 12):
        chunk = blob[j:min(j + 12, end)]
        blines.append("\tBYTE\t" + ",".join(f"0x{b:02X}" for b in chunk))
blobtxt = "\n".join(blines) + "\n"

HEAD = r""";==============================================================================
;  SMPMAIN.A - TurboDOS 86 SMP / V86 boot for a real PC booted over PXE.
;  100% TurboDOS TASM.CMD source (all symbols <= 6 chars); the 386 leaf
;  routines FINDAP, CALIB and STARTAP are BYTE lines from blobs.asm.
;
;  The PXE loader (bootsmp.0) downloads the boot image OSSLAVEP.SYS from
;  tdfsd to 0050:0000 and jumps there:
;    +0x0000  SMPMAIN.SYS (this, <= 8 KB)  -> moves itself to 6000:0000
;    +0x2000  OSSLAVES.SYS (<= 24 KB)      -> each AP's 1 MB slice
;    +0x8000  OSMASTRS.SYS (<= 60 KB)      -> 0050:0000 for the BSP, last
;  SMPMAIN then
;    - checks INT 12h (the UNDI stack sits above 512 KB),
;    - clears the shared IPC block at 0x70000 (64 KB, APs see F000:0000),
;    - copies the AP trampoline to 0x6F000 and the V86 monitor to 0x100000,
;    - calibrates the Local APIC timer against the BIOS tick (CALIB),
;    - lists the enabled APs from the ACPI MADT, else the MP table (FINDAP),
;      at most 11 (consoles Alt-F1..Alt-F11; Alt-F12 is the BSP),
;    - loads OSSLAVES into each AP's slice and starts each AP with a
;      directed INIT-SIPI-SIPI (STARTAP), waits for them to check in,
;    - moves OSMASTRS to 0050:0000 and jumps to it.
;  Messages go to the screen through the BIOS.
;
;  Memory: 0x00500-0x6EFFF BSP TurboDOS, 0x6F000 trampoline, 0x70000-0x7FFFF
;  IPC, 0x80000 up to INT 12h free (UNDI above), 0x100000 monitor,
;  0x110000 + k*0x4000 per-AP tables, 0x1E8000 pristine OSSLAVES,
;  0x200000 + (k-1)*0x100000 AP k's 1 MB.
;==============================================================================
	MODULE	"SMPMAIN"
	TLINK	"HB"

TRPSEG	==	0x6F00			; 0x0006F000 (SIPI vector 0x6F)
IPCSEG	==	0x7000			; 0x00070000 shared IPC block (64 KB)
RUNSEG	==	0x6000			; where SMPMAIN runs
SLVSEG	==	0x0250			; OSSLAVES.SYS in the boot image
MSTSEG	==	0x0850			; OSMASTRS.SYS in the boot image
MAXAPS	==	11			; Alt-F1..Alt-F11

	LOC	Code#

START::
	CLI				; move to RUNSEG: OSMASTRS goes to 0050:0000
	MOV	AX,CS
	MOV	DS,AX
	XOR	SI,SI
	MOV	AX,=RUNSEG
	MOV	ES,AX
	XOR	DI,DI
	MOV	CX,=0x1000		; 8 KB
	CLD
	REP MOVS WORD
	BYTE	0xEA			; JMP FAR RUNSEG:RUN
	WORD	&RUN
	WORD	RUNSEG
RUN:	MOV	AX,CS
	MOV	DS,AX
	MOV	ES,AX
	MOV	SS,AX
	MOV	SP,=0xEF00		; below the trampoline at 0x6F000
	STI
	MOV	SI,&SBAN
	CALL	PRSTR
	INT	0x12			; the UNDI stack must sit above the IPC block
	CMP	AX,=512
	JAE	__M
	MOV	SI,&SNOMEM
	CALL	PRSTR
	JMP	HANG
__M:
	; Enable Fast A20 (port 0x92), enter unreal mode (ES 4 GB limit)
	IN	AL,=0x92
	OR	AL,=0x02
	AND	AL,=0xFE
	OUT	=0x92,AL
	CALL	UNREAL

	; Clear the shared IPC block at 0x7000:0000 (64 KB) and write its header
	PUSH	ES
	MOV	AX,=IPCSEG
	MOV	ES,AX
	XOR	DI,DI
	MOV	CX,=0x8000
	XOR	AX,AX
	CLD
	REP	STOS	WORD
	BYTE	0x26,0xC7,0x06,0x00,0x00,0x54,0x44	; "TD"
	BYTE	0x26,0xC7,0x06,0x02,0x00,0x4F,0x53	; "OS"
	BYTE	0x26,0xC7,0x06,0x04,0x00,0x03,0x00	; version 3 (PC SMP)
	POP	ES

	; Copy the AP trampoline to TRPSEG:0000
	PUSH	ES
	MOV	AX,=TRPSEG
	MOV	ES,AX
	XOR	DI,DI
	MOV	SI,&TRMP0
	MOV	CX,&TRMP1
	SUB	CX,SI
	CLD
	REP	MOVS	BYTE
	POP	ES

	; Patch runtime IDT handler offsets relative to MON32
	MOV	AX,&GPISR
	SUB	AX,&MON32
	MOV	BX,&GPOFF
	MOV	[BX],AX
	MOV	AX,&TMRISR
	SUB	AX,&MON32
	MOV	BX,&TMROFF
	MOV	[BX],AX

	; Copy the 32-bit V86 monitor to physical 0x00100000
	MOV	SI,&MON32
	MOV	CX,&MONEND
	SUB	CX,SI
	XOR	AX,AX
	MOV	ES,AX			; flat ES (base 0, limit 4 GB)
	BYTE	0x66,0xBF,0x00,0x00,0x10,0x00	; MOV EDI, 0x00100000
	CLD
__CM:	LODS	BYTE
	BYTE	0x67,0x26,0x88,0x07	; MOV ES:[EDI], AL
	BYTE	0x66,0x47		; INC EDI
	LOOP	__CM

	; Local APIC timer: count for 50 Hz, stored at IPC + 0x0C
	CALL	CALIB
	PUSH	AX
	MOV	SI,&STMR
	CALL	PRSTR
	BYTE	0x66,0xC1,0xE8,0x10	; SHR EAX, 16
	CALL	PRH16
	POP	AX
	CALL	PRH16
	CALL	PRNL

	; The BSP's APIC ID, then the list of APs
	BYTE	0x66,0xBE,0x20,0x00,0xE0,0xFE	; MOV ESI, 0xFEE00020
	BYTE	0x67,0x26,0x66,0x8B,0x06	; MOV EAX, ES:[ESI]
	BYTE	0x66,0xC1,0xE8,0x18		; SHR EAX, 24
	MOV	BL,AL
	MOV	DI,&APIDS
	MOV	CX,=MAXAPS
	CALL	FINDAP
	MOV	NAPS,CX
	MOV	SI,&SNONE
	CMP	AL,=1
	JNZ	__S2
	MOV	SI,&SMADT
__S2:	CMP	AL,=2
	JNZ	__S3
	MOV	SI,&SMPT
__S3:	CALL	PRSTR
	MOV	AX,NAPS
	CALL	PRH8
	CALL	PRNL
	PUSH	ES			; ap_max = NAPS in the IPC header
	MOV	AX,=IPCSEG
	MOV	ES,AX
	MOV	AX,NAPS
	BYTE	0x26,0xA3,0x08,0x00
	POP	ES
	CMP	NAPS,=0
	JNZ	__CP
	JMP	BSPGO			; no APs: the BSP runs alone

__CP:	; Pristine OSSLAVES.SYS (24 KB) at 0x001E8000 for SMPRESET.CMD
	PUSH	DS
	BYTE	0x66,0xBF,0x00,0x80,0x1E,0x00
	MOV	AX,=SLVSEG
	MOV	DS,AX
	XOR	SI,SI
	MOV	CX,=0x6000
	CLD
__PR:	LODS	BYTE
	BYTE	0x67,0x26,0x88,0x07
	BYTE	0x66,0x47
	LOOP	__PR
	POP	DS

	; OSSLAVES.SYS into each AP k's slice (+0x00500), AP_SLOT = k at +0x04F0
	MOV	BX,=1
__APCP:	CMP	BX,NAPS
	JA	__APCD
	BYTE	0x66,0x31,0xC0		; EAX = (k + 1) * 0x00100000
	MOV	AX,BX
	INC	AX
	BYTE	0x66,0xC1,0xE0,0x14	; SHL EAX, 20
	BYTE	0x66,0x89,0xC7		; MOV EDI, EAX
	BYTE	0x66,0x81,0xC7,0xF0,0x04,0x00,0x00
	MOV	AL,BL
	BYTE	0x67,0x26,0x88,0x07
	BYTE	0x66,0x47
	MOV	AL,BH
	BYTE	0x67,0x26,0x88,0x07
	BYTE	0x66,0x89,0xC7		; MOV EDI, EAX
	BYTE	0x66,0x81,0xC7,0x00,0x05,0x00,0x00
	PUSH	DS
	MOV	AX,=SLVSEG
	MOV	DS,AX
	XOR	SI,SI
	MOV	CX,=0x6000		; 24 KB
	CLD
__CO:	LODS	BYTE
	BYTE	0x67,0x26,0x88,0x07
	BYTE	0x66,0x47
	LOOP	__CO
	POP	DS
	INC	BX
	JMPS	__APCP
__APCD:
	; Start each AP: directed INIT-SIPI-SIPI, vector 0x6F
	MOV	SI,&SSIPI
	CALL	PRSTR
	MOV	SI,&APIDS
	MOV	CX,NAPS
	CALL	STARTAP

	; Wait (about 2 s) for them to check in (ap_count at IPC + 6)
	MOV	CX,=36
__WT:	PUSH	ES
	MOV	AX,=IPCSEG
	MOV	ES,AX
	BYTE	0x26,0xA1,0x06,0x00	; ap_count
	POP	ES
	CMP	AX,NAPS
	JAE	__WD
	CALL	TICK1
	LOOP	__WT
__WD:	PUSH	ES
	MOV	AX,=IPCSEG
	MOV	ES,AX
	MOV	SI,&SUP
	CALL	PRSTR
	BYTE	0x26,0xA1,0x06,0x00
	CALL	PRH8
	CALL	PRNL
	POP	ES

BSPGO:	; Move OSMASTRS.SYS (up to 60 KB) to 0050:0000 and start it
	MOV	SI,&SDON
	CALL	PRSTR
	CLI
	MOV	AX,=MSTSEG
	MOV	DS,AX
	XOR	SI,SI
	MOV	AX,=0x0050
	MOV	ES,AX
	XOR	DI,DI
	MOV	CX,=0xF000
	CLD
	REP MOVS BYTE			; downward: no overlap problem
	XOR	AX,AX			; AL = 0 (boot drive A:)
	BYTE	0xEA,0x00,0x00,0x50,0x00	; JMP FAR 0050:0000

HANG:	CLI
	HLT
	JMPS	HANG

;------------------------------------------------------------------------------
;  TICK1 - wait for the next BIOS tick (about 55 ms)
;------------------------------------------------------------------------------
TICK1:	PUSH	AX
	PUSH	ES
	XOR	AX,AX
	MOV	ES,AX
	BYTE	0x26,0xA1,0x6C,0x04	; MOV AX, ES:[0x046C]
__T1:	BYTE	0x26,0x3B,0x06,0x6C,0x04	; CMP AX, ES:[0x046C]
	JZ	__T1
	POP	ES
	POP	AX
	RET

;------------------------------------------------------------------------------
;  UNREAL - set ES descriptor cache limit to 4 GB, return to real mode
;------------------------------------------------------------------------------
UNREAL:
	CLI
	PUSH	DS
	PUSH	ES
	BYTE	0x66,0x31,0xC0
	MOV	AX,CS
	BYTE	0x66,0xC1,0xE0,0x04
	BYTE	0x66,0x31,0xDB
	MOV	BX,&BGDT
	BYTE	0x66,0x01,0xD8
	MOV	BX,&BGDTR
	ADD	BX,=2
	BYTE	0x66,0x89,0x07
	MOV	BX,&BGDTR
	BYTE	0x0F,0x01,0x17
	BYTE	0x0F,0x20,0xC0
	OR	AL,=0x01
	BYTE	0x0F,0x22,0xC0
	MOV	BX,=0x08
	MOV	ES,BX
	AND	AL,=0xFE
	BYTE	0x0F,0x22,0xC0
	POP	ES
	POP	DS
	STI
	RET

BGDTR:	WORD	15
	WORD	0,0
BGDT:	WORD	0,0,0,0
	WORD	0xFFFF,0x0000,0x9200,0x00CF

;------------------------------------------------------------------------------
;  Screen output through the BIOS
;------------------------------------------------------------------------------
PRCH:	PUSH	AX
	PUSH	BX
	MOV	AH,=0x0E
	XOR	BX,BX
	INT	0x10
	POP	BX
	POP	AX
	RET

PRSTR:	LODS	BYTE
	TEST	AL,AL
	JZ	__PX
	CALL	PRCH
	JMPS	PRSTR
__PX:	RET

PRNL:	MOV	AL,=0x0D
	CALL	PRCH
	MOV	AL,=0x0A
	JMP	PRCH

PRH16:	PUSH	AX
	MOV	AL,AH
	CALL	PRH8
	POP	AX
PRH8:	PUSH	AX
	BYTE	0xC0,0xE8,0x04
	CALL	__HN
	POP	AX
	AND	AL,=0x0F
__HN:	ADD	AL,=0x30
	CMP	AL,=0x3A
	JB	__HO
	ADD	AL,=7
__HO:	JMP	PRCH

NAPS:	WORD	0
APIDS:	BYTE	0,0,0,0,0,0,0,0,0,0,0,0
SBAN:	BYTE	0x0D,0x0A,"TurboDOS 86 SMP/V86 for a PC (PXE UNDI, PC console)",0x0D,0x0A,0
SNOMEM:	BYTE	"Base memory below 512 KB: cannot place the IPC block.",0x0D,0x0A,0
STMR:	BYTE	"APIC timer count for 50 Hz: ",0
SMADT:	BYTE	"APs from the ACPI MADT: ",0
SMPT:	BYTE	"APs from the MP table: ",0
SNONE:	BYTE	"No ACPI MADT or MP table: no APs: ",0
SSIPI:	BYTE	"Starting APs (directed INIT-SIPI-SIPI)...",0x0D,0x0A,0
SUP:	BYTE	"APs up: ",0
SDON:	BYTE	"Starting the BSP master...",0x0D,0x0A,0

;------------------------------------------------------------------------------
;  FINDAP, CALIB, STARTAP: 386 leaf routines (source: blobs.asm, NASM)
;------------------------------------------------------------------------------
"""

open(out, "w").write(HEAD + blobtxt + "\n" + tail + "\n\tEND\tSTART\n")
print("wrote", out)
