/* telnet.c - the Telnet server of TCPIP.386.
 *
 * A connection asks for a user id and a password (users.c), gets a menu of the
 * APs that TCPIP.CFG allows and is then joined to the console of one of them
 * (INT 0x30 functions 245-247 of MON32). When the connection ends, the AP is
 * detached: it goes on, and we read its output and throw it away, until its user
 * or a privileged one connects to it again or gives it back to the machine's own
 * console with the menu's R command.
 *
 * Nothing here waits, except for the disk when the users are read. Input that an
 * AP does not take stays in the connection's receive buffer, which closes the TCP
 * window; output that the client does not take stays in the AP's console ring,
 * which holds up that AP's program.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tdos386.h"
#include "telnet.h"
#include "users.h"
#include "lwip/tcp.h"
#include "lwip/sys.h"

#define PORT        23
#define SESSIONS    12          /* connections at once; the APs that can be used are at most 10 */
#define CLAIM_MS    5000        /* the console driver should let go within a clock tick */
#define MENU_MS     120000      /* a connection that has chosen nothing must not keep its place */
#define LOGIN_MS    60000       /* from connecting until the login */
#define WRONG_MS    2000        /* from a wrong user id or password until the answer */
#define TRIES       3
#define CLOSE_MS    5000        /* for the client to take our last words */
#define NOTES       10          /* lines of each kind on our console in NOTES_MS */
#define NOTES_MS    60000

enum { IAC = 255, DONT = 254, DO = 253, WONT = 252, WILL = 251, SB = 250, AYT = 246, SE = 240 };
enum { OPT_ECHO = 1, OPT_SGA = 3 };

/* the parser: what the next byte is */
enum { P_DATA, P_IAC, P_OPTION, P_SUB, P_SUB_IAC };
/* a connection */
enum { S_FREE, S_ASK, S_CHECK, S_WRONG, S_MENU, S_CLAIM, S_JOINED, S_CLOSE };

struct session {
    int state;
    struct tcp_pcb *pcb;            /* NULL: lost, the session is still to be ended */
    bool gone;                      /* the other side has closed */
    int ap;                         /* S_CLAIM, S_JOINED */
    u32_t since;                    /* S_MENU: last key; S_CHECK, S_WRONG, S_CLAIM, S_CLOSE: start */
    ip_addr_t from;

    char user[USER_MAX + 1];        /* who has logged in; "" = nobody yet */
    bool privileged;
    char name[USER_MAX + 1];        /* as typed: for no one else to see */
    char password[USER_MAX + 1];
    bool second;                    /* the password is asked, not the user id */
    unsigned typed;                 /* characters typed, also those too many */
    bool bad;                       /* it cannot be right */
    const char *why;                /* S_WRONG: the answer */
    int tries;
    u32_t connected;

    uint8_t rx[TCP_WND];            /* as received; the TCP window is its free space */
    unsigned rx_at, rx_len;
    int parse;
    uint8_t verb;                   /* P_OPTION: DO, DONT, WILL or WONT */
    bool cr;                        /* the last character was CR: drop a LF or NUL */
    bool echo, sga, his_sga;        /* options that are on */

    uint8_t key[64];                /* input for the AP, Telnet removed */
    unsigned key_at, key_len;
    char line[8];                   /* the menu's input line */
    unsigned line_len;

    uint8_t reply[64];              /* our side of the negotiation */
    unsigned reply_len;
    uint8_t out[1200];              /* output, Telnet added, not yet given to TCP */
    unsigned out_at, out_len;
    bool out_cr;                    /* the last character sent was CR */
};

static struct session sessions[SESSIONS];
static struct tcp_pcb *listener;
static uint32_t allowed;            /* bit k = AP k */
static uint32_t ours;               /* bit k = we have claimed the console of AP k */
static char owner[TDOS_CON_MAX + 1][USER_MAX + 1];     /* whose session it is, while it is ours */
static unsigned n_accepted, n_refused, n_dropped, n_logins, n_wrong_id, n_wrong_password, n_nobody;
static u32_t slowest;              /* ms that reading the users took */
static bool ending;                 /* no new connections */

/* ---- the consoles of the APs --------------------------------------------- */

static tdos_con_t con;

static int console(uint32_t op, int ap)
{
    con.op = op;
    con.ap = (uint32_t)ap;
    return (int)tdos_bdos(TDOS_CON_CTL, (uint32_t)&con);
}

static int console_io(uint32_t function, int ap, void *buf, unsigned len)
{
    tdos_conio_t io = {0};
    io.ap = (uint32_t)ap;
    io.buf = (uint32_t)buf;
    io.len = len;
    return (int)tdos_bdos(function, (uint32_t)&io);
}

static struct session *user_of(int ap)
{
    for (struct session *s = sessions; s < sessions + SESSIONS; s++)
        if ((s->state == S_CLAIM || s->state == S_JOINED) && s->ap == ap) return s;
    return NULL;
}

static void give_back(int ap)
{
    console(2, ap);
    ours &= ~(1u << ap);
    owner[ap][0] = '\0';
}

/* ---- lines on our own console -------------------------------------------- */

/* Anyone who can connect can cause them, and printing takes time: only NOTES in
 * a minute, then one line with the number of the rest. They never have anything
 * that was typed, which could be a password or control characters. */
static struct notes {
    const char *what;
    u32_t start;
    unsigned shown, hidden;
} logins = { "logins", 0, 0, 0 }, failures = { "connections without a login", 0, 0, 0 };

static bool may_print(struct notes *n)
{
    if (n->hidden == 0 && sys_now() - n->start >= NOTES_MS) { n->start = sys_now(); n->shown = 0; }
    if (n->shown < NOTES) { n->shown++; return true; }
    n->hidden++;
    return false;
}

static void print_hidden(struct notes *n)
{
    if (n->hidden == 0 || sys_now() - n->start < NOTES_MS) return;
    printf("TCPIP: Telnet: %u more %s\n", n->hidden, n->what);
    n->hidden = n->shown = 0;
    n->start = sys_now();
}

/* ---- output -------------------------------------------------------------- */

/* Characters for the client. The caller has made sure that they fit: at most
 * two bytes each. */
static void put(struct session *s, const uint8_t *text, unsigned len)
{
    while (len--) {
        uint8_t c = *text++;
        if (s->out_cr && c != '\n') s->out[s->out_len++] = 0;       /* CR alone is CR NUL */
        s->out_cr = c == '\r';
        if (c == IAC) s->out[s->out_len++] = IAC;
        s->out[s->out_len++] = c;
    }
}

static void say(struct session *s, const char *text)
{
    unsigned len = strlen(text);
    if (s->out_len + 2 * len + 1 <= sizeof(s->out)) put(s, (const uint8_t *)text, len);
}

/* Give waiting output to TCP. True when all of it is gone. */
static bool flush(struct session *s)
{
    bool wrote = false;

    if (s->pcb == NULL) return false;
    for (;;) {
        const uint8_t *from;
        unsigned len, room = tcp_sndbuf(s->pcb);
        /* a reply goes between two pieces of output, never into one */
        bool reply = (s->out_at == 0 || s->out_at == s->out_len) && s->reply_len != 0;
        if (reply) { from = s->reply; len = s->reply_len; }
        else { from = s->out + s->out_at; len = s->out_len - s->out_at; }
        if (len == 0) break;
        if (len > room) len = reply ? 0 : room;
        if (len == 0 || tcp_write(s->pcb, from, (u16_t)len, TCP_WRITE_FLAG_COPY) != ERR_OK) break;
        wrote = true;
        if (reply) s->reply_len = 0;
        else if ((s->out_at += len) == s->out_len) s->out_at = s->out_len = 0;
    }
    if (wrote) tcp_output(s->pcb);
    return s->out_len == 0 && s->reply_len == 0;
}

/* ---- input --------------------------------------------------------------- */

static void reply(struct session *s, uint8_t verb, uint8_t option)
{
    s->reply[s->reply_len++] = IAC;
    s->reply[s->reply_len++] = verb;
    s->reply[s->reply_len++] = option;
}

/* An option is answered only when that changes something or refuses something
 * (RFC 1143), so that the two sides cannot answer each other for ever. */
static void negotiate(struct session *s, uint8_t verb, uint8_t option)
{
    bool *on = option == OPT_ECHO ? &s->echo : option == OPT_SGA ? &s->sga : NULL;

    switch (verb) {
    case DO:
        if (on == NULL) reply(s, WONT, option);
        else if (!*on) { *on = true; reply(s, WILL, option); }
        break;
    case DONT:
        if (on != NULL && *on) { *on = false; reply(s, WONT, option); }
        break;
    case WILL:
        if (option != OPT_SGA) reply(s, DONT, option);
        else if (!s->his_sga) { s->his_sga = true; reply(s, DO, option); }
        break;
    case WONT:
        if (option == OPT_SGA && s->his_sga) { s->his_sga = false; reply(s, DONT, option); }
        break;
    }
}

/* The next character that the user typed, or -1. Takes bytes from rx until
 * there is one. Stops while there is no room for a reply. */
static int next_key(struct session *s)
{
    while (s->rx_len != 0 && s->reply_len + 9 <= sizeof(s->reply)) {
        uint8_t c = s->rx[s->rx_at];
        s->rx[s->rx_at] = 0;                    /* it can be from a password */
        s->rx_at = (s->rx_at + 1) % sizeof(s->rx);
        s->rx_len--;
        if (s->pcb != NULL) tcp_recved(s->pcb, 1);

        switch (s->parse) {
        case P_DATA:
            if (c == IAC) { s->parse = P_IAC; break; }
            if (s->cr && (c == '\n' || c == 0)) { s->cr = false; break; }
            s->cr = c == '\r';
            return c;
        case P_SUB:
            if (c == IAC) s->parse = P_SUB_IAC;
            break;
        case P_SUB_IAC:
            if (c == IAC) { s->parse = P_SUB; break; }
            if (c == SE) { s->parse = P_DATA; break; }
            /* IAC SE is missing, this is the next command */
            /* fall through */
        case P_IAC:
            s->parse = P_DATA;
            if (c == IAC) { s->cr = false; return IAC; }
            if (c >= WILL && c <= DONT) { s->verb = c; s->parse = P_OPTION; }
            else if (c == SB) s->parse = P_SUB;
            else if (c == AYT) { memcpy(s->reply + s->reply_len, "\r\n[Yes]\r\n", 9); s->reply_len += 9; }
            break;
        case P_OPTION:
            s->parse = P_DATA;
            negotiate(s, s->verb, c);
            break;
        }
    }
    return -1;
}

/* ---- the menu ------------------------------------------------------------ */

static const char *condition(int ap)
{
    static char text[32];
    struct session *s = user_of(ap);

    if (s != NULL || (ours & 1u << ap)) {
        snprintf(text, sizeof(text), "%s%s", s ? "in use by " : "detached, ", s ? s->user : owner[ap]);
        return text;
    }
    console(0, ap);
    return !con.up ? "not running" : con.owner != 0 ? "used by another program" : "free";
}

static void menu(struct session *s)
{
    char text[64];

    say(s, "\r\n");
    for (int ap = 1; ap <= TDOS_CON_MAX; ap++) {
        if (!(allowed & 1u << ap)) continue;
        snprintf(text, sizeof(text), "  AP %-2d  %s\r\n", ap, condition(ap));
        say(s, text);
    }
    say(s, "\r\nNumber = connect to that AP, R number = give a detached AP back to the\r\n"
           "machine's own console, Q = quit: ");
}

static void closing(struct session *s, const char *why)
{
    say(s, why);
    s->since = sys_now();
    s->state = S_CLOSE;
}

static void to_menu(struct session *s, const char *why)
{
    s->state = S_MENU;
    s->since = sys_now();
    s->line_len = 0;
    say(s, why);
    menu(s);
}

/* The AP number at the end of the line, or 0 if it is not one of the menu */
static int which(const char *t)
{
    int ap = 0;
    while (*t == ' ') t++;
    if (*t == '\0') return 0;
    while (*t >= '0' && *t <= '9') ap = ap * 10 + (*t++ - '0');         /* 7 digits at most */
    while (*t == ' ') t++;
    return *t == '\0' && ap >= 1 && ap <= TDOS_CON_MAX && (allowed & 1u << ap) ? ap : 0;
}

static void choose(struct session *s)
{
    const char *t = s->line;
    char c;
    int ap, r;

    s->line[s->line_len] = '\0';
    while (*t == ' ') t++;
    c = (char)(*t & 0xDF);
    if (*t == '\0') { to_menu(s, ""); return; }
    if (c == 'Q' && t[1] == '\0') { closing(s, "\r\nBye\r\n"); return; }
    ap = which(c == 'R' ? t + 1 : t);
    if (ap == 0) { to_menu(s, "\r\nNot a choice.\r\n"); return; }
    if (user_of(ap) != NULL) { to_menu(s, "\r\nThat AP is in use.\r\n"); return; }
    if (c == 'R' && !(ours & 1u << ap)) { to_menu(s, "\r\nThat AP is not detached.\r\n"); return; }
    if ((ours & 1u << ap) && !s->privileged && strcmp(owner[ap], s->user) != 0) {
        to_menu(s, "\r\nThat session belongs to another user.\r\n");
        return;
    }
    if (c == 'R') {
        give_back(ap);
        to_menu(s, "\r\nGiven back.\r\n");
        return;
    }
    if (!(ours & 1u << ap)) {
        r = console(1, ap);
        if (r != 0) {
            to_menu(s, r == CON_EDOWN ? "\r\nThat AP is not running.\r\n" : "\r\nThat AP cannot be used now.\r\n");
            return;
        }
        ours |= 1u << ap;
        strcpy(owner[ap], s->user);             /* it stays theirs, also when a privileged user connects */
    }
    s->ap = ap;
    s->since = sys_now();
    s->state = S_CLAIM;
}

/* Keys for the menu. One line at a time, so that its output fits. */
static bool menu_keys(struct session *s)
{
    bool some = false;
    int c;

    while (s->state == S_MENU && s->out_len == 0 && (c = next_key(s)) >= 0) {
        uint8_t k = (uint8_t)c;
        some = true;
        s->since = sys_now();
        if (k == '\r' || k == '\n') { say(s, "\r\n"); choose(s); }
        else if ((k == 8 || k == 127) && s->line_len != 0) { s->line_len--; if (s->echo) say(s, "\b \b"); }
        else if (k >= ' ' && k < 127 && s->line_len < sizeof(s->line) - 1) {
            s->line[s->line_len++] = (char)k;
            if (s->echo) put(s, &k, 1);
        }
    }
    return some;
}

/* ---- the login ----------------------------------------------------------- */

static void ask(struct session *s, bool password)
{
    s->state = S_ASK;
    s->second = password;
    s->typed = 0;
    s->bad = false;
    say(s, password ? "Enter password: " : "Enter user id: ");
}

/* Keys for the two questions of LOGON. Input that comes early waits in rx. What is
 * too long or has a control character in it is wrong, not cut. */
static bool login_keys(struct session *s)
{
    char *to = s->second ? s->password : s->name;
    bool some = false, echo = s->echo && !s->second;
    int c;

    while (s->state == S_ASK && s->out_len == 0 && (c = next_key(s)) >= 0) {
        uint8_t k = (uint8_t)c;
        some = true;
        if (k == '\r' || k == '\n') {
            say(s, "\r\n");
            if (s->typed > USER_MAX) s->bad = true;
            else to[s->typed] = '\0';
            if (s->typed == 0 && !s->bad && !s->second) { ask(s, false); break; }
            s->since = sys_now();
            s->state = S_CHECK;
        } else if (k == 8 || k == 127) {
            if (s->typed == 0) continue;
            s->typed--;
            if (echo) say(s, "\b \b");
        } else if (k < ' ' || k > '~') s->bad = true;
        else {
            if (s->typed < USER_MAX) to[s->typed] = (char)k;
            s->typed++;
            if (echo) put(s, &k, 1);
        }
    }
    return some;
}

/* Check what the connection that has waited longest has typed. Everything stops
 * while the file is read, so that takes at most a tenth of the time, also when
 * someone tries passwords on all connections. If its drive is away a read takes
 * seconds; then there is one in half a minute. */
static bool check_one(void)
{
    static u32_t last, pause;
    struct session *s = NULL;
    u32_t now = sys_now(), took;
    int r;

    for (struct session *t = sessions; t < sessions + SESSIONS; t++)
        if (t->state == S_CHECK && t->pcb != NULL && !t->gone && (s == NULL || now - t->since > now - s->since)) s = t;
    if (s == NULL) return false;
    if (s->bad) r = s->second ? USERS_PASSWORD : USERS_UNKNOWN;
    else {
        if (now - last < pause) return false;
        r = users_check(s->name, s->second ? s->password : NULL, &s->privileged);
        last = sys_now();
        took = last - now;
        pause = took < 10 ? 100 : took > 3000 ? 30000 : took * 10;
        if (took > slowest) slowest = took;
    }
    memset(s->password, 0, sizeof(s->password));
    if (r == USERS_OK) {
        strcpy(s->user, s->name);
        n_logins++;
        if (may_print(&logins)) printf("TCPIP: Telnet: %s logged on from %s\n", s->user, ipaddr_ntoa(&s->from));
        to_menu(s, "");
    } else if (r == USERS_PASSWORD && !s->second) ask(s, true);
    else {
        if (r == USERS_PASSWORD) { s->why = "Incorrect password\r\n"; n_wrong_password++; }
        else {
            s->why = r == USERS_UNKNOWN ? "Invalid user id\r\n" : "Unable to log on\r\n";
            s->second = false;                  /* also when the user has just been taken out */
            if (r == USERS_UNKNOWN) n_wrong_id++;
        }
        s->state = S_WRONG;
    }
    return true;
}

/* ---- the connected AP ---------------------------------------------------- */

static bool join(struct session *s)
{
    static uint8_t buf[255];
    bool some = false;
    int n;

    /* its output, if TCP has taken all we had: twice 255 fit into out */
    if (s->pcb != NULL && s->out_len == 0) {
        n = console_io(TDOS_CON_READ, s->ap, buf, sizeof(buf));
        if (n > 0) { put(s, buf, (unsigned)n); some = true; }
    }
    /* our input */
    for (;;) {
        int c;
        if (s->key_at == s->key_len) s->key_at = s->key_len = 0;
        while (s->key_len < sizeof(s->key) && (c = next_key(s)) >= 0) s->key[s->key_len++] = (uint8_t)c;
        if (s->key_at == s->key_len) break;
        n = console_io(TDOS_CON_WRITE, s->ap, s->key + s->key_at, s->key_len - s->key_at);
        if (n <= 0) break;
        s->key_at += (unsigned)n;
        some = true;
    }
    return some;
}

/* ---- TCP ----------------------------------------------------------------- */

static err_t on_receive(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err)
{
    struct session *s = arg;
    (void)pcb; (void)err;

    if (p == NULL) { s->gone = true; return ERR_OK; }
    /* It fits: TCP takes no more than its window, which is what rx has free */
    for (struct pbuf *q = p; q != NULL; q = q->next)
        for (unsigned i = 0; i < q->len && s->rx_len < sizeof(s->rx); i++)
            s->rx[(s->rx_at + s->rx_len++) % sizeof(s->rx)] = ((uint8_t *)q->payload)[i];
    for (struct pbuf *q = p; q != NULL; q = q->next) memset(q->payload, 0, q->len);     /* a password? */
    pbuf_free(p);
    return ERR_OK;
}

/* reset, or keepalive or retransmission gave up: the pcb is gone already */
static void on_error(void *arg, err_t err)
{
    struct session *s = arg;
    (void)err;
    s->pcb = NULL;
    n_dropped++;
}

static err_t on_accept(void *arg, struct tcp_pcb *pcb, err_t err)
{
    static const char full[] = "\r\nAll connections are in use. Try again later.\r\n";
    struct session *s = sessions;
    (void)arg;

    if (err != ERR_OK || pcb == NULL) return ERR_VAL;
    while (s < sessions + SESSIONS && s->state != S_FREE) s++;
    if (s == sessions + SESSIONS || ending) {
        n_refused++;
        tcp_write(pcb, full, sizeof(full) - 1, 0);
        if (tcp_close(pcb) == ERR_OK) return ERR_OK;
        tcp_abort(pcb);
        return ERR_ABRT;
    }
    n_accepted++;
    memset(s, 0, sizeof(*s));
    s->pcb = pcb;
    ip_addr_copy(s->from, pcb->remote_ip);
    s->connected = sys_now();
    tcp_arg(pcb, s);
    tcp_recv(pcb, on_receive);
    tcp_err(pcb, on_error);
    tcp_nagle_disable(pcb);
    ip_set_option(pcb, SOF_KEEPALIVE);
    pcb->keep_idle = 60000;                 /* a dead client is noticed in two minutes */
    pcb->keep_intvl = 10000;
    pcb->keep_cnt = 6;
    s->echo = s->sga = true;
    reply(s, WILL, OPT_ECHO);
    reply(s, WILL, OPT_SGA);
    say(s, "\r\nSystem log on\r\n");
    ask(s, false);
    return ERR_OK;
}

/* End a session. What it had claimed stays ours: detached. */
static void end(struct session *s)
{
    if (s->pcb != NULL) {
        tcp_arg(s->pcb, NULL);
        tcp_recv(s->pcb, NULL);
        tcp_err(s->pcb, NULL);
        /* with unread input tcp_close would reset it and lose our last words */
        if (s->rx_len != 0) tcp_recved(s->pcb, (u16_t)s->rx_len);
        if (tcp_close(s->pcb) != ERR_OK) tcp_abort(s->pcb);
    }
    if (s->user[0] == '\0' && !ending) {
        n_nobody++;
        if (may_print(&failures))
            printf("TCPIP: Telnet: no login from %s, %d wrong\n", ipaddr_ntoa(&s->from), s->tries);
    }
    memset(s, 0, sizeof(*s));                   /* S_FREE, and nothing left of what was typed */
}

/* -------------------------------------------------------------------------- */

static bool serve(struct session *s)
{
    bool some = false;
    int r;

    if (s->pcb == NULL || s->gone) { end(s); return true; }
    flush(s);
    if (s->state < S_MENU && sys_now() - s->connected > LOGIN_MS) closing(s, "\r\nNo login in time, closing.\r\n");
    switch (s->state) {
    case S_ASK:
        some = login_keys(s);
        break;
    case S_WRONG:
        if (sys_now() - s->since < WRONG_MS) break;
        if (++s->tries == TRIES) closing(s, s->why);
        else { say(s, s->why); ask(s, s->second); }
        some = true;
        break;
    case S_MENU:
        some = menu_keys(s);
        if (s->state == S_MENU && sys_now() - s->since > MENU_MS && s->out_len == 0)
            closing(s, "\r\nNothing chosen, closing.\r\n");
        break;
    case S_CLAIM:
        r = console(0, s->ap);
        if (r == 0 && con.ready) {
            char text[80];
            snprintf(text, sizeof(text), "\r\nConnected to AP %d. Closing the connection detaches it.\r\n", s->ap);
            say(s, text);
            s->state = S_JOINED;
        } else if (r != 0 || sys_now() - s->since > CLAIM_MS) {
            give_back(s->ap);
            to_menu(s, "\r\nThe machine's console does not let go of that AP.\r\n");
        }
        some = true;
        break;
    case S_JOINED:
        some = join(s);
        break;
    case S_CLOSE:
        if (s->out_len == 0 || sys_now() - s->since > CLOSE_MS) { end(s); return true; }
        break;
    }
    flush(s);
    return some;
}

bool telnet_poll(void)
{
    static uint8_t away[256];
    bool some = false;

    if (listener == NULL) return false;
    for (struct session *s = sessions; s < sessions + SESSIONS; s++)
        if (s->state != S_FREE && serve(s)) some = true;
    if (check_one()) some = true;
    print_hidden(&logins);
    print_hidden(&failures);
    for (int ap = 1; ap <= TDOS_CON_MAX; ap++)      /* detached: let their programs go on */
        if ((ours & 1u << ap) && user_of(ap) == NULL && console_io(TDOS_CON_READ, ap, away, sizeof(away)) > 0)
            some = true;
    return some;
}

bool telnet_start(uint32_t aps)
{
    struct tcp_pcb *pcb = tcp_new();

    allowed = aps;
    if (pcb == NULL || tcp_bind(pcb, IP_ADDR_ANY, PORT) != ERR_OK) return false;
    listener = tcp_listen_with_backlog(pcb, 4);
    if (listener == NULL) return false;
    tcp_accept(listener, on_accept);
    return true;
}

void telnet_counts(void)
{
    if (listener == NULL) return;
    printf("TCPIP: Telnet connections %u, refused %u, lost %u\n", n_accepted, n_refused, n_dropped);
    printf("TCPIP: Telnet logins %u, wrong user ids %u, wrong passwords %u, connections without a login %u, slowest check %u ms\n",
           n_logins, n_wrong_id, n_wrong_password, n_nobody, (unsigned)slowest);
    for (int ap = 1; ap <= TDOS_CON_MAX; ap++) {
        struct session *s = user_of(ap);
        if (!(allowed & 1u << ap)) continue;
        printf("TCPIP: AP %d %s%s%s\n", ap, condition(ap), s ? " from " : "",
               s ? ipaddr_ntoa(&s->from) : "");
    }
}

void telnet_stop(void)
{
    if (listener == NULL) return;
    ending = true;
    for (struct session *s = sessions; s < sessions + SESSIONS; s++) {
        if (s->state == S_FREE) continue;
        if (s->out_len == 0) say(s, "\r\nTCPIP.386 is ending.\r\n");
        flush(s);
        end(s);
    }
    for (int ap = 1; ap <= TDOS_CON_MAX; ap++) if (ours & 1u << ap) give_back(ap);
    tcp_close(listener);
    listener = NULL;
}
