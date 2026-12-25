; cktlink.inc - CKTSMP shared-memory SPSC ring transport for CKTRDR.COM
; (resident part; cktinst.inc has the installation).
; Replaces tpcnet's packet-driver link.inc for FreeDOS running on a PC SMP AP.
; Zero IN/OUT instructions; communicates directly with the BSP master (0x0200).

%define CKTLINK
CKT_IPCSEG  equ 0F000h
CKT_SLOTSZ  equ 192
CKT_NRINGS  equ 8
CKT_RMASK   equ 7

; INT 28h, the DOS idle hook: the old handler, then as below.
int28:  pushf
        call    far [cs:old28]
        call    ckt_beat
        sti
        hlt
        iret

; INT 2Fh AX=1680h, release the time slice: heartbeat, wait for an interrupt.
cktidle:
        call    ckt_beat
        sti
        hlt
        xor     al,al
        iret

; INT 13h: OSSLAVED.SYS reads the boot image over the same rings. [busy] keeps
; TURBOPRN, which prints from INT 1Ch, from taking its replies.
int13:  cmp     byte [cs:busy],0
        jne     .pass
        mov     byte [cs:busy],1
        pushf
        call    far [cs:old13]
        mov     byte [cs:busy],0
        sti
        retf    2
.pass:  jmp     far [cs:old13]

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
        mov     ax,[si+1]               ; MSGDID
        mov     [cs:ckt_did],ax
        mov     al,[si+0Ch]             ; the function
        mov     [cs:ckt_fn],al
        call    ckt_tick
        mov     [cs:ckt_t0],ax
        xor     ch,ch
        mov     cl,[si]                 ; MSGLEN
        test    cx,cx
        jnz     .nz
        inc     cx
.nz:    cmp     cx,188
        jbe     .ok
        mov     cx,188
.ok:    push    di
        rep     movsb
        pop     di
        mov     al,[cs:ckt_ser]         ; MSGPID: see receive
        or      [es:di+3],al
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

ckt_tick:                               ; AX = BIOS timer, 55 ms ticks
        push    ds
        xor     ax,ax
        mov     ds,ax
        mov     ax,[046Ch]
        pop     ds
        ret

; receive: wait for next message in CKTSMP RX ring, copy to [useg:uoff].
; Returns AL = 0 on success, 0FFh if the server of the request is lost.
;
; The master passes requests for tdfsd on (NETFWD). When tdfsd doesn't answer,
; the request comes back with result FFh, which can also mean "not found":
; - after the first part of a reply only a lost server gives FFh. NETFWD leaves
;   the "more follows" bit of that part set, but nothing follows.
; - otherwise tdfsd says "not found" at once. The master notices a restart when
;   it sends the request again, 0.5 s later, and gives up after 3 s.
; When tdfsd restarts at the wrong moment, the master sends no reply at all, so
; we don't wait longer than CKT_WAIT, except for a record lock (C42) and for the
; drives of the master itself, which may ask about a disk error on its console.
; A reply can still come later. Bits 2-4 of MSGPID, which the master gives back,
; change after each request without a reply, and one with other bits is dropped.
; (Not after every request: the master keeps the state of a search by MSGPID.)
; They are never 0, so OSSLAVED.SYS can drop a late reply of ours too.
CKT_LOST    equ 8                       ; ticks
CKT_WAIT    equ 182                     ; 10 s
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
        cmp     word [cs:ckt_did],0200h
        je      .wait
        cmp     byte [cs:ckt_fn],42
        je      .wait
        call    ckt_tick
        sub     ax,[cs:ckt_t0]
        cmp     ax,CKT_WAIT
        jb      .wait
        mov     al,[cs:ckt_ser]
        add     al,4
        and     al,1Ch
        jnz     .ser
        mov     al,4
.ser:   mov     [cs:ckt_ser],al
        mov     dl,0FFh
        jmp     .ret
.got:   mov     ax,[es:bx+2]            ; tail
        mov     cx,CKT_SLOTSZ
        mul     cx
        add     ax,bx
        add     ax,4
        mov     si,ax                   ; ES:SI = RX slot
        mov     dl,1                    ; DL = 1: not for this request
        mov     al,[es:si+3]            ; MSGPID
        and     al,1Ch
        cmp     al,[cs:ckt_ser]
        jne     .next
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
        les     di,[cs:uoff]
        and     byte [es:di+3],0E3h
        xor     dl,dl                   ; DL = result
        cmp     byte [es:di+0Bh],0FFh   ; AL of the reply
        jne     .res
        test    byte [es:di+0Ah],4      ; MSGFCD: more follows
        jnz     .lost
        cmp     word [cs:ckt_did],0200h ; the master answers for itself
        je      .res
        call    ckt_tick
        sub     ax,[cs:ckt_t0]
        cmp     ax,CKT_LOST
        jb      .res
.lost:  mov     dl,0FFh
.res:   mov     ax,CKT_IPCSEG
        mov     es,ax
.next:  mov     ax,[es:bx+2]            ; advance tail
        inc     ax
        and     ax,CKT_RMASK
        mov     [es:bx+2],ax
        mov     di,[cs:ckt_st]
        inc     word [es:di+8]          ; status.rx_cnt++
        cmp     dl,1
        je      .wait
.ret:
        pop     es
        pop     ds
        mov     al,dl
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        ret

; Resident state for CKTSMP
ckt_slot dw     1
ckt_hb   dw     0090h
ckt_st   dw     0340h
ckt_rx   dw     0400h
ckt_tx   dw     0C00h
uoff     dw     0
useg     dw     0
ckt_did  dw     0                       ; the last request: its destination,
ckt_t0   dw     0                       ; when it was sent,
ckt_fn   db     0                       ; its function
ckt_ser  db     4                       ; bits 2-4 of its MSGPID, 4-1Ch
old13    dd     0
old28    dd     0
