; spin.asm - compute for about 50 s with interrupts on and no system calls, for
; the watchdog test of smptest.py: SPIN86.CMD (nasm -DCMD) and SPINDOS.COM
        bits 16
%ifdef CMD
        org 0
        db 1
        dw 0x20
        dw 0
        dw 0x20
        dw 0x0FFF
        times 128-($-$$) db 0
        section .prog vstart=0 align=1
        times 0x100 db 0
%else
        org 0x100
%endif
start:  push cs
        pop ds
        mov dx,m1
        call pr
        db 0x0f,0x31
        call unit
        mov [t0],ax
l:      mov cx,0
i:      imul bx,cx,777
        loop i
        db 0x0f,0x31
        call unit
        sub ax,[t0]
        cmp ax,500
        jb l
        mov dx,m2
        call pr
%ifdef CMD
        mov cl,0
        mov dl,0
        int 0xE0
%else
        mov ax,0x4c00
        int 0x21
%endif
unit:   shld edx,eax,4
        mov ax,dx
        ret
pr:
%ifdef CMD
        mov cl,9
        int 0xE0
%else
        mov ah,9
        int 0x21
%endif
        ret
m1:     db 'SPINNING',13,10,'$'
m2:     db 'SPIN DONE',13,10,'$'
t0:     dw 0
        times 32 db 0
