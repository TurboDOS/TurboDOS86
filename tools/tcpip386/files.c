/* files.c - files and directories of all drives, for the servers of TCPIP.386.
 *
 * It knows nothing of FTP or TCP. Every call does a few system calls and returns;
 * one of them can take seconds only if the drive's server does not answer.
 *
 * FAT and tdfsd drives have directories: the module FATDIR (T-function 41) of the
 * drive's owner lists them, looks at entries and renames, and an FCB call works in
 * the current directory. That belongs to our whole AP, so each call here sets it,
 * does its work and puts it back: two users, TCPIP.CFG and the file of users never
 * see the directory of someone else. Open files don't depend on it. CP/M drives
 * have only names. All files are those of user 0.
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "files.h"
#include "tdos386.h"
#ifdef TCPIPS
#include "test.h"
#endif

#define F_CLOSE     16
#define F_SFIRST    17
#define F_SNEXT     18
#define F_DELETE    19
#define DRV_LOGIN   24
#define F_DMAOFF    26
#define F_READRAND  33
#define F_WRITERAND 34
#define F_SIZE      35

/* functions of FATDIR, and results */
enum { D_GETCWD = 1, D_PROBE = 2, D_FIND = 5, D_ATTR = 6, D_RENAME = 7 };
enum { D_NOTFOUND = 2, D_NOPATH = 3, D_REFUSED = 5 };
/* attributes */
enum { A_READONLY = 0x01, A_DIR = 0x10, A_ANY = 0x16 };
/* kinds of a list */
enum { K_DRIVES, K_DIRS, K_FLAT };

const char *file_error(int error)
{
    static const char *const text[] = {
        "OK", "End", "No such file or directory", "Not a name of TurboDOS (8.3)", "That name exists",
        "That is a directory", "The file is read-only", "Refused: in use, not empty or not possible on this drive",
        "Disk or directory full", "Error on the drive"
    };
    return text[error];
}

/* ---- system calls -------------------------------------------------------- */

static uint8_t block[FILE_REC];

static unsigned call(uint32_t function, const void *at)
{
    return (unsigned)(tdos_bdos(function, (uint32_t)at) & 0xFFu);
}

static tdos_usrfn_t fn;

/* A function of FATDIR on drive (0 = A), with block as its data */
static unsigned fatdir(unsigned base, unsigned function, unsigned drive, unsigned dh)
{
    memset(&fn, 0, sizeof(fn));
    fn.route_ch = TDOS_ROUTE_DRV(drive);
    fn.func_bl = (uint8_t)(base + function);
    fn.dx = (uint16_t)(dh << 8 | drive);
    fn.buf_ptr = (uint32_t)block;
    return (unsigned)(tdos_bdos(TDOS_USER_FUNC, (uint32_t)&fn) & 0xFFu);
}

/* The number of FATDIR's first function on that drive; 0: it has no directories */
static unsigned has_dirs(unsigned drive)
{
    memset(block, 0, sizeof(block));
    memcpy(block, "FATDIR  ", 8);
    unsigned base = fatdir(0, 0, drive, 0);
    /* our own machine has the module for all its drives, also those with CP/M */
    return base == 0 || base == 0xFF || fatdir(base, D_PROBE, drive, 0) != 0 ? 0 : base;
}

static uint32_t number(const uint8_t *p, unsigned bytes)
{
    uint32_t v = 0;
    while (bytes--) v = v << 8 | p[bytes];
    return v;
}

static void put_number(uint8_t *p, uint32_t v, unsigned bytes)
{
    for (; bytes--; v >>= 8) *p++ = (uint8_t)v;
}

/* ---- names --------------------------------------------------------------- */

static bool good_char(int c)
{
    return c > ' ' && c <= '~' && strchr("*?:/\\.,;<>=[]|\"+", c) == NULL && !(c >= 'a' && c <= 'z');
}

/* NAME.EXT to the 11 characters of an FCB. False: not a name, or one of $.DIR and
 * $.DSK, which are the directory and the whole disk. */
static bool to_fcb(uint8_t out[11], const char *s)
{
    int at = 0, end = 8;

    memset(out, ' ', 11);
    for (; *s; s++) {
        if (*s == '.' && end == 8 && at > 0 && s[1] != '\0') { at = 8; end = 11; continue; }
        if (at == end || !good_char(*s)) return false;
        out[at++] = (uint8_t)*s;
    }
    return at > 0 && memcmp(out, "$       DIR", 11) != 0 && memcmp(out, "$       DSK", 11) != 0;
}

/* And back. False for an entry that nobody could name. */
static bool from_fcb(char out[13], const uint8_t in[11])
{
    uint8_t again[11], plain[11];
    int n = 0;

    for (int i = 0; i < 11; i++) plain[i] = in[i] & 0x7F;
    for (int i = 0; i < 11; i++) {
        if (i == 8 && plain[8] != ' ') out[n++] = '.';
        if (plain[i] != ' ') out[n++] = (char)plain[i];
    }
    out[n] = '\0';
    return to_fcb(again, out) && memcmp(again, plain, 11) == 0;
}

int file_path(char path[FILE_PATH], const char *from, const char *typed)
{
    char p[FILE_PATH], name[13];
    uint8_t fcb[11];
    size_t len;

    strcpy(p, *typed == '/' ? "/" : from);
    len = strlen(p);
    if (len == 1) len = 0;                              /* now each part adds "/NAME" */
    while (*typed) {
        unsigned n = 0;
        if (*typed == '/') { typed++; continue; }
        for (; *typed && *typed != '/'; typed++) {
            if (n == sizeof(name) - 1) return FILE_NAME;
            name[n++] = (char)toupper((unsigned char)*typed);
        }
        name[n] = '\0';
        if (!strcmp(name, ".")) continue;
        if (!strcmp(name, "..")) {
            while (len > 0 && p[--len] != '/') { }
            continue;
        }
        if (len == 0) {                                 /* a drive; "A:" is one too */
            if (name[0] < 'A' || name[0] > 'P' || (n != 1 && strcmp(name + 1, ":") != 0)) return FILE_NONE;
            name[n = 1] = '\0';
        } else if (!to_fcb(fcb, name)) return FILE_NAME;
        if (len + 1 + n >= FILE_PATH) return FILE_NAME;
        p[len++] = '/';
        memcpy(p + len, name, n);
        len += n;
    }
    p[len] = '\0';
    strcpy(path, len ? p : "/");
    return FILE_OK;
}

/* ---- the current directory ----------------------------------------------- */

static struct place {
    unsigned drive;             /* 0 = A */
    unsigned base;              /* of FATDIR, 0: no directories */
    bool fat;                   /* a FAT drive, not tdfsd */
    bool root;                  /* the file is in the root */
    bool moved;
    tdos_cwd_t home;            /* the AP's own current directory */
    uint8_t name[11];           /* the last part of the path, all spaces for a root */
} here;

static bool change_dir(const char *path)                /* "\DIR\DIR" */
{
    char p[FILE_PATH + 8];
    p[0] = (char)('A' + here.drive);
    p[1] = ':';
    strcpy(p + 2, path);
    return call(TDOS_CHDIR, p) == 0;
}

static void leave(void)
{
    if (here.moved && !change_dir(here.home.path)) change_dir("\\");
    here.moved = false;
}

#ifdef TCPIPS
/* The files with the host key and the seed, each with its temporary one. They are
 * in the root of a FAT drive. Only the functions at the end of this file open them;
 * for everyone else they are not in a list and refused by name. */
static struct secret {
    bool used;
    uint8_t drive, name[11];
} secrets[FILE_SECRETS][2];
static bool secrets_open;

static bool is_secret(unsigned drive, const uint8_t name[11])
{
    for (int i = 0; i < FILE_SECRETS * 2; i++) {
        const struct secret *s = &secrets[i / 2][i % 2];
        int n = 0;
        while (n < 11 && (name[n] & 0x7F) == s->name[n]) n++;
        if (s->used && s->drive == drive && n == 11) return !secrets_open;
    }
    return false;
}
#define HIDE_SECRET(l, name) || ((l)->secrets && is_secret((l)->drive, name))
#else
#define HIDE_SECRET(l, name)
#endif

/* The user areas 1 to 31 of a tdfsd drive are directories in its root */
static bool user_area(const char *name)
{
    int n = 0;
    if (*name < '1' || *name > '9') return false;
    while (*name >= '0' && *name <= '9' && n <= 31) n = n * 10 + *name++ - '0';
    return n <= 31 && (*name == '\0' || *name == '/');
}

/* Go to a directory; FILE_OK: call leave() afterwards */
static int enter_dir(const char *path)
{
    char dir[FILE_PATH];
    unsigned i;

    here.moved = false;
    here.drive = (unsigned)(path[1] - 'A');
    here.root = path[2] == '\0';
    memset(here.name, ' ', sizeof(here.name));
    here.base = has_dirs(here.drive);
    if (here.base == 0) return here.root ? FILE_OK : FILE_NONE;
    /* where we are, and DH says whether it is FAT */
    memset(&here.home, 0, sizeof(here.home));
    memset(block, 0, sizeof(block));
    if (fatdir(here.base, D_GETCWD, here.drive, 0) != 0) return FILE_NONE;
    here.fat = fn.dx_out >> 8 == 0xFA;
    memcpy(here.home.path, block, sizeof(here.home.path) - 1);
    if (!here.fat && path[2] && user_area(path + 3)) return FILE_NONE;
    strcpy(dir, path[2] ? path + 2 : "\\");
    for (i = 0; dir[i]; i++) if (dir[i] == '/') dir[i] = '\\';
    if (strcmp(dir, here.home.path) == 0) return FILE_OK;
    here.moved = true;
    if (change_dir(dir)) return FILE_OK;
    leave();
    return FILE_NONE;
}

/* Go to the directory that a file or directory is in; its name is in here.name */
static int enter(const char *path)
{
    char dir[FILE_PATH];
    char *last;
    int r;

    strcpy(dir, path);
    last = strrchr(dir, '/');
    if (last == dir) return FILE_ISDIR;                 /* "/" or a drive */
    *last = '\0';
    r = enter_dir(dir);
    if (r != FILE_OK) return r;
    to_fcb(here.name, last + 1);                        /* file_path has checked it */
    if (here.base != 0 && !here.fat && here.root && user_area(last + 1)) { leave(); return FILE_NONE; }
#ifdef TCPIPS
    if (here.fat && here.root && is_secret(here.drive, here.name)) { leave(); return FILE_DENIED; }
#endif
    return FILE_OK;
}

static void make_fcb(uint8_t fcb[36], const uint8_t name[11])
{
    memset(fcb, 0, 36);
    fcb[0] = (uint8_t)(here.drive + 1);
    memcpy(fcb + 1, name, 11);
}

/* ---- looking ------------------------------------------------------------- */

/* Open here.name to read and find its exact length. A length that does not agree
 * with the number of records is not believed, as in libc386: some drives return
 * one that nobody has set. */
static int open_here(uint8_t fcb[36], uint32_t *length)
{
    uint32_t exact = 0, records;

    make_fcb(fcb, here.name);
    fcb[32] = 1;                                        /* only to read */
    if (call(TDOS_OPEN_LEN, fcb) != 0) return FILE_DENIED;
    if (tdos_bdos(TDOS_GET_LEN, (uint32_t)fcb) == 0) exact = number(fcb + 32, 4);
    memset(fcb + 32, 0, 4);
    if (call(F_SIZE, fcb) == 0xFF) { call(F_CLOSE, fcb); return FILE_ERROR; }
    records = number(fcb + 33, 3);
    if (exact > records * FILE_REC || exact + FILE_REC <= records * FILE_REC) exact = records * FILE_REC;
    *length = exact;
    return FILE_OK;
}

static void entry_info(struct file_info *info, unsigned attributes)
{
    info->dir = (attributes & A_DIR) != 0;
    info->readonly = (attributes & A_READONLY) != 0;
    info->time = (uint16_t)number(block + 14, 2);
    info->date = (uint16_t)number(block + 16, 2);
    info->length = info->dir ? 0 : number(block + 18, 4);
}

/* About the entry name in the current directory */
static int info_here(const uint8_t name[11], struct file_info *info)
{
    uint8_t fcb[36];
    unsigned r;

    memset(info, 0, sizeof(*info));
    if (here.base != 0) {
        memset(block, 0, sizeof(block));
        memcpy(block, name, 11);
        if (fatdir(here.base, D_ATTR, here.drive, 0) != 0) return FILE_NONE;
        entry_info(info, block[13]);
    } else {
        make_fcb(fcb, name);
        call(F_DMAOFF, block);
        r = call(F_SFIRST, fcb);
        if (r > 3) return FILE_NONE;
        /* a FIFO loses what is read from it, so leave those alone as well */
        info->readonly = ((block[r * 32 + 9] | block[r * 32 + 1]) & 0x80) != 0;
        memcpy(here.name, name, 11);
        if (open_here(fcb, &info->length) == FILE_OK) call(F_CLOSE, fcb);
        else {                                          /* another AP has it */
            make_fcb(fcb, name);
            if (call(F_SIZE, fcb) != 0xFF) info->length = number(fcb + 33, 3) * FILE_REC;
        }
    }
    from_fcb(info->name, name);
    return FILE_OK;
}

int file_info(const char *path, struct file_info *info)
{
    int r = enter(path);

    if (r == FILE_ISDIR) {                              /* the list of drives, or a root */
        memset(info, 0, sizeof(*info));
        info->dir = true;
        if (path[1] == '\0') return FILE_OK;
        if (!((unsigned)tdos_bdos(DRV_LOGIN, 0) >> (path[1] - 'A') & 1u)) return FILE_NONE;
        r = enter_dir(path);
    } else if (r == FILE_OK) r = info_here(here.name, info);
    else return r;
    leave();
    return r;
}

/* ---- lists --------------------------------------------------------------- */

static int find_next(struct file_list *l)
{
    char name[13];

    do {
        memset(block, 0, sizeof(block));
        put_number(block, l->next, 2);
        block[2] = A_ANY;
        memset(block + 3, '?', 11);
        put_number(block + 22, l->dir, 2);
        if (fatdir(l->base, D_FIND, l->drive, 0) != 0) return FILE_END;
        l->next = number(block, 2);
        l->dir = number(block + 22, 2);
    } while (!from_fcb(name, block + 2) || (l->hide && user_area(name)) HIDE_SECRET(l, block + 2));
    entry_info(&l->found, block[13]);
    strcpy(l->found.name, name);
    return FILE_OK;
}

int file_list(struct file_list *l, const char *path)
{
    int r;

    l->next = l->count = 0;
    l->first = false;
    l->kind = K_DRIVES;
    if (path[1] == '\0') {
        l->dir = (unsigned)(tdos_bdos(DRV_LOGIN, 0) & 0xFFFFu);
        return FILE_OK;
    }
    if (!((unsigned)tdos_bdos(DRV_LOGIN, 0) >> (path[1] - 'A') & 1u)) return FILE_NONE;
    r = enter_dir(path);
    if (r != FILE_OK) return r;
    l->drive = (uint8_t)here.drive;
    if (here.base != 0) {
        /* The first search is in the current directory and returns a number for
         * it, with which the others work from anywhere. */
        l->kind = K_DIRS;
        l->dir = 0xFFFF;
        l->hide = here.root && !here.fat;
        l->base = here.base;
#ifdef TCPIPS
        l->secrets = here.root && here.fat;
#endif
        l->first = find_next(l) == FILE_OK;
    } else {
        /* Any other file call would end this search, so take all names now */
        uint8_t fcb[36];
        unsigned at;
        l->kind = K_FLAT;
        make_fcb(fcb, (const uint8_t *)"???????????");
        call(F_DMAOFF, block);
        for (at = call(F_SFIRST, fcb); at <= 3 && l->count < FILE_NAMES; at = call(F_SNEXT, fcb))
            memcpy(l->names[l->count++], block + at * 32 + 1, 11);
    }
    leave();
    return FILE_OK;
}

int file_next(struct file_list *l, struct file_info *info)
{
    if (l->kind == K_DRIVES) {
        while (l->next < 16 && !(l->dir >> l->next & 1u)) l->next++;
        if (l->next == 16) return FILE_END;
        memset(info, 0, sizeof(*info));
        info->dir = true;
        info->name[0] = (char)('A' + l->next++);
        return FILE_OK;
    }
    if (l->kind == K_DIRS) {
        if (!l->first) return FILE_END;
        *info = l->found;
        l->first = find_next(l) == FILE_OK;
        return FILE_OK;
    }
    here.drive = l->drive;
    here.base = 0;
    while (l->next < l->count) {
        uint8_t *name = l->names[l->next++];
        for (int i = 0; i < 11; i++) name[i] &= 0x7F;
        /* it can have been deleted since, or have a name that nobody can type */
        if (from_fcb(info->name, name) && info_here(name, info) == FILE_OK) return FILE_OK;
    }
    return FILE_END;
}

/* ---- reading ------------------------------------------------------------- */

int file_open(struct file *f, const char *path)
{
    struct file_info info;
    int r = enter(path);

    if (r != FILE_OK) return r;
    r = info_here(here.name, &info);
    if (r == FILE_OK) r = info.dir ? FILE_ISDIR : open_here(f->fcb, &f->length);
    leave();
    strcpy(f->path, path);
    return r;
}

int file_read(struct file *f, uint32_t at, uint8_t buf[FILE_REC], unsigned *got)
{
    unsigned skip = at % FILE_REC, n = FILE_REC - skip;

    *got = 0;
    if (at >= f->length) return FILE_OK;
    if (n > f->length - at) n = f->length - at;
    put_number(f->fcb + 33, at / FILE_REC, 3);
    call(F_DMAOFF, block);
    if (call(F_READRAND, f->fcb) != 0) return FILE_ERROR;
    memcpy(buf, block + skip, n);
    *got = n;
    return FILE_OK;
}

void file_close(struct file *f)
{
    call(F_CLOSE, f->fcb);
}

/* ---- writing ------------------------------------------------------------- */

/* $FTP$n.NEW while it is written, $FTP$n.OLD for the file that it replaces */
static void temporary(uint8_t name[11], int number, const char *type)
{
    memcpy(name, "$FTP$   ", 8);
    if (number < 10) name[5] = (uint8_t)('0' + number);
    else { name[5] = (uint8_t)('0' + number / 10); name[6] = (uint8_t)('0' + number % 10); }
    memcpy(name + 8, type, 3);
}

static bool exists(const uint8_t name[11])
{
    struct file_info info;
    return info_here(name, &info) == FILE_OK;
}

static bool delete_here(const uint8_t name[11])
{
    uint8_t fcb[36];
    make_fcb(fcb, name);
    return call(F_DELETE, fcb) != 0xFF;
}

/* In the current directory. The new name must be free: not every drive checks. */
static bool rename_here(const uint8_t from[11], const uint8_t to[11])
{
    uint8_t fcb[36];

    if (exists(to)) return false;
    make_fcb(fcb, from);
    memcpy(fcb + 17, to, 11);
    return call(23, fcb) != 0xFF;
}

/* May a new file take the place of what is there? */
static int replaceable(void)
{
    struct file_info info;

    if (info_here(here.name, &info) != FILE_OK) return FILE_OK;
    return info.dir ? FILE_ISDIR : info.readonly ? FILE_READONLY : FILE_OK;
}

int file_create(struct file *f, const char *path, int slot)
{
    uint8_t name[11];
    int r = enter(path);

    if (r != FILE_OK) return r;
    r = replaceable();
    strcpy(f->path, path);
    f->length = 0;
#ifdef TCPIPS
    f->aside = false;
#endif
    /* A .NEW is what a crash or a power failure has left. With a .OLD next to it
     * it was replacing that file: then both stay, and another number is used.
     * Another machine can be writing a .NEW here too; that cannot be deleted. */
    f->step = slot < 10 ? 2 : FILE_MORE;
    for (f->number = slot; r == FILE_OK; f->number += f->step) {
        if (f->number > (slot < 10 ? 9 : 99)) { r = FILE_FULL; break; }
        temporary(name, f->number, "OLD");
        if (exists(name)) continue;
        temporary(name, f->number, "NEW");
        delete_here(name);
        make_fcb(f->fcb, name);
        if (call(TDOS_MAKE_LEN, f->fcb) == 0) break;
    }
    leave();
    return r;
}

static int write_record(struct file *f, uint32_t record)
{
    put_number(f->fcb + 33, record, 3);
    call(F_DMAOFF, f->rec);
    return call(F_WRITERAND, f->fcb) == 0 ? FILE_OK : FILE_FULL;
}

