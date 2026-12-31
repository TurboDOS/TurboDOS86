/* session.c - the sessions of TCPIP.386: login, menu and the consoles of the APs.
 *
 * A connection logs in (users.c), gets a menu of the APs that the config file allows
 * its server and is then joined to the console of one of them (INT 0x30 functions
 * 245-247 of MON32). When the connection ends, the AP is detached: it goes on, and we
 * read its output and throw it away, until its user or a privileged one connects to it
 * again, with this server or another one, or gives it back to the machine's own console
 * with the menu's R command.
 *
 * ^S D closes the connection from the keyboard. The ^S goes to the AP at once, as every
 * key does: it is the attention request of TurboDOS, and the D would be one of the
 * answers to it. So the AP gets a ^Q after it, or its program would stand still. ^S and
 * ^Q stand here for the two keys of session_attention(): we cannot see which ones the
 * system of the AP has.
 *
 * Nothing here waits, except for the disk when the users are read. Input that an AP
 * does not take stays with the server, which stops the client; output that the client
 * does not take stays in the AP's console ring, which holds up that AP's program.
 */
#include <stdio.h>
#include <string.h>

#include "session.h"
#include "lwip/sys.h"

#define CLAIM_MS    5000        /* the console driver should let go within a clock tick */
#define MENU_MS     120000      /* a connection that has chosen nothing must not keep its place */
#define LOGIN_MS    60000       /* from connecting until the login, or until the menu */
#define WRONG_MS    2000        /* from a wrong user id or password until the answer */
#define CLOSE_MS    5000        /* for the client to take our last words */

static uint8_t atnchr = 0x13, reschr = 0x11;            /* ^S ^Q; atnchr 0 = no key disconnects */
static struct session *all;         /* of all servers */
static uint32_t ours;               /* bit k = we have claimed the console of AP k */
static uint32_t commands;           /* and of these: it is for a command, see exec.c */
static uint32_t resume;             /* and its program is still to get ^S ^Q, see detach() */
static char owner[TDOS_CON_MAX + 1][USER_MAX + 1];     /* whose session it is, while it is ours */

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
    for (struct session *s = all; s != NULL; s = s->next)
        if ((s->state == S_CLAIM || s->state == S_JOINED) && s->ap == ap) return s;
    return NULL;
}

static void give_back(int ap)
{
    console(2, ap);
    ours &= ~(1u << ap);
    commands &= ~(1u << ap);
    resume &= ~(1u << ap);
    owner[ap][0] = '\0';
}

/* ---- the menu ------------------------------------------------------------ */

void session_say(struct session *s, const char *text)
{
    s->server->put(s, (const uint8_t *)text, strlen(text));
}

static const char *condition(int ap)
{
    static char text[32];
    struct session *s = user_of(ap);

    if (commands & 1u << ap) {
        snprintf(text, sizeof(text), "runs a command of %s", owner[ap]);
        return text;
    }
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

    session_say(s, "\r\n");
    for (int ap = 1; ap <= TDOS_CON_MAX; ap++) {
        if (!(s->server->aps & 1u << ap)) continue;
        snprintf(text, sizeof(text), "  AP %-2d  %s\r\n", ap, condition(ap));
        session_say(s, text);
    }
    session_say(s, "\r\nNumber = connect to that AP, R number = give a detached AP back to the\r\n"
                   "machine's own console, Q = quit: ");
}

void session_close(struct session *s, const char *why)
{
    session_say(s, why);
    s->since = sys_now();
    s->state = S_CLOSE;
}

bool session_close_late(const struct session *s)
{
    return sys_now() - s->since > CLOSE_MS;
}

static void to_menu(struct session *s, const char *why)
{
    s->state = S_MENU;
    s->since = sys_now();
    s->line_len = 0;
    session_say(s, why);
    menu(s);
}

void session_menu(struct session *s) { to_menu(s, ""); }

/* The AP number at the end of the line, or 0 if it is not one of the menu */
static int which(const struct session *s, const char *t)
{
    int ap = 0;
    while (*t == ' ') t++;
    if (*t == '\0') return 0;
    while (*t >= '0' && *t <= '9') ap = ap * 10 + (*t++ - '0');         /* 7 digits at most */
    while (*t == ' ') t++;
    return *t == '\0' && ap >= 1 && ap <= TDOS_CON_MAX && (s->server->aps & 1u << ap) ? ap : 0;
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
    if (c == 'Q' && t[1] == '\0') { session_close(s, "\r\nBye\r\n"); return; }
    ap = which(s, c == 'R' ? t + 1 : t);
    if (ap == 0) { to_menu(s, "\r\nNot a choice.\r\n"); return; }
    if (user_of(ap) != NULL || (commands & 1u << ap)) { to_menu(s, "\r\nThat AP is in use.\r\n"); return; }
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

    while (s->state == S_MENU && s->server->idle(s) && (c = s->server->key(s)) >= 0) {
        uint8_t k = (uint8_t)c;
        some = true;
        s->since = sys_now();
        if (k == '\r' || k == '\n') { session_say(s, "\r\n"); choose(s); }
        else if ((k == 8 || k == 127) && s->line_len != 0) { s->line_len--; if (s->echo) session_say(s, "\b \b"); }
        else if (k >= ' ' && k < 127 && s->line_len < sizeof(s->line) - 1) {
            s->line[s->line_len++] = (char)k;
            if (s->echo) s->server->put(s, &k, 1);
        }
    }
    return some;
}

/* ---- the login ----------------------------------------------------------- */

void session_welcome(struct session *s)
{
    struct server *v = s->server;

    strcpy(s->user, s->name);
    v->n_logins++;
    if (notes_may_print(&v->logins)) printf("TCPIP: %s: %s logged on from %s\n", v->name, s->user, ipaddr_ntoa(&s->from));
    v->welcome(s);
}

/* Check what the connection that has waited longest has typed */
static bool check_one(void)
{
    struct session *s = NULL;
    struct server *v;
    u32_t now = sys_now();
    int r;

    for (struct session *t = all; t != NULL; t = t->next)
        if (t->state == S_CHECK && !t->lost && (s == NULL || now - t->since > now - s->since)) s = t;
    if (s == NULL) return false;
    v = s->server;
#ifdef TCPIPS
    if (s->public_key != NULL) {
        r = s->bad ? USERS_KEY : users_login_key(s->name, s->public_key, &s->privileged);
        if (r == USERS_LATER) return false;
        if (r == USERS_OK) { v->prove(s); return true; }
        v->n_wrong_key++;
        s->result = r;
        v->wrong(s, false);
        return true;
    }
#endif
    if (s->bad) r = s->second ? USERS_PASSWORD : USERS_UNKNOWN;
    else r = users_login(s->name, s->second ? s->password : NULL, &s->privileged);
    if (r == USERS_LATER) return false;
    memset(s->password, 0, sizeof(s->password));
    if (r == USERS_OK) session_welcome(s);
    else if (r == USERS_PASSWORD && !s->second) v->password(s);
    else {
        if (r == USERS_PASSWORD) v->n_wrong_password++;
        else if (r == USERS_UNKNOWN) v->n_wrong_id++;
        s->result = r;
        s->state = S_WRONG;
    }
    return true;
}

/* ---- the connected AP ---------------------------------------------------- */

/* The ^S ^Q after ^S D. False: the AP has no room for them yet. If it took only the ^S,
 * it gets another one the next time, which does no harm. */
static bool resumed(int ap)
{
    uint8_t keys[] = { atnchr, reschr };
    int n;

    if (!(resume & 1u << ap)) return true;
    n = console_io(TDOS_CON_WRITE, ap, keys, sizeof(keys));
    if (n >= 0 && n < (int)sizeof(keys)) return false;
    resume &= ~(1u << ap);              /* also after an error: the AP is being reset */
    return true;
}

/* ^S D. What the AP has not taken yet is dropped, and the ^S can be a part of that. An
 * earlier one can have stopped the program all the same, so the AP gets both keys. */
static void detach(struct session *s)
{
    s->key_at = s->key_len = 0;
    resume |= 1u << s->ap;
    session_close(s, "\r\nDisconnected. The AP goes on: connect to it again to return.\r\n");
}

/* The next key for the AP, or -1 */
static int ap_key(struct session *s)
{
    int c = s->server->key(s);

    if (c < 0) return c;
    if (s->attention && (c == 'D' || c == 'd')) { detach(s); return -1; }
    s->attention = atnchr != 0 && c == atnchr;
    return c;
}

static bool join(struct session *s)
{
    static uint8_t buf[255];
    bool some = false;
    int n;

    /* its output, if the server has sent all it had: this fits into SESSION_OUT,
     * also if every character needs two */
    if (s->server->idle(s)) {
        n = console_io(TDOS_CON_READ, s->ap, buf, sizeof(buf));
        if (n > 0) { s->server->put(s, buf, (unsigned)n); some = true; }
    }
    /* our input */
    while (resumed(s->ap)) {
        int c;
        if (s->key_at == s->key_len) s->key_at = s->key_len = 0;
        while (s->key_len < sizeof(s->key) && (c = ap_key(s)) >= 0) s->key[s->key_len++] = (uint8_t)c;
        if (s->state != S_JOINED) return true;
        if (s->key_at == s->key_len) break;
        n = console_io(TDOS_CON_WRITE, s->ap, s->key + s->key_at, s->key_len - s->key_at);
        if (n <= 0) break;
        s->key_at += (unsigned)n;
        some = true;
    }
    return some;
}

/* -------------------------------------------------------------------------- */

void session_attention(uint8_t attention, uint8_t go_on)
{
    atnchr = attention;
    reschr = go_on;
}

void session_begin(struct session *s, struct server *server, const ip_addr_t *from)
{
    s->server = server;
    s->state = S_ASK;
    ip_addr_copy(s->from, *from);
    s->connected = sys_now();
    s->next = all;
    all = s;
}

/* What it had claimed stays ours: detached */
void session_end(struct session *s, bool ending)
{
    struct server *v = s->server;

    if (s->user[0] == '\0' && !ending) {
        v->n_nobody++;
        if (notes_may_print(&v->failures))
            printf("TCPIP: %s: no login from %s, %d wrong\n", v->name, ipaddr_ntoa(&s->from), s->tries);
    }
    for (struct session **p = &all; *p != NULL; p = &(*p)->next)
        if (*p == s) { *p = s->next; break; }
    memset(s, 0, sizeof(*s));                   /* S_FREE, and nothing left of what was typed */
}

bool session_serve(struct session *s)
{
    bool some = false;
    int r;

    if (s->state < S_MENU && sys_now() - s->connected > LOGIN_MS) session_close(s, "\r\nNo login in time, closing.\r\n");
    switch (s->state) {
    case S_ASK:
        some = s->server->ask(s);
        break;
    case S_WRONG:
        if (sys_now() - s->since < WRONG_MS) break;
        s->tries++;
        s->server->wrong(s, s->tries == TRIES);
        some = true;
        break;
    case S_MENU:
        some = menu_keys(s);
        if (s->state == S_MENU && sys_now() - s->since > MENU_MS && s->server->idle(s))
            session_close(s, "\r\nNothing chosen, closing.\r\n");
        break;
    case S_CLAIM:
        r = console(0, s->ap);
        if (r == 0 && con.ready) {
            char text[80], key[24] = "Closing";
            if (atnchr != 0) snprintf(key, sizeof(key), "Ctrl-%c D or closing", atnchr + '@');
            snprintf(text, sizeof(text), "\r\nConnected to AP %d. %s the connection detaches it.\r\n", s->ap, key);
            session_say(s, text);
            s->attention = false;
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
    }
    return some;
}

bool sessions_poll(void)
{
    static uint8_t away[256];
    bool some = check_one();

    for (int ap = 1; ap <= TDOS_CON_MAX; ap++)      /* detached: let their programs go on */
        if ((ours & ~commands & 1u << ap) && user_of(ap) == NULL) {
            resumed(ap);
            if (console_io(TDOS_CON_READ, ap, away, sizeof(away)) > 0) some = true;
        }
    return some;
}

bool session_ap_begin(int ap, const char *user)
{
    if ((ours & 1u << ap) || console(1, ap) != 0) return false;
    ours |= 1u << ap;
    commands |= 1u << ap;
    strcpy(owner[ap], user);
    return true;
}

bool session_ap_ready(int ap) { return console(0, ap) == 0 && con.ready; }
bool session_ap_up(int ap) { return console(0, ap) == 0 && con.up; }
int session_ap_read(int ap, uint8_t *to, unsigned max) { return console_io(TDOS_CON_READ, ap, to, max); }
int session_ap_write(int ap, const uint8_t *from, unsigned len) { return console_io(TDOS_CON_WRITE, ap, (void *)from, len); }
void session_ap_end(int ap) { give_back(ap); }

void session_counts(const struct server *v)
{
    printf("TCPIP: %s logins %u, wrong user ids %u, wrong passwords %u, connections without a login %u, slowest check %u ms\n",
           v->name, v->n_logins, v->n_wrong_id, v->n_wrong_password, v->n_nobody, users_slowest());
}

void sessions_counts(uint32_t aps)
{
    for (int ap = 1; ap <= TDOS_CON_MAX; ap++) {
        struct session *s = user_of(ap);
        if (!(aps & 1u << ap)) continue;
        printf("TCPIP: AP %d %s%s%s\n", ap, condition(ap), s ? " from " : "",
               s ? ipaddr_ntoa(&s->from) : "");
    }
}

void sessions_stop(void)
{
    for (int ap = 1; ap <= TDOS_CON_MAX; ap++) if (ours & 1u << ap) give_back(ap);
}
