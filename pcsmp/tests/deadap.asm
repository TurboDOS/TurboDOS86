; deadap.asm - DEADAP.CMD: end this AP in one of four ways, for the watchdog
; test of smptest.py.
;   DEADAP C  loop with interrupts off      (no ticks)
;   DEADAP H  halt with interrupts off      (MON32 ticks, no heartbeat)
;   DEADAP V  loop, clock interrupt taken   (MON32 ticks, no heartbeat)
;   DEADAP F  invalid instruction           (fatal stop in MON32)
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
        push cs
        pop ds
        mov dx, text
        mov cl, 9
        int 0xE0
        mov al, [0x82]                  ; the letter in the command tail
        cmp al, 'H'
        je halt
        cmp al, 'V'
        je vector
        cmp al, 'F'
        je fault
        cli
        jmp $
halt:   cli
        hlt
        jmp halt
vector: cli
        xor ax, ax
        mov es, ax
        mov word [es:0x20], back
        mov [es:0x22], cs
        sti
        jmp $
back:   iret
fault:  ud2

text:   db "HUNG", 13, 10, "$"
        align 16
fend:
