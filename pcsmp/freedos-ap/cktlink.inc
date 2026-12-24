; cktlink.inc - CKTSMP shared-memory SPSC ring transport for CKTRDR.COM
; Replaces tpcnet's packet-driver link.inc for FreeDOS running on a PC SMP AP.
; Zero IN/OUT instructions; communicates directly with the BSP master (0x0200).

CKT_IPCSEG  equ 0F000h
CKT_SLOTSZ  equ 192
CKT_NRINGS  equ 8
CKT_RMASK   equ 7

; Called once at install time by linkup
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
        mov     word [cs:srv_node],0200h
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

ckt_beat:
        push    ax
        push    bx
        push    es
        mov     ax,CKT_IPCSEG
        mov     es,ax
        mov     bx,[cs:ckt_hb]
        inc     word [es:bx]
        jnz     .nz
        inc     word [es:bx]
.nz:    pop     es
        pop     bx
        pop     ax
        ret

; send: transmit message at [useg:uoff] (length = byte [0], MSGLEN) over CKTSMP TX ring.
; Returns AL = 0 on success.
send:   push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    ds
        push    es
        cld
        mov     ax,CKT_IPCSEG
        mov     es,ax
        mov     bx,[cs:ckt_tx]
.wait:  mov     ax,[es:bx]              ; head
        mov     cx,ax
        inc     ax
        and     ax,CKT_RMASK
        cmp     ax,[es:bx+2]            ; tail
        jne     .have
        call    ckt_beat
        sti
        hlt
        jmp     .wait
.have:  push    ax                      ; save next_head
        mov     ax,cx                   ; head
        mov     cx,CKT_SLOTSZ
        mul     cx
        add     ax,bx
        add     ax,4
        mov     di,ax                   ; ES:DI = TX slot
        lds     si,[cs:uoff]
        xor     ch,ch
        mov     cl,[si]                 ; MSGLEN
        test    cx,cx
        jnz     .nz
        inc     cx
.nz:    cmp     cx,188
        jbe     .ok
        mov     cx,188
.ok:    rep     movsb
        pop     ax                      ; next_head
        mov     [es:bx],ax
        mov     bx,[cs:ckt_st]
        inc     word [es:bx+10]         ; status.tx_cnt++
        mov     ax,0C306h               ; wake BSP via MON32
        int     30h
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        xor     al,al
        ret

; receive: wait for next message in CKTSMP RX ring, copy to [useg:uoff].
; Returns AL = 0 on success.
receive:
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    ds
        push    es
        cld
        mov     ax,CKT_IPCSEG
        mov     es,ax
        mov     bx,[cs:ckt_rx]
.wait:  mov     ax,[es:bx]              ; head
        cmp     ax,[es:bx+2]            ; tail
        jne     .got
        call    ckt_beat
        sti
        hlt
        jmp     .wait
.got:   mov     ax,[es:bx+2]            ; tail
        mov     cx,CKT_SLOTSZ
        mul     cx
        add     ax,bx
        add     ax,4
        mov     si,ax                   ; ES:SI = RX slot
        xor     ch,ch
        mov     cl,[es:si]              ; MSGLEN
        test    cx,cx
        jnz     .rnz
        inc     cx
.rnz:   cmp     cx,184
        jbe     .rok
        mov     cx,184
.rok:   push    es
        pop     ds                      ; DS = IPCSEG
        les     di,[cs:uoff]            ; ES:DI = caller buffer
        rep     movsb
        mov     ax,CKT_IPCSEG
        mov     es,ax
        mov     ax,[es:bx+2]            ; advance tail
        inc     ax
        and     ax,CKT_RMASK
        mov     [es:bx+2],ax
        mov     bx,[cs:ckt_st]
        inc     word [es:bx+8]          ; status.rx_cnt++
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        xor     al,al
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
putmac: ret

; Resident state for CKTSMP
ckt_slot dw     1
ckt_hb   dw     0090h
ckt_st   dw     0340h
ckt_rx   dw     0400h
ckt_tx   dw     0C00h
uoff     dw     0
useg     dw     0
hellook  db     1
