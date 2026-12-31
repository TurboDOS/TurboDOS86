/* ssh.c - wolfSSH for sshd.zig, made from the SSH server of TCPIPS.386 (../tcpip386/ssh.c).
 *
 * There is one session channel for a shell, with or without a terminal, and nothing else:
 * no commands, no SFTP, no forwarding, and no way in without a password or a signature.
 *
 * wolfSSH does not wait: it takes what has come and says that it wants more.
 */
#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "ssh.h"

#include <wolfssl/wolfcrypt/asn_public.h>
#include <wolfssl/wolfcrypt/ed25519.h>
#include <wolfssl/wolfcrypt/memory.h>
#include <wolfssh/internal.h>       /* sessionIdSz, the count of failures, SendPacket */
#include <wolfssh/ssh.h>

#define TRIES  3                /* passwords, then we disconnect */
#define OFFERS 10               /* public keys that are not ours, besides the TRIES */
#define HEAP   (1024 * 1024)    /* for wolfSSH, all connections together */
#define WINDOW 4096             /* input that a client may send ahead */

/* What we offer. Every client since about 2014 has these. */
#define KEX     "curve25519-sha256,curve25519-sha256@libssh.org"
#define CIPHER  "aes128-gcm@openssh.com,aes128-ctr"
#define MAC     "hmac-sha2-256"

struct ssh {
    void *link;
    WOLFSSH *ssh;
    bool hungry;                /* wolfSSH wants input, and there is none */
    bool waiting;               /* with a password or key, for the answer */
    bool proving;               /* the key is the user's, and wolfSSH may check the signature */
    bool keyed;                 /* the first key exchange is done */
    bool in;                    /* the login: wolfSSH_accept() is done */
    bool over;                  /* wolfSSH cannot go on with it */
    unsigned wrong;             /* passwords */
    bool channel, shell, ended;
    bool resized;
    unsigned cols, rows;
    word32 id;                  /* of the channel */
};

static WOLFSSH_CTX *ctx;

/* ---- the C library ------------------------------------------------------- */

int errno;                      /* the library has it beside its main() */

/* wolfSSH has these for a public key as a line of text, for texts about a connection and
 * for the screen of a client. Nobody gets there. */
char *strtok_r(char *s, const char *delim, char **save) { (void)s; (void)delim; (void)save; return NULL; }
int snprintf(char *s, size_t n, const char *format, ...) { (void)format; if (n != 0) *s = '\0'; return 0; }
int printf(const char *format, ...) { (void)format; return 0; }

/* All memory of wolfSSL and wolfSSH. It is wiped when it is given back, whatever it was
 * for, and there is a limit. */
struct block { size_t size, zero; };
static size_t heap;

static void *take(size_t n)
{
    struct block *b;

    if (n > HEAP || heap + n > HEAP || (b = malloc(sizeof(*b) + n)) == NULL) return NULL;
    b->size = n;
    heap += n;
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

/* ---- the network --------------------------------------------------------- */

static int io_receive(WOLFSSH *ssh, void *to, word32 len, void *arg)
{
    struct ssh *c = arg;
    int n = sshd_receive(c->link, to, len);
    (void)ssh;

    if (n > 0) return n;
    c->hungry = n == SSH_AGAIN;
    return n == SSH_AGAIN ? WS_CBIO_ERR_WANT_READ : WS_CBIO_ERR_CONN_CLOSE;
}

static int io_send(WOLFSSH *ssh, void *from, word32 len, void *arg)
{
    struct ssh *c = arg;
    int n = sshd_send(c->link, from, len);
    (void)ssh;

    /* Until the login all that we have to say fits. Only a client that takes nothing gets
     * here, and wolfSSH_accept() could lose a packet after WANT_WRITE. */
    if (!c->in && n != (int)len) return WS_CBIO_ERR_CONN_CLOSE;
    if (n > 0) return n;
    return n == SSH_AGAIN ? WS_CBIO_ERR_WANT_WRITE : WS_CBIO_ERR_CONN_CLOSE;
}

/* ---- the login ----------------------------------------------------------- */

/* The key in "ssh-ed25519" and 32 bytes, as strings with their lengths. NULL: another. */
static const uint8_t *unpack(const byte *blob, word32 len)
{
    static const uint8_t head[] = "\0\0\0\13ssh-ed25519\0\0\0\40";

    if (blob == NULL || len != sizeof(head) - 1 + SSH_KEY_BYTES || memcmp(blob, head, sizeof(head) - 1) != 0) return NULL;
    return blob + sizeof(head) - 1;
}

/* wolfSSH calls this for a request, and after WOULD_BLOCK again for the same one */
static int on_login(byte type, WS_UserAuthData *data, void *arg)
{
    struct ssh *c = arg;
    const uint8_t *key;
    int answer = SSH_NO;

    c->proving = false;
    if (type == WOLFSSH_USERAUTH_PASSWORD) {
        answer = sshd_password(c->link, data->username, data->usernameSz,
                               data->sf.password.password, data->sf.password.passwordSz);
        /* wolfSSH counts too, keys as well, and disconnects at its limit: this one is it */
        if (answer == SSH_NO && ++c->wrong >= TRIES) c->ssh->maxAuthAttempts = c->ssh->authFailures + 1;
    } else if (type == WOLFSSH_USERAUTH_PUBLICKEY
               && (key = unpack(data->sf.publicKey.publicKey, data->sf.publicKey.publicKeySz)) != NULL) {
        answer = sshd_key(c->link, data->username, data->usernameSz, key);
        /* A yes is only half of it: a client that asked whether it may use the key is told
         * so, and with a signature wolfSSH checks that next and calls on_result(). */
        c->proving = answer == SSH_YES;
    }
    c->waiting = answer == SSH_WAIT;
    return answer == SSH_YES ? WOLFSSH_USERAUTH_SUCCESS
         : answer == SSH_WAIT ? WOLFSSH_USERAUTH_WOULD_BLOCK : WOLFSSH_USERAUTH_FAILURE;
}

/* wolfSSH has checked the signature of a key that on_login() has said yes to */
static int on_result(byte result, WS_UserAuthData *data, void *arg)
{
    struct ssh *c = arg;
    bool right;

    if (data->type != WOLFSSH_USERAUTH_PUBLICKEY) return WS_SUCCESS;
    right = result == WOLFSSH_USERAUTH_SUCCESS && c->proving && data->sf.publicKey.hasSignature;
    c->proving = false;
    sshd_signature(c->link, right);
    return right ? WS_SUCCESS : WS_ERROR;
}

static int on_types(WOLFSSH *ssh, void *arg)
{
    (void)ssh; (void)arg;
    return WOLFSSH_USERAUTH_PASSWORD | WOLFSSH_USERAUTH_PUBLICKEY;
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

static unsigned number(const byte *p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }

/* The size of the window, from `at` on */
static bool size(struct ssh *c, const byte *data, word32 len, word32 at)
{
    if (at > len || len - at < 8) return false;
    c->cols = number(data + at);
    c->rows = number(data + at + 4);
    c->resized = true;
    return true;
}

static int on_request(WOLFSSH_CHANNEL *channel, const byte *type, word32 len, const byte *data,
                      word32 data_len, int reply, void *arg)
{
    struct ssh *c = arg;
    bool good = false;
    (void)channel; (void)reply;

#define IS(name) (len == sizeof(name) - 1 && memcmp(type, name, len) == 0)
    if (IS("shell") && !c->shell) good = c->shell = true;
    else if (IS("pty-req") && !c->shell) good = data_len >= 4 && number(data) <= data_len - 4 && size(c, data, data_len, 4 + number(data));
    else if (IS("window-change")) good = size(c, data, data_len, 0);
#undef IS                       /* exec, subsystem, env, X11, agent and signal are not here */
    return good ? WOLFSSH_REQ_ACCEPT : WOLFSSH_REQ_REJECT;
}

/* ---- for sshd.zig -------------------------------------------------------- */

int ssh_host_key(const uint8_t seed[SSH_KEY_BYTES], const uint8_t public_key[SSH_KEY_BYTES])
{
    static ed25519_key key;
    static uint8_t der[128];
    int n;

    /* Before wolfSSL takes any memory */
    if (wolfSSL_SetAllocators(take, give, take_again) != 0 || wolfSSH_Init() != WS_SUCCESS) return 0;
    if ((ctx = wolfSSH_CTX_new(WOLFSSH_ENDPOINT_SERVER, NULL)) == NULL) return 0;
    wolfSSH_SetIORecv(ctx, io_receive);
    wolfSSH_SetIOSend(ctx, io_send);
    wolfSSH_SetUserAuth(ctx, on_login);
    wolfSSH_SetUserAuthResult(ctx, on_result);
    wolfSSH_SetUserAuthTypes(ctx, on_types);
    n = wc_ed25519_init(&key);
    if (n == 0) n = wc_ed25519_import_private_key(seed, SSH_KEY_BYTES, public_key, SSH_KEY_BYTES, &key);
    if (n == 0) n = wc_Ed25519KeyToDer(&key, der, sizeof(der));
    wc_ed25519_free(&key);
    if (n > 0) n = wolfSSH_CTX_UsePrivateKey_buffer(ctx, der, (word32)n, WOLFSSH_FORMAT_ASN1) == WS_SUCCESS;
    for (volatile uint8_t *p = der; p < der + sizeof(der); p++) *p = 0;
    if (n == 1
        && wolfSSH_CTX_SetAlgoListKex(ctx, KEX) == WS_SUCCESS
        && wolfSSH_CTX_SetAlgoListCipher(ctx, CIPHER) == WS_SUCCESS
        && wolfSSH_CTX_SetAlgoListMac(ctx, MAC) == WS_SUCCESS
        && wolfSSH_CTX_SetMaxAuthAttempts(ctx, TRIES + OFFERS) == WS_SUCCESS
        && wolfSSH_CTX_SetWindowPacketSize(ctx, WINDOW, WINDOW) == WS_SUCCESS
        && wolfSSH_CTX_SetAppChannels(ctx, 1) == WS_SUCCESS
        && wolfSSH_CTX_SetChannelOpenCb(ctx, on_channel) == WS_SUCCESS
        && wolfSSH_CTX_SetChannelReqAnyCb(ctx, on_request) == WS_SUCCESS) return 1;
    wolfSSH_CTX_free(ctx);
    ctx = NULL;
    return 0;
}

struct ssh *ssh_new(void *link)
{
    struct ssh *c;

    if (ctx == NULL || (c = take(sizeof(*c))) == NULL) return NULL;
    memset(c, 0, sizeof(*c));
    c->link = link;
    if ((c->ssh = wolfSSH_new(ctx)) == NULL) { give(c); return NULL; }
    wolfSSH_SetIOReadCtx(c->ssh, c);
    wolfSSH_SetIOWriteCtx(c->ssh, c);
    wolfSSH_SetUserAuthCtx(c->ssh, c);
    wolfSSH_SetUserAuthResultCtx(c->ssh, c);
    wolfSSH_SetChannelOpenCtx(c->ssh, c);
    wolfSSH_SetChannelReqCtx(c->ssh, c);
    return c;
}

void ssh_free(struct ssh *c)
{
    if (c == NULL) return;
    wolfSSH_free(c->ssh);
    give(c);
}

int ssh_step(struct ssh *c)
{
    int r, error;

    if (c->over) return SSH_OVER;
    c->hungry = false;
    /* What waits goes out before anything more comes in. Else the answers for a client that
     * asks and never reads would take all the memory, which others need too. */
    if (c->in && wolfSSH_OutputPending(c->ssh)) {
        r = wolfSSH_SendPacket(c->ssh);
        if (r == WS_WANT_WRITE || (r == WS_FATAL_ERROR && wolfSSH_get_error(c->ssh) == WS_WANT_WRITE)) return SSH_NOTHING;
        if (r != WS_SUCCESS) { c->over = true; return SSH_OVER; }
    }
    r = c->in ? wolfSSH_worker(c->ssh, NULL) : wolfSSH_accept(c->ssh);
    error = wolfSSH_get_error(c->ssh);
    if (!c->in) {
        if (r == WS_SUCCESS) c->in = true;
        else if (error != WS_WANT_READ && error != WS_AUTH_PENDING) c->over = true;
        /* a second key exchange before the login is only good for keeping us busy */
        else if (c->keyed && wolfSSH_RekeyPending(c->ssh)) c->over = true;
        else if (c->ssh->sessionIdSz != 0 && !wolfSSH_RekeyPending(c->ssh)) c->keyed = true;
        return c->over ? SSH_OVER : c->hungry || c->waiting ? SSH_NOTHING : SSH_SOME;
    }
    switch (r == WS_FATAL_ERROR ? error : r) {
    case WS_SUCCESS: case WS_CHAN_RXD: case WS_REKEYING: case WS_WANT_READ: case WS_WANT_WRITE:
    case WS_EOF:                                /* only the input ends: LOGOFF can be in it */
        return c->hungry ? SSH_NOTHING : SSH_SOME;
    default:
        c->over = true;
        return SSH_OVER;
    }
}

int ssh_keyed(const struct ssh *c) { return c->keyed; }
int ssh_shell(const struct ssh *c) { return c->in && c->shell; }
int ssh_sending(const struct ssh *c) { return c->in && wolfSSH_OutputPending(c->ssh); }

int ssh_window(struct ssh *c, unsigned *cols, unsigned *rows)
{
    if (!c->resized) return 0;
    c->resized = false;
    *cols = c->cols;
    *rows = c->rows;
    return 1;
}

unsigned ssh_read(struct ssh *c, uint8_t *to, unsigned len)
{
    int n = c->over || c->ended || !c->shell ? 0 : wolfSSH_ChannelIdRead(c->ssh, c->id, to, len);
    return n > 0 ? (unsigned)n : 0;
}

unsigned ssh_write(struct ssh *c, const uint8_t *from, unsigned len)
{
    int n;

    if (c->over || c->ended || wolfSSH_OutputPending(c->ssh) || wolfSSH_RekeyPending(c->ssh)) return 0;
    n = wolfSSH_ChannelIdSend(c->ssh, c->id, (byte *)from, len);
    if (n > 0) return (unsigned)n;
    if (n != WS_WINDOW_FULL && n != WS_REKEYING && n != WS_WANT_WRITE) c->over = true;
    return 0;
}

void ssh_exit(struct ssh *c, int status)
{
    /* During a key exchange nothing may go out. The caller tries again. */
    if (c->over || c->ended || !c->shell || wolfSSH_RekeyPending(c->ssh)) return;
    wolfSSH_stream_exit(c->ssh, status);
    c->ended = true;
}

void ssh_disconnect(struct ssh *c)
{
    if (!c->over) wolfSSH_SendDisconnect(c->ssh, WOLFSSH_DISCONNECT_BY_APPLICATION);
    c->over = true;
}
