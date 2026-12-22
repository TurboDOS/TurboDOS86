#ifndef _SETJMP_H
#define _SETJMP_H

/* Saved registers: ebx, esi, edi, ebp, esp, eip */
typedef unsigned int jmp_buf[6];

int  setjmp(jmp_buf env);
void longjmp(jmp_buf env, int val) __attribute__((noreturn));

#endif /* _SETJMP_H */
