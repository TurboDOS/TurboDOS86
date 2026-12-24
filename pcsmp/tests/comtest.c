/* COMTEST <letter><n> : comm channel n of the master (T-functions 34 to 40
 * through function 248), for smptest.py
 *  P  print the rate codes of channels 0 to 3
 *  B  rates, options, modem lines, and channels and functions that do not exist
 *  E  send every character back until a key; never lets T36 wait
 *  W  send characters with T36 only, more than a host that reads nothing takes
 *  R  wait for one character in T35 */
#include "tdos386.h"

static uint8_t ch = COMM_REMOTE;

static void pc(char c) { tdos_bdos(2, (uint8_t)c); }
static void ps(const char *s) { while (*s) pc(*s++); }
static void pd(uint32_t v) {
    char b[12]; int n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) pc(b[--n]);
}
static uint32_t comm(uint32_t fn, uint8_t v) { return tdos_comm(fn, ch, v); }

static uint32_t nbad;
static void want(const char *what, uint32_t got, uint32_t expect) {
    if (got == expect) return;
    nbad++; ps("BAD "); ps(what); ps(" gave "); pd(got); ps("\r\n");
}

static void bad(void) {
    uint32_t i;
    for (i = 0; i < 16; i++) { comm(COMM_SETRATE, (uint8_t)i); want("rate", comm(COMM_GETRATE, 0), i); }
    comm(COMM_SETRATE, 0xCF); want("rate with CTS option", comm(COMM_GETRATE, 0), 0x4F);
    want("room with CTS option", comm(COMM_GETMODEM, 0) & 0x81, 0x81);
    comm(COMM_SETRATE, 0x2F); want("rate with input off", comm(COMM_GETRATE, 0), 0x2F);
    comm(COMM_SETRATE, 0x0F);
    comm(COMM_SETMODEM, 0x00); comm(COMM_SETMODEM, 0xC0);
    want("function 33", comm(33, 0), 0xFFFF);
    want("function 41", comm(41, 0), 0xFFFF);
    want("function 0", comm(0, 0), 0xFFFF);
    for (i = 4; i < 128; i++) {
        uint8_t c = (uint8_t)(COMM_REMOTE | i);
        want("rate of a channel that is not there", tdos_comm(COMM_GETRATE, c, 0), 0xFF);
        want("its status", tdos_comm(COMM_STATUS, c, 0), 0);
        want("its input", tdos_comm(COMM_IN, c, 0), 0);
        want("its modem lines", tdos_comm(COMM_GETMODEM, c, 0), 0);
        tdos_comm(COMM_OUT, c, 'x'); tdos_comm(COMM_SETRATE, c, 3); tdos_comm(COMM_SETMODEM, c, 0);
    }
    ps("ARGS bad="); pd(nbad); ps("\r\n");
}

static int key(void) { return (tdos_bdos(11, 0) & 0xFFu) != 0; }

static void echo(void) {
    uint32_t total = 0;
    ps("ECHO READY\r\n");
    while (!key())
        while (comm(COMM_STATUS, 0)) {
            uint8_t c = (uint8_t)comm(COMM_IN, 0);
            while (!(comm(COMM_GETMODEM, 0) & COMM_ROOM)) if (key()) goto end;
            comm(COMM_OUT, c); total++;
        }
end:
    tdos_bdos(1, 0);
    ps("\r\nECHOED "); pd(total); ps("\r\n");
}

__attribute__((section(".text._start")))
void _start(void)
{
    uintptr_t a = 0x80;
    __asm__ ("" : "+r"(a));
    const volatile uint8_t *tail = (const volatile uint8_t *)a;
    char m = 0;
    uint32_t i;
    for (i = 1; i <= tail[0]; i++)
        if (tail[i] > ' ') {
            m = (char)tail[i];
            if (i < tail[0]) ch = (uint8_t)(COMM_REMOTE | (tail[i + 1] - '0'));
            break;
        }
    if (m == 'P') {
        ps("PORTS");
        for (i = 0; i < 4; i++) { pc(' '); pd(tdos_comm(COMM_GETRATE, (uint8_t)(COMM_REMOTE | i), 0)); }
        ps("\r\n");
    }
    if (m == 'B') bad();
    if (m == 'E') echo();
    if (m == 'W') { for (i = 0; i < 40000u; i++) comm(COMM_OUT, (uint8_t)i); ps("WROTE\r\n"); }
    if (m == 'R') { ps("WAITING\r\n"); i = comm(COMM_IN, 0); ps("GOT "); pd(i); ps("\r\n"); }
    tdos_bdos(0, 0);
    for (;;) {}
}
