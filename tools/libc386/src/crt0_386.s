    .section .text._start, "ax", @progbits
    .globl _start
    .extern __bss_start
    .extern _end
    .extern __libc_init_and_run

_start:
    cld
    movl    $__bss_start, %edi
    movl    $_end, %ecx
    cmpl    %edi, %ecx
    jbe     1f
    subl    %edi, %ecx
    xorl    %eax, %eax
    rep     stosb
1:
    call    __libc_init_and_run
2:
    xorl    %eax, %eax
    xorl    %edx, %edx
    int     $0x30
    jmp     2b
