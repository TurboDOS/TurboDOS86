/* ftp.c - the FTP server of TCPIP.386: RFC 959, passive mode only (also RFC 2428).
 *
 * It has the commands and the connections; files.c has the files. The users are
 * those of Telnet (users.c), with the same limits on wrong tries.
 *
 * Nothing here waits. In each turn of the main loop a transfer moves at most
 * RECORDS records, so Telnet, ping and the other user go on. What the drive has
 * not taken stays in the receive buffer, which closes the TCP window; what the
 * client has not taken stops only its own transfer.
 *
 * Each of the two users has its own port for data, on which we always listen. A
 * connection to it is taken only after PASV or EPSV, only one, and only from the
 * address of the control connection.
 */
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "files.h"
#include "ftp.h"
#include "notes.h"
#include "users.h"
#include "zone.h"
#include "lwip/sys.h"
#include "lwip/tcp.h"

#define PORT        21
#define RECORDS     8           /* 128 bytes each, in one turn */
#define ENTRIES     2           /* of a list, in one turn */
#define TRIES       3
#define LOGIN_MS    60000       /* from connecting until the login */
#define WRONG_MS    2000        /* from a wrong user id or password until the answer */
#define IDLE_MS     300000      /* without a command */
#define DATA_MS     30000       /* from a command until its data connection */
#define STALL_MS    60000       /* a transfer in which nothing moves */
#define SURE_MS     50          /* from the end of the data until an upload counts */
#define CLOSE_MS    5000        /* for the client to take our last words */

/* a control connection */
enum { S_FREE, S_COMMAND, S_CHECK, S_WRONG, S_CLOSE };
/* what goes over the data connection */
enum { T_NONE, T_LIST, T_SEND, T_RECEIVE };

/* What has been received and not used yet; the TCP window is its free space */
struct ring {
    uint8_t byte[TCP_WND];
    unsigned at, len;
};

struct session {
    int state;
    struct tcp_pcb *pcb;            /* NULL: lost, the session is still to be ended */
    bool gone;                      /* the other side has closed */
    ip_addr_t from;
    u32_t connected, since;         /* since: last command, or start of the state */
    struct ring rx;
    int iac;                        /* in a Telnet command: bytes still to be ignored */
    char line[256];
    unsigned line_len;              /* more than fits: too long */
    bool line_bad, line_ready;
    char out[768];                  /* answers not yet given to TCP */
    unsigned out_at, out_len;

    char name[USER_MAX + 1], password[USER_MAX + 1];
    bool named, bad;                /* USER came; it or the password cannot be right */
    const char *why;                /* S_WRONG: the answer */
    int tries;
    bool in, privileged;            /* logged in */
    char dir[FILE_PATH];
    char rename_from[FILE_PATH];    /* "" = no RNFR just before */

    bool passive;                   /* a data connection may come */
    struct tcp_pcb *data;
    bool data_gone;                 /* the client has sent all */
    bool data_lost;                 /* reset */
    bool data_shut;                 /* we have sent all */
    bool data_done;                 /* and the client has it */
    struct ring data_rx;

    int transfer;
    u32_t moved;                    /* when something last moved */
    struct file file;
    u32_t at;                       /* T_SEND: how much has been read */
    struct file_list list;
    bool list_end, names;           /* names: NLST */
    char prefix[FILE_PATH], pattern[16];
    char piece[FILE_PATH + 80];     /* for TCP */
    unsigned piece_len;
};

static struct session sessions[FTP_USERS];
static struct tcp_pcb *listener, *data_listener[FTP_USERS];
static u16_t first_port;
static ip4_addr_t told;             /* the address for PASV, 0 = ours */
static bool ending;
static unsigned n_accepted, n_refused, n_logins, n_wrong, n_sent, n_received, n_failed, n_strangers;
static struct notes logins = { "FTP", "logins", 0, 0, 0 };
static struct notes failures = { "FTP", "connections without a login", 0, 0, 0 };

/* ---- the control connection ---------------------------------------------- */

/* A line for the client. A command is only taken when out is empty, and no
 * command has answers that don't fit into it. */
static void answer(struct session *s, const char *format, ...)
{
    va_list ap;
    int room = (int)(sizeof(s->out) - s->out_len) - 2, n;

    if (room <= 0) return;
    va_start(ap, format);
    n = vsnprintf(s->out + s->out_len, (size_t)room, format, ap);
    va_end(ap);
    if (n < 0) return;
    if (n >= room) n = room - 1;
    s->out_len += (unsigned)n;
    s->out[s->out_len++] = '\r';
    s->out[s->out_len++] = '\n';
}

static void answer_error(struct session *s, int error)
{
    int code = error == FILE_FULL ? 452 : error == FILE_ERROR ? 451 : 550;
    answer(s, "%d %s", code, file_error(error));
}

static void flush(struct session *s)
{
    if (s->pcb == NULL || s->out_len == 0) return;
    while (s->out_at < s->out_len) {
        unsigned len = s->out_len - s->out_at, room = tcp_sndbuf(s->pcb);
        if (len > room) len = room;
        if (len == 0 || tcp_write(s->pcb, s->out + s->out_at, (u16_t)len, TCP_WRITE_FLAG_COPY) != ERR_OK) break;
        s->out_at += len;
    }
    if (s->out_at == s->out_len) s->out_at = s->out_len = 0;
    tcp_output(s->pcb);
}

static void closing(struct session *s, const char *why)
{
    answer(s, "%s", why);
    s->since = sys_now();
    s->state = S_CLOSE;
}

static void ring_put(struct ring *r, struct pbuf *p)
{
    /* It fits: TCP takes no more than its window, which is what the ring has free */
    for (struct pbuf *q = p; q != NULL; q = q->next) {
        for (unsigned i = 0; i < q->len && r->len < sizeof(r->byte); i++)
            r->byte[(r->at + r->len++) % sizeof(r->byte)] = ((uint8_t *)q->payload)[i];
        memset(q->payload, 0, q->len);              /* a password? */
    }
    pbuf_free(p);
}

/* Take bytes until there is a whole line in s->line */
static bool next_line(struct session *s)
{
    unsigned taken = 0;

    while (!s->line_ready && s->rx.len != 0) {
        uint8_t c = s->rx.byte[s->rx.at];
        s->rx.byte[s->rx.at] = 0;
        s->rx.at = (s->rx.at + 1) % sizeof(s->rx.byte);
        s->rx.len--;
        taken++;
        /* Telnet commands, which some clients send before ABOR */
        if (s->iac == 2) { s->iac = c >= 251 && c <= 254 ? 1 : 0; continue; }
        if (s->iac == 1) { s->iac = 0; continue; }
        if (c == 255) { s->iac = 2; continue; }
        if (c == '\n') {
            if (s->line_len != 0 && s->line_len <= sizeof(s->line) && s->line[s->line_len - 1] == '\r') s->line_len--;
            if (s->line_len >= sizeof(s->line)) s->line_bad = true;
            else s->line[s->line_len] = '\0';
            s->line_ready = true;
            break;
        }
        if ((c < ' ' && c != '\r') || c > '~') s->line_bad = true;
        if (s->line_len < sizeof(s->line)) s->line[s->line_len++] = (char)c;
    }
    if (taken != 0 && s->pcb != NULL) tcp_recved(s->pcb, (u16_t)taken);
    return s->line_ready;
}

/* ---- the data connection ------------------------------------------------- */

static void forget(struct tcp_pcb *pcb)
{
    tcp_arg(pcb, NULL);
    tcp_recv(pcb, NULL);
    tcp_sent(pcb, NULL);
    tcp_err(pcb, NULL);
}

/* No data connection any more. Unless all has been sent it is reset, so that the
 * client does not take what it has for a whole file. */
static void drop_data(struct session *s, bool reset)
{
    if (s->data != NULL) {
        struct tcp_pcb *pcb = s->data;
        s->data = NULL;
        forget(pcb);
        if (reset || tcp_close(pcb) != ERR_OK) tcp_abort(pcb);
    }
    s->passive = s->data_gone = s->data_lost = s->data_shut = s->data_done = false;
    s->data_rx.at = s->data_rx.len = 0;
    s->piece_len = 0;
}

static err_t on_data(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err)
{
    struct session *s = arg;
    (void)err;

    if (p != NULL) { ring_put(&s->data_rx, p); s->moved = sys_now(); return ERR_OK; }
    s->data_gone = true;
    s->moved = sys_now();
    if (s->data_shut) {                 /* both sides have closed: lwIP ends it alone */
        s->data_done = true;
        forget(pcb);
        s->data = NULL;
    }
    return ERR_OK;
}

static err_t on_data_sent(void *arg, struct tcp_pcb *pcb, u16_t len)
{
    struct session *s = arg;
    (void)pcb; (void)len;
    s->moved = sys_now();
    return ERR_OK;
}

static void on_data_error(void *arg, err_t err)
{
    struct session *s = arg;
    s->data = NULL;
    if (err == ERR_CLSD && s->data_shut) s->data_done = true;       /* closed in the normal way */
    else s->data_lost = true;
}

static err_t on_data_accept(void *arg, struct tcp_pcb *pcb, err_t err)
{
    struct session *s = arg;

    if (err != ERR_OK || pcb == NULL) return ERR_VAL;
    if (s->state != S_COMMAND || !s->passive || s->data != NULL || !ip_addr_cmp(&pcb->remote_ip, &s->from)) {
        n_strangers++;
        tcp_abort(pcb);
        return ERR_ABRT;
    }
    s->passive = false;
    s->data = pcb;
    s->moved = sys_now();
    tcp_arg(pcb, s);
    tcp_recv(pcb, on_data);
    tcp_sent(pcb, on_data_sent);
    tcp_err(pcb, on_data_error);
    return ERR_OK;
}

/* ---- transfers ----------------------------------------------------------- */

/* Is there, or will there be, a data connection for this command? */
static bool have_data(struct session *s)
{
    if (s->passive || (s->data != NULL && !s->data_lost)) return true;
    answer(s, "425 Use PASV or EPSV first");
    return false;
}

static void begin(struct session *s, int transfer, const char *what)
{
    s->transfer = transfer;
    s->moved = sys_now();
    s->piece_len = 0;
    answer(s, "150 %s", what);
}

/* The transfer has ended without success */
static void fail(struct session *s)
{
    if (s->transfer == T_SEND) file_close(&s->file);
    if (s->transfer == T_RECEIVE) file_abandon(&s->file);
    s->transfer = T_NONE;
    s->since = sys_now();
    n_failed++;
    drop_data(s, true);
}

static bool matches(const char *pattern, const char *name)
{
    for (; *pattern; pattern++, name++) {
        if (*pattern == '*') {
            do { if (matches(pattern + 1, name)) return true; } while (*name++);
            return false;
        }
        if (*name == '\0' || (*pattern != '?' && *pattern != *name)) return false;
    }
    return *name == '\0';
}

static void list_line(struct session *s, const struct file_info *f)
{
    static const char month[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    unsigned m = f->date >> 5 & 15, d = f->date & 31, y = 1980 + (f->date >> 9);

    if (m < 1 || m > 12 || d == 0) { m = d = 1; y = 1980; }
    if (s->names) snprintf(s->piece, sizeof(s->piece), "%s%s\r\n", s->prefix, f->name);
    else snprintf(s->piece, sizeof(s->piece), "%s   1 turbodos turbodos %10lu %.3s %2u  %4u %s\r\n",
                  f->dir ? "drwxr-xr-x" : f->readonly ? "-r--r--r--" : "-rw-r--r--",
                  (unsigned long)f->length, month + 3 * (m - 1), d, y, f->name);
    s->piece_len = strlen(s->piece);
}

/* The next piece for the client into s->piece; none: that was all */
static int next_piece(struct session *s)
{
    struct file_info info;
    int r;

    if (s->transfer == T_SEND) {
        r = file_read(&s->file, s->at, (uint8_t *)s->piece, &s->piece_len);
        s->at += s->piece_len;
        return r;
    }
    if (s->list_end) return FILE_OK;
    r = file_next(&s->list, &info);
    if (r == FILE_END) { s->list_end = true; return FILE_OK; }
    if (r == FILE_OK && (s->pattern[0] == '\0' || matches(s->pattern, info.name))) list_line(s, &info);
    return r;
}

static bool send_data(struct session *s)
{
    int limit = s->transfer == T_SEND ? RECORDS : ENTRIES;
    bool wrote = false;

    if (s->data_shut) {
        if (s->data != NULL && s->data->snd_queuelen == 0) s->data_done = true;
        if (!s->data_done) return false;
        if (s->transfer == T_SEND) { file_close(&s->file); n_sent++; }
        s->transfer = T_NONE;
        s->since = sys_now();
        drop_data(s, false);
        answer(s, "226 Done");
        return true;
    }
    for (int i = 0; i < limit; i++) {
        if (s->piece_len == 0) {
            bool end;
            int r;
            if (tcp_sndbuf(s->data) < sizeof(s->piece)) break;
            r = next_piece(s);
            if (r != FILE_OK) { fail(s); answer_error(s, r); return true; }
            end = s->transfer == T_SEND ? s->piece_len == 0 : s->list_end;
            if (end) {
                /* FIN goes out with the last data, and the client confirms both */
                tcp_nagle_disable(s->data);
                if (tcp_shutdown(s->data, 0, 1) == ERR_OK) { s->data_shut = true; s->moved = sys_now(); }
                break;
            }
            wrote = true;                           /* also a name that does not match */
            if (s->piece_len == 0) continue;
        }
        if (tcp_write(s->data, s->piece, (u16_t)s->piece_len, TCP_WRITE_FLAG_COPY) != ERR_OK) break;
        s->piece_len = 0;
        wrote = true;
    }
    if (s->data != NULL) tcp_output(s->data);
    return wrote;
}

static bool receive_data(struct session *s)
{
    struct ring *r = &s->data_rx;
    unsigned taken = 0;
    int e = FILE_OK;

    while (e == FILE_OK && r->len != 0 && taken < RECORDS * FILE_REC) {
        unsigned n = sizeof(r->byte) - r->at;
        if (n > r->len) n = r->len;
        if (n > FILE_REC) n = FILE_REC;
        e = file_write(&s->file, r->byte + r->at, n);
        r->at = (r->at + n) % sizeof(r->byte);
        r->len -= n;
        taken += n;
    }
    if (e != FILE_OK) { fail(s); answer_error(s, e); return true; }
    if (taken != 0) {
        s->moved = sys_now();
        if (s->data != NULL) tcp_recved(s->data, (u16_t)taken);
        return true;
    }
    /* The end of the data looks the same if the client was killed. Then the end of
     * its control connection comes too, and that can be a moment later. */
    if (!s->data_gone || sys_now() - s->moved < SURE_MS) return false;
    e = file_commit(&s->file);                      /* all of it is there */
    s->transfer = T_NONE;
    s->since = sys_now();
    drop_data(s, false);
    if (e == FILE_OK) { n_received++; answer(s, "226 Stored"); }
    else { n_failed++; answer_error(s, e); }
    return true;
}

static bool transfer(struct session *s)
{
    if (s->data_lost) { fail(s); answer(s, "426 The data connection was lost"); return true; }
    if (s->data == NULL && !s->data_done) {
        if (sys_now() - s->moved < DATA_MS) return false;
        fail(s);
        answer(s, "425 No data connection came");
        return true;
    }
    if (sys_now() - s->moved > STALL_MS) {
        fail(s);
        answer(s, "426 Nothing moved for a minute, given up");
        return true;
    }
    return s->transfer == T_RECEIVE ? receive_data(s) : send_data(s);
}

/* ---- commands ------------------------------------------------------------ */

static bool path_of(struct session *s, const char *arg, char path[FILE_PATH])
{
    int r = file_path(path, s->dir, arg);
    if (r != FILE_OK) answer_error(s, r);
    return r == FILE_OK;
}

static void done(struct session *s, int result, const char *text)
{
    if (result == FILE_OK) answer(s, "%s", text);
    else answer_error(s, result);
}

static void c_user(struct session *s, char *arg)
{
    if (s->in) { answer(s, "503 You are logged on already"); return; }
    s->named = true;
    s->bad = strlen(arg) > USER_MAX;
    strcpy(s->name, s->bad ? "" : arg);
    answer(s, "331 Enter the password");            /* also for a user who does not exist */
}

static void c_pass(struct session *s, char *arg)
{
    if (s->in || !s->named) { answer(s, "503 USER comes first"); return; }
    if (strlen(arg) > USER_MAX) s->bad = true;
    else strcpy(s->password, arg);
    memset(arg, 0, strlen(arg));
    s->since = sys_now();
    s->state = S_CHECK;
}

static void c_quit(struct session *s, char *arg) { (void)arg; closing(s, "221 Bye"); }
static void c_noop(struct session *s, char *arg) { (void)arg; answer(s, "200 OK"); }
static void c_syst(struct session *s, char *arg) { (void)arg; answer(s, "215 UNIX Type: L8 (TurboDOS)"); }

static void c_feat(struct session *s, char *arg)
{
    (void)arg;
    answer(s, "211-Features:\r\n EPSV\r\n MDTM\r\n PASV\r\n SIZE\r\n211 End");
}

/* Nothing is converted: text files of TurboDOS have CR LF, as the network wants */
static void c_type(struct session *s, char *arg)
{
    if (!strcasecmp(arg, "A") || !strcasecmp(arg, "A N") || !strcasecmp(arg, "I") || !strcasecmp(arg, "L 8"))
        answer(s, "200 OK, the bytes of a file are never changed");
    else answer(s, "504 Only TYPE A and TYPE I");
}

static void c_mode(struct session *s, char *arg)
{
    answer(s, strcasecmp(arg, "S") ? "504 Only MODE S" : "200 OK");
}

static void c_stru(struct session *s, char *arg)
{
    answer(s, strcasecmp(arg, "F") ? "504 Only STRU F" : "200 OK");
}

static void c_pwd(struct session *s, char *arg)
{
    (void)arg;
    answer(s, "257 \"%s\" is the current directory", s->dir);
}

static void c_cwd(struct session *s, char *arg)
{
    char path[FILE_PATH];
    struct file_info info;
    int r;

    if (!path_of(s, arg, path)) return;
    r = file_info(path, &info);
    if (r == FILE_OK && !info.dir) answer(s, "550 That is not a directory");
    else {
        if (r == FILE_OK) strcpy(s->dir, path);
        done(s, r, "250 OK");
    }
}

static void c_cdup(struct session *s, char *arg) { (void)arg; c_cwd(s, ".."); }

static void c_pasv(struct session *s, char *arg)
{
    unsigned port = first_port + (unsigned)(s - sessions);
    const ip4_addr_t *a = ip4_addr_isany_val(told) ? ip_2_ip4(&s->pcb->local_ip) : &told;

    (void)arg;
    drop_data(s, true);
    s->passive = true;
    answer(s, "227 Entering Passive Mode (%u,%u,%u,%u,%u,%u)", ip4_addr1(a), ip4_addr2(a),
           ip4_addr3(a), ip4_addr4(a), port >> 8, port & 255);
}

static void c_epsv(struct session *s, char *arg)
{
    if (!strcasecmp(arg, "ALL")) { answer(s, "200 OK"); return; }
    if (*arg && strcmp(arg, "1") != 0) { answer(s, "522 Only IPv4, use (1)"); return; }
    drop_data(s, true);
    s->passive = true;
    answer(s, "229 Entering Extended Passive Mode (|||%u|)", first_port + (unsigned)(s - sessions));
}

static void c_port(struct session *s, char *arg)
{
    (void)arg;
    answer(s, "502 No active mode here: use passive mode (PASV or EPSV)");
}

static void list(struct session *s, char *arg, bool names)
{
    char path[FILE_PATH], *last;
    struct file_info info;
    int r;

    while (*arg == '-') {                           /* options like -la, as for ls */
        while (*arg && *arg != ' ') arg++;
        while (*arg == ' ') arg++;
    }
    s->names = names;
    s->list_end = false;
    s->pattern[0] = s->prefix[0] = '\0';
    last = strrchr(arg, '/');
    last = last ? last + 1 : arg;
    if (strchr(last, '*') || strchr(last, '?')) {           /* names like *.TXT, which mget of some clients needs */
        if (strlen(last) >= sizeof(s->pattern)) { answer_error(s, FILE_NAME); return; }
        for (unsigned i = 0; (s->pattern[i] = (char)toupper((unsigned char)last[i])) != '\0'; i++) { }
        if (!strcmp(s->pattern, "*.*")) s->pattern[1] = '\0';
        *last = '\0';
    }
    if (strlen(arg) + 2 > sizeof(s->prefix)) { answer_error(s, FILE_NAME); return; }
    if (!path_of(s, arg, path)) return;
    r = file_info(path, &info);
    if (r != FILE_OK) { answer_error(s, r); return; }
    if (!have_data(s)) return;
    if (info.dir) {
        r = file_list(&s->list, path);
        if (r != FILE_OK) { answer_error(s, r); return; }
        strcpy(s->prefix, arg);                     /* so that the names work in RETR */
        if (*arg && arg[strlen(arg) - 1] != '/') strcat(s->prefix, "/");
    }
    begin(s, T_LIST, "Here is the list");
    if (!info.dir) {
        last = strrchr(arg, '/');
        if (last != NULL) { last[1] = '\0'; strcpy(s->prefix, arg); }
        list_line(s, &info);
        s->list_end = true;
    }
}

static void c_list(struct session *s, char *arg) { list(s, arg, false); }
static void c_nlst(struct session *s, char *arg) { list(s, arg, true); }

static void c_retr(struct session *s, char *arg)
{
    char path[FILE_PATH];
    int r;

    if (!path_of(s, arg, path) || !have_data(s)) return;
    r = file_open(&s->file, path);
    if (r != FILE_OK) { answer_error(s, r); return; }
    s->at = 0;
    begin(s, T_SEND, "Here is the file");
}

static void c_stor(struct session *s, char *arg)
{
    char path[FILE_PATH];
    int r;

    if (!path_of(s, arg, path) || !have_data(s)) return;
    r = file_create(&s->file, path, (int)(s - sessions));
    if (r != FILE_OK) { answer_error(s, r); return; }
    begin(s, T_RECEIVE, "Send the file");
}

static void c_dele(struct session *s, char *arg)
{
    char path[FILE_PATH];
    if (path_of(s, arg, path)) done(s, file_delete(path), "250 Deleted");
}

static void c_mkd(struct session *s, char *arg)
{
    char path[FILE_PATH], text[FILE_PATH + 16];
    if (!path_of(s, arg, path)) return;
    snprintf(text, sizeof(text), "257 \"%s\" made", path);
    done(s, file_mkdir(path), text);
}

static void c_rmd(struct session *s, char *arg)
{
    char path[FILE_PATH];
    if (path_of(s, arg, path)) done(s, file_rmdir(path), "250 Deleted");
}

static void c_rnfr(struct session *s, char *arg)
{
    char path[FILE_PATH];
    struct file_info info;
    int r;

    if (!path_of(s, arg, path)) return;
    r = strlen(path) < 3 ? FILE_DENIED : file_info(path, &info);       /* a drive has no name to change */
    if (r == FILE_OK) strcpy(s->rename_from, path);
    done(s, r, "350 Now RNTO");
}

static void c_rnto(struct session *s, char *arg)
{
    char path[FILE_PATH];

    if (s->rename_from[0] == '\0') { answer(s, "503 RNFR comes first"); return; }
    if (path_of(s, arg, path)) done(s, file_rename(s->rename_from, path), "250 Renamed");
}

/* About a file; false: it is none, and that has been said */
static bool about(struct session *s, const char *arg, struct file_info *info)
{
    char path[FILE_PATH];
    int r;

    if (!path_of(s, arg, path)) return false;
    r = file_info(path, info);
    if (r == FILE_OK && info->dir) r = FILE_ISDIR;
    if (r != FILE_OK) answer_error(s, r);
    return r == FILE_OK;
}

static void c_size(struct session *s, char *arg)
{
    struct file_info info;
    if (about(s, arg, &info)) answer(s, "213 %lu", (unsigned long)info.length);
}

static void c_mdtm(struct session *s, char *arg)
{
    struct file_info f;
    struct zone_time t;
    uint32_t utc;

    if (!about(s, arg, &f)) return;
    utc = zone_utc(f.date, f.time);
    if (utc == 0) { answer(s, "550 That file has no date"); return; }
    zone_split(utc, &t);
    answer(s, "213 %04u%02u%02u%02u%02u%02u", t.year, t.month, t.day, t.hour, t.minute, t.second);
}

static void c_abor(struct session *s, char *arg)
{
    (void)arg;
    if (s->transfer != T_NONE) { fail(s); answer(s, "426 The transfer was ended"); }
    else drop_data(s, true);
    answer(s, "226 OK");
}

enum { OPEN = 1, ARG = 2 };         /* allowed before the login; needs something after it */
static const struct {
    char name[5];
    int flags;
    void (*run)(struct session *s, char *arg);
} commands[] = {
    { "USER", OPEN | ARG, c_user }, { "PASS", OPEN, c_pass }, { "QUIT", OPEN, c_quit }, { "NOOP", OPEN, c_noop },
    { "SYST", OPEN, c_syst }, { "FEAT", OPEN, c_feat }, { "ABOR", OPEN, c_abor },
    { "TYPE", ARG, c_type }, { "MODE", ARG, c_mode }, { "STRU", ARG, c_stru },
    { "PWD", 0, c_pwd }, { "XPWD", 0, c_pwd }, { "CWD", ARG, c_cwd }, { "CDUP", 0, c_cdup },
    { "PASV", 0, c_pasv }, { "EPSV", 0, c_epsv }, { "PORT", 0, c_port }, { "EPRT", 0, c_port },
    { "LIST", 0, c_list }, { "NLST", 0, c_nlst }, { "RETR", ARG, c_retr }, { "STOR", ARG, c_stor },
    { "DELE", ARG, c_dele }, { "RNFR", ARG, c_rnfr }, { "RNTO", ARG, c_rnto },
    { "MKD", ARG, c_mkd }, { "RMD", ARG, c_rmd }, { "SIZE", ARG, c_size }, { "MDTM", ARG, c_mdtm },
};

static void line_used(struct session *s)
{
    memset(s->line, 0, sizeof(s->line));
    s->line_len = 0;
    s->line_ready = s->line_bad = false;
}

/* Do the next command, if there is one. During a transfer only ABOR; what else
 * comes waits for its end. */
static bool command(struct session *s)
{
    char *arg;
    unsigned i;

    if (s->out_len != 0 || !next_line(s)) return false;
    if (s->transfer != T_NONE && (s->line_bad || strcasecmp(s->line, "ABOR") != 0)) return false;
    s->since = sys_now();
    if (s->line_bad) {
        s->rename_from[0] = '\0';
        answer(s, "500 The line is too long or has characters that no command has");
        line_used(s);
        return true;
    }
    arg = strchr(s->line, ' ');
    if (arg != NULL) *arg++ = '\0';
    else arg = s->line + strlen(s->line);
    for (i = 0; i < sizeof(commands) / sizeof(commands[0]); i++)
        if (strcasecmp(s->line, commands[i].name) == 0) break;
    if (i == sizeof(commands) / sizeof(commands[0])) answer(s, "502 No such command here");
    else if (!s->in && !(commands[i].flags & OPEN)) answer(s, "530 Log on first");
    else if (*arg == '\0' && (commands[i].flags & ARG)) answer(s, "501 Something is missing after %s", commands[i].name);
    else commands[i].run(s, arg);
    if (i == sizeof(commands) / sizeof(commands[0]) || commands[i].run != c_rnfr) s->rename_from[0] = '\0';
    line_used(s);
    return true;
}

/* ---- the login ----------------------------------------------------------- */

static bool check(struct session *s)
{
    int r = s->bad ? USERS_PASSWORD : users_login(s->name, s->password, &s->privileged);

    if (r == USERS_LATER) return false;
    memset(s->password, 0, sizeof(s->password));
    s->named = false;
    if (r == USERS_OK) {
        s->in = true;
        s->state = S_COMMAND;
        strcpy(s->dir, "/");
        n_logins++;
        if (notes_may_print(&logins)) printf("TCPIP: FTP: %s logged on from %s\n", s->name, ipaddr_ntoa(&s->from));
        answer(s, "230 Welcome. The directories are the drives.");
    } else {
        if (r == USERS_PASSWORD || r == USERS_UNKNOWN) { s->why = "530 Wrong user id or password"; n_wrong++; }
        else s->why = "530 Unable to log on";
        s->since = sys_now();
        s->state = S_WRONG;
    }
    return true;
}

/* ---- TCP ----------------------------------------------------------------- */

static err_t on_receive(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err)
{
    struct session *s = arg;
    (void)pcb; (void)err;

    if (p == NULL) s->gone = true;
    else ring_put(&s->rx, p);
    return ERR_OK;
}

static void on_error(void *arg, err_t err)
{
    struct session *s = arg;
    (void)err;
    s->pcb = NULL;
}

static err_t on_accept(void *arg, struct tcp_pcb *pcb, err_t err)
{
    static const char full[] = "421 All connections are in use. Try again later.\r\n";
    struct session *s = sessions;
    (void)arg;

    if (err != ERR_OK || pcb == NULL) return ERR_VAL;
    while (s < sessions + FTP_USERS && s->state != S_FREE) s++;
    if (s == sessions + FTP_USERS || ending) {
        n_refused++;
        tcp_write(pcb, full, sizeof(full) - 1, 0);
        if (tcp_close(pcb) == ERR_OK) return ERR_OK;
        tcp_abort(pcb);
        return ERR_ABRT;
    }
    n_accepted++;
    memset(s, 0, sizeof(*s));
    s->pcb = pcb;
    s->state = S_COMMAND;
    ip_addr_copy(s->from, pcb->remote_ip);
    s->connected = s->since = sys_now();
    tcp_arg(pcb, s);
    tcp_recv(pcb, on_receive);
    tcp_err(pcb, on_error);
    tcp_nagle_disable(pcb);
    ip_set_option(pcb, SOF_KEEPALIVE);
    pcb->keep_idle = 60000;                 /* a dead client is noticed in two minutes */
    pcb->keep_intvl = 10000;
    pcb->keep_cnt = 6;
    answer(s, "220 TurboDOS FTP");
    return ERR_OK;
}

static void end(struct session *s)
{
    if (s->transfer != T_NONE) fail(s);
    drop_data(s, true);
    if (s->pcb != NULL) {
        forget(s->pcb);
        /* with unread input tcp_close would reset it and lose our last words */
        if (s->rx.len != 0) tcp_recved(s->pcb, (u16_t)s->rx.len);
        if (tcp_close(s->pcb) != ERR_OK) tcp_abort(s->pcb);
    }
    if (!s->in && !ending && notes_may_print(&failures))
        printf("TCPIP: FTP: no login from %s, %d wrong\n", ipaddr_ntoa(&s->from), s->tries);
    memset(s, 0, sizeof(*s));                   /* S_FREE, and nothing left of what was typed */
}

/* -------------------------------------------------------------------------- */

static bool serve(struct session *s)
{
    bool some = false;

    /* Without its control connection an upload is not complete, whatever came */
    if (s->pcb == NULL || s->gone) { end(s); return true; }
    flush(s);
    if (!s->in && s->state != S_CLOSE && sys_now() - s->connected > LOGIN_MS) closing(s, "421 No login in time, closing");
    switch (s->state) {
    case S_COMMAND:
        if (command(s)) some = true;
        if (s->state == S_COMMAND && s->transfer != T_NONE && transfer(s)) some = true;
        if (s->state == S_COMMAND && s->transfer == T_NONE && sys_now() - s->since > IDLE_MS)
            closing(s, "421 No command for five minutes, closing");
        break;
    case S_CHECK:
        some = check(s);
        break;
    case S_WRONG:
        if (sys_now() - s->since < WRONG_MS) break;
        s->state = S_COMMAND;
        s->since = sys_now();
        if (++s->tries < TRIES) answer(s, "%s", s->why);
        else { answer(s, "%s", s->why); closing(s, "421 Too many tries, closing"); }
        some = true;
        break;
    case S_CLOSE:
        if (s->out_len == 0 || sys_now() - s->since > CLOSE_MS) { end(s); return true; }
        break;
    }
    flush(s);
    return some;
}

bool ftp_poll(void)
{
    static unsigned first;
    bool some = false;

    if (listener == NULL) return false;
    first++;                                    /* neither user is always the first */
    for (unsigned i = 0; i < FTP_USERS; i++) {
        struct session *s = &sessions[(first + i) % FTP_USERS];
        if (s->state != S_FREE && serve(s)) some = true;
    }
    notes_poll(&logins);
    notes_poll(&failures);
    return some;
}

static struct tcp_pcb *listen_on(u16_t port, void *arg, tcp_accept_fn accept)
{
    struct tcp_pcb *pcb = tcp_new(), *l;

    if (pcb == NULL || tcp_bind(pcb, IP_ADDR_ANY, port) != ERR_OK) return NULL;
    l = tcp_listen_with_backlog(pcb, 4);
    if (l == NULL) return NULL;
    tcp_arg(l, arg);
    tcp_accept(l, accept);
    return l;
}

bool ftp_start(u16_t data_port, const ip4_addr_t *address)
{
    first_port = data_port;
    told = *address;
    for (int i = 0; i < FTP_USERS; i++) {
        data_listener[i] = listen_on((u16_t)(data_port + i), &sessions[i], on_data_accept);
        if (data_listener[i] == NULL) return false;
    }
    listener = listen_on(PORT, NULL, on_accept);
    return listener != NULL;
}

void ftp_counts(void)
{
    if (listener == NULL) return;
    printf("TCPIP: FTP connections %u, refused %u, logins %u, wrong tries %u\n", n_accepted, n_refused, n_logins, n_wrong);
    printf("TCPIP: FTP files sent %u, received %u, failed transfers %u, data connections refused %u\n",
           n_sent, n_received, n_failed, n_strangers);
}

void ftp_stop(void)
{
    if (listener == NULL) return;
    ending = true;
    for (struct session *s = sessions; s < sessions + FTP_USERS; s++) {
        if (s->state == S_FREE) continue;
        if (s->out_len == 0) answer(s, "421 TCPIP.386 is ending");
        flush(s);
        end(s);
    }
    tcp_close(listener);
    listener = NULL;
    for (int i = 0; i < FTP_USERS; i++) tcp_close(data_listener[i]);
}
