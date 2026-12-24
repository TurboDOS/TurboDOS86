/* sftp.c - the SFTP server of TCPIPS.386: version 3 of the protocol, as OpenSSH and
 * WinSCP use it (draft-ietf-secsh-filexfer-02).
 *
 * ssh.c has the connection and the channel, files.c the files, with the same rules as
 * for FTP: "/" is the list of drives, names are 8.3, and an upload has a temporary name
 * until the client closes it. If the connection ends before that, the old file stays.
 *
 * Requests are done one after the other, and the next one is taken from the channel
 * only when there is room for its answer. So a client can send as many ahead as it
 * likes: they fill the channel's window, and then it has to wait. In each turn of the
 * main loop at most RECORDS records are moved, as with FTP. The data of a WRITE goes
 * to the file as it comes, and that of a READ to the client, so a request can be longer
 * than anything here.
 *
 * WinSCP sends a file of 100 KB or more as NAME.EXT.filepart, deletes NAME.EXT and
 * renames. That is no name of TurboDOS, and need not be one: such a file is an upload
 * that keeps its temporary name until it is renamed. Only the connection that sends it
 * sees it, and it does not outlive that connection.
 */
#include <stdio.h>
#include <string.h>

#include "files.h"
#include "sftp.h"
#include "ssh.h"
#include "lwip/sys.h"

#define RECORDS     8           /* 128 bytes each, in one turn */
#define ENTRIES     2           /* of a list, in one turn */
#define NAMES       16          /* of a list, in one answer */
#define FILES       4           /* open at once, for each user */
#define LISTS       2
#define REQUEST_MAX (256 * 1024 + 1024)     /* what OpenSSH's server takes */
#define DATA_MAX    32768       /* of one READ; a client asks again for the rest */
#define ROOM        400         /* for any answer except data and a list */
#define ENTRY_ROOM  160         /* for a name in a list */
#define STALL_MS    60000       /* in the middle of something, and nothing moves */
#define IDLE_MS     1800000     /* no request */

enum {
    T_INIT = 1, T_VERSION, T_OPEN, T_CLOSE, T_READ, T_WRITE, T_LSTAT, T_FSTAT, T_SETSTAT, T_FSETSTAT,
    T_OPENDIR, T_READDIR, T_REMOVE, T_MKDIR, T_RMDIR, T_REALPATH, T_STAT, T_RENAME,
    T_STATUS = 101, T_HANDLE, T_DATA, T_NAME, T_ATTRS
};
/* status codes */
enum { X_OK, X_EOF, X_NO_FILE, X_DENIED, X_FAILURE, X_BAD, X_UNSUPPORTED = 8 };
/* of OPEN */
enum { F_READ = 1, F_WRITE = 2, F_APPEND = 4, F_CREAT = 8, F_TRUNC = 16, F_EXCL = 32 };
/* attributes */
enum { A_SIZE = 1, A_MODE = 4, A_TIMES = 8 };

/* what is going on with a request */
enum { W_REQUEST, W_SKIP, W_WRITE, W_CLOSE, W_READ, W_LIST };

struct open_file {
    enum { FREE, READING, WRITING, WAITING } state;     /* WAITING: a .filepart that is closed */
    uint32_t handle;
    struct file f;
    uint16_t date, time;                /* READING */
    bool partial;                       /* it was opened as NAME.EXT.filepart */
    bool changed;
    bool failed;                        /* something is missing in it: it will not be kept */
    bool append;
    uint32_t announced;                 /* the length that WinSCP told us in OPEN, or NOT_KNOWN */
    uint32_t since;
    /* WRITING without F_TRUNC: the old file. What the client does not write stays as it
     * was, so it is copied. */
    bool has_old;
    struct file old;
};
#define NOT_KNOWN 0xFFFFFFFFu

struct open_list {
    uint32_t handle;                    /* 0: free */
    char dir[FILE_PATH];
    struct file_list l;
    bool end;
};

struct sftp {
    struct ssh *c;                      /* NULL: free */
    bool greeted, broken;
    uint32_t moved;                     /* when something last did */
    uint32_t last_handle;

    int work;
    uint8_t in[1024];                   /* a request, without the data of a WRITE */
    unsigned in_len;
    uint32_t left;                      /* what of the request is still to come */
    uint32_t id;
    int code;                           /* the answer after W_SKIP and W_WRITE */
    const char *text;

    struct open_file *file;             /* W_WRITE, W_CLOSE, W_READ */
    uint32_t at, count;
    struct open_list *list;             /* W_LIST */
    unsigned names;

    uint8_t out[4096];                  /* what a channel packet can have */
    unsigned out_at, out_len;

    struct open_file files[FILES];
    struct open_list lists[LISTS];
};

static struct sftp users[SFTP_USERS];
static unsigned n_begun, n_refused, n_sent, n_received, n_lost;

/* ---- answers ------------------------------------------------------------- */

/* The answers fit: a request is not taken without ROOM */
static void put8(struct sftp *s, unsigned v) { if (s->out_len < sizeof(s->out)) s->out[s->out_len++] = (uint8_t)v; }

static void put32(struct sftp *s, uint32_t v)
{
    for (int i = 24; i >= 0; i -= 8) put8(s, v >> i & 255);
}

static void put_text(struct sftp *s, const char *t)
{
    put32(s, strlen(t));
    while (*t) put8(s, (uint8_t)*t++);
}

/* Start one, and return where its length must go */
static unsigned start(struct sftp *s, int type)
{
    unsigned at = s->out_len;
    put32(s, 0);
    put8(s, (unsigned)type);
    put32(s, s->id);
    return at;
}

static void patch(struct sftp *s, unsigned at, uint32_t v)
{
    for (int i = 0; i < 4; i++) s->out[at + i] = (uint8_t)(v >> (24 - 8 * i));
}

static void finish(struct sftp *s, unsigned at) { patch(s, at, s->out_len - at - 4); }

static void status(struct sftp *s, int code, const char *text)
{
    unsigned at = start(s, T_STATUS);
    put32(s, (uint32_t)code);
    put_text(s, text);
    put_text(s, "");
    finish(s, at);
}

static int code_of(int error)
{
    switch (error) {
    case FILE_OK: return X_OK;
    case FILE_END: return X_EOF;
    case FILE_NONE: return X_NO_FILE;
    case FILE_READONLY: case FILE_DENIED: return X_DENIED;
    default: return X_FAILURE;                  /* version 3 has no others */
    }
}

static void result(struct sftp *s, int error) { status(s, code_of(error), file_error(error)); }

/* Seconds since 1970. A file has the time of the machine's clock, and that is taken to
 * be UTC: TurboDOS knows no zones. */
static uint32_t unix_time(uint16_t date, uint16_t time)
{
    static const uint16_t before[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    unsigned y = date >> 9, m = date >> 5 & 15, d = date & 31;
    uint32_t days;

    if (m < 1 || m > 12 || d == 0) return 0;
    /* 1980 was a leap year; the DOS format ends before 2100 is not one, or in 2107 */
    days = y * 365 + (y + 3) / 4 + before[m - 1] + (d - 1) + (y % 4 == 0 && m > 2) + 3652;
    if (y > 120 || (y == 120 && m > 2)) days--;
    return days * 86400 + (time >> 11) * 3600u + (time >> 5 & 63u) * 60 + (time & 31u) * 2;
}

static unsigned mode_of(const struct file_info *i)
{
    return i->dir ? 040755 : i->readonly ? 0100444 : 0100644;
}

static void put_attributes(struct sftp *s, const struct file_info *i)
{
    uint32_t t = unix_time(i->date, i->time);

    put32(s, t ? A_SIZE | A_MODE | A_TIMES : A_SIZE | A_MODE);
    put32(s, 0);
    put32(s, i->length);
    put32(s, mode_of(i));
    if (t) { put32(s, t); put32(s, t); }
}

static void attributes(struct sftp *s, const struct file_info *i)
{
    unsigned at = start(s, T_ATTRS);
    put_attributes(s, i);
    finish(s, at);
}

static void answer_handle(struct sftp *s, uint32_t handle)
{
    unsigned at = start(s, T_HANDLE);
    put32(s, 4);
    put32(s, handle);
    finish(s, at);
}

/* ---- reading a request --------------------------------------------------- */

struct reader {
    const uint8_t *p;
    unsigned n;
    bool bad;                           /* it was shorter than it said */
};

static uint32_t get32(struct reader *r)
{
    uint32_t v = 0;
    if (r->n < 4) { r->bad = true; r->n = 0; return 0; }
    for (int i = 0; i < 4; i++) v = v << 8 | *r->p++;
    r->n -= 4;
    return v;
}

/* Lengths and positions. What no file here can have is NOT_KNOWN. */
static uint32_t get64(struct reader *r)
{
    uint32_t high = get32(r), low = get32(r);
    return high ? NOT_KNOWN : low;
}

/* A path, as it was sent. False: it cannot be one of ours. */
static bool get_text(struct reader *r, char to[256])
{
    uint32_t len = get32(r);
    bool good = len < 256;

    to[0] = '\0';
    if (len > r->n) { r->bad = true; r->n = 0; return false; }
    for (uint32_t i = 0; i < len; i++) {
        uint8_t c = *r->p++;
        if (c < ' ' || c > '~') good = false;
        if (good) to[i] = (char)c;
    }
    r->n -= len;
    if (!good) return false;
    to[len] = '\0';
    return true;
}

static uint32_t get_handle(struct reader *r)
{
    if (get32(r) == 4) return get32(r);
    r->bad = true;
    return 0;
}

/* The attributes, of which only the length matters */
static uint32_t get_length(struct reader *r)
{
    uint32_t flags = get32(r);
    return flags & A_SIZE ? get64(r) : NOT_KNOWN;
}

/* ---- names --------------------------------------------------------------- */

#define PART ".filepart"

/* The path that a client typed; part: it was one of WinSCP's NAME.EXT.filepart, and path
 * is that of NAME.EXT */
static int path_of(struct reader *r, char path[FILE_PATH], bool *part)
{
    char typed[256];
    size_t len;

    *part = false;
    if (!get_text(r, typed)) return FILE_NAME;
    len = strlen(typed);
    if (len > sizeof(PART) - 1 && strcasecmp(typed + len - (sizeof(PART) - 1), PART) == 0) {
        typed[len - (sizeof(PART) - 1)] = '\0';
        *part = true;
    }
    int e = file_path(path, "/", typed);
    /* a drive or "/" has none */
    if (e == FILE_OK && *part && (typed[strlen(typed) - 1] == '/' || strlen(path) < 4)) return FILE_NAME;
    return e;
}

static struct open_file *part_of(struct sftp *s, const char *path)
{
    for (struct open_file *f = s->files; f < s->files + FILES; f++)
        if ((f->state == WRITING || f->state == WAITING) && f->partial && strcmp(f->f.path, path) == 0) return f;
    return NULL;
}

static void part_info(const struct open_file *f, struct file_info *i)
{
    memset(i, 0, sizeof(*i));
    i->length = f->f.length;
}

/* About a path that must exist */
static int look(struct sftp *s, struct reader *r, struct file_info *info)
{
    char path[FILE_PATH];
    bool part;
    int e = path_of(r, path, &part);

    if (e == FILE_NAME) return FILE_NONE;               /* there cannot be one */
    if (e != FILE_OK) return e;
    if (part) {
        struct open_file *f = part_of(s, path);
        if (f == NULL) return FILE_NONE;
        part_info(f, info);
        return FILE_OK;
    }
    return file_info(path, info);
}

/* ---- open files ---------------------------------------------------------- */

static uint32_t new_handle(struct sftp *s)
{
    if (++s->last_handle == 0) s->last_handle = 1;
    return s->last_handle;
}

static struct open_file *file_of(struct sftp *s, uint32_t handle)
{
    for (struct open_file *f = s->files; f < s->files + FILES; f++)
        if ((f->state == READING || f->state == WRITING) && f->handle == handle) return f;
    return NULL;
}

static struct open_list *list_of(struct sftp *s, uint32_t handle)
{
    for (struct open_list *l = s->lists; l < s->lists + LISTS; l++)
        if (handle != 0 && l->handle == handle) return l;
    return NULL;
}

static void old_done(struct open_file *f)
{
    if (f->has_old) file_close(&f->old);
    f->has_old = false;
}

/* Close it without keeping what was written */
static void drop(struct open_file *f)
{
    if (f->state == READING) file_close(&f->f);
    else if (f->state != FREE) { old_done(f); file_abandon(&f->f); }
    f->state = FREE;
}

static struct open_file *free_file(struct sftp *s)
{
    struct open_file *oldest = NULL;

    for (struct open_file *f = s->files; f < s->files + FILES; f++) {
        if (f->state == FREE) return f;
        if (f->state == WAITING && (oldest == NULL || f->since - oldest->since > 0x80000000u)) oldest = f;
    }
    if (oldest != NULL) drop(oldest);                   /* an upload that was given up */
    return oldest;
}

static void do_open(struct sftp *s, struct reader *r)
{
    char path[FILE_PATH];
    struct file_info info;
    struct open_file *f;
    bool part, there;
    int e = path_of(r, path, &part);
    uint32_t flags = get32(r), length = get_length(r);

    if (r->bad) { status(s, X_BAD, "Not a request"); return; }
    if ((flags & (F_READ | F_WRITE)) == (F_READ | F_WRITE) || !(flags & (F_READ | F_WRITE))) {
        status(s, X_UNSUPPORTED, "A file can be opened to read or to write, not for both");
        return;
    }
    if (e != FILE_OK) { result(s, e); return; }
    if (part) {
        f = part_of(s, path);
        if (f == NULL && !(flags & F_CREAT)) { result(s, FILE_NONE); return; }
        if (flags & F_READ) { status(s, X_UNSUPPORTED, "An upload that is not complete cannot be read"); return; }
        if (f != NULL) {
            if (f->state != WAITING || (flags & F_EXCL)) { result(s, FILE_EXISTS); return; }
            if (!(flags & F_TRUNC)) {                   /* go on with it */
                f->state = WRITING;
                f->append = (flags & F_APPEND) != 0;
                f->handle = new_handle(s);
                answer_handle(s, f->handle);
                return;
            }
            drop(f);
        }
    }
    e = file_info(path, &info);
    if (e != FILE_OK && e != FILE_NONE) { result(s, e); return; }
    there = e == FILE_OK;
    if (there && info.dir) { result(s, FILE_ISDIR); return; }
    if (!there && !part && ((flags & F_READ) || !(flags & F_CREAT))) { result(s, e); return; }
    if (there && !part && (flags & F_WRITE) && (flags & F_EXCL)) { result(s, FILE_EXISTS); return; }
    f = free_file(s);
    if (f == NULL) { status(s, X_FAILURE, "Too many open files"); return; }
    memset(f, 0, sizeof(*f));
    f->announced = NOT_KNOWN;
    if (flags & F_READ) {
        e = file_open(&f->f, path);
        if (e != FILE_OK) { result(s, e); return; }
        f->state = READING;
        f->date = info.date;
        f->time = info.time;
    } else {
        if (there && !part && !(flags & F_TRUNC)) {
            e = file_open(&f->old, path);
            if (e != FILE_OK) { result(s, e); return; }
            f->has_old = true;
        }
        e = file_create(&f->f, path, 10 + (int)(s - users) * FILES + (int)(f - s->files));
        if (e != FILE_OK) { old_done(f); result(s, e); return; }
        f->state = WRITING;
        f->partial = part;
        f->append = (flags & F_APPEND) != 0;
        f->changed = !f->has_old;
        f->announced = length;
    }
    f->handle = new_handle(s);
    answer_handle(s, f->handle);
}

/* Copy one record of the old file, up to position to. True: all that is there. */
static bool copied(struct open_file *f, uint32_t to, int *e)
{
    uint8_t buf[FILE_REC];
    unsigned got;

    if (f->has_old && to > f->old.length) to = f->old.length;
    if (!f->has_old || f->f.length >= to) return true;
    *e = file_read(&f->old, f->f.length, buf, &got);
    if (*e == FILE_OK && got > to - f->f.length) got = to - f->f.length;
    if (*e == FILE_OK) *e = file_write(&f->f, buf, got);
    if (*e != FILE_OK) { f->failed = true; return true; }
    return false;
}

/* The client has closed a file that it wrote. False: go on in the next turn. */
static bool close_written(struct sftp *s, struct open_file *f)
{
    int e = FILE_OK;

    if (f->changed && !f->failed && !copied(f, NOT_KNOWN, &e)) return false;
    old_done(f);
    if (f->failed) {
        drop(f);
        status(s, X_FAILURE, "Not everything could be written, so nothing was changed");
        return true;
    }
    if (f->partial) {                                   /* until it is renamed */
        f->state = WAITING;
        f->since = sys_now();
    } else if (!f->changed) drop(f);
    else {
        e = file_commit(&f->f);
        f->state = FREE;
        if (e == FILE_OK) n_received++;
    }
    result(s, e);
    return true;
}

static void do_close(struct sftp *s, struct reader *r)
{
    uint32_t handle = get_handle(r);
    struct open_file *f = file_of(s, handle);
    struct open_list *l = list_of(s, handle);

    if (r->bad) status(s, X_BAD, "Not a request");
    else if (l != NULL) { l->handle = 0; result(s, FILE_OK); }
    else if (f == NULL) status(s, X_FAILURE, "That is not open");
    else if (f->state == READING) {
        file_close(&f->f);
        f->state = FREE;
        n_sent++;
        result(s, FILE_OK);
    } else {
        s->file = f;
        s->work = W_CLOSE;
    }
}

static void do_fstat(struct sftp *s, struct reader *r)
{
    struct open_file *f = file_of(s, get_handle(r));
    struct file_info info = {0};

    if (f == NULL) { status(s, X_FAILURE, "That is not open"); return; }
    info.length = f->f.length;
    info.date = f->date;
    info.time = f->time;
    attributes(s, &info);
}

/* Dates and permissions: there is nothing in TurboDOS that sets them, and most clients
 * send them after each upload. So they are taken, and nothing happens. A length must be
 * done, or refused. */
static void do_fsetstat(struct sftp *s, struct reader *r)
{
    struct open_file *f = file_of(s, get_handle(r));
    uint32_t length = get_length(r);

    if (r->bad) status(s, X_BAD, "Not a request");
    else if (f == NULL) status(s, X_FAILURE, "That is not open");
    else if (length == NOT_KNOWN) result(s, FILE_OK);
    else if (f->state != WRITING) result(s, FILE_DENIED);
    else if (f->has_old && length >= f->f.length && length <= f->old.length) {      /* cut the old one there */
        if (length != f->old.length) f->changed = true;
        f->old.length = length;
        result(s, FILE_OK);
    } else if (length == f->f.length) result(s, FILE_OK);       /* longer than the old one */
    else status(s, X_UNSUPPORTED, "A file can only be cut where writing has stopped");
}

static void do_setstat(struct sftp *s, struct reader *r)
{
    struct file_info info;
    int e = look(s, r, &info);
    uint32_t length = get_length(r);

    if (r->bad) status(s, X_BAD, "Not a request");
    else if (e == FILE_OK && length != NOT_KNOWN && length != info.length) status(s, X_UNSUPPORTED, "The length cannot be set here");
    else result(s, e);
}

/* ---- names of files and directories -------------------------------------- */

static void do_stat(struct sftp *s, struct reader *r)
{
    struct file_info info;
    int e = look(s, r, &info);

    if (e == FILE_OK) attributes(s, &info);
    else result(s, e);
}

static void do_realpath(struct sftp *s, struct reader *r)
{
    char path[FILE_PATH + sizeof(PART)];
    bool part;
    int e = path_of(r, path, &part);
    unsigned at;

    if (e != FILE_OK) { result(s, e); return; }
    if (part) strcat(path, PART);
    at = start(s, T_NAME);
    put32(s, 1);
    put_text(s, path);
    put_text(s, path);
    put32(s, 0);
    finish(s, at);
}

static void do_remove(struct sftp *s, struct reader *r)
{
    char path[FILE_PATH];
    bool part;
    int e = path_of(r, path, &part);

    if (e == FILE_OK) {
        struct open_file *f = part_of(s, path);
        if (part) {
            if (f == NULL) e = FILE_NONE;
            else if (f->state != WAITING) e = FILE_DENIED;
            else drop(f);
        } else if (f != NULL && f->state == WAITING && !f->failed && f->announced == f->f.length && !f->f.aside)
            /* WinSCP makes room for the upload, which it will rename now. Until that has
             * come the old file can be put back. */
            e = file_aside(&f->f);
        else e = file_delete(path);
    }
    result(s, e);
}

static void do_directory(struct sftp *s, struct reader *r, int (*what)(const char *path))
{
    char path[FILE_PATH];
    bool part;
    int e = path_of(r, path, &part);

    if (e == FILE_OK) e = part ? FILE_NAME : what(path);
    if (e == FILE_DENIED) status(s, X_FAILURE, file_error(e));  /* most often it is not empty */
    else result(s, e);
}

/* The upload under WinSCP's name is complete: now it gets its own */
static int place(struct open_file *f, const char *to)
{
    const char *last = strrchr(to, '/');
    size_t dir = (size_t)(last - to) + 1;
    struct file_info info;
    int e;

    if (f->state != WAITING || strncmp(f->f.path, to, dir) != 0 || strchr(f->f.path + dir, '/') != NULL) return FILE_DENIED;
    e = file_info(to, &info);
    if (e == FILE_OK) return FILE_EXISTS;
    if (e != FILE_NONE) return e;
    if (strcmp(f->f.path, to) != 0) {
        if (f->f.aside) return FILE_DENIED;             /* the old file could not go back */
        strcpy(f->f.path, to);
    }
    f->state = FREE;
    e = file_commit(&f->f);
    if (e == FILE_OK) n_received++;
    return e;
}

static void do_rename(struct sftp *s, struct reader *r)
{
    char from[FILE_PATH], to[FILE_PATH];
    bool part, to_part;
    int e = path_of(r, from, &part), e2 = path_of(r, to, &to_part);

    if (r->bad) { status(s, X_BAD, "Not a request"); return; }
    if (e == FILE_OK) e = e2 == FILE_OK && to_part ? FILE_NAME : e2;
    if (e == FILE_OK && part) {
        struct open_file *f = part_of(s, from);
        e = f == NULL ? FILE_NONE : place(f, to);
    } else if (e == FILE_OK) e = strlen(from) < 3 ? FILE_DENIED : file_rename(from, to);
    result(s, e);
}

/* ---- lists --------------------------------------------------------------- */

static void do_opendir(struct sftp *s, struct reader *r)
{
    char path[FILE_PATH];
    struct file_info info;
    struct open_list *l = s->lists;
    bool part;
    int e = path_of(r, path, &part);

    if (e == FILE_NAME || part) e = FILE_NONE;
    if (e == FILE_OK) e = file_info(path, &info);
    if (e != FILE_OK) { result(s, e); return; }
    if (!info.dir) { status(s, X_FAILURE, "That is not a directory"); return; }
    while (l < s->lists + LISTS && l->handle != 0) l++;
    if (l == s->lists + LISTS) { status(s, X_FAILURE, "Too many open directories"); return; }
    e = file_list(&l->l, path);
    if (e != FILE_OK) { result(s, e); return; }
    strcpy(l->dir, path);
    l->end = false;
    l->handle = new_handle(s);
    answer_handle(s, l->handle);
}

/* It is put together over several turns, alone in out, and sent when it is complete */
static void do_readdir(struct sftp *s, struct reader *r)
{
    s->list = list_of(s, get_handle(r));
    if (s->list == NULL) status(s, X_FAILURE, "That is not open");
    else if (s->list->end) result(s, FILE_END);
    else {
        s->work = W_LIST;
        s->names = 0;
    }
}

/* Is it the temporary file of an upload that has another name here? */
static const struct open_file *own_part(const struct sftp *s, const char *dir, const char *name)
{
    char other[16];

    for (const struct open_file *f = s->files; f < s->files + FILES; f++) {
        const char *last;
        if ((f->state != WRITING && f->state != WAITING) || !f->partial) continue;
        last = strrchr(f->f.path, '/');
        file_temporary(&f->f, other);
        if ((size_t)(last - f->f.path) == strlen(dir) && memcmp(dir, f->f.path, strlen(dir)) == 0 && strcmp(name, other) == 0) return f;
    }
    return NULL;
}

static void put_entry(struct sftp *s, struct file_info *i)
{
    static const char month[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const struct open_file *f = own_part(s, s->list->dir, i->name);
    char name[13 + sizeof(PART)], text[80 + sizeof(name)];
    unsigned m, d, y;

    strcpy(name, i->name);
    if (f != NULL) {
        strcpy(name, strrchr(f->f.path, '/') + 1);
        strcat(name, PART);
        i->length = f->f.length;
    }
    m = i->date >> 5 & 15; d = i->date & 31; y = 1980 + (i->date >> 9);
    if (m < 1 || m > 12 || d == 0) { m = d = 1; y = 1980; }
    snprintf(text, sizeof(text), "%s   1 turbodos turbodos %10lu %.3s %2u  %4u %s",
             i->dir ? "drwxr-xr-x" : i->readonly ? "-r--r--r--" : "-rw-r--r--",
             (unsigned long)i->length, month + 3 * (m - 1), d, y, name);
    put_text(s, name);
    put_text(s, text);
    put_attributes(s, i);
    s->names++;
}

/* True: the answer is complete */
static bool go_on_list(struct sftp *s)
{
    struct file_info info;

    if (s->out_len == 0) { start(s, T_NAME); put32(s, 0); }
    for (int i = 0; i < ENTRIES && !s->list->end; i++) {
        int e = file_next(&s->list->l, &info);
        if (e != FILE_OK) s->list->end = true;
        else put_entry(s, &info);
        if (s->names == NAMES || s->out_len + ENTRY_ROOM > sizeof(s->out)) break;
    }
    if (!s->list->end && s->names != NAMES && s->out_len + ENTRY_ROOM <= sizeof(s->out)) return false;
    if (s->names == 0) { s->out_len = 0; result(s, FILE_END); }
    else { finish(s, 0); patch(s, 9, s->names); }
    return true;
}

/* ---- data ---------------------------------------------------------------- */

static void do_read(struct sftp *s, struct reader *r)
{
    struct open_file *f = file_of(s, get_handle(r));
    uint32_t at = get64(r), count = get32(r);
    unsigned head;

    if (r->bad) { status(s, X_BAD, "Not a request"); return; }
    if (f == NULL || f->state != READING) { status(s, X_FAILURE, "That is not open to read"); return; }
    if (at >= f->f.length) { result(s, FILE_END); return; }
    if (count > DATA_MAX) count = DATA_MAX;
    if (count > f->f.length - at) count = f->f.length - at;
    head = start(s, T_DATA);
    put32(s, count);
    patch(s, head, 9 + count);
    s->file = f;
    s->at = at;
    s->count = count;
    if (count != 0) s->work = W_READ;
}

/* A record of the file into out. True: there was something to do. */
static bool go_on_read(struct sftp *s)
{
    uint8_t buf[FILE_REC];
    unsigned got;

    if (s->out_len + FILE_REC > sizeof(s->out)) return false;
    /* The length has been told, so after an error only the end of the connection can
     * keep the client from taking it for the file */
    if (file_read(&s->file->f, s->at, buf, &got) != FILE_OK || got == 0) { s->broken = true; return true; }
    if (got > s->count) got = s->count;
    memcpy(s->out + s->out_len, buf, got);
    s->out_len += got;
    s->at += got;
    s->count -= got;
    if (s->count == 0) s->work = W_REQUEST;
    return true;
}

static void do_write(struct sftp *s, struct reader *r)
{
    struct open_file *f = file_of(s, get_handle(r));
    uint32_t at = get64(r), count = get32(r);

    s->work = W_WRITE;
    s->file = f;
    s->at = at;
    s->code = X_OK;
    s->text = file_error(FILE_OK);
    if (r->bad || count != s->left) { s->code = X_BAD; s->text = "Not a request"; }
    else if (f == NULL || f->state != WRITING) { s->code = X_FAILURE; s->text = "That is not open to write"; }
    else if (f->failed) { s->code = X_FAILURE; s->text = "An earlier part could not be written"; }
    else if (count == 0) { }
    else if (at == NOT_KNOWN || at + count < at) { s->code = X_FAILURE; s->text = file_error(FILE_FULL); }
    if (s->code != X_OK) s->work = W_SKIP;
}

static void write_fails(struct sftp *s, const char *text)
{
    s->file->failed = true;
    s->code = X_FAILURE;
    s->text = text;
    s->work = W_SKIP;
}

static bool go_on_write(struct sftp *s)
{
    uint8_t buf[FILE_REC];
    struct open_file *f = s->file;
    int e = FILE_OK, n;

    if (s->left == 0) { status(s, s->code, s->text); s->work = W_REQUEST; return true; }
    if (!copied(f, f->append ? NOT_KNOWN : s->at, &e)) return true;
    if (e != FILE_OK) { write_fails(s, file_error(e)); return true; }
    if (f->append) s->at = f->f.length;
    if (s->at != f->f.length) { write_fails(s, "A file can only be written from its start to its end"); return true; }
    n = ssh_read(s->c, buf, s->left < sizeof(buf) ? s->left : sizeof(buf));
    if (n <= 0) return false;
    s->left -= (unsigned)n;
    s->at += (unsigned)n;
    f->changed = true;
    e = file_write(&f->f, buf, (unsigned)n);
    if (e != FILE_OK) write_fails(s, file_error(e));
    return true;
}

static bool go_on_skip(struct sftp *s)
{
    uint8_t buf[FILE_REC];
    int n;

    if (s->left == 0) { status(s, s->code, s->text); s->work = W_REQUEST; return true; }
    n = ssh_read(s->c, buf, s->left < sizeof(buf) ? s->left : sizeof(buf));
    if (n <= 0) return false;
    s->left -= (unsigned)n;
    return true;
}

/* ---- requests ------------------------------------------------------------ */

static uint32_t in32(const struct sftp *s, unsigned at)
{
    struct reader r = { s->in + at, 4, false };
    return get32(&r);
}

static void request(struct sftp *s)
{
    struct reader r = { s->in + 9, 0, false };
    int type = s->in[4];

    if (!s->greeted) {
        /* INIT has a version in place of the id. We have no extensions to tell. */
        if (type != T_INIT || s->in_len < 9 || s->left != 0 || in32(s, 5) < 3) { s->broken = true; return; }
        s->id = 3;
        finish(s, start(s, T_VERSION));
        s->greeted = true;
        return;
    }
    if (s->in_len < 9 || type == T_INIT) { s->broken = true; return; }
    r.n = s->in_len - 9;
    s->id = in32(s, 5);
    if (type != T_WRITE && s->left != 0) {
        s->code = X_FAILURE;
        s->text = "The request is too long";
        s->work = W_SKIP;
        return;
    }
    switch (type) {
    case T_OPEN: do_open(s, &r); break;
    case T_CLOSE: do_close(s, &r); break;
    case T_READ: do_read(s, &r); break;
    case T_WRITE: do_write(s, &r); break;
    case T_LSTAT: case T_STAT: do_stat(s, &r); break;
    case T_FSTAT: do_fstat(s, &r); break;
    case T_SETSTAT: do_setstat(s, &r); break;
    case T_FSETSTAT: do_fsetstat(s, &r); break;
    case T_OPENDIR: do_opendir(s, &r); break;
    case T_READDIR: do_readdir(s, &r); break;
    case T_REMOVE: do_remove(s, &r); break;
    case T_MKDIR: do_directory(s, &r, file_mkdir); break;
    case T_RMDIR: do_directory(s, &r, file_rmdir); break;
    case T_REALPATH: do_realpath(s, &r); break;
    case T_RENAME: do_rename(s, &r); break;
    default: status(s, X_UNSUPPORTED, "Not possible here");     /* links, extensions */
    }
}

/* Take what there is of the next request, and do it if it is complete. A WRITE is as
 * soon as its data starts. */
static bool take_request(struct sftp *s)
{
    unsigned want = 4;
    int n;

    if (s->out_len + ROOM > sizeof(s->out)) return false;
    if (s->in_len >= 4) {
        uint32_t size = in32(s, 0);
        unsigned most = s->in_len > 4 && s->in[4] == T_WRITE ? 4 + 9 + 4 + 12 : sizeof(s->in);
        if (size == 0 || size > REQUEST_MAX) { s->broken = true; return true; }
        want = s->in_len == 4 ? 5 : 4 + size < most ? 4 + size : most;
        if (s->in_len == want) {
            s->left = 4 + size - want;
            request(s);
            s->in_len = 0;
            return true;
        }
    }
    n = ssh_read(s->c, s->in + s->in_len, want - s->in_len);
    if (n <= 0) return false;
    s->in_len += (unsigned)n;
    return true;
}

static bool go_on(struct sftp *s)
{
    switch (s->work) {
    case W_REQUEST: return take_request(s);
    case W_SKIP: return go_on_skip(s);
    case W_WRITE: return go_on_write(s);
    case W_READ: return go_on_read(s);
    case W_CLOSE:
        if (close_written(s, s->file)) s->work = W_REQUEST;
        return true;
    case W_LIST:
        if (s->names == 0 && s->out_len != 0) return false;     /* it starts at the start of out */
        if (go_on_list(s)) s->work = W_REQUEST;
        return true;
    }
    return false;
}

static void flush(struct sftp *s)
{
    while (s->out_at < s->out_len) {
        unsigned n = ssh_write(s->c, s->out + s->out_at, s->out_len - s->out_at);
        if (n == 0) return;
        s->out_at += n;
        s->moved = sys_now();
    }
    s->out_at = s->out_len = 0;
}

/* -------------------------------------------------------------------------- */

struct sftp *sftp_begin(struct ssh *c)
{
    for (struct sftp *s = users; s < users + SFTP_USERS; s++) {
        if (s->c != NULL) continue;
        memset(s, 0, sizeof(*s));
        s->c = c;
        s->moved = sys_now();
        n_begun++;
        return s;
    }
    n_refused++;
    return NULL;
}

int sftp_serve(struct sftp *s, bool eof)
{
    bool some = false;
    u32_t quiet;

    for (int i = 0; i < RECORDS && !s->broken; i++) {
        if (!go_on(s)) break;
        some = true;
        if (s->work == W_LIST) break;                   /* its steps are longer */
    }
    if (some) s->moved = sys_now();
    /* An answer goes when there is nothing to add to it, or it is a whole packet */
    if ((s->work != W_LIST || s->names == 0) && (s->work != W_READ || s->out_len + FILE_REC > sizeof(s->out))) flush(s);
    if (s->broken) return SFTP_OVER;
    if (some) return SFTP_SOME;
    if (eof && s->out_len == 0) return SFTP_OVER;       /* nothing more comes, and all is done */
    quiet = sys_now() - s->moved;
    if (quiet > IDLE_MS) return SFTP_OVER;
    if (quiet > STALL_MS && (s->out_len != 0 || s->in_len != 0 || s->work != W_REQUEST)) return SFTP_OVER;
    return SFTP_NOTHING;
}

void sftp_end(struct sftp *s)
{
    for (struct open_file *f = s->files; f < s->files + FILES; f++) {
        if (f->state == WRITING || f->state == WAITING) n_lost++;
        drop(f);
    }
    memset(s, 0, sizeof(*s));
}

void sftp_counts(void)
{
    unsigned now = 0;
    for (int i = 0; i < SFTP_USERS; i++) if (users[i].c != NULL) now++;
    printf("TCPIP: SFTP users %u, since the start %u, refused %u, files sent %u, received %u, given up %u\n",
           now, n_begun, n_refused, n_sent, n_received, n_lost);
}
