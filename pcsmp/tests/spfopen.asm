; spfopen.asm - SPFOPEN.CMD: C-function 15 with the S1 byte asked for.
;
; "SPFOPEN K" opens $.DIR, $.DSK, COPY.CMD and NOSUCH.FIL on drive K with
; FCB.CR = FFh, which asks for the S1 byte of the directory entry (CP/M's
; last record byte count). $.DIR and $.DSK have no entry; TurboDOS answers 0.
; TurboDOS 1.43 without patch 1.43-01 refuses to open them. Then it reads one
; record. Prints a line for each file. Used by smptest.py.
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
        mov     al, [0x82]              ; "SPFOPEN K": tail is " K"
        and     al, 0xDF
        sub     al, 'A' - 1
        mov     [drive], al
        mov     cl, 26                  ; records go to buf
        mov     dx, buf
        int     0xE0
        mov     si, names
.next:  push    si
        mov     cx, 11
.show:  lodsb
        call    putc
        loop    .show
        pop     si
        push    si
        mov     di, fcb
        mov     al, [drive]
        stosb
        mov     cx, 11
        rep     movsb
        mov     cx, 20
        xor     al, al
        rep     stosb                   ; EX to the end of the map
        mov     al, 0xFF
        stosb                           ; CR: give me S1
        mov     dx, topen
        call    puts
        mov     cl, 15
        mov     dx, fcb
        int     0xE0
        push    ax
        call    hex
        pop     ax
        inc     al
        jz      .no
        mov     dx, ts1
        call    puts
        mov     al, [fcb + 32]
        call    hex
        mov     byte [fcb + 32], 0
        mov     dx, tread
        call    puts
        mov     cl, 20
        mov     dx, fcb
        int     0xE0
        call    hex
.no:    mov     dx, crlf
        call    puts
        pop     si
        add     si, 11
        cmp     si, names.end
        jb      .next
        xor     cx, cx
        xor     dx, dx
        int     0xE0

putc:   push    cx                      ; AL
        push    si
        mov     dl, al
        mov     cl, 2
        int     0xE0
        pop     si
        pop     cx
        ret
puts:   mov     cl, 9                   ; DX
        int     0xE0
        ret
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

names:  db      '$       DIR$       DSKCOPY    CMDNOSUCH  FIL'
.end:
topen:  db      ' OPEN=$'
ts1:    db      ' S1=$'
tread:  db      ' READ=$'
crlf:   db      13, 10, '$'
drive:  db      0
fcb:    times 36 db 0
buf:    times 128 db 0
fend:
