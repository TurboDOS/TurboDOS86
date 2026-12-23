/* telnet.c - the Telnet server of TCPIP.386.
 *
 * A connection asks for a user id and a password; what follows is in session.c. Here is
 * the protocol: options, the bytes that mean something else, and TCP. Input that is not
 * wanted yet stays in the connection's receive buffer, which closes the TCP window.
 */
#include <stdio.h>
#include <string.h>

#include "session.h"
#include "telnet.h"
#include "lwip/tcp.h"
#include "lwip/sys.h"

#define PORT        23
#define SESSIONS    12          /* connections at once; the APs that can be used are at most 10 */

enum { IAC = 255, DONT = 254, DO = 253, WONT = 252, WILL = 251, SB = 250, AYT = 246, SE = 240 };
enum { OPT_ECHO = 1, OPT_SGA = 3 };

/* the parser: what the next byte is */
enum { P_DATA, P_IAC, P_OPTION, P_SUB, P_SUB_IAC };

/* a connection */
struct telnet {
    struct session s;               /* must be the first */
    struct tcp_pcb *pcb;            /* NULL: lost, the session is still to be ended */
    unsigned typed;                 /* characters typed at a question, also those too many */

    uint8_t rx[TCP_WND];            /* as received; the TCP window is its free space */
    unsigned rx_at, rx_len;
    int parse;
    uint8_t verb;                   /* P_OPTION: DO, DONT, WILL or WONT */
    bool cr;                        /* the last character was CR: drop a LF or NUL */
    bool sga, his_sga;              /* options that are on; s.echo is one too */

    uint8_t reply[64];              /* our side of the negotiation */
    unsigned reply_len;
    uint8_t out[SESSION_OUT];       /* output, Telnet added, not yet given to TCP */
    unsigned out_at, out_len;
    bool out_cr;                    /* the last character sent was CR */
};

static struct telnet connections[SESSIONS];
static struct tcp_pcb *listener;
static unsigned n_accepted, n_refused, n_dropped;
static bool ending;                 /* no new connections */

/* ---- output -------------------------------------------------------------- */

/* Each character can need two, and a CR of the time before a NUL */
static void put(struct session *s, const uint8_t *text, unsigned len)
{
    struct telnet *t = (struct telnet *)s;

    if (t->out_len + 2 * len + 1 > sizeof(t->out)) return;
    while (len--) {
        uint8_t c = *text++;
        if (t->out_cr && c != '\n') t->out[t->out_len++] = 0;       /* CR alone is CR NUL */
        t->out_cr = c == '\r';
        if (c == IAC) t->out[t->out_len++] = IAC;
        t->out[t->out_len++] = c;
    }
}

static bool idle(struct session *s) { return ((struct telnet *)s)->out_len == 0; }

/* Give waiting output to TCP. True when all of it is gone. */
static bool flush(struct telnet *t)
{
    bool wrote = false;

    if (t->pcb == NULL) return false;
    for (;;) {
        const uint8_t *from;
        unsigned len, room = tcp_sndbuf(t->pcb);
        /* a reply goes between two pieces of output, never into one */
        bool reply = (t->out_at == 0 || t->out_at == t->out_len) && t->reply_len != 0;
        if (reply) { from = t->reply; len = t->reply_len; }
        else { from = t->out + t->out_at; len = t->out_len - t->out_at; }
        if (len == 0) break;
        if (len > room) len = reply ? 0 : room;
        if (len == 0 || tcp_write(t->pcb, from, (u16_t)len, TCP_WRITE_FLAG_COPY) != ERR_OK) break;
        wrote = true;
        if (reply) t->reply_len = 0;
        else if ((t->out_at += len) == t->out_len) t->out_at = t->out_len = 0;
    }
    if (wrote) tcp_output(t->pcb);
    return t->out_len == 0 && t->reply_len == 0;
}

/* ---- input --------------------------------------------------------------- */

static void reply(struct telnet *t, uint8_t verb, uint8_t option)
{
    t->reply[t->reply_len++] = IAC;
    t->reply[t->reply_len++] = verb;
    t->reply[t->reply_len++] = option;
}

/* An option is answered only when that changes something or refuses something
 * (RFC 1143), so that the two sides cannot answer each other for ever. */
static void negotiate(struct telnet *t, uint8_t verb, uint8_t option)
{
    bool *on = option == OPT_ECHO ? &t->s.echo : option == OPT_SGA ? &t->sga : NULL;

    switch (verb) {
    case DO:
        if (on == NULL) reply(t, WONT, option);
        else if (!*on) { *on = true; reply(t, WILL, option); }
        break;
    case DONT:
        if (on != NULL && *on) { *on = false; reply(t, WONT, option); }
        break;
    case WILL:
        if (option != OPT_SGA) reply(t, DONT, option);
        else if (!t->his_sga) { t->his_sga = true; reply(t, DO, option); }
        break;
    case WONT:
        if (option == OPT_SGA && t->his_sga) { t->his_sga = false; reply(t, DONT, option); }
        break;
    }
}

/* The next character that the user typed, or -1. Takes bytes from rx until
 * there is one. Stops while there is no room for a reply. */
static int next_key(struct session *s)
{
    struct telnet *t = (struct telnet *)s;

    while (t->rx_len != 0 && t->reply_len + 9 <= sizeof(t->reply)) {
        uint8_t c = t->rx[t->rx_at];
        t->rx[t->rx_at] = 0;                    /* it can be from a password */
        t->rx_at = (t->rx_at + 1) % sizeof(t->rx);
        t->rx_len--;
        if (t->pcb != NULL) tcp_recved(t->pcb, 1);

        switch (t->parse) {
        case P_DATA:
            if (c == IAC) { t->parse = P_IAC; break; }
            if (t->cr && (c == '\n' || c == 0)) { t->cr = false; break; }
            t->cr = c == '\r';
            return c;
        case P_SUB:
            if (c == IAC) t->parse = P_SUB_IAC;
            break;
        case P_SUB_IAC:
            if (c == IAC) { t->parse = P_SUB; break; }
            if (c == SE) { t->parse = P_DATA; break; }
            /* IAC SE is missing, this is the next command */
            /* fall through */
        case P_IAC:
            t->parse = P_DATA;
            if (c == IAC) { t->cr = false; return IAC; }
            if (c >= WILL && c <= DONT) { t->verb = c; t->parse = P_OPTION; }
            else if (c == SB) t->parse = P_SUB;
            else if (c == AYT) { memcpy(t->reply + t->reply_len, "\r\n[Yes]\r\n", 9); t->reply_len += 9; }
            break;
        case P_OPTION:
            t->parse = P_DATA;
            negotiate(t, t->verb, c);
            break;
        }
    }
    return -1;
}

/* ---- the login ----------------------------------------------------------- */

static void question(struct session *s, bool password)
{
    s->state = S_ASK;
    s->second = password;
    s->bad = false;
    ((struct telnet *)s)->typed = 0;
    session_say(s, password ? "Enter password: " : "Enter user id: ");
}

/* Keys for the two questions of LOGON. Input that comes early waits in rx. What is
 * too long or has a control character in it is wrong, not cut. */
static bool ask(struct session *s)
{
    struct telnet *t = (struct telnet *)s;
    char *to = s->second ? s->password : s->name;
    bool some = false, echo = s->echo && !s->second;
    int c;

    while (s->state == S_ASK && idle(s) && (c = next_key(s)) >= 0) {
        uint8_t k = (uint8_t)c;
        some = true;
        if (k == '\r' || k == '\n') {
            session_say(s, "\r\n");
            if (t->typed > USER_MAX) s->bad = true;
            else to[t->typed] = '\0';
            if (t->typed == 0 && !s->bad && !s->second) { question(s, false); break; }
            s->since = sys_now();
            s->state = S_CHECK;
        } else if (k == 8 || k == 127) {
            if (t->typed == 0) continue;
            t->typed--;
            if (echo) session_say(s, "\b \b");
        } else if (k < ' ' || k > '~') s->bad = true;
        else {
            if (t->typed < USER_MAX) to[t->typed] = (char)k;
            t->typed++;
            if (echo) put(s, &k, 1);
        }
    }
    return some;
}

static void password(struct session *s) { question(s, true); }

/* After a user id that is not right, and if the user has just been taken out, ask for
 * the user id again */
static void wrong(struct session *s, bool last)
{
    const char *why = s->result == USERS_PASSWORD ? "Incorrect password\r\n"
                    : s->result == USERS_UNKNOWN ? "Invalid user id\r\n" : "Unable to log on\r\n";

    if (last) session_close(s, why);
    else { session_say(s, why); question(s, s->result == USERS_PASSWORD); }
}

static struct server server = {
    .name = "Telnet", .put = put, .idle = idle, .key = next_key, .ask = ask, .password = password,
    .welcome = session_menu, .wrong = wrong,
    .logins = { "Telnet", "logins", 0, 0, 0 },
    .failures = { "Telnet", "connections without a login", 0, 0, 0 }
};

/* ---- TCP ----------------------------------------------------------------- */

