;==============================================================================
;  tdosboot.asm - Linux bzImage real-mode stub (protocol 2.02) for booting
;  TurboDOS 86 SMP (OSSLAVEF.SYS / OSSLAVEP.SYS) from SYSLINUX, PXELINUX,
;  ISOLINUX, or GRUB2 (linux16 / initrd16).
;
;  SYSLINUX.CFG example:
;    LABEL turbodos
;      LINUX /TDOSBOOT.BIN
;      INITRD /OSSLAVEF.SYS
;
;  Copies the initrd image from ramdisk_image (32-bit physical address) to
;  0050:0000 (linear 0x00500) using unreal mode and jumps to 0050:0000.
;
;  Assemble: nasm -f bin -o TDOSBOOT.BIN tdosboot.asm
;==============================================================================
bits 16
org 0

; --- Sector 0 (0x000..0x1FF): Linux bootsect header ---
    times 0x1F1 db 0
    db 1                        ; +0x1F1 setup_sects = 1 (512B setup sector)
    dw 0                        ; +0x1F2 root_flags
    dd 0x00000020               ; +0x1F4 syssize = 32 paras (512B dummy kernel)
    dw 0                        ; +0x1F8 ram_size
    dw 0                        ; +0x1FA vid_mode
    dw 0                        ; +0x1FC root_dev
    dw 0xAA55                   ; +0x1FE boot_flag

; --- Sector 1 (0x200..0x3FF): Linux setup header & real-mode code ---
; Entered by bootloader at CS:IP = (boot_params_seg + 0x20):0000
setup_base:
    jmp short setup_start       ; +0x200 (CS:0000)
    db "HdrS"                   ; +0x202 header magic
    dw 0x0202                   ; +0x206 version 2.02
    dd 0                        ; +0x208 realmode_swtch
    dw 0x1000                   ; +0x20C start_sys_seg
    dw 0                        ; +0x20E kernel_version
    db 0                        ; +0x210 type_of_loader (filled by loader)
    db 0x01                     ; +0x211 loadflags: bit 0 = LOADED_HIGH (bzImage)
    dw 0x8000                   ; +0x212 setup_move_size
    dd 0x00100000               ; +0x214 code32_start
    dd 0                        ; +0x218 ramdisk_image (filled by loader)
    dd 0                        ; +0x21C ramdisk_size  (filled by loader)
    dd 0                        ; +0x220 bootsect_kludge
    dw 0xDE00                   ; +0x224 heap_end_ptr
    db 0                        ; +0x226 ext_loader_ver
    db 0                        ; +0x227 ext_loader_type
    dd 0                        ; +0x228 cmd_line_ptr
    dd 0x37FFFFFF               ; +0x22C initrd_addr_max

    times (0x260 - ($ - $$)) db 0

setup_start:
    ; Relocate our 1 KB bootsect+setup to 5000:0000 (SYSLINUX 6 loads setup at
    ; 1000:0000, which overlaps 0050:0000 + 86 KB OSSLAVEF.SYS!)
    cli
    mov ax, cs
    sub ax, 0x20                ; AX = boot_params_seg (e.g. 1000h or 9000h)
    mov ds, ax
    mov ax, 0x5000
    mov es, ax
    xor si, si
    xor di, di
    mov cx, 0x0200              ; 512 words = 1024 bytes (Sector 0 + Sector 1)
    cld
    rep movsw
    jmp 0x5020:(reloc_cont - 0x200)

reloc_cont:
    mov ax, 0x5000
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x8000
    sti

    mov si, msg_load
    call prstr

    ; Check INITRD (OSSLAVEF.SYS)
    mov esi, [0x0218]           ; ramdisk_image
    mov ecx, [0x021C]           ; ramdisk_size
    test ecx, ecx
    jz .no_initrd
    cmp ecx, 0x0005F000         ; must fit below 0x60000 (SMPMAIN RUNSEG)
    ja .too_big

    ; Enable Fast A20 (port 0x92)
    in al, 0x92
    or al, 0x02
    and al, 0xFE
    out 0x92, al

    ; Compute linear address of GDT: (DS << 4) + gdt_start
    xor eax, eax
    mov ax, ds
    shl eax, 4
    add eax, gdt_start
    mov [gdt_desc + 2], eax

    ; Enter unreal mode (load 4 GB flat data descriptors into DS & ES)
    cli
    lgdt [gdt_desc]
    mov eax, cr0
    or al, 0x01
    mov cr0, eax
    jmp short .pm1
.pm1:
    mov bx, 0x08
    mov ds, bx
    mov es, bx
    and al, 0xFE
    mov cr0, eax
    jmp short .rm1
.rm1:
    xor ax, ax
    mov ds, ax
    mov es, ax

    ; Copy ECX bytes from 0:ESI (ramdisk_image) -> 0:0x00000500 (0050:0000)
    mov edi, 0x00000500
    cld
    a32 rep movsb

    ; Clean real-mode handoff to SMPMAIN.SYS at 0050:0000
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    jmp 0x0050:0x0000

.no_initrd:
    mov si, msg_no_rd
    call prstr
    jmp .hang
.too_big:
    mov si, msg_big
    call prstr
.hang:
    cli
    hlt
    jmp .hang

; Print NUL-terminated DS:SI via BIOS INT 10h
prstr:
    lodsb
    test al, al
    jz .done
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    jmp prstr
.done:
    ret

align 8
gdt_start:
    dq 0x0000000000000000       ; 0x00: null descriptor
    dq 0x00CF92000000FFFF       ; 0x08: 4 GB flat data (base=0, limit=4GB, 32-bit)
gdt_end:

gdt_desc:
    dw gdt_end - gdt_start - 1
    dd 0

msg_load:   db "TDOSBOOT: loading TurboDOS 86 SMP...", 13, 10, 0
msg_no_rd:  db "TDOSBOOT: missing INITRD (OSSLAVEF.SYS)!", 13, 10, 0
msg_big:    db "TDOSBOOT: INITRD exceeds 380 KB limit!", 13, 10, 0

    times (0x400 - ($ - $$)) db 0

; --- Sector 2 (0x400..0x5FF): 512B dummy protected-mode kernel body ---
    times 512 db 0
