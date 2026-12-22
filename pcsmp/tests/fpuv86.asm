;==============================================================================
;  fpuv86.asm - pending x87 errors in 8086 code must not halt the AP
;
;  Assemble: nasm -f bin -o FPUV86.COM fpuv86.asm
;  Usage:    FPUV86          (on a PC SMP AP; runs under TPC3)
;  MON32 clears each #MF from V86 and continues. Prints PASS or FAIL; with
;  an older monitor the AP stops at the first FWAIT.
;==============================================================================
bits 16
cpu 386
org 0x100

start:
    mov cx, 3                   ; several errors in a row
.again:
    fninit
    fldcw [cw]                  ; zero-divide unmasked
    fld1
    fldz
    fdivp st1, st0
    mov eax, 0x11112222
    mov ebx, 0x33334444
    mov edx, 0x55556666
    mov esi, 0x77778888
    mov edi, 0x9999AAAA
    mov ebp, 0xBBBBCCCC
    mov [oldsp], sp
    push ds
    pop fs
    push ds
    pop gs
    stc
    fwait                       ; #MF
    jnc near .fail
    cmp eax, 0x11112222
    jne near .fail
    cmp ebx, 0x33334444
    jne near .fail
    cmp edx, 0x55556666
    jne near .fail
    cmp esi, 0x77778888
    jne near .fail
    cmp edi, 0x9999AAAA
    jne near .fail
    cmp ebp, 0xBBBBCCCC
    jne near .fail
    cmp sp, [oldsp]
    jne near .fail
    mov ax, ds
    mov bx, cs
    cmp ax, bx
    jne near .fail
    mov bx, es
    cmp ax, bx
    jne near .fail
    mov bx, fs
    cmp ax, bx
    jne near .fail
    mov bx, gs
    cmp ax, bx
    jne near .fail
    fnstsw ax
    test al, al                 ; exception flags cleared
    jnz near .fail
    dec cx
    jnz near .again
    mov dx, pass
    jmp .done
.fail:
    push cs
    pop ds
    mov dx, fail
.done:
    fninit
    mov ah, 0x09
    int 0x21
    mov ax, 0x4C00
    int 0x21

cw:     dw 0x037B
oldsp:  dw 0
pass:   db "FPUV86 PASS", 13, 10, "$"
fail:   db "FPUV86 FAIL", 13, 10, "$"
