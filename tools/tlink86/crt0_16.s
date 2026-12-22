/*
 * crt0_16.s - Pure 8086 startup & 386+ CPU guard for native TLINK86.CMD.
 *
 * Linked FIRST in Code segment (CS:0000). Runs strictly 8086 instructions
 * until an 80386+ processor is confirmed; on 8086/80186/80286 it prints a
 * warning via TurboDOS/CP/M-86 BDOS (INT 0xE0, CL=9) and exits cleanly.
 */
.code16
.text
.globl _start
_start:
    /* --- Pure 8086/80186/80286 vs 80386+ FLAGS detection --- */
    pushf
    popw    %ax
    movw    %ax, %cx            /* save original FLAGS */
    andw    $0x0FFF, %ax        /* try clearing bits 12..15 */
    pushw   %ax
    popf
    pushf
    popw    %ax
    andw    $0xF000, %ax
    cmpw    $0xF000, %ax        /* 8086/80186 always keeps bits 12..15 == 1 */
    je      .not_386

    orw     $0x7000, %ax        /* try setting bits 12..14 (IOPL + NT) */
    pushw   %ax
    popf
    pushf
    popw    %ax
    pushw   %cx                 /* restore original FLAGS */
    popf
    andw    $0x7000, %ax        /* 80286 real mode always clears bits 12..14 */
    jz      .not_386

    /* --- 80386+ confirmed! Safe to use 32-bit prefixes (gcc -m16) --- */
    cld
    movw    %ds, %ax
    movw    %ax, %es
    movw    %ax, %ss            /* SS = DS (x86 inhibits IRQ for next insn) */
    movw    $g_stack+4096, %sp
.code16gcc
    movzwl  %sp, %esp           /* zero high 16 bits of ESP */
    call    tlink16_main
.code16

    /* Exit cleanly via BDOS func 0 (P_TERMCPM) */
.exit:
    movb    $0, %cl
    movb    $0, %dl
    int     $0xE0
    jmp     .exit

.not_386:
    pushw   %cx                 /* restore original FLAGS */
    popf
    movw    $msg_no386, %dx
    movb    $9, %cl             /* C_WRITESTR ('$' terminated) */
    int     $0xE0
    jmp     .exit

.data
msg_no386:
    .ascii  "TLINK86: requires an 80386 or higher processor.\r\n$"
