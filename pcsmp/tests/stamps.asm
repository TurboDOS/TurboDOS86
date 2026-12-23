; stamps.asm - STAMPS.CMD FILE: C-function 102 for clocktest.py and
; prompttest.py. Prints AL, and if it is 0 the create stamp and the update
; stamp: each a day number and the time, in hex: "00 0000 0000 45CC 2115".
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
        mov cl,26               ; a DMA address that must stay as it is
        mov dx,buf
        int 0xE0
        mov di,0x5C+12          ; the function has to set all of this
        push ds
        pop es
        mov cx,20
        mov al,0xEE
        cld
        rep stosb
        mov cl,102
        mov dx,0x5C
        int 0xE0
        push ax
        call hex
        pop ax
        test al,al
        jnz done
        mov si,0x5C+24
        call stamp
        call stamp
        cmp byte [0x5C+12],0    ; password mode
        jne bad
        mov cl,52               ; return DMA address
        int 0xE0
        cmp bx,buf
        jne bad
        mov ax,es
        mov bx,ds
        cmp ax,bx
        je done
bad:    mov dl,'!'
        call out
done:   mov cl,0
        mov dl,0
        int 0xE0
stamp:  mov dl,' '
        call out
        mov al,[si+1]
        call hex
        mov al,[si]
        call hex
        mov dl,' '
        call out
        mov al,[si+2]
        call hex
        mov al,[si+3]
        call hex
        add si,4
        ret
hex:    push ax
        shr al,1
        shr al,1
        shr al,1
        shr al,1
        call dig
        pop ax
        and al,15
dig:    mov dl,'0'
        cmp al,10
        jb .1
        add dl,7
.1:     add dl,al
out:    push si
        mov cl,2
        int 0xE0
        pop si
        ret
buf:    times 128 db 0