static err_t on_receive(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err)
{
    struct telnet *t = arg;
    (void)pcb; (void)err;

    if (p == NULL) { t->s.lost = true; return ERR_OK; }
    /* It fits: TCP takes no more than its window, which is what rx has free */
    for (struct pbuf *q = p; q != NULL; q = q->next)
        for (unsigned i = 0; i < q->len && t->rx_len < sizeof(t->rx); i++)
            t->rx[(t->rx_at + t->rx_len++) % sizeof(t->rx)] = ((uint8_t *)q->payload)[i];
    for (struct pbuf *q = p; q != NULL; q = q->next) memset(q->payload, 0, q->len);     /* a password? */
    pbuf_free(p);
    return ERR_OK;
}

/* reset, or keepalive or retransmission gave up: the pcb is gone already */
static void on_error(void *arg, err_t err)
{
    struct telnet *t = arg;
    (void)err;
    t->pcb = NULL;
    t->s.lost = true;
    n_dropped++;
}

static err_t on_accept(void *arg, struct tcp_pcb *pcb, err_t err)
{
    static const char full[] = "\r\nAll connections are in use. Try again later.\r\n";
    struct telnet *t = connections;
    (void)arg;

    if (err != ERR_OK || pcb == NULL) return ERR_VAL;
    while (t < connections + SESSIONS && t->s.state != S_FREE) t++;
    if (t == connections + SESSIONS || ending) {
        n_refused++;
        tcp_write(pcb, full, sizeof(full) - 1, 0);
        if (tcp_close(pcb) == ERR_OK) return ERR_OK;
        tcp_abort(pcb);
        return ERR_ABRT;
    }
    n_accepted++;
    memset(t, 0, sizeof(*t));
    t->pcb = pcb;
    session_begin(&t->s, &server, &pcb->remote_ip);
    tcp_arg(pcb, t);
    tcp_recv(pcb, on_receive);
    tcp_err(pcb, on_error);
    tcp_nagle_disable(pcb);
    ip_set_option(pcb, SOF_KEEPALIVE);
    pcb->keep_idle = 60000;                 /* a dead client is noticed in two minutes */
    pcb->keep_intvl = 10000;
    pcb->keep_cnt = 6;
    t->s.echo = t->sga = true;
    reply(t, WILL, OPT_ECHO);
    reply(t, WILL, OPT_SGA);
    session_say(&t->s, "\r\nSystem log on\r\n");
    question(&t->s, false);
    return ERR_OK;
}

/* What it had claimed stays ours: detached */
static void end(struct telnet *t)
{
    if (t->pcb != NULL) {
        tcp_arg(t->pcb, NULL);
        tcp_recv(t->pcb, NULL);
        tcp_err(t->pcb, NULL);
        /* with unread input tcp_close would reset it and lose our last words */
        if (t->rx_len != 0) tcp_recved(t->pcb, (u16_t)t->rx_len);
        if (tcp_close(t->pcb) != ERR_OK) tcp_abort(t->pcb);
    }
    session_end(&t->s, ending);
    memset(t, 0, sizeof(*t));                   /* nothing left of what was typed */
}

/* -------------------------------------------------------------------------- */

static bool serve(struct telnet *t)
{
    bool some;

    if (t->s.lost) { end(t); return true; }
    flush(t);
    some = session_serve(&t->s);
    if (t->s.state == S_CLOSE && (idle(&t->s) || session_close_late(&t->s))) { end(t); return true; }
    flush(t);
    return some;
}

bool telnet_poll(void)
{
    bool some = false;

    if (listener == NULL) return false;
    for (struct telnet *t = connections; t < connections + SESSIONS; t++)
        if (t->s.state != S_FREE && serve(t)) some = true;
    notes_poll(&server.logins);
    notes_poll(&server.failures);
    return some;
}

bool telnet_start(uint32_t aps)
{
    struct tcp_pcb *pcb = tcp_new();

    server.aps = aps;
    if (pcb == NULL || tcp_bind(pcb, IP_ADDR_ANY, PORT) != ERR_OK) return false;
    /* lwIP drops a request for a connection when so many others are not complete yet, and
     * the client comes back only after seconds */
    listener = tcp_listen_with_backlog(pcb, SESSIONS);
    if (listener == NULL) return false;
    tcp_accept(listener, on_accept);
    return true;
}

void telnet_counts(void)
{
    if (listener == NULL) return;
    printf("TCPIP: Telnet connections %u, refused %u, lost %u\n", n_accepted, n_refused, n_dropped);
    session_counts(&server);
}

void telnet_stop(void)
{
    if (listener == NULL) return;
    ending = true;
    for (struct telnet *t = connections; t < connections + SESSIONS; t++) {
        if (t->s.state == S_FREE) continue;
        if (idle(&t->s)) session_say(&t->s, "\r\nTCPIP.386 is ending.\r\n");
        flush(t);
        end(t);
    }
    tcp_close(listener);
    listener = NULL;
}