int file_write(struct file *f, const uint8_t *data, unsigned len)
{
    while (len != 0) {
        unsigned at = f->length % FILE_REC, n = FILE_REC - at;
        if (n > len) n = len;
        memcpy(f->rec + at, data, n);
        data += n;
        len -= n;
        f->length += n;
        if (at + n == FILE_REC) {
            int r = write_record(f, f->length / FILE_REC - 1);
            if (r != FILE_OK) return r;
        }
    }
    return FILE_OK;
}

int file_commit(struct file *f)
{
    uint8_t new[11], old[11];
    unsigned rest = f->length % FILE_REC;
    int r = FILE_OK;
    bool replace;

    if (rest != 0) {                                    /* a CP/M drive shows what is behind the end */
        memset(f->rec + rest, 0x1A, FILE_REC - rest);
        r = write_record(f, f->length / FILE_REC);
    }
    if (r == FILE_OK) {
        put_number(f->fcb + 32, f->length, 4);
        if (call(TDOS_SET_LEN, f->fcb) != 0) r = FILE_ERROR;
    }
    if (r != FILE_OK) { file_abandon(f); return r; }
    if (call(F_CLOSE, f->fcb) == 0xFF) r = FILE_ERROR;
    if (enter(f->path) != FILE_OK) return FILE_ERROR;   /* the directory is gone, or the drive */
    temporary(new, f->number, "NEW");
    temporary(old, f->number, "OLD");
    if (r == FILE_OK) r = replaceable();                /* it can have changed */
    if (r == FILE_OK) {
        replace = exists(here.name);
        /* This fails if another AP or machine has the old file open */
        if (replace && !rename_here(here.name, old)) r = FILE_DENIED;
        else if (!rename_here(new, here.name)) {
            r = FILE_ERROR;
            if (replace) rename_here(old, here.name);
        } else if (replace) delete_here(old);
    }
#ifdef TCPIPS
    if (f->aside && r == FILE_OK) delete_here(old);
    else if (f->aside) rename_here(old, here.name);
#endif
    if (r != FILE_OK) delete_here(new);
    leave();
    return r;
}

void file_abandon(struct file *f)
{
    uint8_t new[11];
#ifdef TCPIPS
    uint8_t old[11];
#endif

    call(F_CLOSE, f->fcb);
    if (enter(f->path) != FILE_OK) return;
    temporary(new, f->number, "NEW");
    delete_here(new);
#ifdef TCPIPS
    temporary(old, f->number, "OLD");
    if (f->aside) rename_here(old, here.name);          /* not if there is another one now */
#endif
    leave();
}

#ifdef TCPIPS
void file_temporary(const struct file *f, char name[13])
{
    uint8_t new[11];

    temporary(new, f->number, "NEW");
    from_fcb(name, new);
}

int file_aside(struct file *f)
{
    uint8_t old[11];
    int r = enter(f->path);

    if (r != FILE_OK) return r;
    r = exists(here.name) ? replaceable() : FILE_NONE;
    temporary(old, f->number, "OLD");
    if (r == FILE_OK && !rename_here(here.name, old)) r = FILE_DENIED;
    if (r == FILE_OK) f->aside = true;
    leave();
    return r;
}
#endif

/* ---- names and directories ----------------------------------------------- */

int file_delete(const char *path)
{
    struct file_info info;
    int r = enter(path);

    if (r != FILE_OK) return r;
    r = info_here(here.name, &info);
    if (r == FILE_OK) {
        if (info.dir) r = FILE_ISDIR;
        else if (info.readonly) r = FILE_READONLY;
        else if (!delete_here(here.name)) r = FILE_DENIED;
    }
    leave();
    return r;
}

int file_rename(const char *from, const char *to)
{
    struct file_info info;
    uint8_t target[11];
    const char *a = strrchr(from, '/'), *b = strrchr(to, '/');
    bool same = a - from == b - to && memcmp(from, to, (size_t)(a - from)) == 0;
    size_t len = strlen(from);
    int r;

    if (from[1] != to[1]) return FILE_DENIED;           /* another drive */
    if (strncmp(from, to, len) == 0 && to[len] == '/') return FILE_DENIED;      /* into itself */
    r = enter(to);                                      /* does its directory exist? */
    if (r != FILE_OK) return r == FILE_ISDIR ? FILE_DENIED : r;
    memcpy(target, here.name, sizeof(target));
    if (exists(target)) r = FILE_EXISTS;
    leave();
    if (r != FILE_OK) return r;
    r = enter(from);
    if (r != FILE_OK) return r;
    r = info_here(here.name, &info);
    if (r == FILE_OK && info.readonly) r = FILE_READONLY;
    if (r == FILE_OK && !(same && !info.dir)) {
        /* FATDIR can do it, with paths of up to 63 characters. The first one is
         * from the current directory. */
        if (here.base == 0 || strlen(to + 2) > 63) r = FILE_DENIED;
        else {
            unsigned d;
            memset(block, 0, sizeof(block));
            strcpy((char *)block, a + 1);
            strcpy((char *)block + 64, to + 2);
            d = fatdir(here.base, D_RENAME, here.drive, 0);
            r = d == 0 ? FILE_OK : d == D_NOTFOUND || d == D_NOPATH ? FILE_NONE : FILE_DENIED;
        }
    } else if (r == FILE_OK && !rename_here(here.name, target)) r = FILE_DENIED;
    leave();
    return r;
}

static int make_or_remove(uint32_t function, const char *path)
{
    char name[16];
    struct file_info info;
    unsigned d;
    int r = enter(path);

    if (r != FILE_OK) return r == FILE_ISDIR ? FILE_DENIED : r;
    r = info_here(here.name, &info);
    if (function == TDOS_MKDIR) r = r == FILE_OK ? FILE_EXISTS : FILE_OK;
    else if (r == FILE_OK && !info.dir) r = FILE_NONE;
    if (r == FILE_OK && here.base == 0) r = FILE_DENIED;
    if (r == FILE_OK) {
        name[0] = (char)('A' + here.drive);
        name[1] = ':';
        strcpy(name + 2, strrchr(path, '/') + 1);
        d = call(function, name);
        r = d == 0 ? FILE_OK : d == D_NOTFOUND || d == D_NOPATH ? FILE_NONE : FILE_DENIED;
    }
    leave();
    return r;
}

int file_mkdir(const char *path) { return make_or_remove(TDOS_MKDIR, path); }
int file_rmdir(const char *path) { return make_or_remove(TDOS_RMDIR, path); }

#ifdef TCPIPS
/* ---- the host key and the seed ------------------------------------------- */

/* Only a FAT drive will do. It belongs to this machine and not to the network, and
 * its driver has every write on the disk when the call returns (FATMGR, UNLKF).
 * On a CP/M drive that takes seconds, and nothing tells us when it was. */

int file_secret(int which, const char *name)
{
    char path[FILE_PATH], typed[FILE_PATH] = "/A/";
    struct secret *s = secrets[which];

    if (strlen(name) < 3 || strlen(name) > 14 || name[1] != ':' || strchr(name, '/') != NULL) return FILE_NAME;
    typed[1] = name[0];
    strcat(typed, name + 2);
    if (file_path(path, "/", typed) != FILE_OK || !to_fcb(s->name, path + 3) || memcmp(s->name + 8, "$$$", 3) == 0) return FILE_NAME;
    s->drive = (uint8_t)(path[1] - 'A');
    s->used = true;
    s[1] = *s;
    memcpy(s[1].name + 8, "$$$", 3);
    for (int i = 0; i < FILE_SECRETS; i++)
        if (i != which && secrets[i][0].used && secrets[i][0].drive == s->drive && memcmp(secrets[i][0].name, s->name, 11) == 0)
            return FILE_EXISTS;
    return FILE_OK;
}

static int enter_secret(int which)
{
    char root[3] = "/A";
    int r;

    root[1] = (char)('A' + secrets[which][0].drive);
    r = enter_dir(root);
    if (r != FILE_OK) return FILE_ERROR;
    if (here.base == 0 || !here.fat) { leave(); return FILE_DENIED; }
    memcpy(here.name, secrets[which][0].name, 11);
    secrets_open = true;
    return FILE_OK;
}

static void leave_secret(void)
{
    secrets_open = false;
    memset(block, 0, sizeof(block));
    leave();
}

/* In the current directory. The search reads the directory from the disk, so what
 * comes after it does too: FATMGR keeps only one sector. */
