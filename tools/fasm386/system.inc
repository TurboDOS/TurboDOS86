
; flat assembler system interface for TurboDOS 86 (.386 Ring-3 INT 0x30 ABI)

; Standard CP/M-386 / TurboDOS-386 INT 0x30 function numbers
BDOS_P_TERM       = 0
BDOS_C_WRITE      = 2
BDOS_F_OPEN       = 15
BDOS_F_CLOSE      = 16
BDOS_F_DELETE     = 19
BDOS_F_MAKE       = 22
BDOS_F_DMAOFF     = 26
BDOS_F_READRAND   = 33
BDOS_F_WRITERAND  = 34
BDOS_F_SIZE       = 35
BDOS_T_GET        = 105
BDOS_P_CODE       = 108

; TurboDOS-386 extensions (see pcsmp/PROGRAMMERS_GUIDE_386.md)
TDOS_CHDIR        = 232
TDOS_GETCWD       = 233
TDOS_MAKE_LEN     = 237
TDOS_SET_LEN      = 238
TDOS_GET_LEN      = 239

; TPA layout limits (2 MB flat Ring-3 TPA, stack top at 0x001FFFF0)
TPA_HEAP_TOP      = 0x001E8000		; reserve 96 KB top-of-TPA for stack

; Handle table geometry (16 slots x 192 bytes)
MAX_HANDLES       = 16
SLOT_FCB          = 0			; 36 bytes
SLOT_POS          = 36			; dd: byte cursor
SLOT_SIZE_F       = 40			; dd: exact byte length
SLOT_SEC_REC      = 44			; dd: cached 128B record (0xFFFFFFFF = none)
SLOT_IN_USE       = 48			; db: 0=free, 1=open
SLOT_DIRTY        = 49			; db: 1=sec_buf modified
SLOT_MODIFIED     = 50			; db: 1=created or written
SLOT_EXACT        = 51			; db: 1=drive keeps exact byte lengths
SLOT_SEC_BUF      = 52			; 128 bytes
SLOT_SIZE         = 192

init_memory:
	mov	[stack_limit],TPA_HEAP_TOP
	mov	eax,_bss_end
	mov	[additional_memory],eax
	mov	edx,TPA_HEAP_TOP
	sub	edx,eax			; EDX = max available TPA heap bytes
	mov	ecx,[memory_setting]
	shl	ecx,10
	jnz	check_mem_limit
	mov	ecx,1280*1024
      check_mem_limit:
	cmp	ecx,edx
	jbe	mem_size_ok
	mov	ecx,edx
      mem_size_ok:
	add	eax,ecx
	mov	[memory_end],eax
	sub	eax,[additional_memory]
	shr	eax,2
	add	eax,[additional_memory]
	mov	[additional_memory_end],eax
	mov	[memory_start],eax
	ret

exit_program:
	push	eax
	mov	[exiting],1
	mov	ebx,1
      close_all_loop:
	call	close
	inc	ebx
	cmp	ebx,MAX_HANDLES
	jbe	close_all_loop
	pop	eax
	cmp	[io_failed],0		; a failed close must not exit 0
	je	exit_status_ok
	test	al,al
	jnz	exit_status_ok
	mov	al,0FFh
      exit_status_ok:
	movzx	edx,al
	mov	eax,BDOS_P_CODE
	int	0x30
	xor	eax,eax			; BDOS_P_TERM
	xor	edx,edx
	int	0x30
      exit_hang:
	jmp	exit_hang

get_environment_variable:
	ret

; Report a disk error the FASM core would not notice, then exit 255.
io_fatal:
	mov	[io_failed],1
	mov	esi,io_error_message
	call	display_string
	mov	al,0FFh
	jmp	exit_program

;------------------------------------------------------------------------------
; Path & FCB helpers
;------------------------------------------------------------------------------

; Prepare FCB at EDI from ASCIIZ path at EDX; if path contains '/' or '\',
; save CWD via TDOS_GETCWD (233) and switch directory via TDOS_CHDIR (232).
; Preserves EDI; returns CF=0 on success, CF=1 on an invalid path (wildcard,
; component over 8.3), a directory on a drive without directories, or a
; failed CHDIR.
prepare_path_fcb:
	push	ebx ecx esi edi
	mov	[dir_changed],0

	; Clear 36-byte FCB and space-fill 8.3 name
	push	edi
	xor	al,al
	mov	ecx,36
	rep	stosb
	pop	edi
	push	edi
	inc	edi
	mov	al,' '
	mov	ecx,11
	rep	stosb
	pop	edi

	; Copy ASCIIZ path into path_buf, normalizing '/' -> '\' and uppercasing
	mov	esi,edx
	mov	ebx,path_buf
	xor	ecx,ecx
      copy_path_loop:
	lodsb
	or	al,al
	jz	copy_path_done
	cmp	al,'/'
	jne	not_fwd_slash
	mov	al,'\'
      not_fwd_slash:
	cmp	al,'a'
	jb	path_char_upper
	cmp	al,'z'
	ja	path_char_upper
	sub	al,20h
      path_char_upper:
	cmp	ecx,126
	jae	path_prep_fail
	mov	[ebx+ecx],al
	inc	ecx
	jmp	copy_path_loop
      copy_path_done:
	mov	byte [ebx+ecx],0

	; Check optional D: drive prefix
	mov	esi,path_buf
	xor	eax,eax
	cmp	byte [esi],0
	je	path_prep_fail
	cmp	byte [esi+1],':'
	jne	drive_parsed
	mov	al,[esi]
	sub	al,'A'
	jc	path_prep_fail
	cmp	al,15
	ja	path_prep_fail
	inc	al			; 1..16 (A:..P:)
	mov	[edi],al		; FCB[0] = drive
	add	esi,2
      drive_parsed:
	call	check_names
	jc	path_prep_fail
	; Find last '\' between ESI and end of path_buf
	xor	edx,edx			; EDX = ptr to last '\' (or 0)
	mov	ecx,esi
      scan_slashes:
	mov	al,[ecx]
	or	al,al
	jz	slashes_scanned
	cmp	al,'\'
	jne	next_slash_char
	mov	edx,ecx
      next_slash_char:
	inc	ecx
	jmp	scan_slashes
      slashes_scanned:
	test	edx,edx
	jz	no_dir_prefix

	; Build directory string in dir_buf:
	; - if EDX == ESI ("\FOO" or "D:\FOO"), include trailing '\'
	; - else ("SUB\FOO" or "D:\A\FOO"), stop just before EDX
	push	edi
	push	edx
	mov	ecx,edx
	cmp	edx,esi
	jne	dir_not_root
	inc	ecx
      dir_not_root:
	sub	ecx,path_buf
	mov	esi,path_buf
	mov	edi,dir_buf
	rep	movsb
	xor	al,al
	stosb
	pop	edx
	pop	edi

	; Save current working directory on target drive (0=current, 1..16=A..P)
	movzx	eax,byte [edi]
	mov	[saved_cwd],al
	push	edx
	mov	eax,TDOS_GETCWD
	mov	edx,saved_cwd
	int	0x30
	pop	edx
	test	eax,eax
	jnz	path_prep_fail		; drive has no directories

	mov	[dir_changed],1
	push	edx
	mov	eax,TDOS_CHDIR
	mov	edx,dir_buf
	int	0x30
	pop	edx
	and	eax,0xFF
	jnz	path_prep_fail_restore

	lea	esi,[edx+1]		; basename after last '\'
      no_dir_prefix:
	; Parse 8.3 basename at ESI into FCB[1..11]
	xor	ecx,ecx
      parse_name_loop:
	lodsb
	or	al,al
	jz	name_done
	cmp	al,'.'
	je	parse_ext
	cmp	ecx,8
	jae	parse_name_loop
	mov	[edi+1+ecx],al
	inc	ecx
	jmp	parse_name_loop
      parse_ext:
	xor	ecx,ecx
      parse_ext_loop:
	lodsb
	or	al,al
	jz	name_done
	cmp	ecx,3
	jae	parse_ext_loop
	mov	[edi+9+ecx],al
	inc	ecx
	jmp	parse_ext_loop
      name_done:
	cmp	byte [edi+1],' '
	je	path_prep_fail_restore
	clc
	pop	edi esi ecx ebx
	ret

      path_prep_fail_restore:
	call	restore_cwd
      path_prep_fail:
	stc
	pop	edi esi ecx ebx
	ret

; Check the names in the path at ESI (drive prefix already removed): no
; wildcards, every component fits 8.3, and the last one is a file name.
; CF=1 if not. Preserves ESI.
check_names:
	push	eax ecx esi
      check_component:
	mov	al,[esi]
	cmp	al,'\'
	je	check_skip_one
	cmp	al,'.'
	jne	check_name
	cmp	byte [esi+1],'\'	; ".\"
	je	check_skip_two
	cmp	byte [esi+1],'.'
	jne	check_bad
	cmp	byte [esi+2],'\'	; "..\"
	jne	check_bad
	inc	esi
      check_skip_two:
	inc	esi
      check_skip_one:
	inc	esi
	jmp	check_component
      check_name:
	or	al,al
	jz	check_bad		; empty, or ends in a separator
	mov	ecx,9			; 8 characters and the terminator
      check_name_char:
	lodsb
	or	al,al
	jz	check_good
	cmp	al,'\'
	je	check_component
	cmp	al,'.'
	je	check_ext
	call	check_char
	jc	check_bad
	dec	ecx
	jz	check_bad
	jmp	check_name_char
      check_ext:
	mov	ecx,4
      check_ext_char:
	lodsb
	or	al,al
	jz	check_good
	cmp	al,'\'
	je	check_component
	cmp	al,'.'
	je	check_bad
	call	check_char
	jc	check_bad
	dec	ecx
	jz	check_bad
	jmp	check_ext_char
      check_good:
	clc
	pop	esi ecx eax
	ret
      check_bad:
	stc
	pop	esi ecx eax
	ret
      check_char:
	cmp	al,'?'
	je	check_char_bad
	cmp	al,'*'
	je	check_char_bad
	cmp	al,':'
	je	check_char_bad
	clc
	ret
      check_char_bad:
	stc
	ret

; Restore saved CWD if dir_changed != 0. Preserves CF and EAX.
; saved_cwd is the TDOS_GETCWD reply: drive, 3 reserved bytes, path at +4.
; "X:" is written over the last 2 reserved bytes, so saved_cwd+2 is "X:\path".
restore_cwd:
	pushf
	cmp	[dir_changed],0
	je	restore_cwd_done
	mov	[dir_changed],0
	push	eax edx
	mov	al,[saved_cwd]		; 1..16
	add	al,'A'-1
	mov	[saved_cwd+2],al
	mov	byte [saved_cwd+3],':'
	mov	eax,TDOS_CHDIR
	lea	edx,[saved_cwd+2]
	int	0x30
	pop	edx eax
      restore_cwd_done:
	popf
	ret

; Convert 1-based handle in EBX to slot pointer in ESI. CF=1 if invalid/free.
get_slot:
	cmp	ebx,1
	jb	bad_handle
	cmp	ebx,MAX_HANDLES
	ja	bad_handle
	lea	esi,[ebx-1]
	imul	esi,SLOT_SIZE
	add	esi,handle_table
	cmp	byte [esi+SLOT_IN_USE],0
	je	bad_handle
	clc
	ret
      bad_handle:
	stc
	ret

; Find a free handle slot. Returns EBX = 1-based handle, ESI = slot ptr, CF=0/1.
alloc_slot:
	xor	ebx,ebx
	mov	esi,handle_table
      alloc_slot_loop:
	cmp	byte [esi+SLOT_IN_USE],0
	je	alloc_slot_found
	add	esi,SLOT_SIZE
	inc	ebx
	cmp	ebx,MAX_HANDLES
	jb	alloc_slot_loop
	stc
	ret
      alloc_slot_found:
	inc	ebx			; 1-based handle
	clc
	ret

; Flush dirty 128-byte sector buffer in slot ESI. CF=1 on write error.
flush_slot:
	cmp	byte [esi+SLOT_DIRTY],0
	je	flush_slot_ok
	push	eax ecx edx
	mov	eax,BDOS_F_DMAOFF
	lea	edx,[esi+SLOT_SEC_BUF]
	int	0x30
	mov	eax,[esi+SLOT_SEC_REC]
	mov	[esi+SLOT_FCB+33],al
	mov	[esi+SLOT_FCB+34],ah
	shr	eax,16
	mov	[esi+SLOT_FCB+35],al
	mov	eax,BDOS_F_WRITERAND
	mov	edx,esi
	int	0x30
	test	al,al
	jnz	flush_slot_err
	mov	byte [esi+SLOT_DIRTY],0
	pop	edx ecx eax
      flush_slot_ok:
	clc
	ret
      flush_slot_err:
	pop	edx ecx eax
	stc
	ret

; Ensure record EAX is loaded into slot ESI's sec_buf. A record that was
; never written (F_READRAND result 1 or 4) reads as zeros. CF=1 on error.
load_sector:
	cmp	eax,[esi+SLOT_SEC_REC]
	je	load_sector_ok
	call	flush_slot
	jc	load_sector_err
	push	eax ecx edx edi
	mov	dword [esi+SLOT_SEC_REC],0xFFFFFFFF
	; Zero sec_buf so partial/new records have clean trailing bytes
	lea	edi,[esi+SLOT_SEC_BUF]
	mov	ecx,32
	xor	eax,eax
	rep	stosd
	mov	eax,[esp+12]		; restore target record
	mov	[esi+SLOT_FCB+33],al
	mov	[esi+SLOT_FCB+34],ah
	shr	eax,16
	mov	[esi+SLOT_FCB+35],al
	mov	eax,BDOS_F_DMAOFF
	lea	edx,[esi+SLOT_SEC_BUF]
	int	0x30
	mov	eax,BDOS_F_READRAND
	mov	edx,esi
	int	0x30
	test	al,al
	jz	load_sector_read
	cmp	al,1			; unwritten data
	je	load_sector_hole
	cmp	al,4			; unwritten extent
	jne	load_sector_fail
      load_sector_hole:
	lea	edi,[esi+SLOT_SEC_BUF]
	mov	ecx,32
	xor	eax,eax
	rep	stosd
      load_sector_read:
	pop	edi edx ecx eax
	mov	[esi+SLOT_SEC_REC],eax
      load_sector_ok:
	clc
      load_sector_err:
	ret
      load_sector_fail:
	pop	edi edx ecx eax
	stc
	ret

;------------------------------------------------------------------------------
; File I/O callbacks required by FASM core
;------------------------------------------------------------------------------

; open: EDX = ASCIIZ path -> CF=0, EBX = handle (or CF=1)
; Preserves: ECX, EDX, ESI, EDI, EBP
open:
	push	ecx edx esi edi ebp
	call	alloc_slot
	jc	open_fail
	mov	edi,esi			; EDI = slot (&fcb)
	call	prepare_path_fcb
	jc	open_fail

	mov	eax,BDOS_F_OPEN
	mov	edx,edi
	int	0x30
	cmp	al,0xFF
	je	open_fail

	mov	byte [edi+SLOT_FCB+32],0

	; F_SIZE (35) searches by name, so it runs before the CWD is restored.
	mov	eax,BDOS_F_SIZE
	mov	edx,edi
	int	0x30
	test	al,al
	jnz	open_close_fail
	mov	ecx,[edi+SLOT_FCB+33]
	and	ecx,0x00FFFFFF
	shl	ecx,7			; ECX = length in whole records

	; TDOS_GET_LEN (239) can return uninitialised bytes on drives without
	; exact lengths: take it only if it ends in the last 128-byte record.
	mov	byte [edi+SLOT_EXACT],0
	mov	eax,TDOS_GET_LEN
	mov	edx,edi
	int	0x30
	cmp	eax,0xFFFF
	je	open_got_size
	test	al,al
	jnz	open_got_size
	mov	eax,[edi+SLOT_FCB+32]
	mov	edx,ecx
	sub	edx,eax
	jb	open_got_size
	cmp	edx,128
	jae	open_got_size
	mov	ecx,eax
	mov	byte [edi+SLOT_EXACT],1
      open_got_size:
	call	restore_cwd
	mov	[edi+SLOT_SIZE_F],ecx
	mov	dword [edi+SLOT_POS],0
	mov	dword [edi+SLOT_SEC_REC],0xFFFFFFFF
	mov	byte [edi+SLOT_DIRTY],0
	mov	byte [edi+SLOT_MODIFIED],0
	mov	byte [edi+SLOT_IN_USE],1
	mov	byte [edi+SLOT_FCB+32],0
	clc
	pop	ebp edi esi edx ecx
	ret
      open_close_fail:
	mov	eax,BDOS_F_CLOSE
	mov	edx,edi
	int	0x30
      open_fail:
	call	restore_cwd
	stc
	pop	ebp edi esi edx ecx
	ret

; create: EDX = ASCIIZ path -> CF=0, EBX = handle (or CF=1)
; Preserves: ECX, EDX, ESI, EDI, EBP
create:
	push	ecx edx esi edi ebp
	call	alloc_slot
	jc	create_fail
	mov	edi,esi
	push	edx
	call	prepare_path_fcb
	pop	edx
	jc	create_fail

	; Delete existing file, re-init clean FCB, then create via TDOS_MAKE_LEN / F_MAKE
	push	edx
	mov	eax,BDOS_F_DELETE
	mov	edx,edi
	int	0x30
	pop	edx

	; Re-initialize FCB without re-running CHDIR (already in target dir)
	push	edi
	xor	al,al
	mov	ecx,36
	rep	stosb
	pop	edi
	push	edi
	inc	edi
	mov	al,' '
	mov	ecx,11
	rep	stosb
	pop	edi
	call	reinit_fcb_no_chdir

	mov	eax,BDOS_F_MAKE
	mov	edx,edi
	int	0x30
	cmp	al,0xFF
	je	create_fail

	; A new file reads length 0 on a drive that keeps exact lengths.
	mov	byte [edi+SLOT_EXACT],0
	mov	byte [edi+SLOT_FCB+32],0
	mov	eax,TDOS_GET_LEN
	mov	edx,edi
	int	0x30
	cmp	eax,0xFFFF
	je	create_probed
	test	al,al
	jnz	create_probed
	cmp	dword [edi+SLOT_FCB+32],0
	jne	create_probed
	mov	byte [edi+SLOT_EXACT],1
      create_probed:
	call	restore_cwd

	mov	dword [edi+SLOT_POS],0
	mov	dword [edi+SLOT_SIZE_F],0
	mov	dword [edi+SLOT_SEC_REC],0xFFFFFFFF
	mov	byte [edi+SLOT_DIRTY],0
	mov	byte [edi+SLOT_MODIFIED],1
	mov	byte [edi+SLOT_IN_USE],1
	mov	byte [edi+SLOT_FCB+32],0
	clc
	pop	ebp edi esi edx ecx
	ret
      create_fail:
	call	restore_cwd
	stc
	pop	ebp edi esi edx ecx
	ret

; Helper: populate FCB at EDI from already-normalized path_buf without CHDIR
reinit_fcb_no_chdir:
	push	esi ecx edx
	mov	esi,path_buf
	cmp	byte [esi+1],':'
	jne	reinit_no_drv
	mov	al,[esi]
	sub	al,'A'-1
	mov	[edi],al
	add	esi,2
      reinit_no_drv:
	xor	edx,edx
	mov	ecx,esi
      reinit_scan:
	mov	al,[ecx]
	or	al,al
	jz	reinit_scanned
	cmp	al,'\'
	jne	reinit_next
	mov	edx,ecx
      reinit_next:
	inc	ecx
	jmp	reinit_scan
      reinit_scanned:
	test	edx,edx
	jz	reinit_base
	lea	esi,[edx+1]
      reinit_base:
	xor	ecx,ecx
      reinit_name:
	lodsb
	or	al,al
	jz	reinit_done
	cmp	al,'.'
	je	reinit_ext
	cmp	ecx,8
	jae	reinit_name
	mov	[edi+1+ecx],al
	inc	ecx
	jmp	reinit_name
      reinit_ext:
	xor	ecx,ecx
      reinit_ext_loop:
	lodsb
	or	al,al
	jz	reinit_done
	cmp	ecx,3
	jae	reinit_ext_loop
	mov	[edi+9+ecx],al
	inc	ecx
	jmp	reinit_ext_loop
      reinit_done:
	pop	edx ecx esi
	ret

; close: EBX = handle
; The FASM core ignores CF from close, so a failure (flush, SET_LEN on a drive
; with exact lengths, or F_CLOSE) prints a message and ends with status 255.
; Preserves: EBX, ECX, EDX, ESI, EDI, EBP
close:
	push	ebx ecx edx esi edi ebp
	call	get_slot
	jc	close_done
	xor	ebp,ebp			; EBP = failure flag
	call	flush_slot
	jnc	close_flushed
	inc	ebp
      close_flushed:
	cmp	byte [esi+SLOT_MODIFIED],0
	je	close_fcb
	mov	eax,[esi+SLOT_SIZE_F]
	mov	[esi+SLOT_FCB+32],eax
	mov	eax,TDOS_SET_LEN
	mov	edx,esi
	int	0x30
	cmp	byte [esi+SLOT_EXACT],0
	je	close_fcb		; no exact lengths here: not an error
	test	eax,eax
	jz	close_fcb
	inc	ebp
      close_fcb:
	mov	eax,BDOS_F_CLOSE
	mov	edx,esi
	int	0x30
	cmp	al,0xFF
	jne	close_free
	inc	ebp
      close_free:
	mov	byte [esi+SLOT_IN_USE],0
	mov	byte [esi+SLOT_DIRTY],0
	mov	byte [esi+SLOT_MODIFIED],0
	test	ebp,ebp
	jz	close_done
	mov	[io_failed],1
	mov	esi,close_error_message
	call	display_string
	cmp	[exiting],0
	jne	close_failed
	mov	al,0FFh
	jmp	exit_program
      close_failed:
	stc
      close_done:
	pop	ebp edi esi edx ecx ebx
	ret

