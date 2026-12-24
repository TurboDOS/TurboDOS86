/* agent.c - the QEMU guest agent of TCPIP.386: the port, and the end of the machine.
 *
 * Proxmox ("agent: enabled=1,type=isa") gives the machine one more COM port and sends a
 * line for each command, see qga.c. The port is a comm channel of the master (COMPC,
 * T-functions 34 to 40). The master also switches the machine off (PWRPC, the module
 * PCPOWER of T-function 41). It can do that only on QEMU, and only there does the agent
 * use a port: on a real PC a modem or a printer may be connected to it.
 *
 * Each call to the master takes about 0.1 ms. So nobody asks for input more than once in
 * a clock tick until a line has begun, and little is done in one turn.
 */
#include <stdio.h>
#include <string.h>

#include "agent.h"
#include "qga.h"
#include "tdos386.h"
#include "lwip/sys.h"

#define TURN_OUT    16          /* characters in one turn of the main loop: the FIFO */
#define TURN_IN     64
#define STUCK_MS    5000        /* the host does not read: forget the rest of the answer */
#define PAUSE_MS    2000        /* a line that stops for so long will not go on: its host has gone */
#define BAUD_19200  15          /* QEMU ignores it */

enum { P_CAN, P_OFF, P_RESTART };       /* PCPOWER */

static int port;                        /* 1 to 4: COM1 to COM4, 0 = no AGENT line */
static bool on;
static struct qga qga;
static char line[QGA_LINE];
static unsigned line_len;
static bool too_long;                   /* skip the rest of this line */
static char out[QGA_ANSWER];
static unsigned out_at, out_len;
static u32_t looked;                    /* when nothing was there */
static u32_t came;                      /* when the last character came in */
static u32_t moved;                     /* when the last character went out */
static unsigned n_stuck;

static uint32_t comm(uint32_t function, uint8_t v)
{
    return tdos_comm(function, (uint8_t)(COMM_REMOTE | (port - 1)), v);
}

/* A function of PCPOWER on the master. 0 = it is done, or it can be */
static unsigned power(unsigned function)
{
    static uint8_t block[128];
    static tdos_usrfn_t fn;
    unsigned base;

    memset(&fn, 0, sizeof(fn));
    memset(block, 0, sizeof(block));
    memcpy(block, "PCPOWER ", 8);
    fn.route_ch = TDOS_ROUTE_SERVER;
    fn.buf_ptr = (uint32_t)block;
    base = (unsigned)(tdos_bdos(TDOS_USER_FUNC, (uint32_t)&fn) & 0xFFu);
    if (base == 0 || base == 0xFF) return 0xFF;     /* a master without it */
    fn.func_bl = (uint8_t)(base + function);
    return (unsigned)(tdos_bdos(TDOS_USER_FUNC, (uint32_t)&fn) & 0xFFu);
}

bool agent_port(const char *name)
{
    if (strncasecmp(name, "COM", 3) != 0 || name[3] < '1' || name[3] > '4' || name[4] != '\0') return false;
    port = name[3] - '0';
    return true;
}

void agent_start(const uint8_t mac[6], const ip4_addr_t *address, const ip4_addr_t *mask)
{
    if (port == 0) return;
    if (power(P_CAN) != 0) {
        printf("TCPIP: AGENT is only for virtual machines of QEMU, left off\n");
        return;
    }
    if (comm(COMM_GETRATE, 0) == 0xFF) {
        printf("TCPIP: the agent is OFF: there is no COM%d, or it is the console\n", port);
        return;
    }
    comm(COMM_SETRATE, BAUD_19200);
    comm(COMM_SETMODEM, 0xC0);
    memcpy(qga.mac, mac, 6);
    ip4addr_ntoa_r(address, qga.address, sizeof(qga.address));
    for (u32_t m = lwip_ntohl(ip4_addr_get_u32(mask)); m != 0; m <<= 1) qga.prefix++;
    on = true;
    printf("TCPIP: QEMU guest agent on COM%d\n", port);
}

/* True: something went out */
static bool send(void)
{
    unsigned n = 0;

    while (out_at < out_len && n < TURN_OUT && (comm(COMM_GETMODEM, 0) & COMM_ROOM)) {
        comm(COMM_OUT, (uint8_t)out[out_at++]);
        n++;
    }
    if (n) moved = sys_now();
    else if (out_at < out_len && sys_now() - moved > STUCK_MS) { out_at = out_len = 0; n_stuck++; }
    return n != 0;
}

static void take(uint8_t c)
{
    if (c == 0xFF) { line_len = 0; too_long = false; return; }      /* the host starts anew */
    if (c != '\n') {
        /* a NUL would hide what follows: make it something that JSON does not have */
        if (line_len < sizeof(line) - 1) line[line_len++] = c ? (char)c : '\x01';
        else too_long = true;
        return;
    }
    line[line_len] = '\0';
    out_at = 0;
    out_len = too_long ? qga_too_long(&qga, out) : qga_request(&qga, line, out);
    moved = sys_now();
    line_len = 0;
    too_long = false;
}

bool agent_poll(void)
{
    unsigned n = 0;

    if (!on || qga.then != QGA_STAY) return false;
    if (out_at < out_len) return send();            /* one answer after the other */
    if (line_len == 0 && !too_long && sys_now() == looked) return false;
    while (n < TURN_IN && out_at == out_len && qga.then == QGA_STAY && comm(COMM_STATUS, 0) == 0xFF) {
        take((uint8_t)comm(COMM_IN, 0));
        n++;
    }
    if (n != 0) came = sys_now();
    else {
        looked = sys_now();
        if (looked - came > PAUSE_MS) { line_len = 0; too_long = false; }
    }
    return n != 0;
}

bool agent_stops_machine(void)
{
    if (qga.then == QGA_STAY) return false;
    printf("TCPIP: the host asks to %s this machine\n", qga.then == QGA_RESTART ? "restart" : "switch off");
    return true;
}

void agent_counts(void)
{
    if (on) printf("TCPIP: agent requests %u, errors %u, answers not read %u\n", qga.requests, qga.errors, n_stuck);
}

void agent_stop_machine(void)
{
    power(qga.then == QGA_RESTART ? P_RESTART : P_OFF);
    printf("TCPIP: the machine is still running. Files are closed, so it can be switched off.\n");
}