static int read_secret(const uint8_t name[11], uint8_t *buf, unsigned max, unsigned *len)
{
    struct file_info info;
    uint8_t fcb[36];
    uint32_t length;
    int r = info_here(name, &info);

    if (r != FILE_OK) return r;
    if (info.dir) return FILE_ISDIR;
    memcpy(here.name, name, 11);
    r = open_here(fcb, &length);
    if (r != FILE_OK) return r;
    if (length > max) r = FILE_FULL;
    call(F_DMAOFF, block);
    for (uint32_t at = 0; r == FILE_OK && at < length; at += FILE_REC) {
        put_number(fcb + 33, at / FILE_REC, 3);
        if (call(F_READRAND, fcb) != 0) r = FILE_ERROR;
        else memcpy(buf + at, block, length - at < FILE_REC ? length - at : FILE_REC);
    }
    call(F_CLOSE, fcb);
    *len = length;
    return r;
}

static int write_secret(uint8_t fcb[36], const uint8_t *data, unsigned len)
{
    int r = FILE_OK;

    call(F_DMAOFF, block);
    for (unsigned at = 0; r == FILE_OK && at < len; at += FILE_REC) {
        memset(block, 0x1A, FILE_REC);
        memcpy(block, data + at, len - at < FILE_REC ? len - at : FILE_REC);
        put_number(fcb + 33, at / FILE_REC, 3);
        if (call(F_WRITERAND, fcb) != 0) r = FILE_FULL;
        if (at == 0) TEST_POINT("half");
    }
    put_number(fcb + 32, len, 4);
    if (r == FILE_OK && call(TDOS_SET_LEN, fcb) != 0) r = FILE_ERROR;
    if (call(F_CLOSE, fcb) == 0xFF && r == FILE_OK) r = FILE_ERROR;
    return r;
}

static bool same_on_disk(const uint8_t name[11], const uint8_t *data, unsigned len)
{
    static uint8_t again[FILE_SECRET_MAX];
    unsigned got = 0;
    bool same = read_secret(name, again, sizeof(again), &got) == FILE_OK && got == len && memcmp(again, data, len) == 0;

    memset(again, 0, sizeof(again));
    return same;
}

int file_read_secret(int which, uint8_t *buf, unsigned max, unsigned *len)
{
    int r = enter_secret(which);

    *len = 0;
    if (r != FILE_OK) return r;
    r = read_secret(here.name, buf, max, len);
    leave_secret();
    return r;
}

int file_put_secret(int which, const uint8_t rec[FILE_REC])
{
    uint8_t fcb[36];
    struct file_info info;
    int r = enter_secret(which);

    if (r != FILE_OK) return r;
    r = info_here(here.name, &info);
    make_fcb(fcb, here.name);
    if (r == FILE_NONE) r = call(TDOS_MAKE_LEN, fcb) == 0 ? FILE_OK : FILE_FULL;
    else if (r == FILE_OK) r = info.dir ? FILE_ISDIR : info.readonly ? FILE_READONLY : call(TDOS_OPEN_LEN, fcb) == 0 ? FILE_OK : FILE_DENIED;
    if (r == FILE_OK) r = write_secret(fcb, rec, FILE_REC);
    if (r == FILE_OK && !same_on_disk(secrets[which][0].name, rec, FILE_REC)) r = FILE_ERROR;
    leave_secret();
    return r;
}

int file_new_secret(int which, const uint8_t *data, unsigned len)
{
    uint8_t fcb[36];
    const uint8_t *name = secrets[which][0].name, *temp = secrets[which][1].name;
    int r = enter_secret(which);

    if (r != FILE_OK) return r;
    if (exists(name)) r = FILE_EXISTS;
    if (r == FILE_OK) {
        delete_here(temp);                                      /* of a crash */
        make_fcb(fcb, temp);
        r = call(TDOS_MAKE_LEN, fcb) == 0 ? write_secret(fcb, data, len) : FILE_FULL;
        if (r == FILE_OK && !same_on_disk(temp, data, len)) r = FILE_ERROR;
        TEST_POINT("temporary");
        /* rename_here looks again whether the name is free */
        if (r == FILE_OK && !rename_here(temp, name)) r = FILE_ERROR;
        if (r == FILE_OK && !same_on_disk(name, data, len)) r = FILE_ERROR;
        if (r != FILE_OK) delete_here(temp);
    }
    leave_secret();
    return r;
}
#endif
