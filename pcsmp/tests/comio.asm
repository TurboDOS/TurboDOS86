; comio.asm - COMIO.CMD: a 16-bit program that uses a comm channel.
;
; "COMIO 1" sends every character back that comes on channel 1 of this
; machine, "COMIO R1" on channel 1 of the master (bit 7 of the channel
; number), with T-functions 35 and 36. Ctrl-Z (1Ah) ends it. For smptest.py.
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
        mov     si, 0x82                ; "COMIO R1": tail is " R1"
        mov     dh, 0
        cmp     byte [si], 'R'
        jne     .local
        mov     dh, 0x80
        inc     si
.local: mov     al, [si]
        sub     al, '0'
        or      dh, al
        mov     [chan], dh
        mov     dx, ready
        mov     cl, 9
        int     0xE0
.next:  mov     dh, [chan]
        mov     cl, 35                  ; comm channel input
        int     0xDF
        cmp     al, 0x1A
        je      .end
        mov     dl, al
        mov     dh, [chan]
        mov     cl, 36                  ; comm channel output
        int     0xDF
        jmp     .next
.end:   mov     cl, 0
        mov     dl, 0
        int     0xE0

ready:  db      'READY', 13, 10, '$'
chan:   db      0
fend:
