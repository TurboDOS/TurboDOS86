/* NETECHO [letter] : the network functions 242-244 of MON32, for smptest.py
 *  (none) claim the interface, send every frame back to its sender until a key
 *  S  print the status, claim nothing
 *  B  call the functions with bad arguments and check every result
 *  X  claim, then end without a release
 *  F  claim, then fault
 *  K  claim, then wait in C_READ (to be aborted with ^S ^C) */
#include "tdos386.h"

static tdos_net_t net;
static tdos_netio_t io;
static uint8_t frame[NET_MAXF];

static void pc(char c) { tdos_bdos(2, (uint8_t)c); }
static void ps(const char *s) { while (*s) pc(*s++); }
static void pd(uint32_t v) {
    char b[12]; int n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) pc(b[--n]);
}
static void px(uint8_t v) { pc("0123456789ABCDEF"[v >> 4]); pc("0123456789ABCDEF"[v & 15]); }
static int ctl(uint32_t op) { net.op = op; return (int)tdos_bdos(TDOS_NET_CTL, (uint32_t)&net); }
static int recv(uint32_t buf, uint32_t len, uint32_t wait) {
    io.buf = buf; io.len = len; io.wait = wait;
    return (int)tdos_bdos(TDOS_NET_RECV, (uint32_t)&io);
}
static int send(uint32_t buf, uint32_t len) {
    io.buf = buf; io.len = len;
    return (int)tdos_bdos(TDOS_NET_SEND, (uint32_t)&io);
}

static void status(void) {
    ps("NET owner="); pd(net.owner); ps(" mac=");
    for (int i = 0; i < 6; i++) px(net.mac[i]);
    ps(" received="); pd(net.received); ps(" dropped="); pd(net.dropped);
    ps(" sent="); pd(net.sent); ps("\r\n");
}

static int nbad;
static void want(const char *what, int got, int expect) {
    if (got == expect) return;
    nbad++; ps("BAD "); ps(what); ps(" gave -"); pd((uint32_t)-got); ps("\r\n");
}

static void bad(void) {
    uint32_t b = (uint32_t)frame, top = 0x200000u;
    want("receive before claim", recv(b, NET_MAXF, 0), NET_EOWNER);
    want("send before claim", send(b, 60), NET_EOWNER);
    want("claim", ctl(1), 0);
    want("second claim", ctl(1), 0);
    want("control 3", ctl(3), NET_EPARM);
    want("control at the end", (int)tdos_bdos(TDOS_NET_CTL, top - 31), NET_EPARM);
    want("control at -16", (int)tdos_bdos(TDOS_NET_CTL, 0xFFFFFFF0u), NET_EPARM);
    want("receive block at the end", (int)tdos_bdos(TDOS_NET_RECV, top), NET_EPARM);
    want("send block above", (int)tdos_bdos(TDOS_NET_SEND, 0x80000000u), NET_EPARM);
    want("receive past the end", recv(top - NET_MAXF + 1, NET_MAXF, 0), NET_EPARM);
    want("receive at -1", recv(0xFFFFFFFFu, NET_MAXF, 0), NET_EPARM);
    want("receive, short buffer", recv(b, NET_MAXF - 1, 0), NET_EPARM);
    want("receive, last place", recv(top - NET_MAXF, NET_MAXF, 0), 0);
    frame[12] = 0x08;
    want("send 13", send(b, 13), NET_EPARM);
    want("send 1515", send(b, NET_MAXF + 1), NET_EPARM);
    want("send -1", send(b, 0xFFFFFFFFu), NET_EPARM);
    want("send past the end", send(top - 59, 60), NET_EPARM);
    want("send at -32", send(0xFFFFFFE0u, 60), NET_EPARM);
    frame[12] = 0x88; frame[13] = 0xB5;
    want("send a link frame", send(b, 60), NET_EPARM);
    want("release", ctl(2), 0);
    want("receive after release", recv(b, NET_MAXF, 0), NET_EOWNER);
    ps("ARGS bad="); pd((uint32_t)nbad); ps("\r\n");
}

static void echo(void) {
    uint32_t n = 0;
    ps("ECHO READY\r\n");
    for (;;) {
        int len = recv((uint32_t)frame, NET_MAXF, 1), r;
        if (len < 0) { ps("RECEIVE FAILED\r\n"); break; }
        if (len == 0) {
            if (tdos_bdos(11, 0) & 0xFFu) { tdos_bdos(1, 0); break; }
            continue;
        }
        /* back to the sender; the driver must put in our own address */
        for (int i = 0; i < 6; i++) { frame[i] = frame[6 + i]; frame[6 + i] = 0xEE; }
        while ((r = send((uint32_t)frame, (uint32_t)len)) == NET_EFULL) {}
        if (r) { ps("SEND FAILED\r\n"); break; }
        n++;
    }
    ps("\r\nECHOED "); pd(n); ps("\r\n");
}

__attribute__((section(".text._start")))
void _start(void)
{
    uintptr_t a = 0x80;
    __asm__ ("" : "+r"(a));
    const volatile uint8_t *tail = (const volatile uint8_t *)a;
    char m = 0;
    for (int i = 1; i <= tail[0]; i++) if (tail[i] > ' ') { m = (char)tail[i]; break; }
    int r = 0;
    if (m == 'B') bad();
    else if ((r = ctl(m == 'S' ? 0 : 1)) == NET_ENONE) ps("NO INTERFACE\r\n");
    else if (r == NET_EBUSY) { ps("IN USE BY "); pd(net.owner); ps("\r\n"); }
    else if (r) ps("CONTROL FAILED\r\n");
    else {
        status();
        if (m == 0) { echo(); ctl(2); status(); }
        else if (m == 'F') __asm__ volatile ("ud2");
        else if (m == 'K') { ps("WAITING\r\n"); for (;;) tdos_bdos(1, 0); }
    }
    tdos_bdos(0, 0);
    for (;;) {}
}
