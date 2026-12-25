; cktinst.inc - installation of CKTRDR.COM: the rings of this AP and the
; interrupt vectors. This part of the program does not stay in memory.

linkup: call    ckt_init
        mov     dx,msg_ckt
        call    puts
        mov     ax,[my_node]
        mov     al,ah
        call    puthex
        mov     ax,[my_node]
        call    puthex
        mov     dx,msg_crlf
        call    puts
        clc
        ret
msg_ckt db      'CKTSMP node ','$'

; The interrupts that TPCRDR doesn't use.
ckthook:
        mov     ax,3513h
        int     21h
        mov     [old13],bx
        mov     [old13+2],es
        mov     dx,int13
        mov     ax,2513h
        int     21h
        mov     ax,3528h
        int     21h
        mov     [old28],bx
        mov     [old28+2],es
        mov     dx,int28
        mov     ax,2528h
        int     21h
        ret

; Our number, address and rings.
ckt_init:
        push    ax
        push    bx
        push    cx
        push    es
        xor     ax,ax
        mov     es,ax
        mov     ax,[es:04F0h]           ; AP slot k (1..11) from CKTSMPM
        test    ax,ax
        jnz     .ok
        mov     ax,1
.ok:    mov     [cs:ckt_slot],ax
        mov     bx,ax
        or      bx,0200h
        mov     [cs:my_node],bx
        ; hb_off = 0x50 + k*64
        mov     bx,ax
        mov     cl,6
        shl     bx,cl
        add     bx,0050h
        mov     [cs:ckt_hb],bx
        ; st_off = 0x0340 + (k-1)*16
        dec     ax
        mov     bx,ax
        mov     cl,4
        shl     bx,cl
        add     bx,0340h
        mov     [cs:ckt_st],bx
        ; rx_off = 0x0400 + (k-1)*0x1000, tx_off = rx_off + 0x0800
        mov     bx,ax
        mov     cl,12
        shl     bx,cl
        add     bx,0400h
        mov     [cs:ckt_rx],bx
        add     bx,0800h
        mov     [cs:ckt_tx],bx
        pop     es
        pop     cx
        pop     bx
        pop     ax
        ret

; Helper output routines used by tpcrdr.asm install code
puts:   mov     ah,9
        int     21h
        ret
putc:   push    ax
        push    dx
        mov     dl,al
        mov     ah,2
        int     21h
        pop     dx
        pop     ax
        ret
puthex: push    ax
        shr     al,1
        shr     al,1
        shr     al,1
        shr     al,1
        call    .n
        pop     ax
        and     al,0Fh
.n:     add     al,'0'
        cmp     al,'9'
        jbe     .o
        add     al,7
.o:     jmp     putc
