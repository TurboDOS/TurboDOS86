/*
 * fpu386.c - x87 state regression test for .386 programs under MON32
 *
 * Usage:
 *   FPU386       run twice in a row; both runs must report PASS. Each run
 *                exits with a dirty FPU (full stack, round-up, an unmasked
 *                zero-divide pending) that the next one must not see.
 *   FPU386 MF    raise #MF across a BDOS call: must end with
 *                "exception 10h"; FPU386 must still PASS afterwards.
 *
 * Built by build.sh (FPU386.386).
 */
#include <stdint.h>
#include "tdos386.h"

static void puts_(const char *s) {
    while (*s) tdos_bdos(2, (uint8_t)*s++);
}

static uint16_t fcw(void) {
    uint16_t v;
    __asm__ volatile ("fnstcw %0" : "=m"(v));
    return v;
}

static uint16_t fsw(void) {
    uint16_t v;
    __asm__ volatile ("fnstsw %0" : "=m"(v));
    return v;
}

static void fldcw_(uint16_t v) {
    __asm__ volatile ("fldcw %0" : : "m"(v));
}

/* Unmask zero-divide and divide 1 by 0: #MF at the next waiting instruction */
static void pend_zdiv(void) {
    __asm__ volatile ("fld1\n\tfldz");
    fldcw_(0x037B);
    __asm__ volatile (".byte 0xde, 0xf9");      /* ST1 = ST1 / ST0, pop */
}

__attribute__((section(".text._start")))
void _start(void) {
    uintptr_t tail = 0x80u;
    __asm__ ("" : "+r"(tail));
    const volatile uint8_t *bp = (const volatile uint8_t *)tail;
    int mf = 0;
    for (int i = 1; i <= bp[0]; i++)
        if ((bp[i] | 0x20) == 'm') mf = 1;

    uint32_t env[7];
    uint16_t cw = fcw(), sw = fsw();
    __asm__ volatile ("fnstenv %0\n\tfldenv %0" : "+m"(env));
    if (cw != 0x037F || sw != 0 || (env[2] & 0xFFFFu) != 0xFFFFu) {
        puts_("FPU386 FAIL: FPU not clean at program start\r\n");
        tdos_bdos(0, 0);
    }

    if (mf) {
        pend_zdiv();
        tdos_bdos(BDOS_P_DISPATCH, 0);
        __asm__ volatile ("fwait");
        puts_("FPU386 FAIL: no #MF\r\n");
        tdos_bdos(0, 0);
    }

    fldcw_(0x0B7F);
    __asm__ volatile ("fld1\n\tfld1\n\tfaddp %st, %st(1)");     /* ST0 = 2 */
    uint16_t top = fsw() & 0x3800u;
    puts_("FPU386: BDOS calls with a live FPU\r\n");
    tdos_bdos(BDOS_P_DISPATCH, 0);
    int32_t two = 0;
    if (fcw() == 0x0B7F && (fsw() & 0x3800u) == top)
        __asm__ volatile ("fistpl %0" : "=m"(two));
    puts_(two == 2 ? "FPU386 PASS\r\n" : "FPU386 FAIL: state lost in BDOS call\r\n");

    __asm__ volatile ("fninit\n\t"
                      "fld1\n\tfld1\n\tfld1\n\tfld1\n\tfld1\n\tfld1");
    pend_zdiv();
    tdos_bdos(0, 0);                    /* no waiting x87 instruction after */
    for (;;) { }
}
