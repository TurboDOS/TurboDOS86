; rewrite.asm - REWRITE.CMD FILE: read the first record of FILE and write it
; back, for the date test of clocktest.py: the file is changed, its size is not.
        bits 16
        org 0
        db 1
        dw 0x20
        dw 0
        dw 0x20
        dw 0x0FFF
        times 128-($-$$) db 0
        section .prog vstart=0 align=1
        times 0x100 db 0
start:  push cs
        pop ds
        mov cl,26               ; DMA address
        mov dx,buf
        int 0xE0
        mov cl,15               ; open
        call file
        cmp al,4
        jnb bad
        mov cl,33               ; read record 0
        call file
        test al,al
        jnz bad
        mov cl,34               ; write it back
        call file
        test al,al
        jnz bad
        mov cl,16               ; close
        call file
        cmp al,4
        jnb bad
        mov dx,ok
        jmp short say
bad:    mov dx,no
say:    mov cl,9
        int 0xE0
        mov cl,0
        mov dl,0
        int 0xE0
file:   mov dx,0x5C
        int 0xE0
        ret
ok:     db 'rewritten',13,10,'$'
no:     db 'REWRITE FAILED',13,10,'$'
buf:    times 128 db 0
