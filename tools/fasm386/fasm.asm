
; flat assembler interface for TurboDOS 86 (.386 Ring-3 mode)
; Adapted from FASM 1.73.32 Linux/DOS interfaces (Copyright (c) 1999-2022, Tomasz Grysztar)

	format	binary as '386'
	use32

; 32-byte M386 v1 executable header (placed at file offset 0)
	db	'M','3','8','6'
	db	1, 32			; version = 1, hdr_size = 32
	dw	0			; flags = 0
	dd	0x00000100		; load_off
	dd	_img_end - 0x100	; img_size (initialized code+data only, excludes .bss)
	dd	_start			; entry_off
	dd	1792			; min_kb (within 2 MB TPA)
	dd	0, 0			; reserved

	org	0x00000100

_start:
	cld

	; Zero .bss (_img_end .. _bss_end)
	mov	edi,_img_end
	mov	ecx,_bss_end
	sub	ecx,edi
	xor	al,al
	rep	stosb

	mov	esi,_logo
	call	display_string

	call	get_params
	jc	information

	call	init_memory

	mov	esi,_memory_prefix
	call	display_string
	mov	eax,[memory_end]
	sub	eax,[memory_start]
	add	eax,[additional_memory_end]
	sub	eax,[additional_memory]
	shr	eax,10
	call	display_number
	mov	esi,_memory_suffix
	call	display_string

	call	get_tod_seconds
	mov	[start_time],eax

	and	[preprocessing_done],0
	call	preprocessor
	or	[preprocessing_done],-1
	call	parser
	call	assembler
	call	formatter

	call	display_user_messages
	movzx	eax,[current_pass]
	inc	eax
	call	display_number
	mov	esi,_passes_suffix
	call	display_string

	call	get_tod_seconds
	sub	eax,[start_time]
	jz	display_bytes_count
	call	display_number
	mov	esi,_seconds_suffix
	call	display_string
      display_bytes_count:
	mov	eax,[written_size]
	call	display_number
	mov	esi,_bytes_suffix
	call	display_string
	xor	al,al
	jmp	exit_program

information:
	mov	esi,_usage
	call	display_string
	mov	al,1
	jmp	exit_program

get_params:
	mov	[input_file],0
	mov	[output_file],0
	mov	[symbols_file],0
	mov	[memory_setting],1280
	mov	[passes_limit],100
	mov	[definitions_pointer],predefinitions

	; Copy command tail from CP/M-386 Base Page 0x0080
	movzx	ecx,byte [0x0080]
	cmp	ecx,125
	jbe	tail_len_ok
	mov	ecx,125
      tail_len_ok:
	mov	esi,0x0081
	mov	edi,cmdline_buf
	rep	movsb
	xor	al,al
	stosb

	mov	esi,cmdline_buf
	mov	edi,params
      find_param:
	lodsb
	cmp	al,20h
	je	find_param
	cmp	al,09h
	je	find_param
	cmp	al,'-'
	je	option_param
	cmp	al,0Dh
	je	all_params
	or	al,al
	jz	all_params
	cmp	[input_file],0
	jne	get_output_file
	mov	[input_file],edi
	jmp	process_param
      get_output_file:
	cmp	[output_file],0
	jne	bad_params
	mov	[output_file],edi
      process_param:
	cmp	al,22h
	je	string_param
      copy_param:
	stosb
	lodsb
	cmp	al,20h
	je	param_end
	cmp	al,09h
	je	param_end
	cmp	al,0Dh
	je	param_end
	or	al,al
	jz	param_end
	jmp	copy_param
      string_param:
	lodsb
	cmp	al,22h
	je	string_param_end
	cmp	al,0Dh
	je	param_end
	or	al,al
	jz	param_end
	stosb
	jmp	string_param
      param_end:
	dec	esi
      string_param_end:
	xor	al,al
	stosb
	jmp	find_param

      option_param:
	lodsb
	cmp	al,'m'
	je	memory_option
	cmp	al,'M'
	je	memory_option
	cmp	al,'p'
	je	passes_option
	cmp	al,'P'
	je	passes_option
	cmp	al,'d'
	je	definition_option
	cmp	al,'D'
	je	definition_option
	cmp	al,'s'
	je	symbols_option
	cmp	al,'S'
	je	symbols_option
      bad_params:
	stc
	ret

      memory_option:
	lodsb
	cmp	al,20h
	je	memory_option
	cmp	al,09h
	je	memory_option
	cmp	al,0Dh
	je	bad_params
	or	al,al
	jz	bad_params
	dec	esi
	call	get_option_value
	jc	bad_params
	or	edx,edx
	jz	bad_params
	cmp	edx,1 shl (32-10)
	jae	bad_params
	mov	[memory_setting],edx
	jmp	find_param

      passes_option:
	lodsb
	cmp	al,20h
	je	passes_option
	cmp	al,09h
	je	passes_option
	cmp	al,0Dh
	je	bad_params
	or	al,al
	jz	bad_params
	dec	esi
	call	get_option_value
	jc	bad_params
	or	edx,edx
	jz	bad_params
	cmp	edx,10000h
	ja	bad_params
	mov	[passes_limit],dx
	jmp	find_param

      definition_option:
	lodsb
	cmp	al,20h
	je	definition_option
	cmp	al,09h
	je	definition_option
	cmp	al,0Dh
	je	bad_params
	or	al,al
	jz	bad_params
	dec	esi
	push	edi
	mov	edi,[definitions_pointer]
	call	convert_definition_option
	mov	[definitions_pointer],edi
	pop	edi
	jc	bad_params
	jmp	find_param

      symbols_option:
	lodsb
	cmp	al,20h
	je	symbols_option
	cmp	al,09h
	je	symbols_option
	cmp	al,0Dh
	je	bad_params
	or	al,al
	jz	bad_params
	mov	[symbols_file],edi
	jmp	process_param

      all_params:
	xor	al,al
	stosb
	cmp	[input_file],0
	je	bad_params
	mov	eax,[definitions_pointer]
	mov	byte [eax],0
	mov	[initial_definitions],predefinitions
	clc
	ret

      get_option_value:
	xor	eax,eax
	mov	edx,eax
      get_option_digit:
	lodsb
	cmp	al,20h
	je	option_value_ok
	cmp	al,09h
	je	option_value_ok
	cmp	al,0Dh
	je	option_value_ok
	or	al,al
	jz	option_value_ok
	sub	al,30h
	jc	invalid_option_value
	cmp	al,9
	ja	invalid_option_value
	imul	edx,10
	jo	invalid_option_value
	add	edx,eax
	jc	invalid_option_value
	jmp	get_option_digit
      option_value_ok:
	dec	esi
	clc
	ret
      invalid_option_value:
	stc
	ret

      convert_definition_option:
	mov	edx,edi
	cmp	edi,predefinitions+1000h
	jae	bad_definition_option
	xor	al,al
	stosb
      copy_definition_name:
	lodsb
	cmp	al,'='
	je	copy_definition_value
	cmp	al,20h
	je	bad_definition_option
	cmp	al,09h
	je	bad_definition_option
	cmp	al,0Dh
	je	bad_definition_option
	or	al,al
	jz	bad_definition_option
	cmp	edi,predefinitions+1000h
	jae	bad_definition_option
	stosb
	inc	byte [edx]
	jnz	copy_definition_name
      bad_definition_option:
	stc
	ret
      copy_definition_value:
	lodsb
	cmp	al,20h
	je	definition_value_end
	cmp	al,09h
	je	definition_value_end
	cmp	al,0Dh
	je	definition_value_end
	or	al,al
	jz	definition_value_end
	cmp	al,'\'
	jne	definition_value_char
	cmp	byte [esi],20h
	jne	definition_value_char
	lodsb
      definition_value_char:
	cmp	edi,predefinitions+1000h
	jae	bad_definition_option
	stosb
	jmp	copy_definition_value
      definition_value_end:
	dec	esi
	cmp	edi,predefinitions+1000h
	jae	bad_definition_option
	xor	al,al
	stosb
	clc
	ret

include 'system.inc'

include '../../work/tools/fasm/source/version.inc'

_copyright db 'Copyright (c) 1999-2022, Tomasz Grysztar',0xA,0

_logo db 'flat assembler  version ',VERSION_STRING,' (TurboDOS 386)',0xA,0
_usage db 0xA
       db 'usage: fasm <source> [output]',0xA
       db 'optional settings:',0xA
       db ' -m <limit>         set the limit in kilobytes for the available memory',0xA
       db ' -p <limit>         set the maximum allowed number of passes',0xA
       db ' -d <name>=<value>  define symbolic variable',0xA
       db ' -s <file>          dump symbolic information for debugging',0xA
       db 0
_memory_prefix db '  (',0
_memory_suffix db ' kilobytes memory)',0xA,0
_passes_suffix db ' passes, ',0
_seconds_suffix db ' seconds, ',0
_bytes_suffix db ' bytes.',0xA,0

include '../../work/tools/fasm/source/errors.inc'
include '../../work/tools/fasm/source/symbdump.inc'
include '../../work/tools/fasm/source/preproce.inc'
include '../../work/tools/fasm/source/parser.inc'
include '../../work/tools/fasm/source/exprpars.inc'
include '../../work/tools/fasm/source/assemble.inc'
include '../../work/tools/fasm/source/exprcalc.inc'
include '../../work/tools/fasm/source/formats.inc'
include '../../work/tools/fasm/source/x86_64.inc'
include '../../work/tools/fasm/source/avx.inc'

include '../../work/tools/fasm/source/tables.inc'
include '../../work/tools/fasm/source/messages.inc'

_img_end:

; Uninitialized .bss section (NOT stored in FASM.386 on disk; zeroed at _start)
rb (-$) and 3

include '../../work/tools/fasm/source/variable.inc'

memory_setting dd ?
definitions_pointer dd ?
start_time dd ?
displayed_count dd ?
last_displayed db ?
last_out_char db ?
preprocessing_done db ?
dir_changed db ?

rb (-$) and 3
timestamp_buf rb 8
saved_cwd rb 128
path_buf rb 128
dir_buf rb 128
cmdline_buf rb 128
params rb 256
predefinitions rb 1000h
handle_table rb MAX_HANDLES * SLOT_SIZE

rb (-$) and 15
_bss_end:
