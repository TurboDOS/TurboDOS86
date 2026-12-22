; ringful.asm - RINGFUL.CMD: leave this AP hung with a full receive ring.
;
; Puts one Load File request (T-function 15 for BIGFILE.DAT on the drive in
; the command tail, "RINGFUL A") straight into the AP transmit ring, then
; stops with interrupts off. The server process on the master streams the file
; back, fills the 7 usable slots of the ring and waits in CKTSMPM SEND, until
; PCSRESET restarts this AP. Used by smptest.py.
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
        mov     al, [0x82]              ; "RINGFUL A": tail is " A"
        and     al, 0xDF
        sub     al, 'A' - 1
        mov     [fcb], al
        mov     cl, 9
        mov     dx, text
        int     0xE0
        mov     cl, 141                 ; let the console text go out
        mov     dx, 30
        int     0xE0

        cli
        xor     ax, ax
        mov     es, ax
        mov     bx, [es:0x04F0]         ; k
        mov     al, bl
        mov     [sid], al
        mov     [oid], al
        dec     bx
        mov     cl, 12
        shl     bx, cl
        add     bx, 0x0C00              ; transmit ring of AP k
        mov     ax, 0xF000
        mov     es, ax
        mov     ax, [es:bx]             ; head
        push    ax
        mov     cx, 192
        mul     cx
        add     ax, bx
        add     ax, 4
        mov     di, ax
        mov     si, msg
        mov     cx, msgend - msg
        cld
        rep     movsb
        pop     ax
        inc     ax
        and     ax, 7
        mov     [es:bx], ax             ; publish; the master polls the ring
hang:   jmp     hang

text:   db "HUNG", 13, 10, "$"

msg:    db msgend - msg                 ; MSGLEN
        dw 0x0200                       ; destination: the master
        db 0x70                         ; process id: not a real one
sid:    dw 0x0200                       ; source
oid:    dw 0x0200                       ; originator
        db 0x70                         ; originator process
        db 0                            ; level
        db 0x68                         ; request has FCB; reply FCB + record
        db 0, 15, 0, 0, 0, 0, 0         ; AL, CL = 15 (Load File), CH, DX, BX
        db 0x20                         ; user 0, T-function
fcb:    db 1, "BIGFILE DAT"
        times 24 db 0
        db 0                            ; compatibility flags
msgend:
        align 16
fend:
