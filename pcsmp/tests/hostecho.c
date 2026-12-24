/* HOSTECHO <letter><n> : function 248 of MON32 on COM port n, for smptest.py
 *  E  open the port, send every byte back to the host until a key
 *  O  open and close it, print the result
 *  B  call the function with bad arguments and check every result
 *  X  open, then end without a close
 *  F  open, then fault
 *  K  open, then wait in C_READ (to be aborted with ^S ^C) */
#include "tdos386.h"

static tdos_host_t h;
static uint8_t buf[HOST_MAX + 1];

static void pc(char c) { tdos_bdos(2, (uint8_t)c); }
static void ps(const char *s) { while (*s) pc(*s++); }
static void pd(uint32_t v) {
    char b[12]; int n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) pc(b[--n]);
}
static void ps_int(int v) { if (v < 0) { pc('-'); v = -v; } pd((uint32_t)v); }
static int host(uint32_t op, uint32_t port, uint32_t b, uint32_t len) {
    h.op = op; h.port = port; h.buf = b; h.len = len;
    return (int)tdos_bdos(TDOS_HOST, (uint32_t)&h);
}

static int nbad;
static void want(const char *what, int got, int expect) {
    if (got == expect) return;
    nbad++; ps("BAD "); ps(what); ps(" gave "); ps_int(got); ps("\r\n");
}

static void bad(uint32_t port) {
    uint32_t b = (uint32_t)buf, top = 0x200000u;
    want("read before open", host(HOST_READ, 0, b, 1), NET_EOWNER);
    want("write before open", host(HOST_WRITE, 0, b, 1), NET_EOWNER);
    want("close before open", host(HOST_CLOSE, 0, 0, 0), NET_EOWNER);
    want("open port 0", host(HOST_OPEN, 0, 0, 0), NET_EPARM);
    want("open port 5", host(HOST_OPEN, 5, 0, 0), NET_EPARM);
    want("open port -1", host(HOST_OPEN, 0xFFFFFFFFu, 0, 0), NET_EPARM);
    want("open a port that is not there", host(HOST_OPEN, 4, 0, 0), NET_ENONE);
    want("read after that", host(HOST_READ, 0, b, 1), NET_EOWNER);
    want("open", host(HOST_OPEN, port, 0, 0), 0);
    want("second open", host(HOST_OPEN, port, 0, 0), 0);
    want("operation 4", host(4, 0, b, 1), NET_EPARM);
    want("operation -1", host(0xFFFFFFFFu, 0, b, 1), NET_EPARM);
    want("block at the end", (int)tdos_bdos(TDOS_HOST, top - 31), NET_EPARM);
    want("block at -16", (int)tdos_bdos(TDOS_HOST, 0xFFFFFFF0u), NET_EPARM);
    want("read past the end", host(HOST_READ, 0, top - 1, 2), NET_EPARM);
    want("read behind the end", host(HOST_READ, 0, top + 1, 0), NET_EPARM);
    want("read at -1", host(HOST_READ, 0, 0xFFFFFFFFu, 16), NET_EPARM);
    want("read of -1 bytes", host(HOST_READ, 0, b, 0xFFFFFFFFu), NET_EPARM);
    want("write past the end", host(HOST_WRITE, 0, top - 15, 16), NET_EPARM);
    want("write at 2 GB", host(HOST_WRITE, 0, 0x80000000u, 1), NET_EPARM);
    want("read, last place", host(HOST_READ, 0, top - 16, 16), 0);
    want("read of 0 bytes", host(HOST_READ, 0, b, 0), 0);
    want("write of 0 bytes", host(HOST_WRITE, 0, b, 0), 0);
    want("close", host(HOST_CLOSE, 0, 0, 0), 0);
    want("read after close", host(HOST_READ, 0, b, 1), NET_EOWNER);
    ps("ARGS bad="); pd((uint32_t)nbad); ps("\r\n");
}

static void echo(void) {
    uint32_t total = 0;
    ps("ECHO READY\r\n");
    for (;;) {
        /* one byte more than can pass: it must not be touched */
        buf[HOST_MAX] = 0x77;
        int n = host(HOST_READ, 0, (uint32_t)buf, HOST_MAX + 1), done = 0;
        if (n < 0 || n > HOST_MAX || buf[HOST_MAX] != 0x77) { ps("READ FAILED\r\n"); return; }
        while (done < n) {
            int r = host(HOST_WRITE, 0, (uint32_t)buf + (uint32_t)done, (uint32_t)(n - done));
            if (r < 0) { ps("WRITE FAILED\r\n"); return; }
            done += r;
            if (r == 0 && (tdos_bdos(11, 0) & 0xFFu)) goto key;     /* the host takes nothing */
        }
        total += (uint32_t)n;
        if (n == 0 && (tdos_bdos(11, 0) & 0xFFu)) break;
    }
key:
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
    uint32_t port = 2;
    for (int i = 1; i < tail[0]; i++)
        if (tail[i] > ' ') { m = (char)tail[i]; port = tail[i + 1] - '0'; break; }
    if (m == 'B') bad(port);
    else {
        int r = host(HOST_OPEN, port, 0, 0);
        ps("OPEN result="); ps_int(r); ps("\r\n");
        if (r == 0) {
            if (m == 'E') echo();
            if (m == 'E' || m == 'O') host(HOST_CLOSE, 0, 0, 0);
            if (m == 'F') __asm__ volatile ("ud2");
            if (m == 'K') { ps("WAITING\r\n"); for (;;) tdos_bdos(1, 0); }
        }
    }
    tdos_bdos(0, 0);
    for (;;) {}
}
