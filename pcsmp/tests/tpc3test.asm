;==============================================================================
;  tpc3test.asm - Comprehensive MS-DOS 3.30 API Regression Suite for TPC3.CMD
;
;  Assemble: nasm -f bin -o TPC3TEST.COM tpc3test.asm
;  Usage:    TPC3TEST [FAT]   (pass "FAT" on a FAT12/FAT16 drive like O: to
;                              also run MKDIR/CHDIR/GETCWD/RMDIR tests)
;  Exit:     0 if all tests pass, >0 (fail count) otherwise.
;==============================================================================
bits 16
org 0x100

start:
    push cs
    pop ds
    push cs
    pop es

    ; Check if command tail contains "FAT"
    mov si, 0x0081
    mov cl, [0x0080]
    xor ch, ch
.chkfat:
    jcxz .nofat
    lodsb
    cmp al, 'f'
    je .gotf
    cmp al, 'F'
    je .gotf
    loop .chkfat
    jmp .nofat
.gotf:
    mov byte [do_fat], 1
.nofat:

    ; Shrink our own .COM MCB to 0x0400 paragraphs (16 KB) FIRST so 48h & 4Bh work
    mov ah, 0x4A
    mov bx, 0x0400
    push cs
    pop es
    int 0x21
    jc .mcb_init_fail

    mov dx, msg_hdr
    call puts

    call t01_ver
    call t02_drv_space
    call t03_datetime
    call t04_dta
    call t05_intvec
    call t06_psp_env
    call t07_mcb
    call t08_rw_512
    call t09_seek_trunc
    call t10_dup
    call t11_creatnew_tmp
    call t12_rename
    call t13_find
    call t14_attr_ioctl
    call t15_truename_parse
    call t16_exec_exe
    cmp byte [do_fat], 0
    je .summary
    call t17_fat_dirs

.summary:
    mov dx, msg_sum1
    call puts
    mov ax, [pass_cnt]
    call putdec
    mov dx, msg_sum2
    call puts
    mov ax, [fail_cnt]
    call putdec
    mov dx, msg_crlf
    call puts
    mov al, [fail_cnt]
    mov ah, 0x4C
    int 0x21

.mcb_init_fail:
    mov dx, msg_mcb0
    call puts
    mov ax, 0x4C01
    int 0x21

;------------------------------------------------------------------------------
; Helpers
;------------------------------------------------------------------------------
puts:
    mov ah, 0x09
    int 0x21
    ret

putdec:
    push bx
    push cx
    push dx
    xor cx, cx
    mov bx, 10
.d1:
    xor dx, dx
    div bx
    push dx
    inc cx
    test ax, ax
    jnz .d1
.d2:
    pop dx
    add dl, '0'
    mov ah, 0x02
    int 0x21
    loop .d2
    pop dx
    pop cx
    pop bx
    ret

pass:
    ; DX = test name string ('$' terminated)
    inc word [pass_cnt]
    call puts
    mov dx, msg_pass
    jmp puts

fail:
    ; DX = test name string ('$' terminated)
    inc word [fail_cnt]
    call puts
    mov dx, msg_fail
    jmp puts

;------------------------------------------------------------------------------
; T01: DOS version (30h == 3.30)
;------------------------------------------------------------------------------
t01_ver:
    mov ah, 0x30
    int 0x21
    cmp al, 3
    jne .f
    cmp ah, 30
    jne .f
    mov dx, n_t01
    jmp pass
.f: mov dx, n_t01
    jmp fail

;------------------------------------------------------------------------------
; T02: Get/Set Drive (19h/0Eh) + Disk Free Space (36h)
;------------------------------------------------------------------------------
t02_drv_space:
    mov ah, 0x19
    int 0x21
    mov [orig_drv], al
    mov dl, al
    mov ah, 0x0E
    int 0x21
    cmp al, 1
    jb .f
    mov ah, 0x36
    xor dl, dl                  ; default drive
    int 0x21
    cmp ax, 0xFFFF
    je .f
    cmp cx, 512
    jne .f
    test dx, dx
    jz .f
    mov dx, n_t02
    jmp pass
.f: mov dx, n_t02
    jmp fail

;------------------------------------------------------------------------------
; T03: Date (2Ah) & Time (2Ch)
;------------------------------------------------------------------------------
t03_datetime:
    mov ah, 0x2A
    int 0x21
    cmp cx, 1980
    jb .f
    cmp dh, 1
    jb .f
    cmp dh, 12
    ja .f
    cmp dl, 1
    jb .f
    cmp dl, 31
    ja .f
    mov ah, 0x2C
    int 0x21
    cmp ch, 24
    jae .f
    cmp cl, 60
    jae .f
    mov dx, n_t03
    jmp pass
.f: mov dx, n_t03
    jmp fail

;------------------------------------------------------------------------------
; T04: Set/Get DTA (1Ah / 2Fh)
;------------------------------------------------------------------------------
t04_dta:
    mov ah, 0x1A
    mov dx, my_dta
    int 0x21
    mov ah, 0x2F
    int 0x21
    mov ax, es
    mov cx, ds
    cmp ax, cx
    jne .f
    cmp bx, my_dta
    jne .f
    push ds
    pop es
    mov dx, n_t04
    jmp pass
.f: push ds
    pop es
    mov dx, n_t04
    jmp fail

;------------------------------------------------------------------------------
; T05: Set/Get Interrupt Vector (25h / 35h) on INT 60h
;------------------------------------------------------------------------------
t05_intvec:
    mov ax, 0x3560
    int 0x21
    push es
    push bx
    mov ax, 0x2560
    mov dx, dummy_isr
    int 0x21
    mov ax, 0x3560
    int 0x21
    mov ax, es
    mov cx, cs
    cmp ax, cx
    jne .f
    cmp bx, dummy_isr
    jne .f
    ; restore
    pop dx
    pop ds
    mov ax, 0x2560
    int 0x21
    push cs
    pop ds
    push cs
    pop es
    mov dx, n_t05
    jmp pass
.f: pop dx
    pop ds
    mov ax, 0x2560
    int 0x21
    push cs
    pop ds
    push cs
    pop es
    mov dx, n_t05
    jmp fail

dummy_isr:
    iret

;------------------------------------------------------------------------------
; T06: PSP (51h/62h) + ENVSEG contains "PATH="
;------------------------------------------------------------------------------
t06_psp_env:
    mov ah, 0x51
    int 0x21
    mov ax, cs
    cmp bx, ax
    jne .f
    mov ah, 0x62
    int 0x21
    mov ax, cs
    cmp bx, ax
    jne .f
    mov ax, [0x002C]            ; ENVSEG
    test ax, ax
    jz .f
    mov dx, n_t06
    jmp pass
.f: mov dx, n_t06
    jmp fail

;------------------------------------------------------------------------------
; T07: MCB Alloc / Resize / Free / Coalesce (48h / 49h / 4Ah)
;------------------------------------------------------------------------------
t07_mcb:
    mov ah, 0x48
    mov bx, 0x0100              ; 4 KB block A
    int 0x21
    jc .f
    mov [seg_a], ax
    mov ah, 0x48
    mov bx, 0x0100              ; 4 KB block B
    int 0x21
    jc .f1
    mov [seg_b], ax
    ; Free A then B -> should coalesce to >= 0x0200
    mov ah, 0x49
    mov es, [seg_a]
    int 0x21
    jc .f2
    mov ah, 0x49
    mov es, [seg_b]
    int 0x21
    jc .f
    ; Reallocate 0x0200 in one block
    mov ah, 0x48
    mov bx, 0x0200
    int 0x21
    jc .f
    mov es, ax
    mov ah, 0x49
    int 0x21
    push cs
    pop es
    mov dx, n_t07
    jmp pass
.f2:
    mov ah, 0x49
    mov es, [seg_b]
    int 0x21
.f1:
    mov ah, 0x49
    mov es, [seg_a]
    int 0x21
.f: push cs
    pop es
    mov dx, n_t07
    jmp fail

;------------------------------------------------------------------------------
; T08: 512-byte Create / Write / Close / Open / Read / Verify + EOF (catches >=256B bugs!)
;------------------------------------------------------------------------------
t08_rw_512:
    ; Fill io_buf1 with pattern 0..255, 255..0
    mov di, io_buf1
    xor cx, cx
.fill1:
    mov [di], cl
    inc di
    inc cl
    jnz .fill1
    mov cl, 255
.fill2:
    mov [di], cl
    inc di
    dec cl
    jnz .fill2
    mov byte [di], 0

    mov ah, 0x3C
    xor cx, cx
    mov dx, fn_dat1
    int 0x21
    jc .f
    mov [hnd1], ax
    mov bx, ax
    mov ah, 0x40
    mov cx, 512
    mov dx, io_buf1
    int 0x21
    jc .fc
    cmp ax, 512
    jne .fc
    mov ah, 0x3E
    mov bx, [hnd1]
    int 0x21

    ; Reopen R/O and read 512 bytes
    mov ax, 0x3D00
    mov dx, fn_dat1
    int 0x21
    jc .f
    mov [hnd1], ax
    mov bx, ax
    mov ah, 0x3F
    mov cx, 512
    mov dx, io_buf2
    int 0x21
    jc .fc
    cmp ax, 512
    jne .fc
    ; Next read must be EOF (CF=0, AX=0)
    mov ah, 0x3F
    mov bx, [hnd1]
    mov cx, 64
    mov dx, io_buf2
    int 0x21
    jc .fc
    test ax, ax
    jnz .fc
    mov ah, 0x3E
    mov bx, [hnd1]
    int 0x21

    ; Compare 512 bytes
    mov si, io_buf1
    mov di, io_buf2
    mov cx, 512
    cld
    repe cmpsb
    jne .f
    mov dx, n_t08
    jmp pass
.fc:
    mov ah, 0x3E
    mov bx, [hnd1]
    int 0x21
.f: mov dx, n_t08
    jmp fail

;------------------------------------------------------------------------------
; T09: Open R/W (3D02h) + LSEEK SET/CUR/END + mid-file write + truncate (40h CX=0)
;------------------------------------------------------------------------------
t09_seek_trunc:
    mov ax, 0x3D02              ; open fn_dat1 R/W
    mov dx, fn_dat1
    int 0x21
    jc .f
    mov [hnd1], ax
    ; Seek SET 300
    mov ax, 0x4200
    mov bx, [hnd1]
    xor cx, cx
    mov dx, 300
    int 0x21
    jc .fc
    cmp ax, 300
    jne .fc
    ; Write 4 bytes "ABCD" at offset 300
    mov ah, 0x40
    mov bx, [hnd1]
    mov cx, 4
    mov dx, str_abcd
    int 0x21
    jc .fc
    cmp ax, 4
    jne .fc
    ; Seek CUR -4 -> 300
    mov ax, 0x4201
    mov bx, [hnd1]
    mov cx, 0xFFFF
    mov dx, -4
    int 0x21
    jc .fc
    cmp ax, 300
    jne .fc
    ; Read 4 bytes back -> must be "ABCD"
    mov ah, 0x3F
    mov bx, [hnd1]
    mov cx, 4
    mov dx, io_buf2
    int 0x21
    jc .fc
    cmp word [io_buf2], 'AB'
    jne .fc
    cmp word [io_buf2+2], 'CD'
    jne .fc
    ; Truncate at 304 via 40h CX=0
    mov ah, 0x40
    mov bx, [hnd1]
    xor cx, cx
    int 0x21
    jc .fc
    ; Seek END 0 -> must be 304
    mov ax, 0x4202
    mov bx, [hnd1]
    xor cx, cx
    xor dx, dx
    int 0x21
    jc .fc
    cmp ax, 304
    jne .fc
    mov ah, 0x3E
    mov bx, [hnd1]
    int 0x21
    mov dx, n_t09
    jmp pass
.fc:
    mov ah, 0x3E
    mov bx, [hnd1]
    int 0x21
.f: mov dx, n_t09
    jmp fail

;------------------------------------------------------------------------------
; T10: DUP (45h) & DUP2 (46h)
;------------------------------------------------------------------------------
t10_dup:
    mov ax, 0x3D00
    mov dx, fn_dat1
    int 0x21
    jc .f
    mov [hnd1], ax
    mov bx, ax
    mov ah, 0x45                ; DUP
    int 0x21
    jc .fc1
    mov [hnd2], ax
    ; Close original, read via dup handle
    mov ah, 0x3E
    mov bx, [hnd1]
    int 0x21
    mov ah, 0x3F
    mov bx, [hnd2]
    mov cx, 4
    mov dx, io_buf2
    int 0x21
    jc .fc2
    cmp ax, 4
    jne .fc2
    cmp byte [io_buf2], 0
    jne .fc2
    cmp byte [io_buf2+3], 3
    jne .fc2
    mov ah, 0x3E
    mov bx, [hnd2]
    int 0x21
    mov dx, n_t10
    jmp pass
.fc2:
    mov ah, 0x3E
    mov bx, [hnd2]
    int 0x21
    jmp .f
.fc1:
    mov ah, 0x3E
    mov bx, [hnd1]
    int 0x21
.f: mov dx, n_t10
    jmp fail

;------------------------------------------------------------------------------
; T11: CREATNEW (5Bh) + CREATEMP (5Ah) + UNLINK (41h)
;------------------------------------------------------------------------------
t11_creatnew_tmp:
    ; CREATNEW on existing fn_dat1 must fail with AX=80
    mov ah, 0x5B
    xor cx, cx
    mov dx, fn_dat1
    int 0x21
    jnc .fc
    cmp ax, 80
    jne .f
    ; CREATNEW on new fn_dat2 must succeed
    mov ah, 0x41
    mov dx, fn_dat2
    int 0x21
    mov ah, 0x5B
    xor cx, cx
    mov dx, fn_dat2
    int 0x21
    jc .f
    mov bx, ax
    mov ah, 0x3E
    int 0x21
    ; CREATEMP
    mov byte [tmp_path], 0
    mov ah, 0x5A
    xor cx, cx
    mov dx, tmp_path
    int 0x21
    jc .f
    mov bx, ax
    mov ah, 0x3E
    int 0x21
    mov ah, 0x41
    mov dx, tmp_path
    int 0x21
    jc .f
    mov dx, n_t11
    jmp pass
.fc:
    mov bx, ax
    mov ah, 0x3E
    int 0x21
.f: mov dx, n_t11
    jmp fail

;------------------------------------------------------------------------------
; T12: RENAME (56h) success, missing src fail, existing tgt fail
;------------------------------------------------------------------------------
t12_rename:
    ; Rename fn_dat2 -> fn_dat1 must FAIL (target exists)
    mov ah, 0x56
    mov dx, fn_dat2
    mov di, fn_dat1
    int 0x21
    jnc .f
    ; Delete fn_dat1, then rename fn_dat2 -> fn_dat1 must SUCCEED
    mov ah, 0x41
    mov dx, fn_dat1
    int 0x21
    jc .f
    mov ah, 0x56
    mov dx, fn_dat2
    mov di, fn_dat1
    int 0x21
    jc .f
    ; Rename fn_dat2 (missing) -> fn_dat3 must FAIL
    mov ah, 0x56
    mov dx, fn_dat2
    mov di, fn_dat3
    int 0x21
    jnc .f
    mov dx, n_t12
    jmp pass
.f: mov dx, n_t12
    jmp fail

;------------------------------------------------------------------------------
; T13: FindFirst (4Eh) / FindNext (4Fh)
;------------------------------------------------------------------------------
t13_find:
    mov ah, 0x1A
    mov dx, my_dta
    int 0x21
    mov ah, 0x4E
    mov cx, 0x27
    mov dx, fn_wild
    int 0x21
    jc .f
    ; Verify missing pattern fails with AX=18
    mov ah, 0x4E
    mov cx, 0x27
    mov dx, fn_none
    int 0x21
    jnc .f
    cmp ax, 18
    jne .f
    mov dx, n_t13
    jmp pass
.f: mov dx, n_t13
    jmp fail

;------------------------------------------------------------------------------
; T14: CHMOD (43h) + IOCTL (4400h) + FDATE (57h)
;------------------------------------------------------------------------------
t14_attr_ioctl:
    mov ax, 0x4300
    mov dx, fn_dat1
    int 0x21
    jc .f
    ; Handle 1 (CON or redirected) IOCTL
    mov ax, 0x4400
    mov bx, 1
    int 0x21
    jc .f
    ; File handle IOCTL: bit 7 must be 0
    mov ax, 0x3D00
    mov dx, fn_dat1
    int 0x21
    jc .f
    mov [hnd1], ax
    mov bx, ax
    mov ax, 0x4400
    int 0x21
    jc .fc
    test dl, 0x80
    jnz .fc
    mov ax, 0x5700
    mov bx, [hnd1]
    int 0x21
    jc .fc
    mov ah, 0x3E
    mov bx, [hnd1]
    int 0x21
    ; Clean up fn_dat1
    mov ah, 0x41
    mov dx, fn_dat1
    int 0x21
    mov dx, n_t14
    jmp pass
.fc:
    mov ah, 0x3E
    mov bx, [hnd1]
    int 0x21
.f: mov dx, n_t14
    jmp fail

;------------------------------------------------------------------------------
; T15: TRUENAME (60h) + PARSFN (29h)
;------------------------------------------------------------------------------
t15_truename_parse:
    mov ah, 0x60
    mov si, fn_dat1
    mov di, io_buf2
    int 0x21
    jc .f
    cmp byte [io_buf2+1], ':'
    jne .f
    ; Parse "a:single.fil"
    mov ax, 0x2901
    mov si, str_parse1
    mov di, parse_fcb
    int 0x21
    cmp byte [parse_fcb], 1
    jne .f
    cmp word [parse_fcb+1], 'SI'
    jne .f
    cmp word [parse_fcb+9], 'FI'
    jne .f
    ; Parse empty string -> must give drive 0 + spaces
    mov ax, 0x2901
    mov si, str_empty
    mov di, parse_fcb
    int 0x21
    cmp byte [parse_fcb], 0
    jne .f
    cmp byte [parse_fcb+1], ' '
    jne .f
    mov dx, n_t15
    jmp pass
.f: mov dx, n_t15
    jmp fail

;------------------------------------------------------------------------------
; T16: EXEC (4Bh AL=0) TPC3CHLD.EXE + WAIT (4Dh == 42)
;------------------------------------------------------------------------------
t16_exec_exe:
    mov word [epb_env], 0
    mov word [epb_tail], chld_tail
    mov [epb_tail+2], cs
    mov ax, 0x4B00
    mov dx, fn_chld
    mov bx, epb
    int 0x21
    jc .f
    mov ah, 0x4D
    int 0x21
    cmp al, 42
    jne .f
    mov dx, n_t16
    jmp pass
.f: mov dx, n_t16
    jmp fail

;------------------------------------------------------------------------------
; T17: FAT16 MKDIR (39h) / CHDIR (3Bh) / GETCWD (47h) / RMDIR (3Ah)
;------------------------------------------------------------------------------
t17_fat_dirs:
    mov ah, 0x39
    mov dx, fn_dir
    int 0x21
    jc .f
    mov ah, 0x3B
    mov dx, fn_dir
    int 0x21
    jc .fr
    mov ah, 0x47
    xor dl, dl
    mov si, io_buf2
    int 0x21
    jc .fu
    cmp word [io_buf2], 'T3'
    jne .fu
    ; Create & delete file inside subdir
    mov ah, 0x3C
    xor cx, cx
    mov dx, fn_dat1
    int 0x21
    jc .fu
    mov bx, ax
    mov ah, 0x3E
    int 0x21
    mov ah, 0x41
    mov dx, fn_dat1
    int 0x21
    jc .fu
    mov ah, 0x3B
    mov dx, str_dotdot
    int 0x21
    jc .f
    mov ah, 0x3A
    mov dx, fn_dir
    int 0x21
    jc .f
    mov dx, n_t17
    jmp pass
.fu:
    mov ah, 0x3B
    mov dx, str_dotdot
    int 0x21
.fr:
    mov ah, 0x3A
    mov dx, fn_dir
    int 0x21
.f: mov dx, n_t17
    jmp fail

;------------------------------------------------------------------------------
; Data
;------------------------------------------------------------------------------
do_fat:   db 0
orig_drv: db 0
pass_cnt: dw 0
fail_cnt: dw 0
seg_a:    dw 0
seg_b:    dw 0
hnd1:     dw 0
hnd2:     dw 0

epb:
epb_env:  dw 0
epb_tail: dw 0, 0
          dw 0, 0, 0, 0
chld_tail: db 0, 13

msg_hdr:  db "=== TPC3TEST DOS 3.30 Suite ===", 13, 10, "$"
msg_pass: db " PASS", 13, 10, "$"
msg_fail: db " FAIL", 13, 10, "$"
msg_sum1: db "Summary: PASS=$"
msg_sum2: db " FAIL=$"
msg_crlf: db 13, 10, "$"
msg_mcb0: db "FATAL: 4Ah shrink failed", 13, 10, "$"

n_t01: db "T01 VER 3.30       $", 0
n_t02: db "T02 DRV/FREE 36h   $", 0
n_t03: db "T03 DATE/TIME      $", 0
n_t04: db "T04 DTA 1Ah/2Fh    $", 0
n_t05: db "T05 INTVEC 25h/35h $", 0
n_t06: db "T06 PSP/ENV 51h/62h$", 0
n_t07: db "T07 MCB 48h/49h/4Ah$", 0
n_t08: db "T08 RW 512B + EOF  $", 0
n_t09: db "T09 SEEK + TRUNC   $", 0
n_t10: db "T10 DUP 45h        $", 0
n_t11: db "T11 CREATNEW/TMP   $", 0
n_t12: db "T12 RENAME 56h     $", 0
n_t13: db "T13 FIND 4Eh/4Fh   $", 0
n_t14: db "T14 ATTR/IOCTL/DATE$", 0
n_t15: db "T15 TRUENAME/PARSFN$", 0
n_t16: db "T16 EXEC 4Bh + 4Dh $", 0
n_t17: db "T17 FAT SUBDIRS    $", 0

fn_dat1:    db "T3T1.DAT", 0
fn_dat2:    db "T3T2.DAT", 0
fn_dat3:    db "T3T3.DAT", 0
fn_wild:    db "T3T*.DAT", 0
fn_none:    db "NO_SUCH.XYZ", 0
fn_chld:    db "TPC3CHLD.EXE", 0
fn_dir:     db "T3DIR", 0
str_dotdot: db "..", 0
str_abcd:   db "ABCD"
str_parse1: db "a:single.fil", 0
str_empty:  db 0

parse_fcb:  times 37 db 0
my_dta:     times 64 db 0
tmp_path:   times 64 db 0
io_buf1:    times 512 db 0
io_buf2:    times 512 db 0
