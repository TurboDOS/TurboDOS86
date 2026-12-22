#!/usr/bin/env python3
"""Generate pcsmp/CONVC.A from tdfsd/turbodos/CONANS.A: the ANSI renderer of
CONANS, run per virtual console (state swapped in/out), plus the console
switching, status line, AP ring plumbing and keyboard routing."""
import sys

src, out = sys.argv[1:3]
s = open(src).read()

def rep(t, a, b, n=1):
    c = t.count(a)
    assert c == n, f"expected {n} x {a!r}, found {c}"
    return t.replace(a, b)

# renderer: from COUT to the end of CONANS
body = s[s.index(";\n;\tCOUT: character CL to the screen"):]
# the hardware cursor follows only the console on the screen
body = rep(body, "SETCUR:\tMOV\tAH,=2\n", "SETCUR:\tMOV\tAL,CURC\n\tCMP\tAL,ACTIVE\n\tJNZ\t__SX\n\tMOV\tAH,=2\n")
body = rep(body, "\tMOV\tDL,COL\n\tINT\t0x10\n\tRET\n;\n;\tPOSOF", "\tMOV\tDL,COL\n\tINT\t0x10\n__SX:\tRET\n;\n;\tPOSOF")
# RESET: cursor shape only for the console on the screen; no BIOS mode set
body = rep(body, "\tCALL\tCLS\n\tMOV\tAH,=1\t\t\t; cursor on\n\tMOV\tCX,CURSHP\n\tINT\t0x10\n\tJMP\tSETCUR\n",
                 "\tCALL\tCLS\n\tMOV\tAL,CURC\n\tCMP\tAL,ACTIVE\n\tJNZ\t__RX\n\tMOV\tAH,=1\t\t\t; cursor on\n\tMOV\tCX,CURSHP\n\tINT\t0x10\n__RX:\tJMP\tSETCUR\n")
# ESC c: clear the console's own input, not all type-ahead
body = rep(body, "ERIS:\tCALL\tRESET\n\tMOV\tKOUT,=0\n\tMOV\tKIN,=0\n\tRET\n", "ERIS:\tJMP\tRESET\n")
# cursor on/off: only for the console on the screen
body = rep(body, "\tCMP\tAX,=25\n\tJNZ\t__X\n\tMOV\tAH,=1\n\tINT\t0x10\n__X:\tRET\n",
                 "\tCMP\tAX,=25\n\tJNZ\t__X\n\tMOV\tAL,CURC\n\tCMP\tAL,ACTIVE\n\tJNZ\t__X\n\tMOV\tAH,=1\n\tINT\t0x10\n__X:\tRET\n")
assert "VSEG" in body