; read: EBX = handle, EDX = buf, ECX = count -> CF=0 if all read, CF=1 on EOF.
; A disk error ends the program: the preprocessor does not test CF.
; Preserves: EBX, ECX, EDX, ESI, EDI, EBP
read:
	push	ebx ecx edx esi edi ebp
	call	get_slot
	jc	read_error
	test	ecx,ecx
	jz	read_done_ok
	mov	edi,edx			; EDI = user destination
	mov	ebp,ecx			; EBP = remaining bytes

	; Check for short read vs EOF
	mov	eax,[esi+SLOT_SIZE_F]
	sub	eax,[esi+SLOT_POS]
	jbe	read_error		; pos >= size -> EOF
	xor	ebx,ebx			; EBX = short_flag (0 = full, 1 = short)
	cmp	eax,ebp
	jae	read_loop
	mov	ebp,eax			; clamp to available bytes
	mov	ebx,1

      read_loop:
	mov	eax,[esi+SLOT_POS]
	shr	eax,7			; record #
	call	load_sector
	jc	io_fatal

	mov	edx,[esi+SLOT_POS]
	and	edx,127			; offset within 128-byte sector
	mov	ecx,128
	sub	ecx,edx
	cmp	ecx,ebp
	jbe	read_chunk_ok
	mov	ecx,ebp
      read_chunk_ok:
	push	esi
	lea	esi,[esi+SLOT_SEC_BUF+edx]
	sub	ebp,ecx
	mov	eax,ecx
	rep	movsb
	pop	esi
	add	[esi+SLOT_POS],eax
	test	ebp,ebp
	jnz	read_loop

	test	ebx,ebx
	jnz	read_error
      read_done_ok:
	clc
	pop	ebp edi esi edx ecx ebx
	ret
      read_error:
	stc
	pop	ebp edi esi edx ecx ebx
	ret

; write: EBX = handle, EDX = buf, ECX = count -> CF=0 ok, CF=1 error
; Preserves: EBX, ECX, EDX, ESI, EDI, EBP
write:
	push	ebx ecx edx esi edi ebp
	call	get_slot
	jc	write_error
	test	ecx,ecx
	jz	write_done_ok
	mov	byte [esi+SLOT_MODIFIED],1
	mov	ebx,edx			; EBX = user source
	mov	ebp,ecx			; EBP = remaining bytes

      write_loop:
	mov	eax,[esi+SLOT_POS]
	mov	edx,eax
	shr	eax,7			; record #
	and	edx,127			; offset within 128-byte sector
	jnz	write_partial
	cmp	ebp,128
	jb	write_partial

	; Full aligned 128-byte sector write (skip read-before-write)
	cmp	eax,[esi+SLOT_SEC_REC]
	je	write_full_ready
	call	flush_slot
	jc	write_error
	mov	[esi+SLOT_SEC_REC],eax
      write_full_ready:
	push	esi
	lea	edi,[esi+SLOT_SEC_BUF]
	mov	esi,ebx
	mov	ecx,32
	rep	movsd
	pop	esi
	mov	byte [esi+SLOT_DIRTY],1
	add	ebx,128
	add	dword [esi+SLOT_POS],128
	sub	ebp,128
	jmp	write_update_size

      write_partial:
	call	load_sector
	jc	write_error
	mov	ecx,128
	sub	ecx,edx
	cmp	ecx,ebp
	jbe	write_chunk_ok
	mov	ecx,ebp
      write_chunk_ok:
	push	esi
	lea	edi,[esi+SLOT_SEC_BUF+edx]
	mov	esi,ebx
	mov	eax,ecx
	rep	movsb
	pop	esi
	mov	byte [esi+SLOT_DIRTY],1
	add	ebx,eax
	add	[esi+SLOT_POS],eax
	sub	ebp,eax

      write_update_size:
	mov	eax,[esi+SLOT_POS]
	cmp	eax,[esi+SLOT_SIZE_F]
	jbe	write_next
	mov	[esi+SLOT_SIZE_F],eax
      write_next:
	test	ebp,ebp
	jnz	write_loop

      write_done_ok:
	clc
	pop	ebp edi esi edx ecx ebx
	ret
      write_error:
	stc
	pop	ebp edi esi edx ecx ebx
	ret

; lseek: EBX = handle, EDX = offset, AL = origin (0=SET, 1=CUR, 2=END) -> EAX = new pos
; Preserves: EBX, ECX, EDX, ESI, EDI, EBP
lseek:
	push	ebx ecx edx esi edi ebp
	call	get_slot
	jc	lseek_error
	cmp	al,0
	je	lseek_set
	cmp	al,1
	je	lseek_cur
	cmp	al,2
	je	lseek_end
      lseek_error:
	stc
	pop	ebp edi esi edx ecx ebx
	ret
      lseek_set:
	mov	eax,edx
	jmp	lseek_check
      lseek_cur:
	mov	eax,[esi+SLOT_POS]
	add	eax,edx
	jmp	lseek_check
      lseek_end:
	mov	eax,[esi+SLOT_SIZE_F]
	add	eax,edx
      lseek_check:
	test	eax,eax
	js	lseek_error
	mov	[esi+SLOT_POS],eax
	clc
	pop	ebp edi esi edx ecx ebx
	ret

;------------------------------------------------------------------------------
; Console output & diagnostics
;------------------------------------------------------------------------------

; Emit character in AL via BDOS 2, translating bare LF -> CRLF without doubling
out_char:
	push	eax edx
	cmp	al,0Ah
	jne	out_char_raw
	cmp	[last_out_char],0Dh
	je	out_char_raw
	push	eax
	mov	eax,BDOS_C_WRITE
	mov	edx,0Dh
	int	0x30
	pop	eax
      out_char_raw:
	mov	[last_out_char],al
	movzx	edx,al
	mov	eax,BDOS_C_WRITE
	int	0x30
	pop	edx eax
	ret

display_string:
	push	eax esi
      display_string_loop:
	lodsb
	or	al,al
	jz	display_string_done
	call	out_char
	jmp	display_string_loop
      display_string_done:
	pop	esi eax
	ret

display_character:
	push	eax
	mov	al,dl
	call	out_char
	pop	eax
	ret

display_number:
	push	ebx ecx edx
	mov	ecx,1000000000
	xor	edx,edx
	xor	bl,bl
      display_loop:
	div	ecx
	push	edx
	cmp	ecx,1
	je	display_digit
	or	bl,bl
	jnz	display_digit
	or	al,al
	jz	digit_ok
	not	bl
      display_digit:
	mov	dl,al
	add	dl,30h
	push	ebx ecx
	call	display_character
	pop	ecx ebx
      digit_ok:
	mov	eax,ecx
	xor	edx,edx
	mov	ecx,10
	div	ecx
	mov	ecx,eax
	pop	eax
	or	ecx,ecx
	jnz	display_loop
	pop	edx ecx ebx
	ret

display_user_messages:
	mov	[displayed_count],0
	call	show_display_buffer
	cmp	[displayed_count],0
	je	line_break_ok
	cmp	[last_displayed],0Ah
	je	line_break_ok
	mov	dl,0Ah
	call	display_character
      line_break_ok:
	ret

display_block:
	jecxz	block_displayed
	add	[displayed_count],ecx
	mov	al,[esi+ecx-1]
	mov	[last_displayed],al
	push	eax ecx esi
      display_block_loop:
	lodsb
	call	out_char
	loop	display_block_loop
	pop	esi ecx eax
      block_displayed:
	ret

fatal_error:
	mov	esi,error_prefix
	call	display_string
	pop	esi
	call	display_string
	mov	esi,error_suffix
	call	display_string
	mov	al,0FFh
	jmp	exit_program

