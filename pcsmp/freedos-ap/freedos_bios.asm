;==============================================================================
;  freedos_bios.asm - FreeDOS-on-AP mini-BIOS & CKTSMP boot loader (builds OSSLAVED.SYS)
;
;  Loaded by DLCSMP to 0050:0000 in V86 mode and entered at 0050:0000 with
;  AL = sysdrive, DS=ES=SS=0050h, IF=0.
;
;  Relocates itself to E800:0000 (32 KB top of private AP RAM below the
;  F000:0000 shared IPC alias), leaving 00000..9FFFF (640 KB) free for FreeDOS.
;
;  Hardware / IPC constraints (verified from SLVHDR.A, DLCSMP.A, CKTSMP.A,
;  CONSMP.A, mon32.asm):
;    - Private RAM: 0x00000..0xEFFFF; 0xF0000..0xFFFFF -> shared IPC 0x70000
;    - AP slot k (1..11) at 0000:04F0 (WORD); node = 0x0200 + k
;    - Heartbeat WORD at F000:(0x50 + k*64) (must stay non-zero & increment)
;    - CKTSMP rings at F000:(0x0400 + (k-1)*0x1000), RX +0, TX +0x0800
;      Status entry at F000:(0x0340 + (k-1)*16)
;      Wake BSP after TX head update: mov ax, 0xC306; int 0x30
;    - CONSMP rings at F000:(0xC000 + (k-1)*0x0400), IN +0, OUT +0x0200 (256B)
;    - ALL I/O ports blocked by TSS IOPB: NEVER execute IN or OUT!
;
;  Assemble:
;    nasm -f bin -o OSSLAVED.SYS freedos_bios.asm
;==============================================================================

        bits 16
        org 0

MOVSEG          equ 0xE800
IPCSEG          equ 0xF000
BDASEG          equ 0x0040
VRAMSEG         equ 0xB800

SLOTSZ          equ 192
NRINGS          equ 8
RING_MASK       equ 7
CON_MASK        equ 255

FCD_FRSTMB      equ 0x01
FCD_RQFCB       equ 0x08
FCD_RPFCB       equ 0x20
FCD_RPREC       equ 0x40
FCD_REPMSG      equ 0x80

USR_PRIV_LOGON  equ 0xC0

; Saved interrupt frame offsets from BP (push ax..es, mov bp, sp)
FRAME_ES        equ 0
FRAME_DS        equ 2
FRAME_BP        equ 4
FRAME_DI        equ 6
FRAME_SI        equ 8
FRAME_DX        equ 10
FRAME_CX        equ 12
FRAME_BX        equ 14
FRAME_AX        equ 16
FRAME_IP        equ 18
FRAME_CS        equ 20
FRAME_FLAGS     equ 22

FLAG_CF         equ 0x0001
FLAG_ZF         equ 0x0040

;==============================================================================
;  SLVHDR header (checked by DLCSMP.A at 0050:0000)
;==============================================================================
hdr_start:
        jmp short entry         ; +0..1 (2 bytes)
        nop                     ; +2    (1 byte)
        nop                     ; +3    (1 byte)
        db "TDSLVHDR"           ; +4..11
        dw 3                    ; +12..13 ring layout version (IPC +4)
        dw IMG_SIZE             ; +14..15 total padded image size
        dw 0                    ; +16..17 end_data = 0

;==============================================================================
;  Entry point from DLCSMP at 0050:0000 (AL = sysdrive, IF = 0)
;==============================================================================
entry:
        cli
        cld
        mov     bl, al                  ; preserve sysdrive

        ; Relocate full image from 0050:0000 to E800:0000
        mov     ax, cs
        mov     ds, ax
        mov     ax, MOVSEG
        mov     es, ax
        xor     si, si
        xor     di, di
        mov     cx, IMG_SIZE / 2
        rep     movsw
        jmp     MOVSEG:relocated

relocated:
        mov     ax, MOVSEG
        mov     ds, ax
        mov     es, ax
        mov     ss, ax
        mov     sp, STACK_TOP

        ; Zero BSS area (IMG_SIZE .. bss_end)
        mov     di, IMG_SIZE
        mov     cx, (bss_end - IMG_SIZE) / 2
        xor     ax, ax
        rep     stosw

        mov     [sysdrive], bl

        ; Read AP slot k (1..11) from private 0000:04F0
        xor     ax, ax
        mov     es, ax
        mov     ax, [es:0x04F0]
        test    ax, ax
        jnz     .slot_ok
        mov     ax, 1
.slot_ok:
        mov     [ap_slot], ax
        mov     bx, ax
        or      bx, 0x0200
        mov     [node_addr], bx

        ; Heartbeat offset = 0x50 + k*64
        mov     bx, ax
        shl     bx, 6
        add     bx, 0x0050
        mov     [hb_off], bx

        ; Status entry = 0x0340 + (k-1)*16; CKTSMP RX = 0x0400 + (k-1)*0x1000
        dec     ax
        mov     bx, ax
        shl     bx, 4
        add     bx, 0x0340
        mov     [st_off], bx

        mov     bx, ax
        shl     bx, 12
        add     bx, 0x0400
        mov     [rx_off], bx
        add     bx, 0x0800
        mov     [tx_off], bx

        ; CONSMP rings = 0xC000 + (k-1)*0x0400
        mov     bx, ax
        shl     bx, 10
        add     bx, 0xC000
        mov     [cin_off], bx
        add     bx, 0x0200
        mov     [cout_off], bx

        ; Mark AP status UP in shared IPC table
        mov     ax, IPCSEG
        mov     es, ax
        mov     bx, [st_off]
        mov     word [es:bx + 0], 1             ; state = UP
        mov     ax, [node_addr]
        mov     [es:bx + 2], ax                 ; node = 0x0200 + k

        ; Clear B800:0000 and shadow_vram (2000 cells of 0x0720)
        mov     ax, VRAMSEG
        mov     es, ax
        xor     di, di
        mov     cx, 2000
        mov     ax, 0x0720
        rep     stosw

        mov     ax, MOVSEG
        mov     es, ax
        mov     di, shadow_vram
        mov     cx, 2000
        mov     ax, 0x0720
        rep     stosw
        mov     byte [last_sgr], 0x07

        ; Initialize BDA at 0040:0000..0040:00EF (keep 0040:00F0..00FF intact!)
        mov     ax, BDASEG
        mov     es, ax
        xor     di, di
        mov     cx, 0x00F0 / 2
        xor     ax, ax
        rep     stosw

        mov     word [es:0x0010], 0x0023        ; equipment: 1 floppy, FPU, 80x25 color
        mov     word [es:0x0013], 640           ; 640 KB conventional memory
        mov     byte [es:0x0049], 0x03          ; video mode 3
        mov     word [es:0x004A], 80            ; columns
        mov     word [es:0x004C], 4000          ; page size
        mov     word [es:0x0060], 0x0607        ; cursor shape
        mov     word [es:0x0063], 0x03D4        ; CRTC base (informational)
        mov     byte [es:0x0065], 0x09          ; CRT mode set
        mov     byte [es:0x0084], 24            ; rows - 1
        mov     word [es:0x0085], 16            ; char height
        mov     byte [es:0x0087], 0x60          ; EGA/VGA info
        mov     byte [es:0x0088], 0xF9          ; VGA switches
        mov     byte [es:0x0096], 0x10          ; 101/102 enhanced keyboard

        ; Initialize IVT (0000:0000..0000:03FF)
        xor     ax, ax
        mov     es, ax
        xor     di, di
        mov     cx, 512
        rep     stosw

        ; Default BIOS vectors 0x00..0x1F to dummy_iret
        xor     di, di
        mov     cx, 32
.fill_ivt:
        mov     word [es:di + 0], dummy_iret
        mov     word [es:di + 2], MOVSEG
        add     di, 4
        loop    .fill_ivt

        ; Install specific BIOS & DPT vectors
        mov     word [es:0x08 * 4 + 0], int08_isr
        mov     word [es:0x10 * 4 + 0], int10_isr
        mov     word [es:0x11 * 4 + 0], int11_isr
        mov     word [es:0x12 * 4 + 0], int12_isr
        mov     word [es:0x13 * 4 + 0], int13_isr
        mov     word [es:0x14 * 4 + 0], int14_isr
        mov     word [es:0x15 * 4 + 0], int15_isr
        mov     word [es:0x16 * 4 + 0], int16_isr
        mov     word [es:0x17 * 4 + 0], int17_isr
        mov     word [es:0x18 * 4 + 0], int19_isr
        mov     word [es:0x19 * 4 + 0], int19_isr
        mov     word [es:0x1A * 4 + 0], int1a_isr
        mov     word [es:0x1E * 4 + 0], dpt_table

        ; Default disk geometry (1.44 MB 3.5" floppy) until BPB is parsed
        mov     word [bpb_heads], 2
        mov     word [bpb_spt], 18
        mov     word [bpb_cyls], 80
        mov     byte [drive_type], 4

        call    bump_heartbeat
        sti

        ; Clear remote ANSI screen and print boot banner
        mov     si, str_ansi_init
        call    con_puts_cs
        mov     si, str_banner
        call    bios_puts
        mov     ax, [ap_slot]
        call    bios_put_dec
        mov     si, str_crlf
        call    bios_puts

        ; Scan drives A:..P: (1..16) for FREEDOS .IMG, fallback PCIMAGE .DSK
        mov     si, fname_freedos
        call    scan_drives
        jnc     .found_img

        mov     si, fname_pcimage
        call    scan_drives
        jnc     .found_img

        mov     si, str_no_img
        call    bios_puts
        jmp     halt_forever

.found_img:
        ; Read sector 1 (C=0, H=0, S=1) to 0000:7C00 via INT 13h
        xor     dx, dx
        mov     es, dx
        mov     bx, 0x7C00
        mov     ax, 0x0201              ; AH=02 read, AL=1 sector
        mov     cx, 0x0001              ; CH=0 cyl, CL=1 sec
        int     0x13
        jnc     .read_ok

        mov     si, str_rd_err
        call    bios_puts
        jmp     halt_forever

.read_ok:
        xor     ax, ax
        mov     es, ax
        cmp     word [es:0x7DFE], 0xAA55
        je      .sig_ok
        mov     si, str_bad_sig
        call    bios_puts
        jmp     halt_forever

.sig_ok:
        call    parse_bpb

        ; Report booted image, drive letter, and geometry
        mov     si, str_booting
        call    bios_puts
        mov     al, [active_drive]
        add     al, 'A' - 1
        call    bios_putc
        mov     al, ':'
        call    bios_putc
        mov     si, [active_fname]
        call    bios_put_fcb_name
        mov     si, str_geom1
        call    bios_puts
        mov     ax, [bpb_cyls]
        call    bios_put_dec
        mov     al, '/'
        call    bios_putc
        mov     ax, [bpb_heads]
        call    bios_put_dec
        mov     al, '/'
        call    bios_putc
        mov     ax, [bpb_spt]
        call    bios_put_dec
        mov     si, str_geom2
        call    bios_puts

        ; Hand off to boot sector at 0000:7C00 with DL = 0 (A:)
        xor     ax, ax
        mov     ds, ax
        mov     es, ax
        mov     ss, ax
        mov     sp, 0x7C00
        xor     bx, bx
        xor     cx, cx
        xor     dx, dx
        xor     si, si
        xor     di, di
        xor     bp, bp
        sti
        jmp     0x0000:0x7C00

;==============================================================================
;  halt_forever - halt with active heartbeat so watchdog / PCSRESET works
;==============================================================================
halt_forever:
        call    idle_beat
        jmp     halt_forever

;==============================================================================
;  scan_drives - scan drives 1..16 (A:..P:) for 11-byte FCB name at CS:SI
;  Returns CF=0 if found (active_drive, active_fname, saved_fcb set), CF=1 else
;==============================================================================
scan_drives:
        mov     [active_fname], si
        mov     byte [scan_drv], 1
.next_drv:
        mov     al, [scan_drv]
        cmp     al, 16
        ja      .not_found
        call    try_open_drive
        jnc     .found
        inc     byte [scan_drv]
        jmp     .next_drv
.found:
        mov     al, [scan_drv]
        mov     [active_drive], al
        clc
        ret
.not_found:
        stc
        ret

;------------------------------------------------------------------------------
;  try_open_drive - C-15 open on drive AL with 11-byte name [active_fname]
;  Returns CF=0 on success (saves 36-byte FCB in saved_fcb), CF=1 on failure
;------------------------------------------------------------------------------
try_open_drive:
        push    ax
        push    di
        push    si
        mov     ax, MOVSEG
        mov     es, ax
        mov     di, msgbuf
        mov     cx, 56
        xor     al, al
        rep     stosb

        pop     si
        pop     di
        pop     ax

        mov     byte [msgbuf + 0], 0x38                         ; MSGLEN = 56
        mov     word [msgbuf + 1], 0x0200                       ; DID = BSP
        mov     byte [msgbuf + 3], 0                            ; PID = 0
        mov     bx, [node_addr]
        mov     [msgbuf + 4], bx                                ; SID
        mov     [msgbuf + 6], bx                                ; OID
        mov     byte [msgbuf + 10], FCD_FRSTMB | FCD_RQFCB | FCD_RPFCB
        mov     byte [msgbuf + 12], 15                          ; C-15 open
        mov     byte [msgbuf + 18], USR_PRIV_LOGON
        mov     [msgbuf + 19], al                               ; 1-based drive

        ; Copy 11-byte filename
        mov     si, [active_fname]
        mov     di, msgbuf + 20
        mov     cx, 11
        rep     movsb

        ; Set F6 (bit 7 of fcb+6 -> msgbuf+25) for shared read-only open
        or      byte [msgbuf + 25], 0x80

        call    cktsmp_txrx
        jc      .fail
        cmp     byte [msgbuf + 11], 0                           ; AL == 0?
        jne     .fail

        ; Preserve returned 36-byte FCB
        mov     si, msgbuf + 19
        mov     di, saved_fcb
        mov     cx, 36
        rep     movsb
        clc
        ret
.fail:
        stc
        ret

;==============================================================================
;  parse_bpb - parse FAT BPB at 0000:7C00 into bpb_spt, bpb_heads, bpb_cyls
;==============================================================================
parse_bpb:
        xor     ax, ax
        mov     es, ax
        mov     ax, [es:0x7C18]         ; BPB_SecPerTrk
        mov     bx, [es:0x7C1A]         ; BPB_NumHeads
        test    ax, ax
        jz      .use_media
        cmp     ax, 63
        ja      .use_media
        test    bx, bx
        jz      .use_media
        cmp     bx, 255
        ja      .use_media
        jmp     .have_geom

.use_media:
        mov     cl, [es:0x7C15]         ; BPB_Media
        mov     ax, 18
        mov     bx, 2
        cmp     cl, 0xF0
        je      .have_geom
        cmp     cl, 0xF9
        je      .media_f9
        mov     ax, 9
        cmp     cl, 0xFD
        je      .have_geom
        mov     bx, 1
        cmp     cl, 0xFC
        je      .have_geom
        mov     ax, 8
        mov     bx, 2
        cmp     cl, 0xFF
        je      .have_geom
        mov     bx, 1
        cmp     cl, 0xFE
        je      .have_geom
        mov     ax, 18
        mov     bx, 2
        jmp     .have_geom

.media_f9:
        mov     bx, 2
        mov     ax, 9
        cmp     word [es:0x7C13], 2400
        jne     .have_geom
        mov     ax, 15

.have_geom:
        mov     [bpb_spt], ax
        mov     [bpb_heads], bx
        mov     [dpt_table + 4], al     ; EOT = sectors per track

        ; Compute total sectors (TotSec16 or TotSec32)
        mov     ax, [es:0x7C13]
        xor     dx, dx
        test    ax, ax
        jnz     .got_tot
        mov     ax, [es:0x7C20]
        mov     dx, [es:0x7C22]
.got_tot:
        mov     cx, [bpb_heads]
        mov     bx, ax
        mov     ax, [bpb_spt]
        mul     cx                      ; AX = heads * spt (fits in 16 bits)
        mov     cx, ax
        mov     ax, bx
        jcxz    .def_cyls
        cmp     dx, cx                  ; avoid #DE if TotSec / (H*S) >= 65536
        jae     .cap_cyls
        div     cx
        test    ax, ax
        jnz     .set_cyls
.def_cyls:
        mov     ax, 80
        jmp     .set_cyls
.cap_cyls:
        mov     ax, 1024
.set_cyls:
        mov     [bpb_cyls], ax

        ; Pick BIOS CMOS floppy drive type for INT 13h AH=08h
        mov     byte [drive_type], 4    ; default 1.44M
        mov     ax, [bpb_spt]
        cmp     ax, 15
        jne     .chk_9
        mov     byte [drive_type], 2    ; 1.2M
        ret
.chk_9:
        cmp     ax, 9
        ja      .done_bpb
        mov     byte [drive_type], 3    ; 720K
        cmp     word [bpb_cyls], 45
        ja      .done_bpb
        mov     byte [drive_type], 1    ; 360K
.done_bpb:
        ret

;==============================================================================
;  CKTSMP shared-memory SPSC circuit helpers
;==============================================================================
cktsmp_txrx:
        call    cktsmp_send
        call    cktsmp_recv
        mov     al, [msgbuf + 0]
        cmp     al, 20                  ; physical disk error notification?
        jne     .chk_abort

        ; Reply with abort (msglen=12, PID=fcb[0], swap DID/SID, FCD=0x80, AL=0xFF)
        mov     byte [msgbuf + 0], 12
        mov     al, [msgbuf + 19]
        mov     [msgbuf + 3], al
        mov     ax, [msgbuf + 4]
        mov     [msgbuf + 1], ax
        mov     ax, [node_addr]
        mov     [msgbuf + 4], ax
        mov     byte [msgbuf + 10], FCD_REPMSG
        mov     byte [msgbuf + 11], 0xFF
        jmp     cktsmp_txrx

.chk_abort:
        cmp     al, 11                  ; aborted session reply?
        je      .txrx_err
        clc
        ret
.txrx_err:
        stc
        ret

cktsmp_send:
        mov     ax, IPCSEG
        mov     es, ax
        mov     bx, [tx_off]
.wait_tx:
        mov     ax, [es:bx + 0]         ; head
        mov     cx, ax
        inc     ax
        and     ax, RING_MASK
        cmp     ax, [es:bx + 2]         ; full?
        jne     .have_slot
        call    idle_beat
        jmp     .wait_tx

.have_slot:
        push    ax                      ; save next_head
        mov     ax, cx                  ; head
        mov     cx, SLOTSZ
        mul     cx
        add     ax, bx
        add     ax, 4
        mov     di, ax                  ; ES:DI = TX slot
        mov     si, msgbuf
        movzx   cx, byte [si]
        test    cx, cx
        jnz     .len_nz
        inc     cx
.len_nz:
        cmp     cx, 188
        jbe     .len_ok
        mov     cx, 188
.len_ok:
        cld
        rep     movsb

        pop     ax                      ; next_head
        mov     [es:bx + 0], ax

        ; Increment status tx_cnt
        mov     bx, [st_off]
        inc     word [es:bx + 10]

        ; Wake BSP via MON32 INT 30h AH=C3 AL=06
        mov     ax, 0xC306
        int     0x30
        ret

cktsmp_recv:
        mov     ax, IPCSEG
        mov     es, ax
        mov     bx, [rx_off]
.wait_rx:
        mov     ax, [es:bx + 0]         ; head
        cmp     ax, [es:bx + 2]         ; tail
        jne     .got_msg
        call    idle_beat
        jmp     .wait_rx

.got_msg:
        mov     ax, [es:bx + 2]         ; tail
        mov     cx, SLOTSZ
        mul     cx
        add     ax, bx
        add     ax, 4
        mov     si, ax                  ; ES:SI = RX slot
        test    byte [es:si + 3], 0x1C  ; MSGPID: a late reply for CKTRDR
        jnz     .take                   ; (cktlink.inc): drop it

        movzx   cx, byte [es:si]
        test    cx, cx
        jnz     .rlen_nz
        inc     cx
.rlen_nz:
        cmp     cx, 184
        jbe     .rlen_ok
        mov     cx, 184
.rlen_ok:
        push    ds
        push    es
        pop     ds                      ; DS = IPCSEG
        mov     ax, MOVSEG
        mov     es, ax                  ; ES = MOVSEG
        mov     di, msgbuf
        cld
        rep     movsb
        pop     ds                      ; DS = MOVSEG
        mov     ax, IPCSEG
        mov     es, ax
        xor     si, si                  ; it is ours

.take:
        mov     ax, [es:bx + 2]
        inc     ax
        and     ax, RING_MASK
        mov     [es:bx + 2], ax

        mov     di, [st_off]
        inc     word [es:di + 8]        ; rx_cnt++
        test    si, si
        jnz     .wait_rx
        mov     ax, MOVSEG
        mov     es, ax                  ; restore ES = MOVSEG
        ret

;==============================================================================
;  Heartbeat & idle helpers (NEVER use IN/OUT)
;==============================================================================
bump_heartbeat:
        push    es
        push    bx
        mov     bx, IPCSEG
        mov     es, bx
        mov     bx, [hb_off]
        inc     word [es:bx]
        jnz     .hb_nz
        inc     word [es:bx]            ; keep non-zero for CKTSMPM watchdog
.hb_nz:
        pop     bx
        pop     es
        ret

idle_beat:
        call    bump_heartbeat
        sti
        hlt
        ret

;==============================================================================
;  CONSMP output helpers (DS = MOVSEG assumed)
;==============================================================================
; con_free - returns CX = free bytes in CONSMP OUT ring (ES = IPCSEG)
con_free:
        push    ax
        push    bx
        mov     ax, IPCSEG
        mov     es, ax
        mov     bx, [cout_off]
        mov     cx, [es:bx + 2]         ; tail
        sub     cx, [es:bx + 0]         ; - head
        dec     cx
        and     cx, CON_MASK
        pop     bx
        pop     ax
        ret

; con_putc - write AL to CONSMP OUT ring (waits with idle_beat if full)
con_putc:
        push    ax
        push    es
        push    bx
        push    dx
        push    si
        mov     dl, al
        mov     ax, IPCSEG
        mov     es, ax
        mov     bx, [cout_off]
.wait_out:
        mov     ax, [es:bx + 0]         ; head
        mov     si, ax
        inc     ax
        and     ax, CON_MASK
        cmp     ax, [es:bx + 2]         ; tail
        jne     .put_ch
        call    idle_beat
        jmp     .wait_out
.put_ch:
        mov     [es:bx + 4 + si], dl
        mov     [es:bx + 0], ax
        pop     si
        pop     dx
        pop     bx
        pop     es
        pop     ax
        ret

; con_puts_cs - write NUL-terminated string at CS:SI
con_puts_cs:
        push    ax
.lp:
        cs lodsb
        test    al, al
        jz      .done
        call    con_putc
        jmp     .lp
.done:
        pop     ax
        ret

; con_put_dec_al - write unsigned 8-bit AL as 1..3 decimal digits
con_put_dec_al:
        push    ax
        push    bx
        xor     ah, ah
        mov     bl, 100
        div     bl
        test    al, al
        jz      .tens
        add     al, '0'
        call    con_putc
        mov     al, ah
        xor     ah, ah
        mov     bl, 10
        div     bl
        add     al, '0'
        call    con_putc
        jmp     .ones
.tens:
        mov     al, ah
        xor     ah, ah
        mov     bl, 10
        div     bl
        test    al, al
        jz      .ones
        add     al, '0'
        call    con_putc
.ones:
        mov     al, ah
        add     al, '0'
        call    con_putc
        pop     bx
        pop     ax
        ret

; con_emit_pos - emit ESC [ <row+1> ; <col+1> H (DH = 0..24, DL = 0..79)
con_emit_pos:
        push    ax
        mov     al, 0x1B
        call    con_putc
        mov     al, '['
        call    con_putc
        mov     al, dh
        inc     al
        call    con_put_dec_al
        mov     al, ';'
        call    con_putc
        mov     al, dl
        inc     al
        call    con_put_dec_al
        mov     al, 'H'
        call    con_putc
        pop     ax
        ret

; con_emit_sgr - emit ANSI SGR for CGA attr AL if different from [last_sgr]
con_emit_sgr:
        cmp     al, [last_sgr]
        je      .done
        mov     [last_sgr], al
        push    ax
        push    bx
        push    si
        mov     bl, al                  ; save attr
        mov     al, 0x1B
        call    con_putc
        mov     al, '['
        call    con_putc
        mov     al, '0'
        call    con_putc
        cmp     bl, 0x07
        je      .end_m

        ; Bold if bit 3 set
        test    bl, 0x08
        jz      .chk_blink
        mov     al, ';'
        call    con_putc
        mov     al, '1'
        call    con_putc

.chk_blink:
        test    bl, 0x80
        jz      .fg_col
        mov     al, ';'
        call    con_putc
        mov     al, '5'
        call    con_putc

.fg_col:
        mov     al, ';'
        call    con_putc
        mov     al, '3'
        call    con_putc
        mov     al, bl
        and     ax, 0x0007
        mov     si, cga_to_ansi
        add     si, ax
        mov     al, [si]
        add     al, '0'
        call    con_putc

        mov     al, ';'
        call    con_putc
        mov     al, '4'
        call    con_putc
        mov     al, bl
        shr     al, 4
        and     ax, 0x0007
        mov     si, cga_to_ansi
        add     si, ax
        mov     al, [si]
        add     al, '0'
        call    con_putc

.end_m:
        mov     al, 'm'
        call    con_putc
        pop     si
        pop     bx
        pop     ax
.done:
        ret

; sanitize_char - map control bytes <0x20 and 0x7F to space for cell rendering
sanitize_char:
        cmp     al, 0x20
        jb      .sp
        cmp     al, 0x7F
        je      .sp
        ret
.sp:
        mov     al, ' '
        ret

;==============================================================================
;  Boot-time BIOS console print helpers (INT 10h AH=0Eh)
;==============================================================================
bios_putc:
        push    ax
        push    bx
        mov     ah, 0x0E
        mov     bx, 0x0007
        int     0x10
        pop     bx
        pop     ax
        ret

bios_puts:
        push    ax
        push    si
.lp:
        lodsb
        test    al, al
        jz      .done
        call    bios_putc
        jmp     .lp
.done:
        pop     si
        pop     ax
        ret

bios_put_dec:
        push    ax
        push    bx
        push    cx
        push    dx
        xor     cx, cx
        mov     bx, 10
.div_lp:
        xor     dx, dx
        div     bx
        push    dx
        inc     cx
        test    ax, ax
        jnz     .div_lp
.out_lp:
        pop     ax
        add     al, '0'
        call    bios_putc
        loop    .out_lp
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        ret

bios_put_fcb_name:
        push    ax
        push    cx
        push    si
        mov     cx, 8
.n_lp:
        lodsb
        cmp     al, ' '
        je      .n_skip
        call    bios_putc
.n_skip:
        loop    .n_lp
        mov     al, '.'
        call    bios_putc
        mov     cx, 3
.e_lp:
        lodsb
        cmp     al, ' '
        je      .e_skip
        call    bios_putc
.e_skip:
        loop    .e_lp
        pop     si
        pop     cx
        pop     ax
        ret

;==============================================================================
;  INT 08h - Timer ISR (50 Hz APIC timer -> ~18.2 Hz BDA tick, heartbeat,
;            and throttled B800 shadow-diff ANSI refresh)
;==============================================================================
int08_isr:
        push    ax
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    ds
        push    es

        mov     ax, MOVSEG
        mov     ds, ax
        cld

        ; 1. Bump CKTSMPM heartbeat and status table ticks
        call    bump_heartbeat
        mov     ax, IPCSEG
        mov     es, ax
        mov     bx, [st_off]
        inc     word [es:bx + 6]        ; status.ticks++
        inc     word [ticks_50hz]

        ; 2. Scale 50 Hz -> 18.2068 Hz BDA tick (23864 / 65536 * 50)
        add     word [tick_acc], 23864
        jnc     .chk_shadow

        mov     ax, BDASEG
        mov     es, ax
        add     word [es:0x006C], 1
        adc     word [es:0x006E], 0
        cmp     word [es:0x006E], 0x0018
        jb      .chk_shadow
        ja      .midnight
        cmp     word [es:0x006C], 0x00B0
        jb      .chk_shadow
.midnight:
        mov     word [es:0x006C], 0
        mov     word [es:0x006E], 0
        mov     byte [es:0x0070], 1

.chk_shadow:
        ; 3. Throttled B800 shadow-diff every 5 ticks (10 Hz) when not in INT 10h
        cmp     byte [in_video], 0
        jne     .call_1c
        dec     byte [shadow_div]
        jnz     .call_1c
        mov     byte [shadow_div], 5
        call    shadow_diff_refresh

.call_1c:
        ; 4. Invoke user timer hook INT 1Ch
        int     0x1C

        pop     es
        pop     ds
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        iret

;------------------------------------------------------------------------------
;  shadow_diff_refresh - emit ANSI updates for B800 cells changed outside INT10
;  Never blocks inside INT 08h: stops early if CONSMP OUT ring gets tight.
;------------------------------------------------------------------------------
shadow_diff_refresh:
        call    con_free
        cmp     cx, 40
        jb      .ret_fast

        mov     byte [diff_emitted], 0
        mov     word [diff_last_pos], 0xFFFF
        xor     bx, bx                  ; cell index 0..1999
        xor     dh, dh                  ; row 0..24
.row_lp:
        xor     dl, dl                  ; col 0..79
.col_lp:
        mov     ax, VRAMSEG
        mov     es, ax
        mov     si, bx
        shl     si, 1
        mov     ax, [es:si]             ; B800 cell (AH=attr, AL=char)
        cmp     ax, [shadow_vram + si]
        je      .next_cell

        ; Ensure enough CONSMP OUT headroom (incl. final cursor restore)
        push    ax
        call    con_free
        cmp     cx, 36
        pop     ax
        jb      .stop_early

        ; Update shadow cell now that we will emit it
        mov     [shadow_vram + si], ax
        mov     byte [diff_emitted], 1

        ; Position cursor if not sequential
        cmp     bx, [diff_last_pos]
        je      .pos_ok
        call    con_emit_pos
.pos_ok:
        mov     [diff_last_pos], bx
        inc     word [diff_last_pos]

        push    ax
        mov     al, ah
        call    con_emit_sgr
        pop     ax
        call    sanitize_char
        call    con_putc

.next_cell:
        inc     bx
        inc     dl
        cmp     dl, 80
        jb      .col_lp
        inc     dh
        cmp     dh, 25
        jb      .row_lp

.stop_early:
        cmp     byte [diff_emitted], 0
        je      .ret_fast
        ; Restore terminal cursor to BDA page 0 cursor position
        mov     ax, BDASEG
        mov     es, ax
        mov     dx, [es:0x0050]
        call    con_emit_pos
.ret_fast:
        ret

;==============================================================================
;  INT 10h - Video Services (B800:0000 + shadow_vram + CONSMP ANSI output)
;==============================================================================
int10_isr:
        push    ax
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    bp
        push    ds
        push    es
        mov     bp, sp

        mov     ax, MOVSEG
        mov     ds, ax
        cld
        inc     byte [in_video]
        sti

        mov     ax, [bp + FRAME_AX]
        cmp     ah, 0x00
        je      .fn_00
        cmp     ah, 0x01
        je      .fn_01
        cmp     ah, 0x02
        je      .fn_02
        cmp     ah, 0x03
        je      .fn_03
        cmp     ah, 0x05
        je      .fn_05
        cmp     ah, 0x06
        je      .fn_06_07
        cmp     ah, 0x07
        je      .fn_06_07
        cmp     ah, 0x08
        je      .fn_08
        cmp     ah, 0x09
        je      .fn_09
        cmp     ah, 0x0A
        je      .fn_0a
        cmp     ah, 0x0E
        je      .fn_0e
        cmp     ah, 0x0F
        je      .fn_0f
        cmp     ah, 0x12
        je      .fn_12
        cmp     ah, 0x13
        je      .fn_13
        cmp     ah, 0x1A
        je      .fn_1a
        jmp     .done

;--- AH=00h: Set video mode (clear screen, reset cursor & mode 3) ---
.fn_00:
        mov     ax, VRAMSEG
        mov     es, ax
        xor     di, di
        mov     cx, 2000
        mov     ax, 0x0720
        rep     stosw

        mov     ax, MOVSEG
        mov     es, ax
        mov     di, shadow_vram
        mov     cx, 2000
        rep     stosw

        mov     ax, BDASEG
        mov     es, ax
        mov     byte [es:0x0049], 0x03
        mov     word [es:0x004A], 80
        mov     word [es:0x004C], 4000
        xor     ax, ax
        mov     di, 0x0050
        mov     cx, 8
        rep     stosw
        mov     byte [es:0x0062], 0
        mov     byte [es:0x0084], 24

        mov     al, 0x07
        call    con_emit_sgr
        mov     si, str_ansi_init
        call    con_puts_cs
        mov     byte [last_sgr], 0x07
        jmp     .done

;--- AH=01h: Set cursor shape ---
.fn_01:
        mov     ax, BDASEG
        mov     es, ax
        mov     cx, [bp + FRAME_CX]
        mov     [es:0x0060], cx
        jmp     .done

;--- AH=02h: Set cursor position (BH=page, DH=row, DL=col) ---
.fn_02:
        mov     dx, [bp + FRAME_DX]
        cmp     dh, 24
        jbe     .r_ok
        mov     dh, 24
.r_ok:
        cmp     dl, 79
        jbe     .c_ok
        mov     dl, 79
.c_ok:
        mov     bx, [bp + FRAME_BX]
        mov     bl, bh
        xor     bh, bh
        cmp     bl, 7
        ja      .done
        shl     bx, 1
        mov     ax, BDASEG
        mov     es, ax
        mov     [es:0x0050 + bx], dx
        test    bx, bx
        jnz     .done
        call    con_emit_pos
        jmp     .done

;--- AH=03h: Get cursor position ---
.fn_03:
        mov     bx, [bp + FRAME_BX]
        mov     bl, bh
        xor     bh, bh
        xor     dx, dx
        mov     ax, BDASEG
        mov     es, ax
        cmp     bl, 7
        ja      .g3_out
        shl     bx, 1
        mov     dx, [es:0x0050 + bx]
.g3_out:
        mov     [bp + FRAME_DX], dx
        mov     ax, [es:0x0060]
        mov     [bp + FRAME_CX], ax
        jmp     .done

;--- AH=05h: Select active page ---
.fn_05:
        mov     ax, BDASEG
        mov     es, ax
        mov     al, [bp + FRAME_AX]
        mov     [es:0x0062], al
        jmp     .done

;--- AH=06h/07h: Scroll window up/down ---
.fn_06_07:
        mov     ax, [bp + FRAME_AX]     ; AH=06/07, AL=lines
        mov     bx, [bp + FRAME_BX]     ; BH=fill attr
        mov     cx, [bp + FRAME_CX]     ; CH=top, CL=left
        mov     dx, [bp + FRAME_DX]     ; DH=bot, DL=right
        cmp     dh, 24
        jbe     .s_dh
        mov     dh, 24
.s_dh:
        cmp     dl, 79
        jbe     .s_dl
        mov     dl, 79
.s_dl:
        cmp     ch, dh
        ja      .done
        cmp     cl, dl
        ja      .done

        ; Update B800 rectangle
        push    ax
        push    bx
        push    cx
        push    dx
        call    vram_scroll_rect
        pop     dx
        pop     cx
        pop     bx
        pop     ax

        ; Emit ANSI for full-screen clear or full-screen scroll
        cmp     cx, 0x0000
        jne     .done
        cmp     dx, 0x184F              ; (24, 79)
        jne     .done

        test    al, al
        jnz     .full_scroll

        ; Full screen clear: sync shadow_vram too and emit SGR + \e[2J + cursor
        push    bx
        mov     ax, MOVSEG
        mov     es, ax
        mov     di, shadow_vram
        mov     cx, 2000
        mov     ah, bh
        mov     al, ' '
        rep     stosw
        pop     bx

        mov     al, bh
        call    con_emit_sgr
        mov     si, str_ansi_cls
        call    con_puts_cs
        jmp     .restore_cur

.full_scroll:
        cmp     al, 25
        jae     .done
        push    ax
        push    bx
        push    cx
        push    dx
        call    shadow_scroll_full
        pop     dx
        pop     cx
        pop     bx
        pop     ax

        push    ax
        mov     al, bh
        call    con_emit_sgr
        mov     si, str_ansi_home
        call    con_puts_cs
        mov     al, 0x1B
        call    con_putc
        mov     al, '['
        call    con_putc
        pop     ax
        push    ax
        call    con_put_dec_al
        pop     ax
        cmp     ah, 0x06
        mov     al, 'M'
        je      .emit_ml
        mov     al, 'L'
.emit_ml:
        call    con_putc

.restore_cur:
        mov     ax, BDASEG
        mov     es, ax
        mov     dx, [es:0x0050]
        call    con_emit_pos
        jmp     .done

;--- AH=08h: Read char/attr at cursor ---
.fn_08:
        call    get_page0_offset        ; DI = byte offset in B800
        mov     ax, VRAMSEG
        mov     es, ax
        mov     ax, [es:di]
        mov     [bp + FRAME_AX], ax
        jmp     .done

;--- AH=09h: Write char + attr CX times at cursor ---
.fn_09:
        mov     cx, [bp + FRAME_CX]
        test    cx, cx
        jz      .done_jmp
        call    get_page0_offset        ; DI = byte offset, DX = cursor (row, col)
        call    clamp_cx_screen
        test    cx, cx
        jz      .done_jmp

        mov     ax, [bp + FRAME_AX]     ; AL = char
        mov     bx, [bp + FRAME_BX]     ; BL = attr
        mov     ah, bl

        push    cx
        push    di
        mov     bx, VRAMSEG
        mov     es, bx
        rep     stosw
        pop     di
        pop     cx

        push    cx
        push    di
        mov     bx, MOVSEG
        mov     es, bx
        add     di, shadow_vram
        rep     stosw
        pop     di
        pop     cx

        push    ax
        call    con_emit_pos
        pop     ax
        push    ax
        mov     al, ah
        call    con_emit_sgr
        pop     ax
        call    sanitize_char
.lp_09:
        call    con_putc
        loop    .lp_09
        call    con_emit_pos
        jmp     .done

;--- AH=0Ah: Write char CX times keeping existing attr ---
.fn_0a:
        mov     cx, [bp + FRAME_CX]
        test    cx, cx
        jz      .done_jmp
        call    get_page0_offset
        call    clamp_cx_screen
        test    cx, cx
        jz      .done_jmp

        mov     al, [bp + FRAME_AX]
        push    cx
        push    di
        call    con_emit_pos
        pop     di
        pop     cx

.lp_0a:
        mov     bx, VRAMSEG
        mov     es, bx
        mov     ah, [es:di + 1]         ; keep existing cell attr
        mov     [es:di], al
        mov     [shadow_vram + di], ax
        push    ax
        mov     al, ah
        call    con_emit_sgr
        pop     ax
        push    ax
        call    sanitize_char
        call    con_putc
        pop     ax
        add     di, 2
        loop    .lp_0a

        call    con_emit_pos
        jmp     .done

;--- AH=0Eh: Teletype output ---
.fn_0e:
        mov     al, [bp + FRAME_AX]
        call    tty_putc
        jmp     .done

;--- AH=0Fh: Get video mode ---
.fn_0f:
        mov     ax, BDASEG
        mov     es, ax
        mov     al, [es:0x0049]
        mov     ah, [es:0x004A]
        mov     [bp + FRAME_AX], ax
        mov     bh, [es:0x0062]
        mov     [bp + FRAME_BX + 1], bh
        jmp     .done

;--- AH=12h: EGA/VGA alternate select ---
.fn_12:
        mov     bx, [bp + FRAME_BX]
        cmp     bl, 0x10
        jne     .done
        mov     word [bp + FRAME_BX], 0x0003    ; color, 256 KB
        mov     word [bp + FRAME_CX], 0x0009
        jmp     .done

;--- AH=13h: Write string (ES:BP, CX len, DH/DL pos, AL mode, BL attr) ---
.fn_13:
        mov     cx, [bp + FRAME_CX]
        test    cx, cx
        jnz     .fn_13_go
.done_jmp:
        jmp     .done
.fn_13_go:
        mov     ax, BDASEG
        mov     es, ax
        push    word [es:0x0050]        ; save original cursor

        mov     dx, [bp + FRAME_DX]
        cmp     dh, 24
        jbe     .r13_ok
        mov     dh, 24
.r13_ok:
        cmp     dl, 79
        jbe     .c13_ok
        mov     dl, 79
.c13_ok:
        mov     [es:0x0050], dx
        call    con_emit_pos

        mov     al, [bp + FRAME_AX]     ; write mode bits 0..1
        mov     bl, [bp + FRAME_BX]     ; default attr
        mov     si, [bp + FRAME_BP]     ; string offset
        mov     dx, [bp + FRAME_ES]     ; string segment
.lp_13:
        mov     es, dx
        mov     ah, [es:si]             ; char
        inc     si
        test    al, 0x02
        jz      .no_attr_pair
        mov     bl, [es:si]             ; attr
        inc     si
.no_attr_pair:
        push    ax
        push    bx
        push    cx
        push    dx
        push    si
        mov     al, ah
        call    tty_putc_attr
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        loop    .lp_13

        pop     dx                      ; original cursor
        test    al, 0x01                ; bit 0 = update cursor?
        jnz     .done
        mov     ax, BDASEG
        mov     es, ax
        mov     [es:0x0050], dx
        call    con_emit_pos
        jmp     .done

;--- AH=1Ah: Display combination code (VGA color) ---
.fn_1a:
        cmp     byte [bp + FRAME_AX], 0
        jne     .done
        mov     byte [bp + FRAME_AX], 0x1A
        mov     word [bp + FRAME_BX], 0x0008
        jmp     .done

.done:
        dec     byte [in_video]
        pop     es
        pop     ds
        pop     bp
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        iret

;------------------------------------------------------------------------------
;  INT 10h helpers (DS = MOVSEG)
;------------------------------------------------------------------------------
get_page0_offset:
        push    cx
        mov     ax, BDASEG
        mov     es, ax
        mov     dx, [es:0x0050]         ; DH=row, DL=col
        mov     al, dh
        mov     cl, 80
        mul     cl
        mov     cl, dl
        xor     ch, ch
        add     ax, cx
        shl     ax, 1
        mov     di, ax
        pop     cx
        ret

clamp_cx_screen:
        mov     ax, 4000
        sub     ax, di
        shr     ax, 1
        cmp     cx, ax
        jbe     .ok
        mov     cx, ax
.ok:
        ret

; tty_putc (uses existing cell attr) / tty_putc_attr (forces BL attr when printable)
tty_putc:
        push    bx
        mov     bl, [tty_esc_st]
        test    bl, bl
        jnz     .in_esc
        cmp     al, 0x1B
        je      .start_esc
        mov     bl, 0xFF                ; sentinel: keep cell attr
        call    tty_putc_attr
        pop     bx
        ret
.start_esc:
        mov     byte [tty_esc_st], 1
        call    con_putc
        pop     bx
        ret
.in_esc:
        cmp     bl, 1                   ; right after ESC
        je      .esc_lead
        cmp     bl, 2                   ; inside CSI: ESC [ ... <0x40..0x7E>
        je      .in_csi
        cmp     bl, 3                   ; inside APC/DCS/OSC string
        je      .in_str
        ; state 4: saw ESC inside string
        cmp     al, '\'
        je      .esc_done
        mov     byte [tty_esc_st], 3
        cmp     al, 0x1B
        jne     .emit_esc
        mov     byte [tty_esc_st], 4
        jmp     .emit_esc
.esc_lead:
        cmp     al, '['
        je      .go_csi
        cmp     al, '_'                 ; Kitty APC
        je      .go_str
        cmp     al, 'P'                 ; DCS / Sixel
        je      .go_str
        cmp     al, ']'                 ; OSC
        je      .go_str
        cmp     al, 0x1B
        je      .emit_esc
.esc_done:
        mov     byte [tty_esc_st], 0
.emit_esc:
        call    con_putc
        pop     bx
        ret
.go_csi:
        mov     byte [tty_esc_st], 2
        jmp     .emit_esc
.go_str:
        mov     byte [tty_esc_st], 3
        jmp     .emit_esc
.in_csi:
        cmp     al, 0x1B
        je      .start_esc
        cmp     al, 0x40
        jb      .emit_esc
        cmp     al, 0x7E
        ja      .emit_esc
        jmp     .esc_done
.in_str:
        cmp     al, 0x07                ; BEL ends OSC
        je      .esc_done
        cmp     al, 0x1B
        jne     .emit_esc
        mov     byte [tty_esc_st], 4
        jmp     .emit_esc

tty_putc_attr:
        mov     cx, BDASEG
        mov     es, cx
        mov     dx, [es:0x0050]         ; DH=row, DL=col

        cmp     al, 0x0D
        je      .cr
        cmp     al, 0x0A
        je      .lf
        cmp     al, 0x08
        je      .bs
        cmp     al, 0x07
        je      .bel

        ; Printable / graphic byte
        push    ax
        mov     al, dh
        mov     cl, 80
        mul     cl
        mov     cl, dl
        xor     ch, ch
        add     ax, cx
        shl     ax, 1
        mov     di, ax
        pop     ax

        mov     cx, VRAMSEG
        mov     es, cx
        mov     ah, bl
        cmp     ah, 0xFF
        jne     .have_attr
        mov     ah, [es:di + 1]
.have_attr:
        mov     [es:di], ax
        mov     [shadow_vram + di], ax

        push    ax
        mov     al, ah
        call    con_emit_sgr
        pop     ax
        call    con_putc

        inc     dl
        cmp     dl, 80
        jb      .save_cur
        xor     dl, dl
        mov     al, 0x0D
        call    con_putc
        mov     al, 0x0A
        call    con_putc
        jmp     .advance_row

.cr:
        xor     dl, dl
        call    con_putc
        jmp     .save_cur

.bs:
        test    dl, dl
        jz      .save_cur
        dec     dl
        call    con_putc
        jmp     .save_cur

.bel:
        call    con_putc
        ret

.lf:
        call    con_putc
.advance_row:
        inc     dh
        cmp     dh, 25
        jb      .save_cur
        mov     dh, 24
        call    scroll_one_line_up

.save_cur:
        mov     cx, BDASEG
        mov     es, cx
        mov     [es:0x0050], dx
        ret

; scroll_one_line_up - scroll B800 & shadow_vram up 1 row, fill row 24 with 0x0720
scroll_one_line_up:
        push    dx
        push    ds
        mov     ax, VRAMSEG
        mov     es, ax
        mov     ds, ax
        mov     si, 160
        xor     di, di
        mov     cx, 24 * 80
        rep     movsw
        mov     ax, 0x0720
        mov     cx, 80
        rep     stosw
        pop     ds

        mov     ax, MOVSEG
        mov     es, ax
        mov     si, shadow_vram + 160
        mov     di, shadow_vram
        mov     cx, 24 * 80
        rep     movsw
        mov     ax, 0x0720
        mov     cx, 80
        rep     stosw
        pop     dx
        ret

; shadow_scroll_full - scroll shadow_vram up (AH=6) or down (AH=7) AL rows, fill BH
shadow_scroll_full:
        mov     cx, MOVSEG
        mov     es, cx
        cmp     ah, 0x06
        jne     .down
        ; Up AL rows
        push    ax
        mov     cl, 25
        sub     cl, al                  ; rows to move
        xor     ch, ch
        mov     al, 80
        mul     cl
        mov     cx, ax                  ; words to move
        pop     ax
        push    ax
        xor     ah, ah
        mov     si, 160
        mul     si
        mov     si, ax
        add     si, shadow_vram
        mov     di, shadow_vram
        rep     movsw
        pop     ax
        xor     ah, ah
        mov     cl, 80
        mul     cl
        mov     cx, ax
        mov     ah, bh
        mov     al, ' '
        rep     stosw
        ret
.down:
        std
        push    ax
        mov     cl, 25
        sub     cl, al
        xor     ch, ch
        mov     al, 80
        mul     cl
        mov     cx, ax
        pop     ax
        push    ax
        xor     ah, ah
        mov     di, 160
        mul     di
        mov     si, shadow_vram + 3998
        sub     si, ax
        mov     di, shadow_vram + 3998
        rep     movsw
        cld
        pop     ax
        xor     ah, ah
        mov     cl, 80
        mul     cl
        mov     cx, ax
        mov     di, shadow_vram
        mov     ah, bh
        mov     al, ' '
        rep     stosw
        ret

; vram_scroll_rect - scroll/clear B800 rectangle (AH=6/7, AL=lines, BH=attr, CH/CL..DH/DL)
vram_scroll_rect:
        mov     [scr_fn], ah
        mov     [scr_lines], al
        mov     [scr_attr], bh
        mov     [scr_top], ch
        mov     [scr_left], cl
        mov     [scr_bot], dh
        mov     [scr_right], dl

        mov     al, dh
        sub     al, ch
        inc     al                      ; height
        mov     bl, dl
        sub     bl, cl
        inc     bl                      ; width
        mov     [scr_w], bl

        mov     al, [scr_lines]
        test    al, al
        jz      .clear_all
        mov     ah, dh
        sub     ah, ch
        inc     ah
        cmp     al, ah
        jb      .do_scroll
.clear_all:
        mov     al, [scr_top]
.clr_row:
        cmp     al, [scr_bot]
        ja      .done_rect
        call    fill_b800_row
        inc     al
        jmp     .clr_row

.do_scroll:
        cmp     byte [scr_fn], 0x06
        jne     .scroll_dn
        ; Scroll up
        mov     al, [scr_top]
.up_lp:
        mov     ah, al
        add     ah, [scr_lines]
        cmp     ah, [scr_bot]
        ja      .up_fill
        call    copy_b800_row           ; row AH -> row AL
        inc     al
        jmp     .up_lp
.up_fill:
        cmp     al, [scr_bot]
        ja      .done_rect
        call    fill_b800_row
        inc     al
        jmp     .up_fill

.scroll_dn:
        mov     al, [scr_bot]
.dn_lp:
        cmp     al, [scr_top]
        jb      .done_rect
        mov     ah, al
        sub     ah, [scr_lines]
        jc      .dn_fill
        cmp     ah, [scr_top]
        jb      .dn_fill
        call    copy_b800_row           ; row AH -> row AL
        dec     al
        jmp     .dn_lp
.dn_fill:
        mov     al, [scr_top]
        mov     ah, al
        add     ah, [scr_lines]
        dec     ah
.dn_flp:
        cmp     al, ah
        ja      .done_rect
        call    fill_b800_row
        inc     al
        jmp     .dn_flp

.done_rect:
        ret

; row_col_off - AL=row, [scr_left]=col -> DI byte offset in B800
row_col_off:
        push    ax
        xor     ah, ah
        mov     di, 80
        mul     di
        mov     dl, [scr_left]
        xor     dh, dh
        add     ax, dx
        shl     ax, 1
        mov     di, ax
        pop     ax
        ret

fill_b800_row:
        push    ax
        push    cx
        call    row_col_off
        mov     ax, VRAMSEG
        mov     es, ax
        mov     cl, [scr_w]
        xor     ch, ch
        mov     ah, [scr_attr]
        mov     al, ' '
        rep     stosw
        pop     cx
        pop     ax
        ret

; copy_b800_row - copy row AH -> row AL (width [scr_w])
copy_b800_row:
        push    ax
        push    cx
        push    ds
        call    row_col_off
        mov     cx, di                  ; dest DI
        mov     al, ah
        call    row_col_off
        mov     si, di                  ; src SI
        mov     di, cx
        mov     cl, [scr_w]
        xor     ch, ch
        mov     ax, VRAMSEG
        mov     es, ax
        mov     ds, ax
        rep     movsw
        pop     ds
        pop     cx
        pop     ax
        ret

;==============================================================================
;  INT 11h / INT 12h / INT 14h / INT 15h / INT 17h / INT 19h / INT 1Ah
;==============================================================================
dummy_iret:
        iret

int11_isr:
        push    ds
        mov     ax, BDASEG
        mov     ds, ax
        mov     ax, [0x0010]
        pop     ds
        iret

int12_isr:
        push    ds
        mov     ax, BDASEG
        mov     ds, ax
        mov     ax, [0x0013]
        pop     ds
        iret

int14_isr:
        mov     ah, 0x80                ; timeout / no UART
        iret

int15_isr:
        push    ax
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    bp
        push    ds
        push    es
        mov     bp, sp
        mov     byte [bp + FRAME_AX + 1], 0x86
        or      word [bp + FRAME_FLAGS], FLAG_CF
        pop     es
        pop     ds
        pop     bp
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        iret

int17_isr:
        mov     ah, 0x01                ; timeout / no LPT
        iret

int19_isr:
        sti
        mov     ax, MOVSEG
        mov     ds, ax
        mov     si, str_reboot
        call    bios_puts
        jmp     halt_forever

int1a_isr:
        push    ax
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    bp
        push    ds
        push    es
        mov     bp, sp

        mov     ax, BDASEG
        mov     ds, ax
        mov     ax, [bp + FRAME_AX]
        cmp     ah, 0x00
        je      .get_ticks
        cmp     ah, 0x01
        je      .set_ticks
        or      word [bp + FRAME_FLAGS], FLAG_CF
        jmp     .out

.get_ticks:
        mov     dx, [0x006C]
        mov     cx, [0x006E]
        mov     al, [0x0070]
        mov     byte [0x0070], 0
        mov     [bp + FRAME_DX], dx
        mov     [bp + FRAME_CX], cx
        mov     [bp + FRAME_AX], al
        and     word [bp + FRAME_FLAGS], ~FLAG_CF
        jmp     .out

.set_ticks:
        mov     dx, [bp + FRAME_DX]
        mov     cx, [bp + FRAME_CX]
        mov     [0x006C], dx
        mov     [0x006E], cx
        mov     byte [0x0070], 0
        and     word [bp + FRAME_FLAGS], ~FLAG_CF

.out:
        pop     es
        pop     ds
        pop     bp
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        iret

;==============================================================================
;  INT 13h - Disk I/O (virtual floppy DL=0 over CKTSMP C-33 Random Read)
;==============================================================================
int13_isr:
        push    ax
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    bp
        push    ds
        push    es
        mov     bp, sp

        mov     ax, MOVSEG
        mov     ds, ax
        cld
        sti

        mov     ax, [bp + FRAME_AX]
        mov     dx, [bp + FRAME_DX]

        cmp     ah, 0x00
        je      .fn_00
        cmp     ah, 0x01
        je      .fn_01
        cmp     ah, 0x02
        je      .fn_02
        cmp     ah, 0x03
        je      .fn_03
        cmp     ah, 0x04
        je      .fn_04
        cmp     ah, 0x08
        je      .fn_08
        cmp     ah, 0x15
        je      .fn_15
        cmp     ah, 0x16
        je      .fn_16
        jmp     .err_inval

.fn_00:
        mov     byte [last_dsk_err], 0
        jmp     .ok_zero

.fn_01:
        mov     al, [last_dsk_err]
        mov     [bp + FRAME_AX], al
        mov     byte [bp + FRAME_AX + 1], 0
        and     word [bp + FRAME_FLAGS], ~FLAG_CF
        jmp     .done

.fn_03:
        test    dl, dl
        jnz     .err_drv
        mov     al, 0x03                ; write protect error
        jmp     .err_code

.fn_04:
        test    dl, dl
        jnz     .err_drv
        jmp     .ok_zero

.fn_08:
        test    dl, dl
        jnz     .err_drv
        mov     byte [bp + FRAME_AX + 1], 0
        mov     al, [drive_type]
        mov     [bp + FRAME_BX], al
        mov     byte [bp + FRAME_BX + 1], 0

        mov     ax, [bpb_cyls]
        dec     ax
        cmp     ax, 1023
        jbe     .c8_ok
        mov     ax, 1023
.c8_ok:
        mov     ch, al                  ; cyl low 8 bits
        mov     cl, ah
        shl     cl, 6
        mov     al, [bpb_spt]
        and     al, 0x3F
        or      cl, al
        mov     [bp + FRAME_CX], cx

        mov     al, [bpb_heads]
        dec     al
        mov     dh, al
        mov     dl, 1                   ; 1 floppy drive
        mov     [bp + FRAME_DX], dx

        mov     word [bp + FRAME_ES], MOVSEG
        mov     word [bp + FRAME_DI], dpt_table
        and     word [bp + FRAME_FLAGS], ~FLAG_CF
        jmp     .done

.fn_15:
        test    dl, dl
        jnz     .no_drv_15
        mov     byte [bp + FRAME_AX + 1], 0x01  ; diskette without changeline
        and     word [bp + FRAME_FLAGS], ~FLAG_CF
        jmp     .done
.no_drv_15:
        mov     byte [bp + FRAME_AX + 1], 0x00
        and     word [bp + FRAME_FLAGS], ~FLAG_CF
        jmp     .done

.fn_16:
        test    dl, dl
        jnz     .err_drv
        jmp     .ok_zero

.fn_02:
        test    dl, dl
        jnz     .err_drv
        mov     al, [bp + FRAME_AX]     ; sector count
        test    al, al
        jz      .ok_zero

        mov     cx, [bp + FRAME_CX]
        mov     bl, cl
        and     bl, 0x3F                ; sector (1-based)
        jz      .err_bad_sec
        dec     bl

        ; cyl = ((CL & 0xC0) << 2) | CH
        mov     al, cl
        shr     al, 6
        mov     ah, al
        mov     al, ch                  ; AX = cyl
        mul     word [bpb_heads]        ; DX:AX = cyl * heads
        mov     cl, [bp + FRAME_DX + 1] ; DH = head
        xor     ch, ch
        add     ax, cx
        adc     dx, 0                   ; DX:AX = cyl * heads + head

        ; Multiply 32-bit DX:AX by bpb_spt
        mov     cx, ax
        mov     ax, dx
        mul     word [bpb_spt]
        xchg    ax, cx
        mul     word [bpb_spt]
        add     dx, cx
        xor     bh, bh
        add     ax, bx
        adc     dx, 0                   ; DX:AX = LBA

        ; rec_num = LBA * 4 (24-bit in r0, r1, r2)
        shl     ax, 1
        rcl     dx, 1
        shl     ax, 1
        rcl     dx, 1
        mov     [rd_rec_lo], ax
        mov     [rd_rec_hi], dl

        mov     al, [bp + FRAME_AX]
        mov     [rd_secs_req], al
        mov     byte [rd_secs_done], 0

        mov     di, [bp + FRAME_BX]     ; caller buffer offset
        mov     ax, [bp + FRAME_ES]     ; caller buffer segment
        mov     [rd_buf_seg], ax

.sec_loop:
        mov     byte [rd_recs_left], 4
.rec_loop:
        ; Build C-33 Random Read request using saved_fcb
        push    di
        mov     ax, MOVSEG
        mov     es, ax
        mov     di, msgbuf
        mov     cx, 19
        xor     al, al
        rep     stosb

        mov     si, saved_fcb
        mov     di, msgbuf + 19
        mov     cx, 36
        rep     movsb
        pop     di

        mov     byte [msgbuf + 0], 0x38                         ; MSGLEN = 56
        mov     word [msgbuf + 1], 0x0200                       ; DID = BSP
        mov     bx, [node_addr]
        mov     [msgbuf + 4], bx                                ; SID
        mov     [msgbuf + 6], bx                                ; OID
        mov     byte [msgbuf + 10], FCD_RQFCB | FCD_RPFCB | FCD_RPREC
        mov     byte [msgbuf + 12], 33                          ; C-33 read random
        mov     byte [msgbuf + 18], USR_PRIV_LOGON
        mov     al, [active_drive]
        mov     [msgbuf + 19], al
        or      byte [msgbuf + 25], 0x80
        mov     ax, [rd_rec_lo]
        mov     [msgbuf + 52], ax
        mov     al, [rd_rec_hi]
        mov     [msgbuf + 54], al
        mov     byte [msgbuf + 55], 0                           ; compat

        push    di
        call    cktsmp_txrx
        pop     di
        jc      .rd_fail
        cmp     byte [msgbuf + 11], 0
        jne     .rd_fail

        ; Copy 128 bytes to caller ES:DI (handle 64 KB offset wrap)
        mov     ax, [rd_buf_seg]
        mov     es, ax
        mov     si, msgbuf + 56
        mov     cx, 64
        rep     movsw
        cmp     di, 128
        jae     .after_wrap
        add     word [rd_buf_seg], 0x1000
.after_wrap:
        ; Increment 24-bit record number
        add     word [rd_rec_lo], 1
        adc     byte [rd_rec_hi], 0

        dec     byte [rd_recs_left]
        jnz     .rec_loop

        inc     byte [rd_secs_done]
        mov     al, [rd_secs_done]
        cmp     al, [rd_secs_req]
        jb      .sec_loop

        mov     [bp + FRAME_AX], al
        mov     byte [bp + FRAME_AX + 1], 0
        mov     byte [last_dsk_err], 0
        and     word [bp + FRAME_FLAGS], ~FLAG_CF
        jmp     .done

.rd_fail:
        mov     al, [rd_secs_done]
        mov     [bp + FRAME_AX], al
        mov     al, 0x04
        jmp     .err_code

.ok_zero:
        mov     byte [bp + FRAME_AX + 1], 0
        and     word [bp + FRAME_FLAGS], ~FLAG_CF
        jmp     .done

.err_bad_sec:
        mov     al, 0x04
        jmp     .err_code
.err_drv:
        mov     al, 0x80
        jmp     .err_code
.err_inval:
        mov     al, 0x01
.err_code:
        mov     [last_dsk_err], al
        mov     [bp + FRAME_AX + 1], al
        or      word [bp + FRAME_FLAGS], FLAG_CF
.done:
        pop     es
        pop     ds
        pop     bp
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        iret

;==============================================================================
;  INT 16h - Keyboard Services (CONSMP IN ring + ANSI CSI/SS3 parser)
;==============================================================================
int16_isr:
        push    ax
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    bp
        push    ds
        push    es
        mov     bp, sp

        mov     ax, MOVSEG
        mov     ds, ax
        cld
        sti

        mov     ax, [bp + FRAME_AX]
        cmp     ah, 0x00
        je      .wait_key
        cmp     ah, 0x10
        je      .wait_key
        cmp     ah, 0x01
        je      .peek_key
        cmp     ah, 0x11
        je      .peek_key
        cmp     ah, 0x02
        je      .shift_02
        cmp     ah, 0x12
        je      .shift_12
        jmp     .done

.wait_key:
        call    kbd_poll
        mov     al, [kbuf_head]
        cmp     al, [kbuf_tail]
        jne     .pop_key
        call    idle_beat
        jmp     .wait_key

.pop_key:
        mov     bl, [kbuf_tail]
        xor     bh, bh
        shl     bx, 1
        mov     ax, [kbuf + bx]
        mov     bl, [kbuf_tail]
        inc     bl
        and     bl, 15
        mov     [kbuf_tail], bl
        mov     [bp + FRAME_AX], ax
        jmp     .done

.peek_key:
        call    kbd_poll
        mov     al, [kbuf_head]
        cmp     al, [kbuf_tail]
        je      .peek_empty
        mov     bl, [kbuf_tail]
        xor     bh, bh
        shl     bx, 1
        mov     ax, [kbuf + bx]
        mov     [bp + FRAME_AX], ax
        and     word [bp + FRAME_FLAGS], ~FLAG_ZF
        jmp     .done

.peek_empty:
        or      word [bp + FRAME_FLAGS], FLAG_ZF
        jmp     .done

.shift_02:
        mov     byte [bp + FRAME_AX], 0
        jmp     .done

.shift_12:
        mov     word [bp + FRAME_AX], 0

.done:
        pop     es
        pop     ds
        pop     bp
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        iret

;------------------------------------------------------------------------------
;  kbd_poll - drain CONSMP IN ring through ANSI CSI/SS3 state machine -> kbuf
;------------------------------------------------------------------------------
kbd_poll:
        mov     ax, IPCSEG
        mov     es, ax
        mov     bx, [cin_off]
.drain_lp:
        mov     ax, [es:bx + 0]         ; head
        mov     si, [es:bx + 2]         ; tail
        cmp     ax, si
        je      .chk_esc_timeout

        mov     al, [es:bx + 4 + si]
        inc     si
        and     si, CON_MASK
        mov     [es:bx + 2], si

        ; Ignore LF immediately following CR (telnet CRLF)
        cmp     al, 0x0A
        jne     .not_crlf
        cmp     byte [con_last_cr], 0
        je      .not_crlf
        mov     byte [con_last_cr], 0
        jmp     .drain_lp
.not_crlf:
        mov     byte [con_last_cr], 0
        cmp     al, 0x0D
        jne     .process_byte
        mov     byte [con_last_cr], 1

.process_byte:
        push    bx
        push    es
        call    kbd_feed_byte
        pop     es
        pop     bx
        jmp     .drain_lp

.chk_esc_timeout:
        cmp     byte [esc_state], 1
        jne     .poll_done
        mov     ax, [ticks_50hz]
        sub     ax, [esc_tick]
        cmp     ax, 2                   ; ~40 ms timeout for lone ESC
        jb      .poll_done
        mov     byte [esc_state], 0
        mov     ax, 0x011B              ; ESC (scan 01, ascii 1B)
        call    kbd_push
.poll_done:
        ret

kbd_feed_byte:
        mov     cl, [esc_state]
        cmp     cl, 0
        je      .st_norm
        cmp     cl, 1
        je      .st_esc
        cmp     cl, 2
        je      .st_csi
        jmp     .st_ss3

.st_norm:
        cmp     al, 0x1B
        jne     .emit_ascii
        mov     byte [esc_state], 1
        mov     ax, [ticks_50hz]
        mov     [esc_tick], ax
        ret

.emit_ascii:
        cmp     al, 0x7F                ; terminal DEL -> Backspace
        jne     .not_del
        mov     ax, 0x0E08
        jmp     kbd_push
.not_del:
        cmp     al, 0x08
        jne     .not_bs
        mov     ax, 0x0E08
        jmp     kbd_push
.not_bs:
        cmp     al, 0x0D
        jne     .not_cr
        mov     ax, 0x1C0D
        jmp     kbd_push
.not_cr:
        cmp     al, 0x09
        jne     .not_tab
        mov     ax, 0x0F09
        jmp     kbd_push
.not_tab:
        xor     ah, ah
        jmp     kbd_push

.st_esc:
        cmp     al, '['
        jne     .chk_ss3
        mov     byte [esc_state], 2
        mov     word [csi_num], 0
        mov     byte [csi_semi], 0
        ret
.chk_ss3:
        cmp     al, 'O'
        jne     .esc_other
        mov     byte [esc_state], 3
        ret
.esc_other:
        push    ax
        mov     byte [esc_state], 0
        mov     ax, 0x011B
        call    kbd_push
        pop     ax
        jmp     .st_norm

.st_ss3:
        mov     byte [esc_state], 0
        mov     si, ss3_map
        jmp     kbd_lookup_table

.st_csi:
        cmp     al, '0'
        jb      .csi_non_dig
        cmp     al, '9'
        ja      .csi_non_dig
        cmp     byte [csi_semi], 0
        jne     .csi_stay
        sub     al, '0'
        xor     ah, ah
        mov     cx, ax
        mov     ax, [csi_num]
        mov     dx, 10
        mul     dx
        add     ax, cx
        mov     [csi_num], ax
.csi_stay:
        ret
.csi_non_dig:
        cmp     al, ';'
        jne     .csi_chk_priv
        mov     byte [csi_semi], 1
        ret
.csi_chk_priv:
        cmp     al, '?'
        je      .csi_stay
        cmp     al, 0x40
        jb      .csi_stay
        mov     byte [esc_state], 0
        cmp     al, '~'
        je      .csi_tilde
        mov     si, csi_letter_map
        jmp     kbd_lookup_table

.csi_tilde:
        mov     ax, [csi_num]
        mov     si, csi_tilde_map
.t_lp:
        mov     cl, [si]
        test    cl, cl
        jz      .t_done
        cmp     al, cl
        je      .t_hit
        add     si, 2
        jmp     .t_lp
.t_hit:
        mov     ah, [si + 1]
        xor     al, al
        jmp     kbd_push
.t_done:
        ret

; kbd_lookup_table - table of (byte char, byte scan), 0-terminated
kbd_lookup_table:
.lp:
        mov     cl, [si]
        test    cl, cl
        jz      .done
        cmp     al, cl
        je      .hit
        add     si, 2
        jmp     .lp
.hit:
        mov     ah, [si + 1]
        xor     al, al
        jmp     kbd_push
.done:
        ret

kbd_push:
        mov     bl, [kbuf_head]
        mov     bh, bl
        inc     bl
        and     bl, 15
        cmp     bl, [kbuf_tail]
        je      .full
        push    ax
        mov     al, bh
        xor     ah, ah
        shl     ax, 1
        mov     di, ax
        pop     ax
        mov     [kbuf + di], ax
        mov     [kbuf_head], bl
.full:
        ret

;==============================================================================
;  Read-only tables & strings
;==============================================================================
cga_to_ansi:    db 0, 4, 2, 6, 1, 5, 3, 7

fname_freedos:  db "FREEDOS IMG"
fname_pcimage:  db "PCIMAGE DSK"

; Standard 11-byte Diskette Parameter Table (INT 1Eh)
dpt_table:
        db 0xDF, 0x02, 0x25, 0x02, 18, 0x1B, 0xFF, 0x54, 0xF6, 0x0F, 0x08

ss3_map:
        db 'P', 0x3B, 'Q', 0x3C, 'R', 0x3D, 'S', 0x3E   ; F1..F4
        db 'H', 0x47, 'F', 0x4F                           ; Home, End
        db 'A', 0x48, 'B', 0x50, 'C', 0x4D, 'D', 0x4B   ; Arrows
        db 0

csi_letter_map:
        db 'A', 0x48, 'B', 0x50, 'C', 0x4D, 'D', 0x4B   ; Arrows
        db 'H', 0x47, 'F', 0x4F                           ; Home, End
        db 'P', 0x3B, 'Q', 0x3C, 'R', 0x3D, 'S', 0x3E   ; F1..F4 alt
        db 0

csi_tilde_map:
        db  1, 0x47,  2, 0x52,  3, 0x53,  4, 0x4F       ; Home, Ins, Del, End
        db  5, 0x49,  6, 0x51                           ; PgUp, PgDn
        db 11, 0x3B, 12, 0x3C, 13, 0x3D, 14, 0x3E       ; F1..F4
        db 15, 0x3F, 17, 0x40, 18, 0x41, 19, 0x42       ; F5..F8
        db 20, 0x43, 21, 0x44, 23, 0x85, 24, 0x86       ; F9..F12
        db 0

str_ansi_init:  db 0x1B, "[0m"
str_ansi_cls:   db 0x1B, "[2J"
str_ansi_home:  db 0x1B, "[H", 0
str_banner:     db "OSSLAVED FreeDOS-on-AP mini-BIOS (AP ", 0
str_crlf:       db ")", 13, 10, 0
str_no_img:     db "No FREEDOS.IMG or PCIMAGE.DSK found on A:-P:. Halted.", 13, 10, 0
str_rd_err:     db "Boot sector read error. Halted.", 13, 10, 0
str_bad_sig:    db "Invalid boot sector (missing 0xAA55). Halted.", 13, 10, 0
str_booting:    db "Booting ", 0
str_geom1:      db " (", 0
str_geom2:      db " CHS)...", 13, 10, 0
str_reboot:     db 13, 10, "INT 19h reboot requested. Halted for PCSRESET.", 13, 10, 0

; Pad image to 128-byte record boundary for DLCSMP
        times (128 - (($ - $$) % 128)) % 128 db 0
end_img:
IMG_SIZE        equ (end_img - $$)

;==============================================================================
;  Resident BSS (zeroed at startup in E800 segment, NOT stored in OSSLAVED.SYS)
;==============================================================================
absolute IMG_SIZE

sysdrive:       resb 1
scan_drv:       resb 1
active_drive:   resb 1
drive_type:     resb 1
last_sgr:       resb 1
in_video:       resb 1
shadow_div:     resb 1
diff_emitted:   resb 1
last_dsk_err:   resb 1
con_last_cr:    resb 1
esc_state:      resb 1
csi_semi:       resb 1
kbuf_head:      resb 1
kbuf_tail:      resb 1

scr_fn:         resb 1
scr_lines:      resb 1
scr_attr:       resb 1
scr_top:        resb 1
scr_left:       resb 1
scr_bot:        resb 1
scr_right:      resb 1
scr_w:          resb 1

rd_rec_hi:      resb 1
rd_secs_req:    resb 1
rd_secs_done:   resb 1
rd_recs_left:   resb 1

                alignb 2
ap_slot:        resw 1
node_addr:      resw 1
hb_off:         resw 1
st_off:         resw 1
rx_off:         resw 1
tx_off:         resw 1
cin_off:        resw 1
cout_off:       resw 1
active_fname:   resw 1
bpb_heads:      resw 1
bpb_spt:        resw 1
bpb_cyls:       resw 1
tick_acc:       resw 1
ticks_50hz:     resw 1
esc_tick:       resw 1
csi_num:        resw 1
diff_last_pos:  resw 1
rd_rec_lo:      resw 1
rd_buf_seg:     resw 1

kbuf:           resw 16
tty_esc_st:     resb 1
saved_fcb:      resb 36
msgbuf:         resb 188
shadow_vram:    resw 2000

                alignb 2
bss_end:
STACK_TOP       equ bss_end + 512
