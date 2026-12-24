; pcsmp/mon32.asm - 32-bit V86 + Ring-3 CP/M-386 Monitor for PC SMP APs.
; Loaded at physical/linear 0x00100000 by SMPMAIN.
;
; At boot SMPMAIN starts every AP once. It takes a slot and stops: it has no
; system yet. Later CKTSMPM on the master puts the number of the slot in
; reset_slot and the loader DLCSMP at 0010:0000 in the AP's memory, and starts
; the AP again. Then it goes on to V86 mode there.
;
; Per-AP private structures at struct_base = 0x00110000 + k * 0x4000 (k=1..11):
;   +0x0000..+0x0FFF  Page Directory (PD)
;   +0x1000..+0x1FFF  Page Table 0 (PT0: 0x00000..0xFFFFF V86 + IPC, 0x100000..0x3FFFFF mon)
;   +0x2000..+0x2108  TSS (0x68) + IRBM (0x20, bit 0x30 set) + IOPB (0x81 of 0xFF)
;   +0x2140..+0x216F  GDT (6 entries: NULL, 08=KCODE, 10=KDATA, 18=UCODE, 20=UDATA, 28=TSS)
;   +0x2180..+0x2185  GDTR
;   +0x2200..+0x29FF  IDT (256 entries)
;   +0x2A00..+0x2A07  IDTR
;   +0x2A08..+0x2A0B  Linear pointer to V86 CPM386_RUN param block
;   +0x2A10..+0x2A53  V86_SAVE (17 dwords: PUSHAD + V86 IRETD frame)
;   +0x2A60..+0x2A93  R3_SAVE  (13 dwords: PUSHAD + Ring-3 IRETD frame)
;   +0x2AA0..+0x2FFF  Ring-0 stack (ESP0 = struct_base + 0x3000)
;   +0x3000..+0x3FFF  Page Table 1 (PT1: linear 0x00400000..0x005FFFFF -> AP k's 2 MB Ring-3 TPA
;                     at physical 0x01000000 + (k-1)*0x00200000)

        bits 32
        org 0x00100000

IPC_PHYS    equ 0x00070000
IPC_V86     equ 0x000F0000
LAPIC       equ 0xFEE00000
TPA_LIN     equ 0x00400000
TPA_LEN     equ 0x00200000      ; 2 MB per AP (512 pages)
TPA_PHYS0   equ 0x01000000      ; physical base for AP 1 (16 MB)

; IPv4 and ARP frames for one Ring-3 program (functions 242-244): this part of
; the IPC block is shared with CKTANY, which owns NET_PRESENT, NET_MAC,
; NET_HEAD and the statistics
NET_OFF     equ 0xEC00
NET         equ IPC_V86 + NET_OFF
NET_PRESENT equ NET + 0         ; byte: 1 = CKTANY has a virtio-net card
NET_MAC     equ NET + 2         ; 6 bytes
NET_OWNER   equ NET + 8         ; byte: AP that claimed the interface, 0 = none
NET_HEAD    equ NET + 9         ; byte: received frames, count (CKTANY)
NET_TAIL    equ NET + 10        ; byte: received frames, count (taken here)
NET_TXF     equ NET + 11        ; byte: frame to send: set here, cleared by CKTANY
NET_TLEN    equ NET + 16        ; word: length of the frame to send
NET_RCNT    equ NET + 18        ; words: frames received, dropped, sent
NET_DCNT    equ NET + 20
NET_TCNT    equ NET + 22
NET_RBUF    equ 0x00140000      ; received frames: NET_RN slots of NET_BLEN bytes,
                                ; length word at +0, frame at +4
NET_RN      equ 128             ; a power of 2, as IPRN in CKTANY
NET_TBUF    equ NET + 0xC40 + 10 ; frame to send, after a 10-byte virtio header
NET_BLEN    equ 1536
NET_MAXF    equ 1514            ; longest Ethernet frame, without its CRC

; Byte channel to the host of a virtual machine for one Ring-3 program
; (function 248): a COM port, used only in QEMU. FINDVM in SMPMAIN writes these
; 16 bytes before any AP starts. No program can reach them.
HC          equ 0x0010EFF0
HC_VM       equ HC + 0          ; byte: 1 = the machine is QEMU
HC_OWNER    equ HC + 1          ; byte: AP that has the port open, 0 = none
HC_PORT     equ HC + 2          ; word: I/O address of that port
HC_MAX      equ 16              ; bytes in one call: the FIFO of the UART

; Console rings of one AP for a program on another (functions 245-247). One
; byte per AP k in each table. CON_OWN: AP whose program has claimed console k,
; 0 = none; written here. CON_USE: 1 = the console driver on the BSP (CONVC or
; VSERSMP) uses the rings of AP k; written by that driver. It clears the byte
; when it sees an owner and sets it when the owner is gone. CKTSMPM sets bit 1
; from the stop of AP k until it has cleared the rings. The rings are used
; here only with our AP in CON_OWN and CON_USE = 0.
CON_OFF     equ 0xFE40
CON_OWN     equ IPC_V86 + CON_OFF
CON_USE     equ IPC_V86 + CON_OFF + 0x10
CON_RINGS   equ IPC_V86 + 0xC000 ; + (k-1)*0x400: IN +0, OUT +0x200, each head,
                                ; tail (words) and 256 bytes
CON_MAX     equ 11

OFF_TSS     equ 0x2000
OFF_GDT     equ 0x2140
OFF_GDTR    equ 0x2180
OFF_IDT     equ 0x2200
OFF_IDTR    equ 0x2A00
OFF_RUNPTR  equ 0x2A08
OFF_V86SAVE equ 0x2A10
OFF_R3SAVE  equ 0x2A60
OFF_ESP0    equ 0x3000
OFF_PT1     equ 0x3000

; =============================================================================
;  Entry point at 0x00100000 (from 16-bit trampoline TRMP0)
; =============================================================================
mon_entry:
        mov     ax, 0x10
        mov     ds, ax
        mov     es, ax
        mov     ss, ax
        mov     fs, ax
        mov     gs, ax

        ; Read Local APIC ID into EBX
        mov     eax, [LAPIC + 0x20]
        shr     eax, 24
        mov     ebx, eax

        ; Acquire spinlock at IPC_PHYS + 0x10
        mov     al, 1
.lock:  xchg    al, [IPC_PHYS + 0x10]
        test    al, al
        jnz     .lock

        ; Claim slot k: reuse reset_slot (+0x1C) if non-zero, else ++ap_count (+0x06)
        xor     ebp, ebp
        movzx   ecx, word [IPC_PHYS + 0x1C]
        test    ecx, ecx
        jz      .claim
        mov     word [IPC_PHYS + 0x1C], 0
        jmp     .gotk
.claim: inc     ebp                             ; first start: only be counted
        movzx   ecx, word [IPC_PHYS + 0x06]
        inc     ecx
        mov     word [IPC_PHYS + 0x06], cx
.gotk:  mov     byte [IPC_PHYS + 0x10], 0       ; release spinlock

        ; Park extra CPUs beyond ap_max (+0x08)
        cmp     ecx, [IPC_PHYS + 0x08]
        jbe     .okap
        cli
.park:  hlt
        jmp     .park
.okap:
        ; AP k was reset while its program had the network interface: free it
        cmp     [IPC_PHYS + NET_OFF + 8], cl
        jne     .nonet
        mov     byte [IPC_PHYS + NET_OFF + 8], 0
.nonet:
        cmp     [HC_OWNER], cl                  ; or the host channel
        jne     .nohc
        mov     byte [HC_OWNER], 0
.nohc:
        ; and the consoles that program had claimed
        mov     eax, CON_MAX
.ncon:  cmp     [IPC_PHYS + CON_OFF + eax], cl
        jne     .nconx
        mov     byte [IPC_PHYS + CON_OFF + eax], 0
.nconx: dec     eax
        jnz     .ncon
        ; struct_base = 0x00110000 + k * 0x4000, ESP = struct_base + OFF_ESP0
        mov     esi, ecx
        shl     esi, 14
        add     esi, 0x00110000
        lea     esp, [esi + OFF_ESP0]

        ; slot_ptr = IPC_PHYS + 0x20 + k * 64
        mov     edi, ecx
        shl     edi, 6
        add     edi, IPC_PHYS + 0x20

        ; Fill slot header
        mov     [edi + 0x00], bl                ; apic_id
        mov     byte [edi + 0x01], 1            ; online
        lea     eax, [ecx + 1]
        shl     eax, 20                         ; slice_base = (k+1) * 1 MB
        mov     [edi + 0x04], eax               ; slice_base
        mov     dword [edi + 0x08], 0x00100000  ; slice_len = 1 MB
        mov     word [edi + 0x1C], 0xF000       ; ipc_seg
        mov     word [edi + 0x2E], 0            ; no Ring-3 program, no fatal stop
        test    ebp, ebp
        jnz     .park                           ; until CKTSMPM starts it with INIT and SIPI

        push    ecx                             ; [esp+12] = k
        push    esi                             ; [esp+8]  = struct_base
        push    edi                             ; [esp+4]  = slot_ptr
        push    eax                             ; [esp+0]  = slice_base

        ; Zero PD (4 KB) + PT0 (4 KB)
        mov     edi, esi
        xor     eax, eax
        mov     ecx, 0x0800
        cld
        rep     stosd

        ; Zero PT1 (4 KB at struct_base + OFF_PT1)
        lea     edi, [esi + OFF_PT1]
        mov     ecx, 0x0400
        rep     stosd

        ; PT0[0..255]: 0x00000..0xFFFFF -> slice_base | U|W|P
        mov     edx, [esp]                      ; slice_base
        lea     edi, [esi + 0x1000]
        mov     eax, edx
        or      al, 0x07
        mov     ecx, 256
.p1:    stosd
        add     eax, 0x1000
        loop    .p1

        ; PT0[240..255]: alias 0xF0000..0xFFFFF -> IPC_PHYS (64 KB) | U|W|P
        lea     edi, [esi + 0x13C0]
        mov     eax, IPC_PHYS | 0x07
        mov     ecx, 16
.p2:    stosd
        add     eax, 0x1000
        loop    .p2

        ; PT0[256..1023]: identity 0x100000..0x3FFFFF | W|P (supervisor only)
        lea     edi, [esi + 0x1400]
        mov     eax, 0x00100003
        mov     ecx, 768
.p3:    stosd
        add     eax, 0x1000
        loop    .p3

        ; PT1[0..511]: linear 0x00400000..0x005FFFFF -> TPA_PHYS0 + (k-1)*2MB | U|W|P
        mov     eax, [esp + 12]                 ; k (1..11)
        dec     eax
        shl     eax, 21                         ; (k-1) * 0x00200000
        add     eax, TPA_PHYS0 | 0x07
        lea     edi, [esi + OFF_PT1]
        mov     ecx, 512
.p4:    stosd
        add     eax, 0x1000
        loop    .p4

        ; PDE[0] = PT0 | U|W|P, PDE[1] = PT1 | U|W|P
        lea     eax, [esi + 0x1007]
        mov     [esi + 0x00], eax
        lea     eax, [esi + OFF_PT1 + 7]
        mov     [esi + 0x04], eax

        ; Shared APIC PT at 0x0010F000 (0xFEE00000, PCD|PWT|W|P)
        mov     dword [0x0010F800], 0xFEE0001B
        mov     dword [esi + 0x0FEC], 0x0010F003

        ; Enable paging (CR3 = struct_base, CR0.PG = 1)
        mov     eax, esi
        mov     cr3, eax
        mov     eax, cr0
        or      eax, 0x80000000
        mov     cr0, eax

        ; Enable hardware x87 FPU: clear EM (bit 2), TS (bit 3); set MP (bit 1), NE (bit 5)
        mov     eax, cr0
        and     eax, ~0x0C
        or      eax, 0x22
        mov     cr0, eax
        fninit

        ; Enable CR4.VME (bit 0) so software INT n dispatches directly in V86
        mov     eax, cr4
        or      al, 0x01
        mov     cr4, eax

        ; Init per-AP TSS at ESI + OFF_TSS
        ;   0x00..0x67: TSS (104 bytes)
        ;   0x68..0x87: IRBM (32 bytes, all 0 except bit 0x30 = 1!)
        ;   0x88..0x108: IOPB (128 bytes + terminator, all 0xFF = block all I/O)
        lea     edi, [esi + OFF_TSS]
        xor     eax, eax
        mov     ecx, 34                         ; 136 bytes (TSS + IRBM)
        rep     stosd
        mov     eax, 0xFFFFFFFF
        mov     ecx, 33                         ; 132 bytes (IOPB + terminator)
        rep     stosd
        lea     eax, [esi + OFF_ESP0]
        mov     [esi + OFF_TSS + 0x04], eax     ; TSS.ESP0
        mov     dword [esi + OFF_TSS + 0x08], 0x10 ; TSS.SS0
        mov     word [esi + OFF_TSS + 0x66], 0x0088 ; TSS.IOPB_BASE
        mov     byte [esi + OFF_TSS + 0x108], 0xFF  ; IOPB terminator
        ; Set IRBM bit 0x30 (byte 6, bit 0) -> V86 INT 0x30 traps to IDT[0x30]!
        mov     byte [esi + OFF_TSS + 0x68 + 6], 0x01

        ; Per-AP GDT at ESI + OFF_GDT (6 entries = 48 bytes)
        lea     edi, [esi + OFF_GDT]
        ; 0x00: NULL
        mov     dword [edi + 0x00], 0
        mov     dword [edi + 0x04], 0
        ; 0x08: KCODE (base 0, limit 4G, DPL0 RX 32-bit)
        mov     dword [edi + 0x08], 0x0000FFFF
        mov     dword [edi + 0x0C], 0x00CF9A00
        ; 0x10: KDATA (base 0, limit 4G, DPL0 RW 32-bit)
        mov     dword [edi + 0x10], 0x0000FFFF
        mov     dword [edi + 0x14], 0x00CF9200
        ; 0x18: UCODE (base 0x00400000, limit 0x001FF = 2MB, DPL3 RX 32-bit) -> RPL3 0x1B
        mov     dword [edi + 0x18], 0x000001FF
        mov     dword [edi + 0x1C], 0x00C0FA40
        ; 0x20: UDATA (base 0x00400000, limit 0x001FF = 2MB, DPL3 RW 32-bit) -> RPL3 0x23
        mov     dword [edi + 0x20], 0x000001FF
        mov     dword [edi + 0x24], 0x00C0F240
        ; 0x28: TSS (base = ESI + OFF_TSS, limit = 0x0108, type 0x89)
        lea     eax, [esi + OFF_TSS]
        mov     word [edi + 0x28], 0x0108
        mov     word [edi + 0x2A], ax
        shr     eax, 16
        mov     byte [edi + 0x2C], al
        mov     byte [edi + 0x2D], 0x89
        mov     byte [edi + 0x2E], 0x00
        mov     byte [edi + 0x2F], ah

        ; Load GDTR and TR (selector 0x28)
        mov     word [esi + OFF_GDTR], 0x002F
        mov     [esi + OFF_GDTR + 2], edi
        lgdt    [esi + OFF_GDTR]
        mov     ax, 0x28
        ltr     ax

        ; Zero per-AP IDT at ESI + OFF_IDT (256 entries = 2048 bytes)
        lea     edi, [esi + OFF_IDT]
        xor     eax, eax
        mov     ecx, 512
        rep     stosd

        ; Install exception handlers 0..19 (DPL0 0x8E)
        xor     ecx, ecx
.idte:  mov     eax, [exc_table + ecx*4]
        mov     dl, 0x8E
        call    set_idt
        inc     ecx
        cmp     ecx, 20
        jb      .idte

        ; Vector 0x30: INT30ISR (DPL3 0xEE — both V86 hypercall and Ring-3 BDOS!)
        mov     ecx, 0x30
        mov     eax, int30_isr
        mov     dl, 0xEE
        call    set_idt

        ; Vector 0x40: TMRISR (Local APIC timer, DPL0 0x8E)
        mov     ecx, 0x40
        mov     eax, tmr_isr
        mov     dl, 0x8E
        call    set_idt

        ; Vector 0x41: WAKEISR (wake-up from the BSP, DPL0 0x8E)
        mov     ecx, 0x41
        mov     eax, wake_isr
        mov     dl, 0x8E
        call    set_idt

        ; Load IDTR
        lea     eax, [esi + OFF_IDT]
        mov     word [esi + OFF_IDTR], 0x07FF
        mov     [esi + OFF_IDTR + 2], eax
        lidt    [esi + OFF_IDTR]

        ; Enable Local APIC (SVR = 0x1FF) + periodic timer (vec 0x40, div 16, 50 Hz)
        mov     dword [LAPIC + 0xF0], 0x000001FF
        mov     dword [LAPIC + 0x3E0], 0x00000003
        mov     dword [LAPIC + 0x320], 0x00020040
        mov     eax, [IPC_V86 + 0x0C]           ; calibrated count (paging on: IPC alias)
        mov     [LAPIC + 0x380], eax

        ; Pop saved registers; set EAX = 0
        pop     eax                             ; discard slice_base
        pop     edi                             ; slot_ptr
        pop     esi                             ; struct_base
        pop     ebx                             ; k
        xor     eax, eax

        ; Enter V86 mode at CS:IP = 0010:0000: the loader DLCSMP, interrupts off
        push    dword 0x00                      ; GS
        push    dword 0x00                      ; FS
        push    dword 0x10                      ; DS
        push    dword 0x10                      ; ES
        push    dword 0x10                      ; SS
        push    dword 0x000003E0                ; ESP
        push    dword 0x00023002                ; EFLAGS (VM=1, IOPL=3, IF=0)
        push    dword 0x10                      ; CS
        push    dword 0x00                      ; EIP
        iretd

; Helper: set IDT[ECX] = handler EAX, type DL (ESI = struct_base)
set_idt:
        push    edi
        lea     edi, [esi + OFF_IDT + ecx*8]
        mov     [edi + 0], ax
        mov     word [edi + 2], 0x0008
        mov     byte [edi + 4], 0
        mov     [edi + 5], dl
        push    eax
        shr     eax, 16
        mov     [edi + 6], ax
        pop     eax
        pop     edi
        ret

; =============================================================================
;  Exception stubs 0..19 (vector 13 goes to gp_isr)
; =============================================================================
%macro EXC_NOERR 1
exc_%1:
        push    dword 0
        push    dword %1
        jmp     exc_common
%endmacro

%macro EXC_ERR 1
exc_%1:
        push    dword %1
        jmp     exc_common
%endmacro

        EXC_NOERR 0
        EXC_NOERR 1
        EXC_NOERR 2
        EXC_NOERR 3
        EXC_NOERR 4
        EXC_NOERR 5
        EXC_NOERR 6
        EXC_NOERR 7
        EXC_ERR   8
        EXC_NOERR 9
        EXC_ERR   10
        EXC_ERR   11
        EXC_ERR   12
        ; 13 is gp_isr
        EXC_ERR   14
        EXC_NOERR 15
        EXC_NOERR 16
        EXC_ERR   17
        EXC_NOERR 18
        EXC_NOERR 19

exc_table:
        dd exc_0, exc_1, exc_2, exc_3, exc_4, exc_5, exc_6, exc_7
        dd exc_8, exc_9, exc_10, exc_11, exc_12, gp_isr, exc_14, exc_15
        dd exc_16, exc_17, exc_18, exc_19

; slot + 0x2E: 1 while a Ring-3 program runs (TurboDOS stands still then), for
; the watchdog in CKTSMPM. EBP = struct_base. EDI destroyed.
%macro  R3FLAG 1
        mov     edi, ebp
        sub     edi, 0x00110000
        shr     edi, 8                          ; k * 0x4000 -> k * 64
        mov     byte [edi + IPC_V86 + 0x4E], %1
%endmacro

; Common exception handler (stack: [esp+0]=vec, [4]=err, [8]=eip, [12]=cs, [16]=eflags, [20]=uesp, [24]=uss)
exc_common:
        pushad
        ; Now: [esp+0..28]=PUSHAD (EAX at +28), [32]=vec, [36]=err, [40]=eip, [44]=cs, [48]=eflags, [52]=uesp
        mov     ax, 0x10
        mov     ds, ax
        mov     es, ax
        cld
        ; Only unwind if from Ring-3 (VM==0 && (CS & 3)==3)
        test    dword [esp + 48], 0x00020000
        jnz     .v86
        mov     eax, [esp + 44]
        and     eax, 3
        cmp     eax, 3
        jne     .hang
        ; Derive struct_base = ESP & ~0x3FFF
        mov     ebp, esp
        and     ebp, 0xFFFFC000
        mov     edi, [ebp + OFF_RUNPTR]
        test    edi, edi
        jz      .hang
        mov     word [edi + 0x0C], 2            ; exit_type = CPU_FAULT
        mov     eax, [esp + 32]
        mov     word [edi + 0x0E], ax           ; fault_vec
        mov     eax, [esp + 28]
        mov     [edi + 0x10], eax               ; fault EAX
        mov     eax, cr2
        mov     [edi + 0x14], eax               ; CR2
        mov     eax, [esp + 40]
        mov     [edi + 0x18], eax               ; fault EIP
        mov     eax, [esp + 36]
        mov     [edi + 0x1C], eax               ; fault err
        mov     eax, [esp + 52]
        mov     [edi + 0x20], eax               ; fault ESP
        fninit                                  ; program is over: clean FPU
        call    net_release
        jmp     return_to_v86
        ; From V86 only a pending x87 error (#MF) is survivable: clear it and
        ; rerun the waiting instruction. IRETD reloads ES, DS, FS and GS.
.v86:   cmp     dword [esp + 32], 16
        jne     .hang
        fnclex
        popad
        add     esp, 8                          ; discard vector and error code
        iretd
.hang:  mov     al, [esp + 32]                  ; the vector
; fatal stop, reason in AL: slot + 0x2F = 0x80 + reason, for CKTSMPM
fatal:  cli
        mov     edi, esp
        sub     edi, 0x00110000
        shr     edi, 14
        shl     edi, 6
        or      al, 0x80
        mov     [edi + IPC_V86 + 0x4F], al
.stop:  hlt
        jmp     .stop

; =============================================================================
;  GPISR - #GP handler (vector 13):
;    - If from Ring-3 (VM==0): forward to exc_common as vector 13.
;    - If from V86 (VM==1): reflect INT n, trap HLT (0xF4), skip CLTS (0F 06).
; =============================================================================
gp_isr:
        test    dword [esp + 12], 0x00020000    ; EFLAGS.VM?
        jnz     .from_v86
        push    dword 13
        jmp     exc_common
.from_v86:
        add     esp, 4                          ; discard error code
        push    ds
        push    eax
        push    ebx
        push    ecx
        push    edi
        mov     ax, 0x10
        mov     ds, ax
        ; After 5 pushes (20 bytes): [esp+20]=EIP, [24]=CS, [28]=EFLAGS, [32]=ESP, [36]=SS
        mov     eax, [esp + 24]
        shl     eax, 4
        add     eax, [esp + 20]
        ; INT n (0xCD nn)?
        cmp     byte [eax], 0xCD
        jne     .chk_hlt
        movzx   ecx, byte [eax + 1]
        add     dword [esp + 20], 2
        mov     ecx, [ecx*4]
        call    v86_reflect_ecx
        jmp     .gpx
.chk_hlt:
        cmp     byte [eax], 0xF4                ; HLT?
        jne     .chk_clts
        inc     dword [esp + 20]
        ; slot_ptr = IPC_V86 + 0x20 + (((ESP - 0x110000) >> 14) << 6)
        mov     ebx, esp
        sub     ebx, 0x00110000
        shr     ebx, 14
        shl     ebx, 6
        lea     edi, [ebx + IPC_V86 + 0x20]
        inc     dword [edi + 0x10]              ; slot.hlts++
        ; A wake-up that came since the last HLT: do not halt, let V86 poll
        cmp     byte [edi + 0x02], 0            ; slot.wake
        jne     .woken
        mov     eax, [edi + 0x0C]               ; slot.ticks
        sti
        hlt
        cli
        ; Woken by the BSP and not by the timer: no clock tick to reflect
        cmp     eax, [edi + 0x0C]
        je      .woken
        ; Reflect vector 0x08 if V86 IF=1 and IVT[8] != 0
        test    dword [esp + 28], 0x00000200
        jz      .gpx
        mov     ecx, [0x00000020]
        test    ecx, ecx
        jz      .gpx
        call    v86_reflect_ecx
        jmp     .gpx
.woken: mov     byte [edi + 0x02], 0
        jmp     .gpx
.chk_clts:
        cmp     word [eax], 0x060F              ; CLTS (used by TPA.CMD)?
        jne     .gphlt
        add     dword [esp + 20], 2
.gpx:   pop     edi
        pop     ecx
        pop     ebx
        pop     eax
        pop     ds
        iretd
.gphlt: mov     al, 13                          ; #GP that nobody handles
        jmp     fatal

; Helper: reflect ECX (CS:IP) onto V86 stack.
; Called with 4-byte return addr on top of the 5-push GP/TMR frame (+4 offset!).
v86_reflect_ecx:
        mov     eax, [esp + 40]                 ; SS
        shl     eax, 4
        mov     ebx, [esp + 36]                 ; ESP
        sub     ebx, 6
        and     ebx, 0x0000FFFF
        mov     [esp + 36], ebx
        add     ebx, eax
        mov     eax, [esp + 24]                 ; old EIP
        mov     [ebx + 0], ax
        mov     eax, [esp + 28]                 ; old CS
        mov     [ebx + 2], ax
        mov     eax, [esp + 32]                 ; old EFLAGS
        mov     [ebx + 4], ax
        and     dword [esp + 32], ~0x00000200   ; clear IF
        movzx   eax, cx
        mov     [esp + 24], eax                 ; new EIP
        shr     ecx, 16
        mov     [esp + 28], ecx                 ; new CS
        ret

; =============================================================================
;  TMRISR - Local APIC periodic timer ISR (vector 0x40)
; =============================================================================
tmr_isr:
        push    ds
        push    eax
        push    ebx
        push    ecx
        push    edi
        mov     ax, 0x10
        mov     ds, ax
        mov     ebx, esp
        sub     ebx, 0x00110000
        shr     ebx, 14
        shl     ebx, 6
        lea     edi, [ebx + IPC_V86 + 0x20]
        inc     dword [edi + 0x0C]              ; slot.ticks++
        mov     dword [LAPIC + 0xB0], 0         ; EOI
        ; Reflect vector 0x08 only if interrupted from V86 (VM=1) AND IF=1
        mov     eax, [esp + 28]
        and     eax, 0x00020200
        cmp     eax, 0x00020200
        jne     .tmx
        mov     ecx, [0x00000020]
        test    ecx, ecx
        jz      .tmx
        call    v86_reflect_ecx
.tmx:   pop     edi
        pop     ecx
        pop     ebx
        pop     eax
        pop     ds
        iretd

; =============================================================================
;  WAKEISR - wake-up interrupt from the BSP (vector 0x41, sent by CKTSMPM after
;  it puts a message in this AP's RX ring). Ends a HLT; slot.wake makes the next
;  HLT return at once if the interrupt came while the dispatcher was running.
; =============================================================================
wake_isr:
        push    ds
        push    eax
        push    ebx
        mov     ax, 0x10
        mov     ds, ax
        mov     ebx, esp
        sub     ebx, 0x00110000
        shr     ebx, 14
        shl     ebx, 6
        mov     byte [ebx + IPC_V86 + 0x22], 1  ; slot.wake
        inc     dword [ebx + IPC_V86 + 0x40]    ; slot.wakes_in++
        mov     dword [LAPIC + 0xB0], 0         ; EOI
        pop     ebx
        pop     eax
        pop     ds
        iretd

; =============================================================================
;  INT30ISR - Vector 0x30 (DPL=3):
;    - From Ring-3 (VM==0): CP/M-386 BDOS syscall -> save Ring-3 state,
;      report func/info to V86 CPM386_RUN, resume V86 CPM386.CMD.
;    - From V86 (VM==1): CPM386.CMD hypercall (AH=0xC3, AL=0..5, DS:SI=param).
;      CKTSMP: AH=0xC3, AL=6 sends the wake-up interrupt to the BSP (no param).
;      LOD386: AH=0xC3, AL=7 says that no Ring-3 program runs any more.
; =============================================================================
int30_isr:
        pushad
        ; Stack:
        ;   [+00] EDI  [+04] ESI  [+08] EBP  [+0C] ESP_orig
        ;   [+10] EBX  [+14] EDX  [+18] ECX  [+1C] EAX
        ;   [+20] EIP  [+24] CS   [+28] EFLAGS [+2C] ESP [+30] SS
        ;   (if VM==1): [+34] ES  [+38] DS  [+3C] FS  [+40] GS
        mov     ax, 0x10
        mov     ds, ax
        mov     es, ax
        cld
        mov     ebp, esp
        and     ebp, 0xFFFFC000                 ; struct_base
        test    dword [esp + 0x28], 0x00020000  ; EFLAGS.VM?
        jnz     .from_v86

        ; --- Ring-3 CP/M-386 BDOS syscall ---
        ; Function 0 (P_TERM, tested on AX as the loaders do) ends the program:
        ; leave a clean FPU. Every other call keeps the program's FPU state.
        cmp     word [esp + 0x1C], 0
        jne     .r3_live
        fninit
        call    net_release
.r3_live:
        mov     eax, [esp + 0x1C]
        sub     eax, 242
        cmp     eax, 6
        jbe     net_call                        ; 242-248 never leave Ring-0
        ; Save 13 dwords (52 bytes) into R3_SAVE
        mov     esi, esp
        lea     edi, [ebp + OFF_R3SAVE]
        mov     ecx, 13
        rep     movsd
        ; Fill V86 CPM386_RUN struct
        mov     edi, [ebp + OFF_RUNPTR]
        mov     word [edi + 0x0C], 1            ; exit_type = BDOS_SYSCALL
        mov     word [edi + 0x0E], 0x30
        mov     eax, [esp + 0x1C]               ; user EAX (func)
        mov     [edi + 0x10], eax
        mov     eax, [esp + 0x14]               ; user EDX (info)
        mov     [edi + 0x14], eax
        mov     eax, [esp + 0x20]               ; user EIP
        mov     [edi + 0x18], eax
        mov     dword [edi + 0x1C], 0
        mov     eax, [esp + 0x2C]               ; user ESP
        mov     [edi + 0x20], eax
        jmp     return_to_v86

.from_v86:
        ; Verify magic AH == 0xC3
        cmp     byte [esp + 0x1D], 0xC3
        jne     .v86_ret
        ; Compute linear pointer to V86 [DS:SI] in EBX
        movzx   eax, word [esp + 0x38]          ; V86 DS
        shl     eax, 4
        movzx   ebx, word [esp + 0x04]          ; V86 SI
        add     ebx, eax
        mov     al, [esp + 0x1C]                ; subfunction

        cmp     al, 0
        je      .fn_probe
        cmp     al, 1
        je      .fn_zero
        cmp     al, 2
        je      .fn_copy_in
        cmp     al, 3
        je      .fn_copy_out
        cmp     al, 4
        je      .fn_start
        cmp     al, 5
        je      .fn_resume
        cmp     al, 6
        je      .fn_wake
        cmp     al, 7
        je      .fn_ended
        mov     word [esp + 0x1C], 0xFFFF
        jmp     .v86_ret

.fn_ended:
        ; The CLI is back at its prompt: no program runs, whatever ended it
        call    net_release
        mov     word [esp + 0x1C], 0
        jmp     .v86_ret

.fn_wake:
        call    wake_bsp
        mov     word [esp + 0x1C], 0
        jmp     .v86_ret

.fn_probe:
        mov     word [esp + 0x1C], 0x3386       ; AX = magic
        mov     word [esp + 0x10], 0x0020       ; BX = 32 * 64 KB = 2048 KB
        mov     word [esp + 0x18], 0x0000       ; CX = low16(TPA_LEN)
        mov     word [esp + 0x14], 0x0020       ; DX = high16(TPA_LEN)
        jmp     .v86_ret

.fn_zero:
        ; [EBX+0] = DWORD tpa_off, [EBX+4] = DWORD len
        mov     edi, [ebx + 0]
        mov     ecx, [ebx + 4]
        cmp     edi, TPA_LEN
        ja      .fn_err
        mov     eax, TPA_LEN
        sub     eax, edi
        cmp     ecx, eax
        ja      .fn_err
        add     edi, TPA_LIN
        xor     eax, eax
        rep     stosb
        mov     word [esp + 0x1C], 0
        jmp     .v86_ret

.fn_copy_in:
        ; [EBX+0]=DWORD tpa_off, [EBX+4]=WORD v86_off, [EBX+6]=WORD v86_seg, [EBX+8]=WORD len
        mov     edi, [ebx + 0]
        movzx   ecx, word [ebx + 8]
        cmp     edi, TPA_LEN
        ja      .fn_err
        mov     eax, TPA_LEN
        sub     eax, edi
        cmp     ecx, eax
        ja      .fn_err
        add     edi, TPA_LIN
        movzx   esi, word [ebx + 6]
        shl     esi, 4
        movzx   eax, word [ebx + 4]
        add     esi, eax
        rep     movsb
        mov     word [esp + 0x1C], 0
        jmp     .v86_ret

.fn_copy_out:
        ; [EBX+0]=DWORD tpa_off, [EBX+4]=WORD v86_off, [EBX+6]=WORD v86_seg, [EBX+8]=WORD len
        mov     esi, [ebx + 0]
        movzx   ecx, word [ebx + 8]
        cmp     esi, TPA_LEN
        ja      .fn_err
        mov     eax, TPA_LEN
        sub     eax, esi
        cmp     ecx, eax
        ja      .fn_err
        add     esi, TPA_LIN
        movzx   edi, word [ebx + 6]
        shl     edi, 4
        movzx   eax, word [ebx + 4]
        add     edi, eax
        rep     movsb
        mov     word [esp + 0x1C], 0
        jmp     .v86_ret

.fn_err:
        mov     word [esp + 0x1C], 0xFFFF
.v86_ret:
        popad
        iretd

.fn_start:
        ; Save V86 state & runptr, enter fresh Ring-3 at entry_eip / init_esp
        fninit                                  ; every program starts clean
        call    net_release
        mov     [ebp + OFF_RUNPTR], ebx
        mov     word [esp + 0x1C], 0            ; V86 AX=0 upon return
        mov     esi, esp
        lea     edi, [ebp + OFF_V86SAVE]
        mov     ecx, 17
        rep     movsd
        R3FLAG  1
        mov     eax, [ebx + 0]                  ; entry_eip
        mov     edx, [ebx + 4]                  ; init_esp
        lea     esp, [ebp + OFF_ESP0]
        push    dword 0x23                      ; SS = UDATA|RPL3
        push    edx                             ; ESP
        push    dword 0x00000202                ; EFLAGS (IF=1, IOPL=0, VM=0)
        push    dword 0x1B                      ; CS = UCODE|RPL3
        push    eax                             ; EIP
        mov     ax, 0x23
        mov     ds, ax
        mov     es, ax
        mov     fs, ax
        mov     gs, ax
        xor     eax, eax
        xor     ebx, ebx
        xor     ecx, ecx
        xor     edx, edx
        xor     esi, esi
        xor     edi, edi
        xor     ebp, ebp
        iretd

.fn_resume:
        ; Save V86 state & runptr, update Ring-3 EAX with bdos_ret, resume Ring-3
        mov     [ebp + OFF_RUNPTR], ebx
        mov     word [esp + 0x1C], 0
        mov     esi, esp
        lea     edi, [ebp + OFF_V86SAVE]
        mov     ecx, 17
        rep     movsd
        R3FLAG  1
        mov     eax, [ebx + 8]                  ; bdos_ret
        mov     [ebp + OFF_R3SAVE + 0x1C], eax  ; saved Ring-3 EAX
        lea     esp, [ebp + OFF_ESP0 - 52]
        lea     esi, [ebp + OFF_R3SAVE]
        mov     edi, esp
        mov     ecx, 13
        rep     movsd
        mov     ax, 0x23
        mov     ds, ax
        mov     es, ax
        mov     fs, ax
        mov     gs, ax
        popad
        iretd

; Unwind Ring-0 stack and return to saved V86 context
return_to_v86:
        R3FLAG  0
        lea     esp, [ebp + OFF_ESP0 - 68]
        lea     esi, [ebp + OFF_V86SAVE]
        mov     edi, esp
        mov     ecx, 17
        rep     movsd
        popad
        iretd

; =============================================================================
;  WAKE_BSP - send the wake-up interrupt to the BSP. EBP = struct_base.
;  EAX, EBX, ECX, EDX destroyed.
;  WAKE_CPU - the same to the CPU with APIC ID EAX, vector EDX.
; =============================================================================
wake_bsp:
        ; Slot 0 is the BSP: +0x20 APIC ID, +0x21 vector (0 = not ready yet).
        movzx   eax, byte [IPC_V86 + 0x20]
        movzx   edx, byte [IPC_V86 + 0x21]
        test    edx, edx
        jnz     wake_cpu
        ret
wake_cpu:
        ; IF=0 here, so nothing else on this CPU can use the ICR meanwhile.
        mov     ecx, 100000
.wkb:   test    dword [LAPIC + 0x300], 0x1000   ; previous IPI still pending?
        jz      .wks
        loop    .wkb
.wks:   shl     eax, 24
        mov     [LAPIC + 0x310], eax            ; ICR high: destination
        or      edx, 0x4000                     ; fixed, physical, assert
        mov     [LAPIC + 0x300], edx
        mov     ebx, ebp
        sub     ebx, 0x00110000
        shr     ebx, 14
        shl     ebx, 6
        inc     dword [ebx + IPC_V86 + 0x44]    ; slot.wakes_out++
.wkx:   ret

; =============================================================================
;  NET_RELEASE - free the network interface if this AP's program has it, every
;  console it has claimed, and the host channel. EBP = struct_base. All other
;  registers kept.
; =============================================================================
net_release:
        push    eax
        push    ecx
        mov     eax, ebp
        sub     eax, 0x00110000
        shr     eax, 14                         ; AL = k
        mov     ecx, CON_MAX
.con:   cmp     [CON_OWN + ecx], al
        jne     .conx
        mov     byte [CON_OWN + ecx], 0
.conx:  dec     ecx
        jnz     .con
        pop     ecx
        cmp     [NET_OWNER], al
        jne     .hc
        mov     byte [NET_OWNER], 0
.hc:    cmp     [HC_OWNER], al
        jne     .x
        mov     byte [HC_OWNER], 0
.x:     pop     eax
        ret

; =============================================================================
;  NET_CALL - functions 242 (control), 243 (receive) and 244 (transmit) from
;  Ring-3. EAX = function - 242, stack as in int30_isr, EBP = struct_base.
;  EDX of the program points to a 32-byte block in its TPA. Interrupts are off,
;  but for the HLT of a receive that waits.
; =============================================================================
NET_ENONE   equ -1              ; no interface
NET_EBUSY   equ -2              ; another program has it
NET_EOWNER  equ -3              ; not claimed by this program
NET_EPARM   equ -4              ; bad pointer, length or frame type
NET_EFULL   equ -5              ; the last frame is not sent yet

net_call:
        mov     esi, [esp + 0x14]               ; user EDX
        cmp     esi, TPA_LEN - 32
        ja      .eparm
        add     esi, TPA_LIN
        mov     ebx, ebp
        sub     ebx, 0x00110000
        shr     ebx, 14                         ; BL = k
        cmp     eax, 6
        je      hc_call
        cmp     eax, 3
        jae     con_call
        test    eax, eax
        jz      .ctl
        cmp     [NET_OWNER], bl
        jne     .eowner
        dec     eax
        jnz     .send

        ; --- 243: [ESI+0] buffer, [+4] its length, [+8] wait for a frame? ---
        mov     edi, [esi + 0]
        cmp     edi, TPA_LEN - NET_MAXF
        ja      .eparm
        cmp     dword [esi + 4], NET_MAXF
        jb      .eparm
        add     edi, TPA_LIN
        mov     edx, [esi + 8]
.look:  movzx   eax, byte [NET_TAIL]
        cmp     al, [NET_HEAD]
        jne     .take
        xor     eax, eax
        test    edx, edx
        jz      .ret
        ; Until the next interrupt: a frame, another message or a clock tick.
        ; One that came since the look above is still pending, and ends the HLT.
        xor     edx, edx
        sti
        hlt
        cli
        jmp     .look
.take:  and     eax, NET_RN - 1
        imul    esi, eax, NET_BLEN
        add     esi, NET_RBUF
        movzx   ecx, word [esi]
        add     esi, 4
        cmp     ecx, NET_MAXF
        jbe     .tlen
        mov     ecx, NET_MAXF
.tlen:
        mov     eax, ecx                        ; result: the length
        rep     movsb
        inc     byte [NET_TAIL]                 ; now CKTANY may fill it again
        jmp     .ret

        ; --- 244: [ESI+0] frame, [+4] its length ---
.send:  mov     ecx, [esi + 4]
        mov     esi, [esi + 0]
        cmp     ecx, 14
        jb      .eparm
        cmp     ecx, NET_MAXF
        ja      .eparm
        mov     eax, TPA_LEN
        sub     eax, ecx
        cmp     esi, eax
        ja      .eparm
        add     esi, TPA_LIN
        mov     ax, [esi + 12]
        cmp     ax, 0x0008                      ; IPv4
        je      .type
        cmp     ax, 0x0608                      ; ARP
        jne     .eparm
.type:  mov     eax, NET_EFULL
        cmp     byte [NET_TXF], 0
        jne     .ret
        mov     edx, ecx
        mov     edi, NET_TBUF
        rep     movsb
        mov     ecx, 60                         ; pad a short frame with zeros
        sub     ecx, edx
        jbe     .long
        mov     edx, 60
        xor     eax, eax
        rep     stosb
.long:  mov     eax, [NET_MAC]                  ; the source is always our card
        mov     [NET_TBUF + 6], eax
        mov     ax, [NET_MAC + 4]
        mov     [NET_TBUF + 10], ax
        mov     [NET_TLEN], dx
        mov     byte [NET_TXF], 1
        call    wake_bsp
        xor     eax, eax
        jmp     .ret

        ; --- 242: [ESI+0] 0 = status, 1 = claim, 2 = release ---
.ctl:   mov     eax, NET_ENONE
        cmp     byte [NET_PRESENT], 1
        jne     .ret
        mov     eax, [esi + 0]
        cmp     eax, 2
        ja      .eparm
        jb      .claim
        call    net_release
.claim: xor     edx, edx                        ; result
        cmp     eax, 1
        jne     .stat
        xor     eax, eax
        lock cmpxchg [NET_OWNER], bl
        jz      .new
        cmp     al, bl                          ; ours already
        je      .stat
        mov     edx, NET_EBUSY
        jmp     .stat
.new:   mov     al, [NET_HEAD]                  ; forget what an earlier owner
        mov     [NET_TAIL], al                  ; did not read
.stat:  mov     eax, ebx
        shl     eax, 6
        imul    eax, [eax + IPC_V86 + 0x2C], 20 ; slot.ticks (50 Hz) -> ms
        mov     [esi + 4], eax
        mov     eax, [NET_MAC]
        mov     [esi + 8], eax
        mov     ax, [NET_MAC + 4]
        mov     [esi + 12], ax
        movzx   ax, byte [NET_OWNER]
        mov     [esi + 14], ax
        mov     eax, [NET_RCNT]                 ; received, dropped
        mov     [esi + 16], eax
        mov     ax, [NET_TCNT]
        mov     [esi + 20], ax
        mov     eax, edx
        jmp     .ret

.eowner: mov    eax, NET_EOWNER
        jmp     .ret
.eparm: mov     eax, NET_EPARM
.ret:   mov     [esp + 0x1C], eax
        mov     ax, 0x23
        mov     ds, ax
        mov     es, ax
        popad
        iretd

; =============================================================================
;  HC_CALL - function 248: bytes to and from the host of a virtual machine over
;  a COM port. From net_call: EBX = our AP, ESI = the program's 32-byte block:
;  [+0] 0 = open, 1 = close, 2 = read, 3 = write; [+4] COM port 1-4 (open);
;  [+8] buffer, [+12] length. Results: open and close 0, read and write the
;  number of bytes, at most HC_MAX, 0 = none now; or NET_E*. It never waits, and
;  the UART gives no interrupts. No port is touched unless the machine is QEMU.
; =============================================================================
hc_call:
        mov     eax, [esi + 0]
        cmp     eax, 3
        ja      net_call.eparm
        test    eax, eax
        jz      .open
        cmp     [HC_OWNER], bl
        jne     net_call.eowner
        dec     eax
        jz      .close

        ; --- read, write: EDI = buffer, ECX = length ---
        mov     edi, [esi + 8]
        mov     ecx, [esi + 12]
        cmp     edi, TPA_LEN
        ja      net_call.eparm
        mov     edx, TPA_LEN
        sub     edx, edi
        cmp     ecx, edx
        ja      net_call.eparm
        cmp     ecx, HC_MAX
        jbe     .len
        mov     ecx, HC_MAX
.len:   add     edi, TPA_LIN
        xor     ebx, ebx                        ; bytes done
        movzx   edx, word [HC_PORT]
        dec     eax
        jnz     .write
.rd:    cmp     ebx, ecx
        jae     .done
        add     dl, 5                           ; line status: a byte there?
        in      al, dx
        sub     dl, 5
        test    al, 0x01
        jz      .done
        in      al, dx
        mov     [edi + ebx], al
        inc     ebx
        jmp     .rd
.write: add     dl, 5                           ; line status: FIFO empty?
        in      al, dx
        sub     dl, 5
        test    al, 0x20
        jz      .done
.wr:    cmp     ebx, ecx
        jae     .done
        mov     al, [edi + ebx]
        out     dx, al
        inc     ebx
        jmp     .wr
.done:  mov     eax, ebx
        jmp     net_call.ret

.close: mov     byte [HC_OWNER], 0
        jmp     net_call.ret                    ; EAX = 0

.open:  mov     ecx, [esi + 4]
        dec     ecx
        cmp     ecx, 3
        ja      net_call.eparm
        cmp     byte [HC_VM], 1
        jne     .none
        xor     eax, eax
        lock cmpxchg [HC_OWNER], bl
        jz      .ours
        cmp     al, bl
        jne     .busy
.ours:  movzx   edx, word [.port + ecx * 2]
        mov     [HC_PORT], dx
        add     dl, 7                           ; scratch register: a UART there?
        mov     al, 0x5A
        out     dx, al
        in      al, dx
        cmp     al, 0x5A
        jne     .nouart
        mov     al, 0xA5
        out     dx, al
        in      al, dx
        cmp     al, 0xA5
        jne     .nouart
        mov     ecx, .setup                     ; offset, value
.set:   movzx   edx, word [HC_PORT]
        add     dl, [ecx]
        mov     al, [ecx + 1]
        out     dx, al
        add     ecx, 2
        cmp     ecx, .setend
        jb      .set
        xor     eax, eax
        jmp     net_call.ret
.nouart: mov    byte [HC_OWNER], 0
.none:  mov     eax, NET_ENONE
        jmp     net_call.ret
.busy:  mov     eax, NET_EBUSY
        jmp     net_call.ret

.port:  dw      0x3F8, 0x2F8, 0x3E8, 0x2E8
.setup: db      3, 0x03                         ; so that +1 is the IER
        db      1, 0x00                         ; no interrupts
        db      3, 0x83                         ; 115200 bits/s, 8N1
        db      0, 0x01
        db      1, 0x00
        db      3, 0x03
        db      2, 0xC7                         ; FIFOs on and empty, trigger level 14:
                                                ; QEMU passes on so many bytes at once
        db      4, 0x03                         ; DTR, RTS
.setend:

; =============================================================================
;  CON_CALL - functions 245 (control), 246 (read) and 247 (write): the console
;  of another AP for the program that has the network interface. From net_call:
;  EAX = function - 242, EBX = our AP, ESI = the program's 32-byte block.
; =============================================================================
CON_EDOWN   equ -6              ; that AP is not running
CON_EWAIT   equ -7              ; the console driver has not let go yet

con_call:
        ; --- the AP: 1..CON_MAX, and not our own ---
        mov     ecx, [esi + 4]                  ; 245: ap
        cmp     eax, 3
        je      .ap
        mov     ecx, [esi + 0]                  ; 246, 247: ap
.ap:    cmp     ecx, CON_MAX
        ja      net_call.eparm
        test    ecx, ecx
        jz      net_call.eparm
        cmp     eax, 3
        je      .ctl
        cmp     [CON_OWN + ecx], bl
        jne     net_call.eowner
        cmp     byte [CON_USE + ecx], 0
        jne     .ewait
        mov     edi, ecx                        ; EDI = the AP's rings
        dec     edi
        shl     edi, 10
        add     edi, CON_RINGS
        mov     ebx, [esi + 4]                  ; EBX = buffer, EDX = length
        mov     edx, [esi + 8]
        cmp     edx, TPA_LEN
        ja      net_call.eparm
        push    eax
        mov     eax, TPA_LEN
        sub     eax, edx
        cmp     ebx, eax
        pop     eax
        ja      net_call.eparm
        add     ebx, TPA_LIN
        add     edx, ebx                        ; EDX = end of the buffer
        push    ebx
        cmp     eax, 4
        jne     .write

        ; --- 246: from its OUT ring ---
        add     edi, 0x200
        movzx   eax, byte [edi + 2]             ; tail
.rd:    cmp     ebx, edx
        je      .rdx
        cmp     al, [edi + 0]                   ; head
        je      .rdx
        mov     ah, [edi + 4 + eax]
        mov     [ebx], ah
        xor     ah, ah
        inc     al
        inc     ebx
        jmp     .rd
.rdx:   mov     [edi + 2], ax
        pop     eax
        sub     ebx, eax
        mov     eax, ebx                        ; result: how many
        jmp     net_call.ret

        ; --- 247: into its IN ring, then wake that AP ---
.write: push    ecx
        movzx   eax, byte [edi + 0]             ; head
.wr:    cmp     ebx, edx
        je      .wrx
        mov     cl, al
        inc     cl
        cmp     cl, [edi + 2]                   ; tail: full?
        je      .wrx
        mov     ah, [ebx]
        push    ecx
        movzx   ecx, al
        mov     [edi + 4 + ecx], ah
        pop     ecx
        xor     ah, ah
        mov     al, cl
        inc     ebx
        jmp     .wr
.wrx:   mov     [edi + 0], ax
        pop     ecx
        pop     eax
        sub     ebx, eax
        jz      .none
        push    ebx
        shl     ecx, 6
        movzx   eax, byte [ecx + IPC_V86 + 0x20] ; its APIC ID
        mov     edx, 0x41
        call    wake_cpu
        pop     ebx
.none:  mov     eax, ebx
        jmp     net_call.ret

        ; --- 245: [ESI+0] 0 = status, 1 = claim, 2 = release; [+4] the AP ---
.ctl:   mov     edx, [esi + 0]
        cmp     edx, 2
        ja      net_call.eparm
        mov     edi, ecx
        shl     edi, 6                          ; EDI = offset of its slot
        xor     eax, eax
        test    edx, edx
        jz      .stat
        dec     edx
        jz      .claim
        cmp     [CON_OWN + ecx], bl             ; release
        jne     .notus
        mov     byte [CON_OWN + ecx], 0
        jmp     .stat
.notus: mov     eax, NET_EOWNER
        jmp     .stat
.claim: cmp     cl, bl
        je      net_call.eparm
        cmp     [NET_OWNER], bl
        jne     .notus
        cmp     byte [edi + IPC_V86 + 0x21], 1  ; slot.online
        mov     eax, CON_EDOWN
        jne     .stat
        xor     eax, eax
        lock cmpxchg [CON_OWN + ecx], bl
        jz      .new
        cmp     al, bl                          ; ours already
        mov     eax, NET_EBUSY
        jne     .stat
.new:   push    ebx
        push    ecx
        call    wake_bsp                        ; the driver should see it now
        pop     ecx
        pop     ebx
        xor     eax, eax
.stat:  movzx   edx, byte [CON_OWN + ecx]
        mov     [esi + 8], dx                   ; owner
        xor     edx, edx
        cmp     byte [CON_USE + ecx], 0
        jne     .busy
        cmp     [CON_OWN + ecx], bl
        jne     .busy
        inc     edx
.busy:  mov     [esi + 10], dx                  ; ready
        movzx   edx, byte [edi + IPC_V86 + 0x21]
        mov     [esi + 12], dx                  ; up
        mov     [esi + 14], bx                  ; our own AP
        jmp     net_call.ret
.ewait: mov     eax, CON_EWAIT
        jmp     net_call.ret