HEAD = r""";
;	CONVC.A - TurboDOS console for the BSP master of the PC SMP system:
;	the PC's screen and keyboard shared by virtual consoles, one for
;	the BSP and one for each AP, with ANSI (VT100/xterm subset)
;	emulation in each (the renderer of CONANS).
;
;	  Alt-F1 .. Alt-F11   AP 1 .. AP 11 (those that booted)
;	  Alt-F12             the BSP master (console 0)
;
;	Rows 1-24 are the console on the screen (24 rows, as a VT100); row
;	25 is a status line: the consoles, the one on the screen
;	highlighted, a "*" on those with new output.
;
;	Each console has its ANSI state (cursor, attribute, scroll region,
;	parser) in a save area and an 80 x 24 screen. The console on the
;	screen renders straight into video memory; the others render into
;	their own buffers (at 6380:0000, 3840 bytes each, which MSTSMU keeps
;	out of TurboDOS's memory). A switch copies the screen out to the old
;	console's buffer and the new console's buffer in. RLOCK keeps a
;	switch or an AP's output out of a render that the timer interrupted.
;
;	An AP's console is the pair of CONSMP rings in the shared IPC block
;	(7000:C000 + (k-1)*400h: IN at +0, OUT at +200h, 256 bytes each).
;	The poll routine CVPOLR drains every AP's OUT ring into its console
;	and handles a pending switch; keys go to the console on the screen:
;	console 0's type-ahead, or AP k's IN ring. Replies to ESC [ 6 n and
;	ESC [ c go to the console that asked.
;
;	CONDR_ (console 0, the BSP's own), DL=function:
;	  0 status: AL=-1 and CL=char if a character is waiting (not consumed)
;	  1 input:  AL=char, waiting if necessary
;	  2 output: char in CL
;	  8/9 enter/leave error-message mode: CR LF
;	  10 conditional output: AL=-1 (the screen is never busy)
;
	MODULE	"CONVC"
;
NCOL	==	80
NROW	==	24			; rows per console (row 25: status line)
KBSIZ	==	64			; console 0 type-ahead (power of 2)
MAXC	==	12			; consoles: BSP + 11 APs
BUFSEG	==	0x6380			; console buffers, 0xF0 paragraphs each
BUFPAR	==	0xF0
IPCSEG	==	0x7000			; shared IPC block
CONOFF	==	0xC000			; AP console rings
COWN	==	0xFE40			; + k: AP that has claimed AP k's console,
					; 0 = none (MON32, functions 245-247)
CUSE	==	0xFE50			; + k: bit 0 = this driver uses its rings
					; (bit 1: CKTSMPM, the AP is being reset)
STROW	==	NROW*NCOL*2		; offset of the status line
;
	LOC	Data#
;
FFCHR::	BYTE	0x1A			; patch point: TurboDOS clear-screen char
PHYSV:	WORD	0xB800			; video memory segment
CURSHP:	WORD	0x0607			; cursor shape (start/end scan line)
NCONS:	BYTE	1			; consoles: 1 + APs that booted
ACTIVE:	BYTE	0			; console on the screen
CURC:	BYTE	0			; console whose state is loaded
RLOCK:	BYTE	0			; 0xFF = a render or switch is running
PENDSW:	BYTE	0			; switch waiting for RLOCK: console + 1
KTGT:	BYTE	0			; where KSTOR puts characters
ACT:	BYTE	0,0,0,0,0,0,0,0,0,0,0,0	; console has new output (not seen)
HELD:	BYTE	0,0,0,0,0,0,0,0,0,0,0,0	; 0xFF = we have let go of its rings
;
;	The loaded console's state: STBEG .. STEND, saved per console in SAVES
;
STBEG	==	.
VSEG:	WORD	0xB800			; where this console renders
ROW:	BYTE	0			; cursor
COL:	BYTE	0
WRAPF:	BYTE	0			; 0xFF = last column written: wrap next
TOP:	BYTE	0			; scroll region
BOT:	BYTE	NROW-1
SROW:	BYTE	0			; saved cursor (ESC 7, CSI s)
SCOL:	BYTE	0
ATTR:	BYTE	0x07			; current attribute
FG:	BYTE	7			; colours (CGA order) and SGR flags
BG:	BYTE	0
BOLD:	BYTE	0
BLINK:	BYTE	0
REV:	BYTE	0
STATE:	BYTE	0			; 0 text, 1 after ESC, 2 in CSI, 3 skip one
PRIV:	BYTE	0			; CSI ? seen
NPAR:	BYTE	0			; parameters seen
PIDX:	BYTE	0			; parameter being collected
PARS:	WORD	0,0,0,0,0,0,0,0
STEND	==	.
STLEN	==	STEND-STBEG
SAVES:	RES	MAXC*STLEN
;
CMAP:	BYTE	0,4,2,6,1,5,3,7		; ANSI colour -> CGA colour
;
KBUF:	RES	KBSIZ			; console 0 type-ahead
KIN:	WORD	0
KOUT:	WORD	0
KBUSY:	BYTE	0			; 0xFF = KPOLR running
WAITF:	BYTE	0			; 0xFF = CIN waits on CISPH
BRKFL:	BYTE	0			; 0xFF = Ctrl-Break pressed
CISPH:	WORD	0			; console input semaphore
	WORD	CISPH+2
	WORD	CISPH+2
KPOL:	WORD	0,0,&KPOLR		; keyboard poll node (1.43 format)
CVPOL:	WORD	0,0,&CVPOLR		; AP console poll node
;
MSGTEL:	BYTE	0x0D,0x0A,"[This console is in use by Telnet]",0x0D,0x0A,0
MSGREL:	BYTE	0x0D,0x0A,"[Telnet has released this console]",0x0D,0x0A,0
STTXT:	BYTE	" TurboDOS SMP ",0
STCEL:	BYTE	" 1  2  3  4  5  6  7  8  9 10 11"
;
; extended key (scan code) -> string
KXTAB:	BYTE	0x48
	WORD	&KUP
	BYTE	0x50
	WORD	&KDN
	BYTE	0x4D
	WORD	&KRT
	BYTE	0x4B
	WORD	&KLT
	BYTE	0x47
	WORD	&KHOM
	BYTE	0x4F
	WORD	&KEND
	BYTE	0x49
	WORD	&KPGU
	BYTE	0x51
	WORD	&KPGD
	BYTE	0x52
	WORD	&KINS
	BYTE	0x53
	WORD	&KDEL
	BYTE	0x3B
	WORD	&KF1
	BYTE	0x3C
	WORD	&KF2
	BYTE	0x3D
	WORD	&KF3
	BYTE	0x3E
	WORD	&KF4
	BYTE	0x3F
	WORD	&KF5
	BYTE	0x40
	WORD	&KF6
	BYTE	0x41
	WORD	&KF7
	BYTE	0x42
	WORD	&KF8
	BYTE	0x43
	WORD	&KF9
	BYTE	0x44
	WORD	&KF10
	BYTE	0
KUP:	BYTE	0x1B,"[A",0
KDN:	BYTE	0x1B,"[B",0
KRT:	BYTE	0x1B,"[C",0
KLT:	BYTE	0x1B,"[D",0
KHOM:	BYTE	0x1B,"[H",0
KEND:	BYTE	0x1B,"[F",0
KPGU:	BYTE	0x1B,"[5~",0
KPGD:	BYTE	0x1B,"[6~",0
KINS:	BYTE	0x1B,"[2~",0
KDEL:	BYTE	0x1B,"[3~",0
KF1:	BYTE	0x1B,"OP",0
KF2:	BYTE	0x1B,"OQ",0
KF3:	BYTE	0x1B,"OR",0
KF4:	BYTE	0x1B,"OS",0
KF5:	BYTE	0x1B,"[15~",0
KF6:	BYTE	0x1B,"[17~",0
KF7:	BYTE	0x1B,"[18~",0
KF8:	BYTE	0x1B,"[19~",0
KF9:	BYTE	0x1B,"[20~",0
KF10:	BYTE	0x1B,"[21~",0
DAREP:	BYTE	0x1B,"[?1;0c",0
OKREP:	BYTE	0x1B,"[0n",0
;
; ESC x and CSI final characters -> handlers
ESCTB:	BYTE	'['
	WORD	&ECSI
	BYTE	'7'
	WORD	&ESAVE
	BYTE	'8'
	WORD	&ERSTR
	BYTE	'D'
	WORD	&EIND
	BYTE	'M'
	WORD	&ERI
	BYTE	'E'
	WORD	&ENEL
	BYTE	'c'
	WORD	&ERIS
	BYTE	'('
	WORD	&ESKIP
	BYTE	')'
	WORD	&ESKIP
	BYTE	0
CSITB:	BYTE	'A'
	WORD	&CCUU
	BYTE	'B'
	WORD	&CCUD
	BYTE	'C'
	WORD	&CCUF
	BYTE	'D'
	WORD	&CCUB
	BYTE	'E'
	WORD	&CCNL
	BYTE	'F'
	WORD	&CCPL
	BYTE	'G'
	WORD	&CCHA
	BYTE	'd'
	WORD	&CVPA
	BYTE	'H'
	WORD	&CCUP
	BYTE	'f'
	WORD	&CCUP
	BYTE	'J'
	WORD	&CED
	BYTE	'K'
	WORD	&CEL
	BYTE	'X'
	WORD	&CECH
	BYTE	'@'
	WORD	&CICH
	BYTE	'P'
	WORD	&CDCH
	BYTE	'L'
	WORD	&CIL
	BYTE	'M'
	WORD	&CDL
	BYTE	'r'
	WORD	&CSTBM
	BYTE	's'
	WORD	&ESAVE
	BYTE	'u'
	WORD	&ERSTR
	BYTE	'n'
	WORD	&CDSR
	BYTE	'c'
	WORD	&CDA
	BYTE	'h'
	WORD	&CSM
	BYTE	'l'
	WORD	&CRM
	BYTE	'm'
	WORD	&CSGR
	BYTE	0
;
	LOC	Code#
;
;	Initialisation (from HDWNIT, interrupts disabled)
;
CONNIT::
	MOV	AH,=0x0F		; video mode
	INT	0x10
	CMP	AL,=7
	JNZ	__C
	MOV	WORD PHYSV,=0xB000	; monochrome adapter
	MOV	WORD CURSHP,=0x0B0C
	JMPS	__M
__C:	MOV	AX,=0x0003		; 80 x 25 colour text
	INT	0x10
	MOV	AX,=0x1003		; attribute bit 7 = bright background
	MOV	BL,=0
	INT	0x10
__M:	PUSH	ES			; APs that booted (ap_count, at most 11)
	MOV	AX,=IPCSEG
	MOV	ES,AX
	BYTE	0x26,0xA1,0x06,0x00	; MOV AX, ES:[0006]
	POP	ES
	CMP	AX,=MAXC-1
	JBE	__N
	MOV	AX,=MAXC-1
__N:	INC	AL
	MOV	NCONS,AL
	MOV	ACTIVE,=0
	MOV	BL,=0			; every console: power-on state
__I:	PUSH	BX
	MOV	CURC,BL
	MOV	AX,PHYSV		; console 0 starts on the screen
	OR	BL,BL
	JZ	__V
	MOV	AL,BL			; the others in their buffers
	MOV	AH,=BUFPAR
	MUL	AH
	ADD	AX,=BUFSEG
__V:	MOV	VSEG,AX
	CALL	RESET
	POP	BX
	PUSH	BX
	MOV	AL,BL
	CALL	CSAVE
	POP	BX
	INC	BL
	CMP	BL,NCONS
	JB	__I
	PUSH	ES			; the rings of APs 1.. are ours
	MOV	AX,=IPCSEG
	MOV	ES,AX
	MOV	BX,=1
__O:	CMP	BL,NCONS
	JAE	__P
	ES MOV	BYTE CUSE[BX],=1
	INC	BX
	JMPS	__O
__P:	POP	ES
	MOV	CURC,=0
	MOV	AL,=0
	CALL	CLOAD
	CALL	STLINE
	MOV	DX,&KPOL		; keyboard poll routine
	CALL	LNKPOL#
	MOV	DX,&CVPOL		; AP consoles
	CALL	LNKPOL#
	PUSH	DS
	XOR	AX,AX
	MOV	DS,AX
	MOV	(0x1B*4)+0,WORD &BRKISR	; Ctrl-Break
	MOV	(0x1B*4)+2,CS
	POP	DS
	RET
;
BRKISR:	PUSH	AX
	PUSH	BX
	PUSH	CX
	PUSH	DX
	PUSH	DS
	CALL	GETSDS#
	MOV	BRKFL,=0xFF
	POP	DS
	POP	DX
	POP	CX
	POP	BX
	POP	AX
	IRET
;
;	CLOAD / CSAVE: console AL's state into / out of STBEG..STEND
;
CLOAD:	MOV	CURC,AL
	CALL	STADR
	MOV	DI,&STBEG
	JMPS	CCOPY
CSAVE:	CALL	STADR
	MOV	DI,SI
	MOV	SI,&STBEG
CCOPY:	PUSH	ES
	MOV	AX,DS
	MOV	ES,AX
	MOV	CX,=STLEN
	CLD
	REP MOVS BYTE
	POP	ES
	RET
STADR:	MOV	AH,=STLEN		; SI = SAVES + AL * STLEN
	MUL	AH
	ADD	AX,&SAVES
	MOV	SI,AX
	RET
;
;	Driver entry (console 0)
;
CONDR_::
	PUSH	SI
	PUSH	DI
	PUSH	ES
	PUSH	BP
	CLD
	CALL	__D
	POP	BP
	POP	ES
	POP	DI
	POP	SI
	RET
__D:	MOV	AL,DL
	CMP	AL,=10
	JZ	__CO
	OR	AL,AL
	JNZ	__1
	JMP	CSTAT
__1:	DEC	AL
	JNZ	__2
	JMP	CIN
__2:	DEC	AL
	JZ	__CO
	SUB	AL,=8-2
	JZ	__CR
	DEC	AL
	JZ	__CR
	XOR	AL,AL
	RET
__CO:	CALL	OUT0
	MOV	AL,=0xFF
	RET
__CR:	MOV	CL,=0x0D
	CALL	OUT0
	MOV	CL,=0x0A
	CALL	OUT0
	MOV	AL,=0xFF
	RET
;
;	OUT0: CL to console 0, under RLOCK
;
OUT0:	CMP	RLOCK,=0		; (a poll routine's render: let it end)
	JZ	__G
	PUSH	CX
	XOR	BX,BX
	CALL	DELAY#
	POP	CX
	JMPS	OUT0
__G:	MOV	RLOCK,=0xFF
	PUSH	CX
	MOV	AL,=0
	CALL	CLOAD
	POP	CX
	CALL	COUT
	MOV	AL,=0
	CALL	CSAVE
	CMP	ACTIVE,=0
	JZ	__U
	CMP	ACT,=0			; new output on a console not shown
	JNZ	__U
	MOV	ACT,=0xFF
	CALL	STLINE
__U:	MOV	RLOCK,=0
	RET
;
;	Status: AL=-1, CL=char if one is waiting. Give way when none is, so
;	a program polling the console does not hold up the others.
;
CSTAT:	CALL	KPOLR
	MOV	BX,KOUT
	CMP	BX,KIN
	JZ	__N
	MOV	CL,KBUF[BX]
	MOV	AL,=0xFF
	RET
__N:	XOR	BX,BX
	CALL	DELAY#
	XOR	AL,AL
	RET
;
;	Input: wait for a character
;
CIN:	CALL	KPOLR
	CLI
	MOV	BX,KOUT
	CMP	BX,KIN
	JNZ	__G
	MOV	WAITF,=0xFF
	MOV	BX,&CISPH
	CALL	WAIT#
	JMPS	CIN
__G:	STI
	MOV	AL,KBUF[BX]
	INC	BX
	AND	BX,=KBSIZ-1
	MOV	KOUT,BX
	RET
;
;	Keyboard poll routine: keys from the BIOS to the console on the
;	screen; Alt-F1..Alt-F12 switch consoles
;
KPOLR:	CMP	KBUSY,=0
	JNZ	__X
	MOV	KBUSY,=0xFF
	PUSH	SI
	MOV	AL,KTGT
	PUSH	AX
	MOV	AL,ACTIVE
	MOV	KTGT,AL
	CMP	BRKFL,=0
	JZ	__K
	MOV	BRKFL,=0
	MOV	CL,ATNCHR#
	CALL	KSTOR
__K:	MOV	AH,=0x11		; enhanced keyboard: Alt-F11/F12 too
	INT	0x16
	JZ	__D
	MOV	AH,=0x10
	INT	0x16
	OR	AL,AL
	JZ	__E
	CMP	AL,=0xE0
	JNZ	__A
	OR	AH,AH
	JNZ	__E
__A:	MOV	CL,AL
	CALL	KSTOR
	JMPS	__K
__E:	CALL	KALT			; console switch?
	JNC	__K
	MOV	AL,AH			; extended key: scan code
	CALL	KEXT
	JMPS	__K
__D:	POP	AX
	MOV	KTGT,AL
	POP	SI
	MOV	KBUSY,=0
__X:	RET
;
;	KALT: AH = scan code. Alt-F1..Alt-F10 (68h-71h), Alt-F11 (8Bh),
;	Alt-F12 (8Ch): switch (CF=0); else CF=1
;
KALT:	MOV	AL,AH
	CMP	AL,=0x8C
	JNZ	__1
	MOV	AL,=0			; Alt-F12: the BSP
	JMPS	__S
__1:	CMP	AL,=0x8B
	JNZ	__2
	MOV	AL,=11
	JMPS	__S
__2:	CMP	AL,=0x68
	JB	__N
	CMP	AL,=0x71
	JA	__N
	SUB	AL,=0x67		; 1..10
__S:	CMP	AL,NCONS		; a console that exists?
	JAE	__Y
	PUSH	AX
	CALL	SWITCH
	POP	AX
__Y:	CLC
	RET
__N:	STC
	RET
;
;	KSTOR: CL into console KTGT's input: console 0's type-ahead (the
;	attention character flushes it), or AP KTGT's IN ring
;
KSTOR:	CMP	KTGT,=0
	JZ	__0
	XOR	BX,BX
	MOV	BL,KTGT
	CMP	HELD[BX],=0		; not ours now: the key is lost
	JZ	__K
	RET
__K:	PUSH	ES			; AP k: IN ring at 7000:C000+(k-1)*400h
	PUSH	DX
	MOV	AL,KTGT
	DEC	AL
	XOR	AH,AH
	PUSH	CX
	MOV	CL,=10
	SHL	AX,CL
	POP	CX
	ADD	AX,=CONOFF
	MOV	BX,AX
	MOV	AX,=IPCSEG
	MOV	ES,AX
	ES MOV	AX,[BX]			; head
	MOV	DX,AX
	INC	AX
	AND	AX,=0xFF
	ES CMP	AX,2[BX]		; full?
	JZ	__F
	PUSH	BX
	ADD	BX,DX
	ES MOV	4[BX],CL
	POP	BX
	ES MOV	[BX],AX
__F:	POP	DX
	POP	ES
	RET
__0:	CMP	CL,ATNCHR#
	JNZ	__1
	MOV	AX,KIN
	MOV	KOUT,AX
__1:	MOV	BX,KIN
	MOV	AX,BX
	INC	AX
	AND	AX,=KBSIZ-1
	CMP	AX,KOUT
	JZ	__X			; full
	MOV	KBUF[BX],CL
	MOV	KIN,AX
	CMP	WAITF,=0
	JZ	__X
	MOV	WAITF,=0
	MOV	BX,&CISPH
	CALL	SIGNAL#
__X:	RET
;
;	KSTRS: the 0-terminated string at SI into console KTGT's input
;
KSTRS:	MOV	CL,[SI]
	OR	CL,CL
	JZ	__X
	PUSH	SI
	CALL	KSTOR
	POP	SI
	INC	SI
	JMPS	KSTRS
__X:	RET
;
;	KEXT: extended key AL (scan code) -> its sequence
;
KEXT:	MOV	SI,&KXTAB
__L:	MOV	AH,[SI]
	OR	AH,AH
	JZ	__X
	CMP	AH,AL
	JZ	__F
	ADD	SI,=3
	JMPS	__L
__F:	MOV	SI,1[SI]
	CALL	KSTRS
__X:	RET
;
;	SWITCH: put console AL on the screen (later, if a render runs)
;
SWITCH:	CMP	AL,ACTIVE
	JZ	__X
	CMP	RLOCK,=0
	JZ	__G
	INC	AL
	MOV	PENDSW,AL
__X:	RET
__G:	MOV	RLOCK,=0xFF
	PUSH	AX
	MOV	AL,ACTIVE		; the old console: screen -> its buffer
	CALL	BUFOF
	MOV	ES,AX
	PUSH	DS
	MOV	DS,PHYSV
	XOR	SI,SI
	XOR	DI,DI
	MOV	CX,=NROW*NCOL
	CLD
	REP MOVS WORD
	POP	DS
	MOV	AL,ACTIVE
	CALL	STADR
	MOV	AL,ACTIVE
	CALL	BUFOF
	MOV	[SI],AX			; its VSEG = its buffer
	POP	AX
	MOV	ACTIVE,AL		; the new one: its buffer -> screen
	XOR	BX,BX
	MOV	BL,AL
	MOV	ACT[BX],=0
	CALL	BUFOF
	PUSH	DS
	MOV	ES,PHYSV
	MOV	DS,AX
	XOR	SI,SI
	XOR	DI,DI
	MOV	CX,=NROW*NCOL
	CLD
	REP MOVS WORD
	POP	DS
	MOV	AL,ACTIVE
	CALL	STADR
	MOV	AX,PHYSV
	MOV	[SI],AX			; its VSEG = the screen
	MOV	DH,2[SI]		; its cursor (ROW, COL after VSEG)
	MOV	DL,3[SI]
	MOV	AH,=2
	MOV	BH,=0
	INT	0x10
	MOV	AH,=1
	MOV	CX,CURSHP
	INT	0x10
	CALL	STLINE
	MOV	RLOCK,=0
	RET
BUFOF:	XOR	AH,AH			; AX = console AL's buffer segment
	MOV	DL,=BUFPAR
	MUL	DL
	ADD	AX,=BUFSEG
	RET
;
;	STLINE: draw the status line (row 25)
;
STLINE:	MOV	ES,PHYSV
	MOV	DI,=STROW
	CLD
	MOV	AH,=0x1F		; white on blue
	MOV	SI,&STTXT
__T:	MOV	AL,[SI]
	OR	AL,AL
	JZ	__C
	STOS	WORD
	INC	SI
	JMPS	__T
__C:	MOV	BL,=1			; AP consoles: " 1".." 11" as "Fn"
__L:	CMP	BL,NCONS
	JAE	__M
	MOV	AL,BL
	CALL	STCELL
	INC	BL
	JMPS	__L
__M:	MOV	AL,=0			; the BSP: "MST" on Alt-F12
	CALL	STCELL
	MOV	AX,=0x1F20		; rest of the line
__F:	CMP	DI,=STROW+NCOL*2
	JAE	__X
	STOS	WORD
	JMPS	__F
__X:	RET
STCELL:	PUSH	BX			; cell for console AL: " Fn " / " F12 MST "
	XOR	BX,BX
	MOV	BL,AL
	MOV	AH,=0x1F		; colour: on screen, new output, other
	CMP	AL,ACTIVE
	JNZ	__1
	MOV	AH,=0x70
	JMPS	__2
__1:	CMP	ACT[BX],=0
	JZ	__2
	MOV	AH,=0x1E
__2:	PUSH	AX
	MOV	AL,=0x20
	STOS	WORD
	MOV	AL,='F'
	STOS	WORD
	POP	AX
	OR	BL,BL
	JNZ	__3
	PUSH	AX			; F12 MST
	MOV	AL,='1'
	STOS	WORD
	MOV	AL,='2'
	STOS	WORD
	MOV	AL,=0x20
	STOS	WORD
	MOV	AL,='M'
	STOS	WORD
	MOV	AL,='S'
	STOS	WORD
	MOV	AL,='T'
	STOS	WORD
	POP	AX
	JMPS	__4
__3:	PUSH	AX			; Fn (1..11)
	MOV	AL,BL
	CMP	AL,=10
	JB	__5
	MOV	AL,='1'
	STOS	WORD
	MOV	AL,BL
	SUB	AL,=10
__5:	ADD	AL,='0'
	STOS	WORD
	POP	AX
__4:	MOV	AL,=0x20		; "*" if new output
	CMP	ACT[BX],=0
	JZ	__6
	MOV	AL,='*'
__6:	STOS	WORD
	POP	BX
	RET
;
;	CVPOLR: poll routine. A pending switch; every AP's output into its
;	console (up to 256 characters each per pass)
;
CVPOLR:	CMP	RLOCK,=0
	JNZ	__X			; a render was interrupted: next pass
	CMP	PENDSW,=0
	JZ	__A
	MOV	AL,PENDSW
	MOV	PENDSW,=0
	DEC	AL
	CALL	SWITCH
__A:	MOV	BL,=1
__L:	CMP	BL,NCONS
	JAE	__X
	PUSH	BX
	CALL	OWNCK
	JC	__N
	CALL	APOUT
__N:	POP	BX
	INC	BL
	JMPS	__L
__X:	RET
;
;	OWNCK: has a program claimed AP BL's console (Telnet), or released it?
;	C=0: its rings are ours. A driver must not touch the rings once CUSE is
;	0, so let go only when no render (RLOCK) and no KPOLR (KBUSY) that the
;	timer interrupted can still be at work on them.
;
OWNCK:	XOR	BH,BH
	PUSHF
	CLI
	PUSH	ES
	MOV	AX,=IPCSEG
	MOV	ES,AX
	ES MOV	AL,COWN[BX]
	OR	AL,AL
	JNZ	__O
	CMP	HELD[BX],=0
	JNZ	__B
	POP	ES			; ours, as nearly always
	POPF
	CLC
	RET
__O:	CMP	HELD[BX],=0
	JNZ	__S
	CMP	KBUSY,=0
	JNZ	__S
	CMP	RLOCK,=0
	JNZ	__S
	MOV	HELD[BX],=0xFF
	ES AND	BYTE CUSE[BX],=0xFE
	MOV	SI,&MSGTEL
	JMPS	__M
__B:	CMP	RLOCK,=0
	JNZ	__S
	MOV	HELD[BX],=0
	ES OR	BYTE CUSE[BX],=1
	MOV	SI,&MSGREL
__M:	MOV	RLOCK,=0xFF
	POP	ES
	POPF
	PUSH	SI
	MOV	AL,BL
	CALL	CLOAD
	MOV	STATE,=0		; end a sequence cut off half way
	POP	SI
__L:	MOV	CL,[SI]
	OR	CL,CL
	JZ	__E
	PUSH	SI
	CALL	COUT
	POP	SI
	INC	SI
	JMPS	__L
__E:	CALL	APEND
	STC
	RET
__S:	POP	ES
	POPF
	STC
	RET
;
;	APOUT: AP BL's OUT ring into console BL
;
APOUT:	MOV	AL,BL
	DEC	AL
	XOR	AH,AH
	MOV	CL,=10
	SHL	AX,CL
	ADD	AX,=CONOFF+0x200
	MOV	SI,AX			; OUT ring
	PUSH	ES
	MOV	AX,=IPCSEG
	MOV	ES,AX
	ES MOV	AX,[SI]			; head
	ES CMP	AX,2[SI]		; tail
	POP	ES
	JNZ	__G
	RET
__G:	MOV	RLOCK,=0xFF
	CMP	HELD[BX],=0		; let go since OWNCK (a pass in between)?
	JZ	__H
	MOV	RLOCK,=0
	RET
__H:	PUSH	SI
	MOV	AL,BL
	PUSH	AX
	CALL	CLOAD
	MOV	AL,CURC
	MOV	KTGT,AL			; replies go back to this AP
	POP	AX
	POP	SI
	MOV	DH,=0			; at most 256 characters
__L:	PUSH	ES
	MOV	AX,=IPCSEG
	MOV	ES,AX
	ES MOV	BX,2[SI]		; tail
	ES CMP	BX,[SI]
	JZ	__E
	PUSH	BX
	ADD	BX,SI
	ES MOV	CL,4[BX]
	POP	BX
	INC	BX
	AND	BX,=0xFF
	ES MOV	2[SI],BX
	POP	ES
	PUSH	SI
	PUSH	DX
	CALL	COUT
	POP	DX
	POP	SI
	DEC	DH
	JNZ	__L
	PUSH	ES
__E:	POP	ES
;
;	APEND: end of a render into AP console CURC
;
APEND:	MOV	AL,CURC
	CALL	CSAVE
	MOV	AL,CURC
	CMP	AL,ACTIVE
	JZ	__U
	XOR	BX,BX
	MOV	BL,AL
	CMP	ACT[BX],=0
	JNZ	__U
	MOV	ACT[BX],=0xFF
	CALL	STLINE
__U:	MOV	KTGT,=0
	MOV	RLOCK,=0
	RET
"""

open(out, "w").write(HEAD + body)
print("wrote", out, len((HEAD + body).splitlines()), "lines")
