; Start and system calls for C programs under TurboDOS-86, for nasm -f obj and Open Watcom (-ms, registers).
; The program is one group (8080 model): base page at 0, code at 100H, CS = DS = ES.
	cpu 8086
	group DGROUP _TEXT CONST CONST2 _DATA _BSS STACK
	segment _TEXT public align=1 class=CODE
	extern main_, _drv, _free, _blocks, _usr_dh, _days, _hour, _minute
	global _cstart_, _small_code_, _stktop, _heap
_small_code_ equ 0
	resb 100H			; the base page
..start:
_cstart_:
	mov ax,ds			; own stack: the one TurboDOS gives has 96 bytes
	cli
	mov ss,ax
	mov sp,_stktop wrt DGROUP
	sti
	cld
	mov di,_bss wrt DGROUP
	mov cx,bssend wrt DGROUP
	sub cx,di
	xor ax,ax
	rep stosb
	call main_
	xor cx,cx
	xor dx,dx
	int 0E0H

; u8 bdos(AX fn, DX arg): C-function
	global bdos_
bdos_:	push cx
	mov cx,ax
	jmp sys
; u8 usrfn(AX fn, DX d): T-function 41 to the drive in drv, with the record at 80H
	global usrfn_
usrfn_:	push cx
	push bx
	push dx
	mov bx,ax
	mov dh,dl
	mov dl,[_drv wrt DGROUP]
	mov ch,dl
	or ch,10H
	mov cl,41
	call tfn
	mov [_usr_dh wrt DGROUP],dh
	pop dx
	pop bx
	pop cx
	ret
; u8 localfn(AX = BL and BH): T-function 41 of this machine, with the record at 80H
	global localfn_
localfn_: push cx
	push bx
	push dx
	mov bx,ax
	mov cx,41
	xor dx,dx
	call tfn
	pop dx
	pop bx
	pop cx
	ret
; u8 alloc(void): T-function 19 for drv
	global alloc_
alloc_:	push cx
	push bx
	push dx
	mov dl,[_drv wrt DGROUP]
	mov cx,19
	call tfn
	mov [_free wrt DGROUP],dx
	mov [_blocks wrt DGROUP],bx
	pop dx
	pop bx
	pop cx
	ret
; u8 clock(void): T-function 10
	global clock_
clock_:	push cx
	push bx
	push dx
	mov cx,10
	call tfn
	mov [_days wrt DGROUP],bx
	mov [_hour wrt DGROUP],dh
	mov [_minute wrt DGROUP],dl
	pop dx
	pop bx
	pop cx
	ret
; void tick(void): T-function 2
	global tick_
tick_:	push cx
	push bx
	push dx
	mov dx,1
	mov cx,2
	call tfn
	pop dx
	pop bx
	pop cx
	ret
; u8 ready(void): T-function 21 for drv
	global ready_
ready_:	push cx
	push bx
	push dx
	mov dl,[_drv wrt DGROUP]
	mov dh,0FFH
	mov cl,21
	call tfn
	mov al,bl
	pop dx
	pop bx
	pop cx
	ret
; u8 priv(void): T-function 12, privileged log-on
	global priv_
priv_:	push cx
	push bx
	push dx
	mov cx,12
	call tfn
	mov al,ch
	pop dx
	pop bx
	pop cx
	ret
tfn:	push si
	push di
	push bp
	push es
	int 0DFH
	pop es
	pop bp
	pop di
	pop si
	ret
sys:	push bx
	push dx
	push si
	push di
	push bp
	push es
	int 0E0H
	pop es
	pop bp
	pop di
	pop si
	pop dx
	pop bx
	pop cx
	ret
; memcpy(AX to, DX from, BX n), memset(AX to, DX c, BX n)
	global memcpy_, memset_
memcpy_: push si
	push di
	push cx
	mov di,ax
	mov si,dx
	mov cx,bx
	rep movsb
	jmp short out
memset_: push si
	push di
	push cx
	push ax
	mov di,ax
	mov al,dl
	mov cx,bx
	rep stosb
	pop ax
out:	pop cx
	pop di
	pop si
	ret

	segment CONST public align=2 class=DATA
	segment CONST2 public align=2 class=DATA
	segment _DATA public align=2 class=DATA
	segment _BSS public align=2 class=BSS
_bss:
	segment STACK stack align=2 class=STACK
bssend:
	resb 512
_stktop:
_heap:				; the free memory starts here
