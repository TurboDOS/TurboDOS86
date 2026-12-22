/* CONTAKE [letter] n : the console functions 245-247 of MON32, for smptest.py
 * and pctest.py. n = AP 1..11, two digits or one.
 *  (none) claim the network interface and the console of AP n, and join it to
 *         this console until ^] is typed; then release both
 *  S  print the status of AP n, claim nothing
 *  B  call the functions with bad arguments and check every result
 *  H  claim both, then wait in C_READ, reading nothing (to be aborted with ^S ^C)
 *  E  no claim: print all 256 byte values between [ and ], then every key as
 *     two hex digits until Z
 *  X  claim both, then end without a release
 *  F  claim both, then fault */
#include "tdos386.h"

static tdos_net_t net;
static tdos_con_t con;
static tdos_conio_t io;
static uint8_t buf[256];

static void pc(char c) { tdos_bdos(2, (uint8_t)c); }
static void ps(const char *s) { while (*s) pc(*s++); }
static void pd(int32_t v) {
    char b[12]; int n = 0;
    uint32_t u = v < 0 ? 0u - (uint32_t)v : (uint32_t)v;
    if (v < 0) pc('-');
    do { b[n++] = (char)('0' + u % 10u); u /= 10u; } while (u);
    while (n) pc(b[--n]);
}
static int netctl(uint32_t op) { net.op = op; return (int)tdos_bdos(TDOS_NET_CTL, (uint32_t)&net); }
static int ctl(uint32_t op, uint32_t ap) {
    con.op = op; con.ap = ap;
    return (int)tdos_bdos(TDOS_CON_CTL, (uint32_t)&con);
}
static int rd(uint32_t ap, uint32_t b, uint32_t len) {
    io.ap = ap; io.buf = b; io.len = len;
    return (int)tdos_bdos(TDOS_CON_READ, (uint32_t)&io);
}
static int wr(uint32_t ap, uint32_t b, uint32_t len) {
    io.ap = ap; io.buf = b; io.len = len;
    return (int)tdos_bdos(TDOS_CON_WRITE, (uint32_t)&io);
}

static void status(uint32_t ap) {
    int r = ctl(0, ap);
    ps("CON ap="); pd((int32_t)ap); ps(" result="); pd(r); ps(" owner="); pd(con.owner);
    ps(" ready="); pd(con.ready); ps(" up="); pd(con.up); ps(" self="); pd(con.self); ps("\r\n");
}

static int nbad;
static void want(const char *what, int got, int expect) {
    if (got == expect) return;
    nbad++; ps("BAD "); ps(what); ps(" gave "); pd(got); ps("\r\n");
}

/* until the console driver has let go; 0, or the error */
static int take(uint32_t ap) {
    int r = ctl(1, ap);
    for (uint32_t n = 0; r == 0 && !con.ready; n++) {
        if (n == 2000000u) return CON_EWAIT;
        r = ctl(0, ap);
    }
    return r;
}