assembler_error:
	call	display_user_messages
	mov	ebx,[current_line]
	test	ebx,ebx
	jz	display_error_message
	pushd	0
      get_error_lines:
	mov	eax,[ebx]
	cmp	byte [eax],0
	je	get_next_error_line
	push	ebx
	test	byte [ebx+7],80h
	jz	display_error_line
	mov	edx,ebx
      find_definition_origin:
	mov	edx,[edx+12]
	test	byte [edx+7],80h
	jnz	find_definition_origin
	push	edx
      get_next_error_line:
	mov	ebx,[ebx+8]
	jmp	get_error_lines
      display_error_line:
	mov	esi,[ebx]
	call	display_string
	mov	esi,line_number_start
	call	display_string
	mov	eax,[ebx+4]
	and	eax,7FFFFFFFh
	call	display_number
	mov	dl,']'
	call	display_character
	pop	esi
	cmp	ebx,esi
	je	line_number_ok
	mov	dl,20h
	call	display_character
	push	esi
	mov	esi,[esi]
	movzx	ecx,byte [esi]
	inc	esi
	call	display_block
	mov	esi,line_number_start
	call	display_string
	pop	esi
	mov	eax,[esi+4]
	and	eax,7FFFFFFFh
	call	display_number
	mov	dl,']'
	call	display_character
      line_number_ok:
	mov	esi,line_data_start
	call	display_string
	mov	esi,ebx
	mov	edx,[esi]
	call	open
	jc	line_data_displayed
	mov	al,2
	xor	edx,edx
	call	lseek
	mov	edx,[esi+8]
	sub	eax,edx
	jz	line_data_close
	push	eax
	xor	al,al
	call	lseek
	mov	ecx,[esp]
	mov	edx,[additional_memory]
	lea	eax,[edx+ecx]
	cmp	eax,[additional_memory_end]
	ja	out_of_memory
	call	read
	call	close
	pop	ecx
	mov	esi,[additional_memory]
      get_line_data:
	mov	al,[esi]
	cmp	al,0Ah
	je	display_line_data
	cmp	al,0Dh
	je	display_line_data
	cmp	al,1Ah
	je	display_line_data
	or	al,al
	jz	display_line_data
	inc	esi
	loop	get_line_data
      display_line_data:
	mov	ecx,esi
	mov	esi,[additional_memory]
	sub	ecx,esi
	call	display_block
	jmp	line_data_displayed
      line_data_close:
	call	close
      line_data_displayed:
	mov	esi,lf
	call	display_string
	pop	ebx
	or	ebx,ebx
	jnz	display_error_line
	cmp	[preprocessing_done],0
	je	display_error_message
	mov	esi,preprocessed_instruction_prefix
	call	display_string
	mov	esi,[current_line]
	add	esi,16
	mov	edi,[additional_memory]
	xor	dl,dl
      convert_instruction:
	lodsb
	cmp	al,1Ah
	je	copy_symbol
	cmp	al,22h
	je	copy_symbol
	cmp	al,3Bh
	je	instruction_converted
	stosb
	or	al,al
	jz	instruction_converted
	xor	dl,dl
	jmp	convert_instruction
      copy_symbol:
	or	dl,dl
	jz	space_ok
	mov	byte [edi],20h
	inc	edi
      space_ok:
	cmp	al,22h
	je	quoted
	lodsb
	movzx	ecx,al
	rep	movsb
	or	dl,-1
	jmp	convert_instruction
      quoted:
	mov	al,27h
	stosb
	lodsd
	mov	ecx,eax
	jecxz	quoted_copied
      copy_quoted:
	lodsb
	stosb
	cmp	al,27h
	jne	quote_ok
	stosb
      quote_ok:
	loop	copy_quoted
      quoted_copied:
	mov	al,27h
	stosb
	or	dl,-1
	jmp	convert_instruction
      instruction_converted:
	xor	al,al
	stosb
	mov	esi,[additional_memory]
	call	display_string
	mov	esi,lf
	call	display_string
      display_error_message:
	mov	esi,error_prefix
	call	display_string
	pop	esi
	call	display_string
	mov	esi,error_suffix
	call	display_string
	mov	al,2
	jmp	exit_program

;------------------------------------------------------------------------------
; Date & Time (BDOS 105 T_GET -> Unix epoch seconds)
;------------------------------------------------------------------------------

; Returns 64-bit Unix epoch seconds in EDX:EAX. Preserves EBX, ECX, ESI, EDI.
make_timestamp:
	push	ebx ecx esi edi
	mov	eax,BDOS_T_GET
	mov	edx,timestamp_buf
	int	0x30
	movzx	eax,word [timestamp_buf]
	add	eax,2921		; CP/M days (1=1978-01-01) -> Unix days (0=1970-01-01)
	mov	ecx,86400
	mul	ecx			; EDX:EAX = days * 86400
	mov	esi,eax
	mov	edi,edx
	movzx	eax,byte [timestamp_buf+2]	; hour
	imul	eax,3600
	movzx	ecx,byte [timestamp_buf+3]	; min
	imul	ecx,60
	add	eax,ecx
	movzx	ecx,byte [timestamp_buf+4]	; sec
	add	eax,ecx
	xor	edx,edx
	add	eax,esi
	adc	edx,edi
	pop	edi esi ecx ebx
	ret

; Helper for elapsed assembly seconds (returns low 32-bit Unix seconds in EAX)
get_tod_seconds:
	push	edx
	call	make_timestamp
	pop	edx
	ret

io_error_message db 'error: disk I/O failed.',0xA,0
close_error_message db 'error: cannot close file, it may be incomplete.',0xA,0
error_prefix db 'error: ',0
error_suffix db '.'
lf db 0xA,0
line_number_start db ' [',0
line_data_start db ':',0xA,0
preprocessed_instruction_prefix db 'processed: ',0
