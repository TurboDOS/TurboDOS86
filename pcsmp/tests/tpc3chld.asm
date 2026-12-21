;==============================================================================
;  tpc3chld.asm - Minimal MZ .EXE with far relocation for TPC3 4Bh EXEC test
;  Verifies relocation (relocated data seg == CS), prints "CHILD_EXE:OK",
;  and exits with exit code 42 (verified by parent via INT 21h AH=4Dh).
;==============================================================================
bits 16

; --- 32-byte MZ Header (2 paragraphs = 32 bytes) ---
mz_hdr:
    dw 0x5A4D                   ; e_magic = 'MZ'
    dw (img_end - mz_hdr) % 512 ; e_cblp
    dw (img_end - mz_hdr + 511) / 512 ; e_cp
    dw 1                        ; e_crlc = 1 relocation entry
    dw 2                        ; e_cparhdr = 2 paras (32 bytes)
    dw 0                        ; e_minalloc
    dw 0xFFFF                   ; e_maxalloc
    dw (stk_seg - load_base) >> 4 ; e_ss
    dw 0x0100                   ; e_sp
    dw 0                        ; e_csum
    dw entry - load_base        ; e_ip
    dw 0                        ; e_cs
    dw reloc_tab - mz_hdr       ; e_lfarlc = 28
    dw 0                        ; e_ovno

reloc_tab:
    dw reloc_target - load_base ; offset
    dw 0                        ; segment

load_base:
entry:
    ; Load relocated segment into AX; verify it equals CS
    db 0xB8                     ; MOV AX, imm16 (relocated by loader)
reloc_target:
    dw 0x0000
    mov bx, cs
    cmp ax, bx
    jne .bad
    mov ds, ax
    mov dx, msg_ok - load_base
    mov ah, 0x09
    int 0x21
    mov ax, 0x4C2A              ; exit code 42
    int 0x21

.bad:
    mov ax, cs
    mov ds, ax
    mov dx, msg_bad - load_base
    mov ah, 0x09
    int 0x21
    mov ax, 0x4C01
    int 0x21

msg_ok:  db "CHILD_EXE:OK", 13, 10, "$"
msg_bad: db "CHILD_EXE:RELOC_FAIL", 13, 10, "$"

align 16, db 0
stk_seg:
    times 256 db 0
img_end:
