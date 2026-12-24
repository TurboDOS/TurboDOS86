/* POWER <letter> : the end of the machine (module PCPOWER of T-function 41 on the
 * master, PWRPC), for smptest.py
 *  Q  can the machine be switched off?
 *  O  switch it off, R restart it, saving everything first
 *  H  make HELD.DAT on the current drive, 2000 records, and do not close it;
 *     HOLDING, then wait for a key and end without closing it either
 *  C  look at HELD.DAT: CHECK records=n wrong=n */
#include "tdos386.h"

#define RECORDS 2000

static uint8_t rec[128];
static uint8_t fcb[36];

static void pc(char c) { tdos_bdos(2, (uint8_t)c); }
static void ps(const char *s) { while (*s) pc(*s++); }
static void pd(uint32_t v) {
    char b[12]; int n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) pc(b[--n]);
}
static uint32_t file(uint32_t fn) { return tdos_bdos(fn, (uint32_t)fcb) & 0xFFu; }
static void fill(uint32_t r) {
    for (uint32_t i = 0; i < 128; i++) rec[i] = (uint8_t)(r * 7u + i + (r >> 8));
}

static uint32_t power(uint8_t function) {
    static tdos_usrfn_t f;
    static uint8_t block[128] = "PCPOWER ";
    uint32_t base;
    f.route_ch = TDOS_ROUTE_SERVER;
    f.buf_ptr = (uint32_t)block;
    base = tdos_bdos(TDOS_USER_FUNC, (uint32_t)&f) & 0xFFu;
    if (base == 0 || base == 0xFF) return 1000;
    f.func_bl = (uint8_t)(base + function);
    return tdos_bdos(TDOS_USER_FUNC, (uint32_t)&f) & 0xFFu;
}

__attribute__((section(".text._start")))
void _start(void) {
    static const char name[12] = "HELD    DAT";
    uintptr_t a = 0x80;
    __asm__ ("" : "+r"(a));
    const volatile uint8_t *tail = (const volatile uint8_t *)a;
    uint32_t r, wrong = 0;
    char c = 0;

    for (uint32_t i = 1; i <= tail[0]; i++) if (tail[i] > ' ') { c = (char)(tail[i] & 0xDF); break; }
    for (int i = 0; i < 11; i++) fcb[1 + i] = (uint8_t)name[i];
    tdos_bdos(26, (uint32_t)rec);
    if (c == 'Q') { ps("CAN "); pd(power(0)); }
    if (c == 'O') { ps("RETURNED "); pd(power(1)); }
    if (c == 'R') { ps("RETURNED "); pd(power(2)); }
    if (c == 'H') {
        file(19);
        for (int i = 12; i < 36; i++) fcb[i] = 0;
        if (file(22) == 0xFFu) { ps("MAKE FAILED\r\n"); goto end; }
        for (r = 0; r < RECORDS; r++) { fill(r); if (file(21) != 0) { ps("WRITE FAILED\r\n"); goto end; } }
        ps("HOLDING"); tdos_bdos(1, 0);
    }
    if (c == 'C') {
        if (file(15) == 0xFFu) { ps("NO FILE\r\n"); goto end; }
        for (r = 0; file(20) == 0; r++) {
            static uint8_t got[128];
            for (int i = 0; i < 128; i++) got[i] = rec[i];
            fill(r);
            for (int i = 0; i < 128; i++) if (got[i] != rec[i]) { wrong++; break; }
        }
        ps("CHECK records="); pd(r); ps(" wrong="); pd(wrong);
    }
end:
    ps("\r\n");
    tdos_bdos(0, 0);
    for (;;) ;
}