static void bad(uint32_t ap) {
    uint32_t b = (uint32_t)buf, top = 0x200000u, me;
    ctl(0, ap); me = con.self;
    want("claim without the interface", ctl(1, ap), NET_EOWNER);
    want("read before claim", rd(ap, b, 1), NET_EOWNER);
    want("interface", netctl(1), 0);
    want("claim of AP 0", ctl(1, 0), NET_EPARM);
    want("claim of AP 12", ctl(1, 12), NET_EPARM);
    want("claim of AP -1", ctl(1, 0xFFFFFFFFu), NET_EPARM);
    want("claim of our own AP", ctl(1, me), NET_EPARM);
    want("control 3", ctl(3, ap), NET_EPARM);
    want("status of AP 0", ctl(0, 0), NET_EPARM);
    want("control at the end", (int)tdos_bdos(TDOS_CON_CTL, top - 31), NET_EPARM);
    want("control at -16", (int)tdos_bdos(TDOS_CON_CTL, 0xFFFFFFF0u), NET_EPARM);
    want("release before claim", ctl(2, ap), NET_EOWNER);
    want("write before claim", wr(ap, b, 1), NET_EOWNER);
    want("claim", take(ap), 0);
    want("second claim", ctl(1, ap), 0);
    want("ready", con.ready, 1);
    want("read from AP 0", rd(0, b, 1), NET_EPARM);
    want("write to AP 12", wr(12, b, 1), NET_EPARM);
    want("read past the end", rd(ap, top - 255, 256), NET_EPARM);
    want("read at -1", rd(ap, 0xFFFFFFFFu, 1), NET_EPARM);
    want("read, length -1", rd(ap, b, 0xFFFFFFFFu), NET_EPARM);
    want("write past the end", wr(ap, top - 1, 2), NET_EPARM);
    want("write, length 0x200001", wr(ap, 0, top + 1), NET_EPARM);
    want("read block at the end", (int)tdos_bdos(TDOS_CON_READ, top), NET_EPARM);
    want("write block above", (int)tdos_bdos(TDOS_CON_WRITE, 0x80000000u), NET_EPARM);
    want("read of 0 bytes", rd(ap, b, 0), 0);
    want("write of 0 bytes", wr(ap, top, 0), 0);
    want("release", ctl(2, ap), 0);
    want("read after release", rd(ap, b, 1), NET_EOWNER);
    netctl(2);
    ps("ARGS bad="); pd(nbad); ps("\r\n");
}

static void join(uint32_t ap) {
    for (;;) {
        int n = rd(ap, (uint32_t)buf, sizeof buf), i;
        if (n < 0 && n != CON_EWAIT) { ps("READ gave "); pd(n); break; }     /* EWAIT: being reset */
        for (i = 0; i < n; i++) pc((char)buf[i]);
        uint8_t c = (uint8_t)tdos_bdos(6, 0xFF);        /* a key, or 0 */
        if (c == 0x1D) break;
        while (c && ((n = wr(ap, (uint32_t)&c, 1)) == 0 || n == CON_EWAIT)) {}
        if (c && n < 0) { ps("WRITE gave "); pd(n); break; }
    }
}

static void echo(void)
{
    static const char hex[] = "0123456789ABCDEF";
    pc('[');
    /* function 2 expands tabs; to function 6, FD to FF are commands */
    for (uint32_t c = 0; c < 256; c++) tdos_bdos(c < 0xFD ? 6 : 2, c);
    pc(']');
    for (;;) {
        uint8_t c = (uint8_t)tdos_bdos(6, 0xFF);        /* 0 also for no key */
        if (c == 0) continue;
        if (c == 'Z') break;
        pc(hex[c >> 4]); pc(hex[c & 15]); pc(' ');
    }
    ps("DONE\r\n");
}

__attribute__((section(".text._start")))
void _start(void)
{
    uintptr_t a = 0x80;
    __asm__ ("" : "+r"(a));
    const volatile uint8_t *tail = (const volatile uint8_t *)a;
    char m = 0;
    uint32_t ap = 0;
    int r;
    for (int i = 1; i <= tail[0]; i++) {
        if (tail[i] >= '0' && tail[i] <= '9') ap = ap * 10u + tail[i] - '0';
        else if (tail[i] > ' ') m = (char)tail[i];
    }
    if (m == 'S') status(ap);
    else if (m == 'B') bad(ap);
    else if (m == 'E') echo();
    else if ((r = netctl(1)) != 0) { ps("NO INTERFACE "); pd(r); ps("\r\n"); }
    else if ((r = take(ap)) != 0) { ps("NO CONSOLE "); pd(r); ps("\r\n"); netctl(2); }
    else {
        ps("TAKEN "); pd((int32_t)ap); ps("\r\n");
        if (m == 0) { join(ap); ctl(2, ap); netctl(2); ps("\r\nRELEASED\r\n"); }
        else if (m == 'F') __asm__ volatile ("ud2");
        else if (m == 'H') { ps("WAITING\r\n"); for (;;) tdos_bdos(1, 0); }
    }
    tdos_bdos(0, 0);
    for (;;) {}
}
