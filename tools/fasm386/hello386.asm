; Minimal 32-bit .386 Hello World for TurboDOS 86 (FASM syntax)
; Assemble with: FASM HELLO386.ASM HELLO386.386

	format	binary as '386'
	use32

	db	'M','3','8','6'
	db	1, 32
	dw	0
	dd	0x00000100		; load_off
	dd	_img_end - 0x100	; img_size
	dd	_start			; entry_off
	dd	64			; min_kb
	dd	0, 0

	org	0x00000100

_start:
	mov	esi,msg
      .next:
	lodsb
	or	al,al
	jz	.done
	movzx	edx,al
	mov	eax,2			; BDOS C_WRITE
	int	0x30
	jmp	.next
      .done:
	xor	eax,eax			; BDOS P_TERM
	xor	edx,edx
	int	0x30

msg db 'FASM386_HELLO:OK',0Dh,0Ah,0

_img_end:
