; pcsmp/blobs.asm - 386 real/unreal-mode leaf routines for SMPMAIN (PC SMP).
; Assembled with NASM only to produce the BYTE lines in SMPMAIN.A (which
; TurboDOS TASM then assembles); kept as their source. Each routine is
; position independent and self-contained: registers in, registers out.
; All expect ES = 0 with a 4 GB limit (unreal mode), DS = SMPMAIN's segment.

        bits 16
        cpu 386

LAPIC   equ 0xFEE00000
IPCPHYS equ 0x00070000

; -----------------------------------------------------------------------------
; FINDAP: list the enabled application processors.
;   in:  DS:DI = buffer for up to CX APIC IDs, BL = BSP APIC ID, CX = max
;   out: CX = number found, AL = 1 (ACPI MADT), 2 (MP table), 0 (none)
; -----------------------------------------------------------------------------
findap:
        push bp
        push si
        push dx
        mov bp, cx              ; BP = max
        xor cx, cx              ; CX = count
        ; --- ACPI: RSDP in the EBDA's first KB, then E0000-FFFFF
        movzx esi, word [es:0x40E]
        shl esi, 4
        mov edx, esi
        add edx, 1024
        call .rsdp
        jnc .gotr
        mov esi, 0xE0000
        mov edx, 0x100000
        call .rsdp
        jc .mp
.gotr:  mov esi, [es:esi + 16]  ; RSDT
        cmp dword [es:esi], 'RSDT'
        jne .mp
        mov edx, [es:esi + 4]   ; length
        add edx, esi            ; end
        add esi, 36
.rl:    cmp esi, edx
        jae .mp
        push esi
        mov esi, [es:esi]       ; table
        cmp dword [es:esi], 'APIC'
        je .madt
        pop esi
        add esi, 4
        jmp .rl
.madt:  add sp, 4
        mov edx, [es:esi + 4]
        add edx, esi            ; end of MADT
        add esi, 44             ; first entry
.ml:    cmp esi, edx
        jae .mdone
        mov al, [es:esi]        ; type
        movzx eax, al
        cmp al, 0               ; processor local APIC
        jne .m9
        test byte [es:esi + 4], 1
        jz .mn
        mov al, [es:esi + 3]
        call .add
        jmp .mn
.m9:    cmp al, 9               ; processor local x2APIC
        jne .mn
        test byte [es:esi + 8], 1
        jz .mn
        cmp dword [es:esi + 4], 255
        ja .mn
        mov al, [es:esi + 4]
        call .add
.mn:    movzx eax, byte [es:esi + 1]
        test eax, eax
        jz .mdone
        add esi, eax
        jmp .ml
.mdone: mov al, 1
        jmp .x
        ; --- MP table: _MP_ in the EBDA's first KB, the last KB below 640 KB, F0000-FFFFF
.mp:    movzx esi, word [es:0x40E]
        shl esi, 4
        mov edx, esi
        add edx, 1024
        call .mpf
        jnc .gotm
        mov esi, 0x9FC00
        mov edx, 0xA0000
        call .mpf
        jnc .gotm
        mov esi, 0xF0000
        mov edx, 0x100000
        call .mpf
        jc .none
.gotm:  mov esi, [es:esi + 4]   ; configuration table
        test esi, esi
        jz .none
        cmp dword [es:esi], 'PCMP'
        jne .none
        movzx edx, word [es:esi + 0x22] ; entry count
        add esi, 0x2C
.pl:    test dx, dx
        jz .pdone
        cmp byte [es:esi], 0
        jne .pother
        mov al, [es:esi + 3]    ; flags: bit 0 enabled
        test al, 1
        jz .pskip
        mov al, [es:esi + 1]    ; APIC ID
        call .add
.pskip: add esi, 20
        dec dx
        jmp .pl
.pother: add esi, 8
        dec dx
        jmp .pl
.pdone: mov al, 2
        jmp .x
.none:  xor al, al
.x:     pop dx
        pop si
        pop bp
        ret

; add APIC ID AL (unless it is the BSP's, or the list is full)
.add:   cmp al, bl
        je .ar
        cmp cx, bp
        jae .ar
        push di
        add di, cx
        mov [di], al
        pop di
        inc cx
.ar:    ret

; CF=0 and ESI -> "RSD PTR " (checksummed) between ESI and EDX, 16-byte steps
.rsdp:  cmp esi, edx
        jae .rn
        cmp dword [es:esi], 'RSD '
        jne .rs
        cmp dword [es:esi + 4], 'PTR '
        jne .rs
        push cx
        push esi
        xor ax, ax
        mov cx, 20
.rc:    add al, [es:esi]
        inc esi
        loop .rc
        pop esi
        pop cx
        test al, al
        jz .ry
.rs:    add esi, 16
        jmp .rsdp
.ry:    clc
        ret
.rn:    stc
        ret

; CF=0 and ESI -> "_MP_" between ESI and EDX, 16-byte steps
.mpf:   cmp esi, edx
        jae .fn
        cmp dword [es:esi], '_MP_'
        je .fy
        add esi, 16
        jmp .mpf
.fy:    clc
        ret
.fn:    stc
        ret

; -----------------------------------------------------------------------------
; FINDVM: is this machine QEMU? Its ACPI tables have the maker's name "BOCHS ".
; Writes the 16 bytes at HCPHYS, which belong to MON32 (function 248): the
; first is 1 in QEMU, all others and on any other machine 0. A search of its
; own, so that FINDAP does not change; the table is checked before it is used.
;   out: all registers kept
; -----------------------------------------------------------------------------
HCPHYS  equ 0x0010EFF0

findvm:
        pushad
        mov edi, HCPHYS
        xor eax, eax
        mov [es:edi], eax
        mov [es:edi + 4], eax
        mov [es:edi + 8], eax
        mov [es:edi + 12], eax
        movzx esi, word [es:0x40E]
        shl esi, 4
        mov edx, esi
        add edx, 1024
        call findap.rsdp        ; in the same run of BYTE lines
        jnc .got
        mov esi, 0xE0000
        mov edx, 0x100000
        call findap.rsdp
        jc .x
.got:   mov esi, [es:esi + 16]  ; RSDT
        cmp dword [es:esi], 'RSDT'
        jne .x
        mov ecx, [es:esi + 4]   ; length: a header and some pointers
        cmp ecx, 36
        jb .x
        cmp ecx, 4096
        ja .x
        mov edx, esi
        xor al, al
.sum:   add al, [es:edx]
        inc edx
        dec ecx
        jnz .sum
        test al, al
        jnz .x
        cmp dword [es:esi + 10], 'BOCH'
        jne .x
        cmp word [es:esi + 14], 'S '
        jne .x
        inc byte [es:edi]
.x:     popad
        ret

; -----------------------------------------------------------------------------
; CALIB: count Local APIC timer ticks (divide by 16) in one BIOS tick
; (54.925 ms) and store the initial count for a 50 Hz AP timer at IPC+0x0C.
; Interrupts must be on (the BIOS timer). Also enables the BSP's LAPIC.
;   out: EAX = count stored
; -----------------------------------------------------------------------------
calib:
        push esi
        push ecx
        push edx
        mov esi, LAPIC
        mov dword [es:esi + 0xF0], 0x1FF        ; SVR: enable, spurious 0xFF
        mov dword [es:esi + 0x3E0], 3           ; divide by 16
        mov dword [es:esi + 0x320], 0x00010040  ; timer masked, one-shot
        mov ax, [es:0x46C]
.w1:    cmp ax, [es:0x46C]      ; wait for a tick edge
        je .w1
        mov ax, [es:0x46C]
        mov dword [es:esi + 0x380], 0xFFFFFFFF
.w2:    cmp ax, [es:0x46C]
        je .w2
        mov eax, [es:esi + 0x390]               ; current count
        mov dword [es:esi + 0x380], 0           ; stop
        not eax                                  ; elapsed = ~current
        shl eax, 2              ; * 20 ms / 54.925 ms ~ * 4 / 11
        xor edx, edx
        mov ecx, 11
        div ecx
        cmp eax, 1000
        jae .ok
        mov eax, 0x00100000     ; nonsense: fall back to the QEMU value
.ok:    mov edx, IPCPHYS
        mov [es:edx + 0x0C], eax
        pop edx
        pop ecx
        pop esi
        ret

; -----------------------------------------------------------------------------
; STARTAP: INIT, 10 ms, SIPI, 1 ms, SIPI to each APIC ID in DS:SI (CX of
; them), vector 0x6F (trampoline at 0x6F000). Timed by port 61h bit 4
; (refresh, toggles every 15.09 us), so independent of the CPU's speed.
; -----------------------------------------------------------------------------
startap:
        push esi
        push edi
        push eax
        push ecx
        push dx
        jcxz .sx
.sl:    mov dl, [si]            ; APIC ID
        inc si
        mov edi, LAPIC
        movzx eax, dl
        shl eax, 24
        mov [es:edi + 0x310], eax               ; ICR high: destination
        mov dword [es:edi + 0x300], 0x00004500  ; INIT, assert
        call .idle
        push cx
        mov cx, 663             ; 10 ms
        call .dly
        pop cx
        mov [es:edi + 0x310], eax
        mov dword [es:edi + 0x300], 0x0000466F  ; STARTUP, vector 6Fh
        call .idle
        push cx
        mov cx, 66              ; 1 ms
        call .dly
        pop cx
        mov [es:edi + 0x310], eax
        mov dword [es:edi + 0x300], 0x0000466F
        call .idle
        push cx
        mov cx, 66
        call .dly
        pop cx
        loop .sl
.sx:    pop dx
        pop ecx
        pop eax
        pop edi
        pop esi
        ret
.idle:  push ecx                ; wait for the ICR's delivery status to clear
        mov ecx, 100000
.il:    test dword [es:edi + 0x300], 0x1000
        jz .ix
        loop .il, ecx
.ix:    pop ecx
        ret
.dly:   push ax                 ; CX refresh toggles (15.09 us each)
        in al, 0x61
        and al, 0x10
        mov ah, al
.dl:    in al, 0x61
        and al, 0x10
        cmp al, ah
        je .dl
        mov ah, al
        loop .dl
        pop ax
        ret
