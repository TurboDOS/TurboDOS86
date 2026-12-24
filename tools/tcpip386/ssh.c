/* ssh.c - the SSH server of TCPIPS.386: wolfSSH on lwIP.
 *
 * A client logs in with its user id and password, both from users.c as for Telnet, or
 * with a key (keys.c), and gets the menu of session.c, without a second login. There is one session channel for
 * a shell, with or without a terminal, for SFTP (sftp.c) or for one command (exec.c), and
 * nothing else: no forwarding, and no logins without a password request or a signature.
 *
 * wolfSSH does not wait: it takes what has come and says that it wants more. It is
 * called once in a turn, and io_receive() gives it one packet at most, so the longest
 * time in which nothing else runs here is one key exchange. How often that may happen
 * for those who have not logged in is limited, as are their number, their time and what
 * they can make us remember.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exec.h"
#include "keys.h"
#include "random.h"
#include "session.h"
#include "sftp.h"
#include "ssh.h"
#include "test.h"
#include "lwip/tcp.h"
#include "lwip/sys.h"

#include <wolfssl/wolfcrypt/memory.h>
#include <wolfssh/internal.h>       /* only for ssh->rng and the count of failures */
#include <wolfssh/ssh.h>

#define CONNECTIONS 10          /* at once */
#define STRANGERS   4           /* of these not yet logged in */
#define OFFERS      10          /* public keys that are not ours, besides the TRIES */
#define KEY_MS      20000       /* from connecting until the keys are agreed on */
#define SHARE       3           /* after a key exchange, wait so many times its length */
#define HEAP        (640 * 1024)    /* for wolfSSH, all connections together */
#define WINDOW      4096        /* input that a client may send ahead */
#define LAST_WORDS  600         /* exit status, end of data and close need less */
#define GATHER_MS   20          /* output waits so long after a packet with less than */
#define A_LITTLE    200         /* this */

/* What we offer. Every client since about 2014 has these (README.md). */
#define KEX     "curve25519-sha256,curve25519-sha256@libssh.org"
#define CIPHER  "aes128-gcm@openssh.com,aes128-ctr"
#define MAC     "hmac-sha2-256"

struct ssh {
    struct session s;               /* must be the first */
    struct tcp_pcb *pcb;            /* NULL: lost */
    bool gone;                      /* the other side sends no more */
    bool hungry;                    /* wolfSSH wants input, and there is none */
    WOLFSSH *ssh;                   /* NULL: made at its first turn */
    bool fresh;                     /* its random numbers are, for this key exchange */
    bool keyed;                     /* the first key exchange is done */
    bool in;                        /* and the login: wolfSSH_accept() is done */
    bool over;                      /* wolfSSH cannot go on with it */
    enum { NONE, YES, NO } answer;  /* to the password or key that wolfSSH is waiting with */
    uint8_t public_key[KEY_BYTES];
    bool proving;                   /* it is the user's, and wolfSSH may check the signature */

    bool channel, terminal, shell;
    bool refused;                   /* SFTP, so no shell either: WinSCP would try it with SCP */
    struct sftp *sftp;              /* the channel is for it */
    bool command;                   /* or for a command */
    struct job *job;                /* NULL: it is over, or there was no AP for it */
    int status;                     /* the exit status, when it is over */
    word32 id;                      /* of the channel */
    bool eof;                       /* the client sends no more input */
    bool ended;                     /* the channel is closed */

    uint8_t rx[TCP_WND];            /* as received; the TCP window is its free space */
    unsigned rx_at, rx_len;
    unsigned reads;                 /* wolfSSH may read so many times now */
    uint8_t key[128];               /* input, deciphered */
    unsigned key_at, key_len;
    uint8_t out[SESSION_OUT];       /* output for the channel */
    unsigned out_at, out_len;
    u32_t sent;                     /* when there was a little output for the last time */
};

static struct ssh connections[CONNECTIONS];
static struct tcp_pcb *listener;
static WOLFSSH_CTX *ctx;            /* NULL: there is no host key yet */
static bool ending, sftp_allowed;
static unsigned n_accepted, n_refused, n_not_ready, n_dropped, n_keys, n_by_key;
static u32_t key_end, key_pause, key_longest;
static struct server server;

/* ---- memory -------------------------------------------------------------- */

/* All memory of wolfSSL and wolfSSH. It is wiped when it is given back, whatever it was
 * for, and there is a limit. */
struct block { uint32_t size, zero; };
static uint32_t heap, heap_most;

static void *take(size_t n)
{
    struct block *b;

    if (n > HEAP || heap + n > HEAP || (b = malloc(sizeof(*b) + n)) == NULL) return NULL;
    b->size = n;
    heap += n;
    if (heap > heap_most) heap_most = heap;
    return b + 1;
}

static void give(void *p)
{
    struct block *b = (struct block *)p - 1;

    if (p == NULL) return;
    heap -= b->size;
    for (volatile uint8_t *at = p, *end = at + b->size; at < end; at++) *at = 0;
    free(b);
}

static void *take_again(void *p, size_t n)
{
    void *new = take(n);

    if (p == NULL || new == NULL) return new;
    memcpy(new, p, n < ((struct block *)p - 1)->size ? n : ((struct block *)p - 1)->size);
    give(p);
    return new;
}

/* wolfSSH has it for a public key as a line of text, which nobody gives it here */
char *strtok_r(char *s, const char *delim, char **save) { (void)s; (void)delim; (void)save; return NULL; }

/* ---- wolfSSH and TCP ----------------------------------------------------- */

static int io_receive(WOLFSSH *ssh, void *to, word32 len, void *arg)
{
    struct ssh *c = arg;
    word32 n = 0;
    (void)ssh;

    if (c->pcb == NULL) return WS_CBIO_ERR_CONN_CLOSE;
    if (c->rx_len == 0) {
        c->hungry = !c->gone;
        return c->gone ? WS_CBIO_ERR_CONN_CLOSE : WS_CBIO_ERR_WANT_READ;
    }
    if (c->reads == 0) return WS_CBIO_ERR_WANT_READ;
    c->reads--;
    while (n < len && c->rx_len != 0) {
        ((uint8_t *)to)[n++] = c->rx[c->rx_at];
        c->rx_at = (c->rx_at + 1) % sizeof(c->rx);
        c->rx_len--;
    }
    tcp_recved(c->pcb, (u16_t)n);
    return (int)n;
}

static int io_send(WOLFSSH *ssh, void *from, word32 len, void *arg)
{
    struct ssh *c = arg;
    unsigned room;
    (void)ssh;

    if (c->pcb == NULL) return WS_CBIO_ERR_CONN_CLOSE;
    room = tcp_sndbuf(c->pcb);
    if (room < len && !c->in) return WS_CBIO_ERR_CONN_CLOSE;
    /* Until the login all that we have to say fits. Only a client that takes nothing gets
     * here, and wolfSSH_accept() could lose a packet after WANT_WRITE. */
    if (len > room) len = room;
    if (len == 0 || tcp_write(c->pcb, from, (u16_t)len, TCP_WRITE_FLAG_COPY) != ERR_OK)
        return c->in ? WS_CBIO_ERR_WANT_WRITE : WS_CBIO_ERR_CONN_CLOSE;
    tcp_output(c->pcb);
    return (int)len;
}

/* ---- the login ----------------------------------------------------------- */

/* What is too long or has a control character in it is wrong, not cut */
static bool copy(char to[USER_MAX + 1], const byte *from, word32 len)
{
    if (len > USER_MAX) return false;
    for (word32 i = 0; i < len; i++) {
        if (from[i] < ' ' || from[i] > '~') return false;
        to[i] = (char)from[i];
    }
    to[len] = '\0';
    return true;
}

/* wolfSSH calls this for a request, and after WOULD_BLOCK again for the same one.
 * session.c looks at it when its turn comes, and holds back a no. */
static int on_login(byte type, WS_UserAuthData *data, void *arg)
{
    struct ssh *c = arg;
    int answer = c->answer;
    bool key = type == WOLFSSH_USERAUTH_PUBLICKEY && keys_on();

    c->answer = NONE;
    if (type != WOLFSSH_USERAUTH_PASSWORD && !key) return WOLFSSH_USERAUTH_FAILURE;
    /* For a key a yes is only half of it: a client that asked whether it may use the key
     * is told so, and with a signature wolfSSH checks that next and calls on_result(). */
    if (answer == YES) return WOLFSSH_USERAUTH_SUCCESS;
    if (answer == NO || c->s.state != S_ASK) return WOLFSSH_USERAUTH_FAILURE;
    c->s.bad = !copy(c->s.name, data->username, data->usernameSz);
    c->s.public_key = key ? c->public_key : NULL;
    c->proving = false;
    if (key) { if (!keys_unpack(data->sf.publicKey.publicKey, data->sf.publicKey.publicKeySz, c->public_key)) c->s.bad = true; }
    else if (!copy(c->s.password, data->sf.password.password, data->sf.password.passwordSz)) c->s.bad = true;
    c->s.second = true;
    c->s.since = sys_now();
    c->s.state = S_CHECK;
    return WOLFSSH_USERAUTH_WOULD_BLOCK;
}

/* wolfSSH has checked the signature of a key that on_login() has said yes to */
static int on_result(byte result, WS_UserAuthData *data, void *arg)
{
    struct ssh *c = arg;
    bool proving = c->proving;

    if (data->type != WOLFSSH_USERAUTH_PUBLICKEY) return WS_SUCCESS;
    c->proving = false;
    if (result != WOLFSSH_USERAUTH_SUCCESS || !proving || !data->sf.publicKey.hasSignature) {
        server.n_wrong_key++;
        return WS_ERROR;
    }
    n_by_key++;
    session_welcome(&c->s);
    c->answer = NONE;                           /* wolfSSH has it */
    return WS_SUCCESS;
}

static int on_types(WOLFSSH *ssh, void *arg)
{
    (void)ssh; (void)arg;
    return WOLFSSH_USERAUTH_PASSWORD | (keys_on() ? WOLFSSH_USERAUTH_PUBLICKEY : 0);
}

static bool ask(struct session *s) { (void)s; return false; }       /* on_login() does it */

static void welcome(struct session *s)
{
    s->state = S_OPEN;
    ((struct ssh *)s)->answer = YES;
}

static void prove(struct session *s)
{
    s->state = S_ASK;
    ((struct ssh *)s)->answer = YES;
    ((struct ssh *)s)->proving = true;
}

/* wolfSSH counts too, keys as well, and disconnects at its limit: this one is it */
static void wrong(struct session *s, bool last)
{
    struct ssh *c = (struct ssh *)s;

    if (last) c->ssh->maxAuthAttempts = c->ssh->authFailures + 1;
    s->state = S_ASK;
    c->answer = NO;
}

/* ---- the channel --------------------------------------------------------- */

/* wolfSSH has refused all other types and a second one at the same time */
static int on_channel(WOLFSSH_CHANNEL *channel, void *arg)
{
    struct ssh *c = arg;

    if (c->channel || wolfSSH_ChannelGetId(channel, &c->id, WS_CHANNEL_ID_SELF) != WS_SUCCESS) return WS_ERROR;
    c->channel = true;
    return WS_SUCCESS;
}

static int on_request(WOLFSSH_CHANNEL *channel, const byte *type, word32 len, const byte *data,
                      word32 data_len, int reply, void *arg)
{
    struct ssh *c = arg;
    static const char sftp[] = "\0\0\0\4sftp";
    (void)channel; (void)reply;

#define IS(name) (len == sizeof(name) - 1 && memcmp(type, name, len) == 0)
    if (c->sftp != NULL || c->command) return WOLFSSH_REQ_REJECT;
    if (IS("exec")) {
        if (c->shell || c->refused || !exec_on() || data_len < 4 || !exec_right(data + 4, data_len - 4)) return WOLFSSH_REQ_REJECT;
        c->job = exec_begin(data + 4, data_len - 4, c->s.user);
        c->status = EXEC_BUSY;
        c->command = true;
        return WOLFSSH_REQ_ACCEPT;
    }
    if (IS("subsystem") && !c->shell) {
        if (sftp_allowed && data_len == sizeof(sftp) - 1 && memcmp(data, sftp, data_len) == 0) c->sftp = sftp_begin(c);
        c->refused = c->sftp == NULL;
        return c->refused ? WOLFSSH_REQ_REJECT : WOLFSSH_REQ_ACCEPT;
    }
    if (IS("shell") && !c->shell && !c->refused && server.aps != 0) c->shell = true;
    else if (IS("pty-req") && !c->shell) c->terminal = true;
    else if (!IS("window-change")) return WOLFSSH_REQ_REJECT;       /* env, X11, agent, signal */
#undef IS
    return WOLFSSH_REQ_ACCEPT;
}

static void put(struct session *s, const uint8_t *text, unsigned len)
{
    struct ssh *c = (struct ssh *)s;

    if (!c->shell || c->out_len + len > sizeof(c->out)) return;
    memcpy(c->out + c->out_len, text, len);
    c->out_len += len;
}

static bool idle(struct session *s)
{
    struct ssh *c = (struct ssh *)s;
    return c->out_len == 0 && !wolfSSH_OutputPending(c->ssh);
}

static int next_key(struct session *s)
{
    struct ssh *c = (struct ssh *)s;

    if (c->key_at == c->key_len) {
        c->key_at = 0;
        c->key_len = ssh_read(c, c->key, sizeof(c->key));
        if (c->key_len == 0) return -1;
    }
    return c->key[c->key_at++];
}

unsigned ssh_read(struct ssh *c, uint8_t *to, unsigned len)
{
    int n = c->over || c->ended ? 0 : wolfSSH_ChannelIdRead(c->ssh, c->id, to, len);
    return n > 0 ? (unsigned)n : 0;
}

/* As much as the client's window and TCP take */
unsigned ssh_write(struct ssh *c, const uint8_t *from, unsigned len)
{
    int n;

    if (c->over || c->ended || wolfSSH_OutputPending(c->ssh) || wolfSSH_RekeyPending(c->ssh)) return 0;
    n = wolfSSH_ChannelIdSend(c->ssh, c->id, (byte *)from, len);
    if (n > 0) return (unsigned)n;
    if (n != WS_WINDOW_FULL && n != WS_REKEYING && n != WS_WANT_WRITE) c->over = true;
    return 0;
}

/* Waiting output for the channel */
static void flush(struct ssh *c)
{
    while (c->out_len != 0) {
        if (c->out_at == 0 && c->out_len < A_LITTLE) c->sent = sys_now();
        unsigned n = ssh_write(c, c->out + c->out_at, c->out_len - c->out_at);
        if (n == 0) break;
        if ((c->out_at += n) == c->out_len) c->out_at = c->out_len = 0;
    }
}

static struct server server = {
    .name = "SSH", .put = put, .idle = idle, .key = next_key, .ask = ask,
    .prove = prove, .welcome = welcome, .wrong = wrong,
    .logins = { "SSH", "logins", 0, 0, 0 },
    .failures = { "SSH", "connections without a login", 0, 0, 0 }
};
static struct notes refusals = { "SSH", "connections refused", 0, 0, 0 };

/* ---- a command ----------------------------------------------------------- */

/* S_FILES, with a command instead of SFTP. True: there was something to do. */
static bool command(struct ssh *c)
{
    static const char none[] = "No processor is free for commands now. Try again later.\r\n";
    static uint8_t away[128];
    unsigned n = c->out_len;

    while (ssh_read(c, away, sizeof(away)) != 0) ;      /* the program gets no input */
    flush(c);
    if (c->out_len != 0) return c->out_len != n;
    if (c->job != NULL) {
        c->out_len = exec_output(c->job, c->out, sizeof(c->out));
        if (c->out_len != 0) return true;
        if (!exec_ended(c->job, &c->status)) return false;
        exec_leave(c->job);
        c->job = NULL;
        if (c->status != EXEC_BUSY) { session_close(&c->s, ""); return true; }
    }
    wolfSSH_extended_data_send(c->ssh, (byte *)none, sizeof(none) - 1);
    session_close(&c->s, "");
    return true;
}

/* ---- one connection ------------------------------------------------------ */

/* Has wolfSSH more for TCP than it took, and does it take something now? */
static bool can_send(struct ssh *c)
{
    return wolfSSH_OutputPending(c->ssh) && c->pcb != NULL
        && tcp_sndbuf(c->pcb) != 0 && tcp_sndqueuelen(c->pcb) < TCP_SND_QUEUELEN - 2;
}

/* What has happened until now goes into the random numbers for a key exchange */
static bool prepare(struct ssh *c)
{
    if (c->fresh) return true;
    c->fresh = true;
    if (!random_fresh(c->ssh != NULL ? c->ssh->rng : NULL)) return false;
    if (c->ssh != NULL) return true;
    c->ssh = wolfSSH_new(ctx);                  /* its own generator starts from ours here */
    if (c->ssh == NULL) return false;
    wolfSSH_SetIOReadCtx(c->ssh, c);
    wolfSSH_SetIOWriteCtx(c->ssh, c);
    wolfSSH_SetUserAuthCtx(c->ssh, c);
    wolfSSH_SetUserAuthResultCtx(c->ssh, c);
    wolfSSH_SetChannelOpenCtx(c->ssh, c);
    wolfSSH_SetChannelReqCtx(c->ssh, c);
    TEST_REKEY(c->ssh);
    return true;
}

/* Let wolfSSH go on by one packet. False: nothing to do, or it is not its turn. */
static bool step(struct ssh *c)
{
    bool keys = !c->keyed || wolfSSH_RekeyPending(c->ssh);
    u32_t start = sys_now(), took;
    int r, error;

    if (c->over || c->s.state == S_CHECK || c->s.state == S_WRONG) return false;
    if (c->hungry && c->answer == NONE && !can_send(c)) return false;
    if (keys) {
        /* This can be a key exchange. Everything stops meanwhile, so they get a part of
         * the time and not all of it. */
        if (start - key_end < key_pause) return false;
        if (!prepare(c)) { c->over = true; return true; }
    }
    c->reads = 2;                               /* the first block and the rest */
    r = c->in ? wolfSSH_worker(c->ssh, NULL) : wolfSSH_accept(c->ssh);
    error = wolfSSH_get_error(c->ssh);
    if (keys) {
        key_end = sys_now();
        took = key_end - start;
        key_pause = took * SHARE;
        if (took > key_longest) key_longest = took;
        if (!wolfSSH_RekeyPending(c->ssh) && c->ssh->sessionIdSz != 0) {
            c->keyed = true;
            c->fresh = false;
            n_keys++;
        }
    } else if (!c->in && wolfSSH_RekeyPending(c->ssh)) c->over = true;      /* again before the login? */

    if (!c->in) {
        if (r == WS_SUCCESS) c->in = true;
        else if (error != WS_WANT_READ && error != WS_AUTH_PENDING) c->over = true;
        return true;
    }
    switch (r == WS_FATAL_ERROR ? error : r) {
    case WS_SUCCESS: case WS_CHAN_RXD: case WS_REKEYING: case WS_WANT_READ: case WS_WANT_WRITE:
        break;
    case WS_EOF:
        c->eof = true;
        break;
    case WS_CHANNEL_CLOSED:
        c->ended = true;
        c->s.since = sys_now();
        c->s.state = S_CLOSE;                   /* give the client time to say good bye */
        break;
    default:
        c->over = true;
    }
    return true;
}

/* What it had claimed stays ours: detached */
static void end(struct ssh *c)
{
    if (c->pcb != NULL) {
        tcp_arg(c->pcb, NULL);
        tcp_recv(c->pcb, NULL);
        tcp_err(c->pcb, NULL);
        /* with unread input tcp_close would reset it and lose our last words */
        if (c->rx_len != 0) tcp_recved(c->pcb, (u16_t)c->rx_len);
        if (tcp_close(c->pcb) != ERR_OK) tcp_abort(c->pcb);
    }
    if (c->sftp != NULL) sftp_end(c->sftp);
    if (c->job != NULL) exec_leave(c->job);
    wolfSSH_free(c->ssh);
    session_end(&c->s, ending);
    memset(c, 0, sizeof(*c));                   /* nothing left of what was typed */
}

/* S_CLOSE. True: that is all. */
static bool last_words(struct ssh *c)
{
    if (session_close_late(&c->s)) return true;
    if (!c->shell && c->sftp == NULL && !c->command) {
        wolfSSH_SendDisconnect(c->ssh, WOLFSSH_DISCONNECT_BY_APPLICATION);
        return true;
    }
    if (!c->ended && idle(&c->s) && !wolfSSH_RekeyPending(c->ssh) && tcp_sndbuf(c->pcb) >= LAST_WORDS) {
        wolfSSH_stream_exit(c->ssh, c->status);
        c->ended = true;
    }
    return false;                               /* until the client has closed it */
}

static bool serve(struct ssh *c)
{
    bool some = step(c);

    if (c->pcb == NULL || c->over) { end(c); return true; }
    if (!c->keyed && sys_now() - c->s.connected > KEY_MS) { end(c); return true; }
    if (c->s.state == S_OPEN && c->shell) {
        c->s.echo = c->terminal;                /* without one the client shows it */
        session_menu(&c->s);
    }
    if (c->s.state == S_OPEN && c->sftp != NULL) c->s.state = S_FILES;
    if (c->s.state == S_OPEN && c->command) c->s.state = S_FILES;
    if (c->s.state == S_FILES && c->command) return command(c) || some;
    if (c->s.state == S_FILES) {
        int r = sftp_serve(c->sftp, c->eof);
        if (r == SFTP_OVER) session_close(&c->s, "");
        return some || r != SFTP_NOTHING;
    }
    flush(c);
    /* A packet costs as much for one byte as for hundreds. So after a small one the next
     * output waits, and more comes together. */
    if ((c->s.state != S_JOINED || sys_now() - c->sent >= GATHER_MS) && session_serve(&c->s)) some = true;
    /* The input has ended, and the AP has taken all of it */
    if (c->eof && (c->s.state == S_MENU || c->s.state == S_JOINED) && c->s.key_at == c->s.key_len && idle(&c->s)
        && c->key_at == c->key_len && wolfSSH_ChannelIdPeek(c->ssh, c->id, NULL, 1) <= 0) session_close(&c->s, "");
    flush(c);
    if (c->s.state == S_CLOSE && last_words(c)) { end(c); return true; }
    return some;
}

/* ---- TCP ----------------------------------------------------------------- */

static err_t on_receive(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err)
{
    struct ssh *c = arg;
    (void)pcb; (void)err;

    c->hungry = false;
    if (p == NULL) { c->gone = true; return ERR_OK; }
    /* It fits: TCP takes no more than its window, which is what rx has free */
    for (struct pbuf *q = p; q != NULL; q = q->next)
        for (unsigned i = 0; i < q->len && c->rx_len < sizeof(c->rx); i++)
            c->rx[(c->rx_at + c->rx_len++) % sizeof(c->rx)] = ((uint8_t *)q->payload)[i];
    pbuf_free(p);
    return ERR_OK;
}

/* reset, or keepalive or retransmission gave up: the pcb is gone already */
static void on_error(void *arg, err_t err)
{
    struct ssh *c = arg;
    (void)err;
    c->pcb = NULL;
    c->s.lost = true;
    n_dropped++;
}

/* Before the version a server may send other lines, and some clients show them */
static err_t refuse(struct tcp_pcb *pcb, const char *why)
{
    tcp_write(pcb, why, (u16_t)strlen(why), 0);
    if (tcp_close(pcb) == ERR_OK) return ERR_OK;
    tcp_abort(pcb);
    return ERR_ABRT;
}

static err_t on_accept(void *arg, struct tcp_pcb *pcb, err_t err)
{
    struct ssh *c = NULL;
    unsigned strangers = 0;
    (void)arg;

    if (err != ERR_OK || pcb == NULL) return ERR_VAL;
    if (ctx == NULL || random_rng() == NULL) {
        n_not_ready++;
        if (notes_may_print(&refusals))
            printf("TCPIP: SSH: refused %s, there %s yet\n", ipaddr_ntoa(&pcb->remote_ip),
                   random_rng() == NULL ? "are no random numbers" : "is no host key");
        return refuse(pcb, "SSH is not ready yet. Try again later.\r\n");
    }
    for (struct ssh *t = connections; t < connections + CONNECTIONS; t++) {
        if (t->s.state == S_FREE) c = t;
        else if (t->s.user[0] == '\0') strangers++;
    }
    if (c == NULL || strangers >= STRANGERS || ending) {
        n_refused++;
        return refuse(pcb, "All connections are in use. Try again later.\r\n");
    }
    n_accepted++;
    c->pcb = pcb;
    session_begin(&c->s, &server, &pcb->remote_ip);
    tcp_arg(pcb, c);
    tcp_recv(pcb, on_receive);
    tcp_err(pcb, on_error);
    tcp_nagle_disable(pcb);
    ip_set_option(pcb, SOF_KEEPALIVE);
    pcb->keep_idle = 60000;                 /* a dead client is noticed in two minutes */
    pcb->keep_intvl = 10000;
    pcb->keep_cnt = 6;
    return ERR_OK;
}

/* -------------------------------------------------------------------------- */

bool ssh_poll(void)
{
    static unsigned first;                      /* everyone's turn comes */
    bool some = false;

    if (listener == NULL) return false;
    first = (first + 1) % CONNECTIONS;
    for (unsigned i = 0; i < CONNECTIONS; i++) {
        struct ssh *c = &connections[(first + i) % CONNECTIONS];
        if (c->s.state != S_FREE && serve(c)) some = true;
    }
    if (exec_poll()) some = true;
    notes_poll(&server.logins);
    notes_poll(&server.failures);
    notes_poll(&refusals);
    return some;
}

bool ssh_hostkey(const uint8_t *der, unsigned len)
{
    ctx = wolfSSH_CTX_new(WOLFSSH_ENDPOINT_SERVER, NULL);
    if (ctx == NULL) return false;
    wolfSSH_SetIORecv(ctx, io_receive);
    wolfSSH_SetIOSend(ctx, io_send);
    wolfSSH_SetUserAuth(ctx, on_login);
    wolfSSH_SetUserAuthResult(ctx, on_result);
    wolfSSH_SetUserAuthTypes(ctx, on_types);
    if (wolfSSH_CTX_UsePrivateKey_buffer(ctx, der, len, WOLFSSH_FORMAT_ASN1) == WS_SUCCESS
        && wolfSSH_CTX_SetAlgoListKex(ctx, KEX) == WS_SUCCESS
        && wolfSSH_CTX_SetAlgoListCipher(ctx, CIPHER) == WS_SUCCESS
        && wolfSSH_CTX_SetAlgoListMac(ctx, MAC) == WS_SUCCESS
        && wolfSSH_CTX_SetMaxAuthAttempts(ctx, TRIES + (keys_on() ? OFFERS : 0)) == WS_SUCCESS
        && wolfSSH_CTX_SetWindowPacketSize(ctx, WINDOW, WINDOW) == WS_SUCCESS
        && wolfSSH_CTX_SetAppChannels(ctx, 1) == WS_SUCCESS
        && wolfSSH_CTX_SetChannelOpenCb(ctx, on_channel) == WS_SUCCESS
        && wolfSSH_CTX_SetChannelReqAnyCb(ctx, on_request) == WS_SUCCESS) {
        return true;
    }
    wolfSSH_CTX_free(ctx);
    ctx = NULL;
    return false;
}

bool ssh_start(uint16_t port, uint32_t aps, bool sftp)
{
    struct tcp_pcb *pcb;

    /* Before wolfSSL takes any memory */
    if (wolfSSL_SetAllocators(take, give, take_again) != 0 || wolfSSH_Init() != WS_SUCCESS) return false;
    pcb = tcp_new();
    server.aps = aps;
    sftp_allowed = sftp;
    if (pcb == NULL || tcp_bind(pcb, IP_ADDR_ANY, port) != ERR_OK) return false;
    listener = tcp_listen_with_backlog(pcb, 8);
    if (listener == NULL) return false;
    tcp_accept(listener, on_accept);
    return true;
}

void ssh_counts(void)
{
    if (listener == NULL) return;
    printf("TCPIP: SSH connections %u, refused %u, not ready %u, lost %u\n", n_accepted, n_refused, n_not_ready, n_dropped);
    printf("TCPIP: SSH key exchanges %u, longest step %u ms, memory %u KB, at most %u KB\n", n_keys,
           (unsigned)key_longest, (unsigned)(heap + 1023) / 1024, (unsigned)(heap_most + 1023) / 1024);
    session_counts(&server);
    if (keys_on()) printf("TCPIP: SSH logins with a key %u, keys refused %u\n", n_by_key, server.n_wrong_key);
    if (sftp_allowed) sftp_counts();
    exec_counts();
}

void ssh_forget(void)
{
    for (struct ssh *c = connections; c < connections + CONNECTIONS; c++) {
        wolfSSH_free(c->ssh);
        c->ssh = NULL;
    }
    wolfSSH_CTX_free(ctx);
    ctx = NULL;
}

void ssh_stop(void)
{
    ending = true;
    for (struct ssh *c = connections; c < connections + CONNECTIONS; c++) {
        if (c->s.state == S_FREE) continue;
        if (idle(&c->s)) session_say(&c->s, "\r\nTCPIPS.386 is ending.\r\n");
        flush(c);
        if (!c->over && !c->ended && c->pcb != NULL && idle(&c->s) && tcp_sndbuf(c->pcb) >= LAST_WORDS) {
            if ((c->shell || c->sftp != NULL) && !wolfSSH_RekeyPending(c->ssh)) wolfSSH_stream_exit(c->ssh, 0);
            wolfSSH_SendDisconnect(c->ssh, WOLFSSH_DISCONNECT_BY_APPLICATION);
        }
        end(c);
    }
    ssh_forget();
    if (listener != NULL) tcp_close(listener);
    listener = NULL;
}
