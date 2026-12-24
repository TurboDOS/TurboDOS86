; readbuf.asm - READBUF.CMD: read one line with C-function 10 and show it.
;
; "READBUF 20" gives the function a buffer for 20 characters (1 to 255). It
; prints the line it got as [line], its length, and whether the 16 bytes
; behind the buffer are as before. Used by fanledtest.py.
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
        mov     si, 0x82                ; "READBUF 20": tail is " 20"
        xor     ax, ax
.digit: mov     dl, [si]
        inc     si
        sub     dl, '0'
        cmp     dl, 9
        ja      .number
        mov     ah, 10
        mul     ah
        add     al, dl
        jmp     .digit
.number: mov    [buf], al
        mov     ah, 0
        mov     di, buf + 2
        add     di, ax                  ; the 16 bytes behind it
        mov     [guard], di
        mov     al, 0xA5
        mov     cx, 16
        cld
        rep     stosb
        mov     dx, ask
        mov     cl, 9
        int     0xE0
        mov     dx, buf
        mov     cl, 10
        int     0xE0
        mov     dl, 10
        call    out
        mov     dl, '['
        call    out
        mov     si, buf + 2
        mov     ch, 0
        mov     cl, [buf + 1]
        jcxz    .shown
.char:  mov     dl, [si]
        inc     si
        cmp     dl, ' '
        jae     .plain
        push    dx
        mov     dl, '^'
        call    out
        pop     dx
        add     dl, '@'
.plain: call    out
        loop    .char
.shown: mov     dl, ']'
        call    out
        mov     dl, ' '
        call    out
        mov     al, [buf + 1]
        aam     100                     ; AH = hundreds, AL = the rest
        push    ax
        mov     dl, ah
        add     dl, '0'
        call    out
        pop     ax
        aam
        push    ax
        mov     dl, ah
        add     dl, '0'
        call    out
        pop     dx
        add     dl, '0'
        call    out
        mov     di, [guard]
        mov     cx, 16
        mov     dx, good
.check: cmp     byte [di], 0xA5
        jne     .bad
        inc     di
        loop    .check
        jmp     .end
.bad:   mov     dx, bad
.end:   mov     cl, 9
        int     0xE0
        mov     cl, 0
        int     0xE0

out:    push    si                      ; write DL, keep CX and SI
        push    cx
        mov     cl, 2
        int     0xE0
        pop     cx
        pop     si
        ret

ask:    db "line: $"
good:   db " guard ok", 13, 10, "$"
bad:    db " guard OVERWRITTEN", 13, 10, "$"
guard:  dw 0
buf:    times 2 + 255 + 16 db 0
fend:
