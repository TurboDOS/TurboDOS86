; tfn12.asm - TFN12.CMD: prints what T-function 12 (Return Serial Number)
; returns: "ORIGIN=0000 UNIT=0000 VERSION=14". TurboDOS 1.44 has no serial
; number and returns 0 for both. Used by smptest.py.
;
; CP/M-86 8080-model .CMD: one group, code and data together, ORG 100h.
        bits 16
        org 0
        db 1                            ; group 1: code (8080 model)
        dw (fend - base + 15) / 16      ; length in paragraphs
        dw 0
        dw (fend - base + 15) / 16
        dw 0x0FFF
        times 128 - ($ - $$) db 0

        section .prog vstart=0 align=1
base:   times 0x100 db 0
start:  mov     ax, cs
        mov     ds, ax
        mov     es, ax
        mov     cl, 12
        int     0xDF                    ; T-function
        push    cx                      ; CL = version
        push    dx                      ; DX = unit
        push    bx                      ; BX = origin
        mov     dx, torig
        call    puts
        pop     ax
        call    hex4
        mov     dx, tunit
        call    puts
        pop     ax
        call    hex4
        mov     dx, tvers
        call    puts
        pop     ax
        call    hex
        mov     dx, crlf
        call    puts
        xor     cx, cx
        xor     dx, dx
        int     0xE0

putc:   mov     dl, al                  ; AL
        mov     cl, 2
        int     0xE0
        ret
puts:   mov     cl, 9                   ; DX
        int     0xE0
        ret
hex4:   push    ax                      ; AX
        mov     al, ah
        call    hex
        pop     ax
hex:    push    ax                      ; AL
        shr     al, 1
        shr     al, 1
        shr     al, 1
        shr     al, 1
        call    .digit
        pop     ax
.digit: and     al, 15
        add     al, '0'
        cmp     al, '9'
        jbe     putc
        add     al, 7
        jmp     putc

torig:  db      'ORIGIN=$'
tunit:  db      ' UNIT=$'
tvers:  db      ' VERSION=$'
crlf:   db      13, 10, '$'
fend:
