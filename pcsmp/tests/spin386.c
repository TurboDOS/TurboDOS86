/* spin386.c - SPIN386.386: compute for about 50 s without a system call, for the
 * watchdog test of smptest.py. */
#include "tdos386.h"
static void ps(const char *s) { while (*s) tdos_bdos(2, (uint8_t)*s++); }
__attribute__((section(".text._start"))) void _start(void) {
    ps("SPINNING\r\n");
    uint32_t a = 1, d, lo, hi, t0;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi)); t0 = (hi << 4) | (lo >> 28);
    do { for (volatile int i = 0; i < 100000; i++) a = a * 1103515245u + 12345u;
         __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi)); d = ((hi << 4) | (lo >> 28)) - t0; } while (d < 500);
    ps("SPIN DONE\r\n"); tdos_bdos(0, 0);
}
