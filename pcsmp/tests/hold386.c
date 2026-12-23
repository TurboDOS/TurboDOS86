/*
 * hold386.c - hold files and record locks open, or report who holds them.
 *             Used by smptest.py for the AP reset test.
 *
 * Usage (files HR<id>_n.DAT on the current drive):
 *   HOLD386 H id   make 4 exclusive files and one shared file, lock record 3
 *                  of the shared one, print HOLDING, wait for a key, close
 *   HOLD386 W id   the same files, then rewrite and re-read them for ever
 *   HOLD386 P id   try to open each file and to lock record 3:
 *                  PROBE missing=m busy=b free=f lock=held|free|none|nofile
 *                  ("none": the drive has no record locks, as on FAT)
 *   HOLD386 D id   delete the files
 *   HOLD386 F      read a record from the FIFO WAITQ.DO, which waits while it
 *                  is empty: READING, then GOT or READ FAILED
 */
#include <stdint.h>
#include "tdos386.h"

#define NEXCL 4
#define NREC  8

static uint8_t dma[128];
static uint8_t fcbs[NEXCL + 1][36];         /* the last one is shared */
static char id = '0';

static void pc(char c) { tdos_bdos(2, (uint8_t)c); }
static void ps(const char *s) { while (*s) pc(*s++); }
static void pd(uint32_t v) {
    char b[12]; int n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) pc(b[--n]);
}

static uint32_t call(uint32_t fn, uint8_t *f) { return tdos_bdos(fn, (uint32_t)f) & 0xFFu; }

static void init(int n) {
    const char *s = "HR0_0   DAT";
    uint8_t *f = fcbs[n];
    for (int i = 0; i < 36; i++) f[i] = 0;
    for (int i = 0; i < 11; i++) f[1 + i] = (uint8_t)s[i];
    f[3] = (uint8_t)id;
    f[5] = (uint8_t)(n == NEXCL ? 'L' : '0' + n);
}

/* open mode: f5 (bit 7 of the fifth name byte) alone is shared; f5 and f6
 * are exclusive, as COMPAT = 0x80 in the PAR files makes permissive the default */
static void set_mode(int n) {
    fcbs[n][5] |= 0x80u;
    if (n != NEXCL) fcbs[n][6] |= 0x80u;
}

static void rec(uint8_t *f, uint32_t r) { f[33] = (uint8_t)r; f[34] = 0; f[35] = 0; }

static int make_all(void) {
    for (int n = 0; n <= NEXCL; n++) {
        init(n);
        call(19, fcbs[n]);
        init(n); set_mode(n);
        if (call(22, fcbs[n]) == 0xFFu) { ps("MAKE FAILED "); pd((uint32_t)n); ps("\r\n"); return 0; }
        for (uint32_t r = 0; r < NREC; r++) {
            for (int i = 0; i < 128; i++) dma[i] = (uint8_t)(r + (uint32_t)i);
            rec(fcbs[n], r);
            uint32_t e = call(34, fcbs[n]);
            if (e) { ps("WRITE FAILED "); pd((uint32_t)n); pc(' '); pd(e); ps("\r\n"); return 0; }
        }
    }
    rec(fcbs[NEXCL], 3);
    uint32_t e = call(BDOS_F_LOCK, fcbs[NEXCL]);
    if (e == 0xFFu) ps("NO RECORD LOCKS\r\n");
    else if (e) { ps("LOCK FAILED "); pd(e); ps("\r\n"); return 0; }
    return 1;
}

static void probe(void) {
    uint32_t missing = 0, busy = 0, nfree = 0;
    const char *lock = "nofile";
    for (int n = 0; n <= NEXCL; n++) {
        init(n);
        if (call(17, fcbs[n]) == 0xFFu) { missing++; continue; }
        init(n); set_mode(n);
        if (call(15, fcbs[n]) == 0xFFu) { busy++; continue; }
        nfree++;
        if (n == NEXCL) {
            rec(fcbs[n], 3);
            uint32_t e = call(BDOS_F_LOCK, fcbs[n]);
            if (e) lock = e == 0xFFu ? "none" : "held";
            else { lock = "free"; call(BDOS_F_UNLOCK, fcbs[n]); }
        }
        call(16, fcbs[n]);
    }
    ps("PROBE missing="); pd(missing); ps(" busy="); pd(busy);
    ps(" free="); pd(nfree); ps(" lock="); ps(lock); ps("\r\n");
}

__attribute__((section(".text._start")))
void _start(void) {
    uintptr_t a = 0x80;
    __asm__ ("" : "+r"(a));
    const volatile uint8_t *bp = (const volatile uint8_t *)a;
    char m = 0;
    for (int i = 1; i <= bp[0]; i++) {
        char c = (char)bp[i];
        if (c == ' ') continue;
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        if (!m) m = c; else { id = c; break; }
    }
    tdos_bdos(26, (uint32_t)dma);
    if (m == 'P') probe();
    else if (m == 'D') { for (int n = 0; n <= NEXCL; n++) { init(n); call(19, fcbs[n]); } ps("DELETED\r\n"); }
    else if (m == 'F') {
        const char *q = "WAITQ   DO ";
        uint8_t *f = fcbs[0];
        for (int i = 0; i < 11; i++) f[1 + i] = (uint8_t)q[i];
        if (call(15, f) == 0xFFu) ps("OPEN FAILED\r\n");
        else {
            ps("READING\r\n");
            uint32_t e = call(20, f);
            ps(e ? "READ FAILED " : "GOT "); pd(e); ps("\r\n");
            call(16, f);
        }
    }
    else if ((m == 'H' || m == 'W') && make_all()) {
        ps("HOLDING\r\n");
        if (m == 'H') tdos_bdos(1, 0);
        else for (uint32_t k = 0;; k++) {
            uint8_t *f = fcbs[k % NEXCL];
            rec(f, (k / NEXCL) % NREC);
            if (call(34, f) || call(33, f)) { ps("IO FAILED\r\n"); break; }
        }
        for (int n = 0; n <= NEXCL; n++) call(16, fcbs[n]);
        ps("CLOSED\r\n");
    }
    tdos_bdos(0, 0);
}
