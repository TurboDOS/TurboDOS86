#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <tdos386.h>
#include "libc_int.h"

#define MAX_FDS 16

typedef struct {
    uint8_t  used;
    uint8_t  is_con;
    uint8_t  readable;
    uint8_t  writable;
    uint8_t  append;
    uint8_t  dirty;
    uint8_t  exact;       /* drive keeps byte-exact lengths (T-49 works) */
    uint8_t  fcb[36];
    uint32_t pos;
    uint32_t size;
} fd_slot_t;

static fd_slot_t g_fds[MAX_FDS] = {
    { 1, 1, 1, 0, 0, 0, 0, {0}, 0, 0 }, /* fd 0: stdin */
    { 1, 1, 0, 1, 0, 0, 0, {0}, 0, 0 }, /* fd 1: stdout */
    { 1, 1, 0, 1, 0, 0, 0, {0}, 0, 0 }  /* fd 2: stderr */
};

static uint8_t g_dma[128];

extern void (*__libc_atexit_io)(void);

static void io_cleanup_all(void) {
    for (int fd = 3; fd < MAX_FDS; fd++) {
        if (g_fds[fd].used) {
            (void)close(fd);
        }
    }
}

static void register_io_cleanup(void) {
    __libc_atexit_io = io_cleanup_all;
}

static void fcb_set_rand(uint8_t fcb[36], uint32_t rec) {
    fcb[33] = (uint8_t)(rec & 0xFFU);
    fcb[34] = (uint8_t)((rec >> 8) & 0xFFU);
    fcb[35] = (uint8_t)((rec >> 16) & 0xFFU);
}

static void fcb_set_len32(uint8_t fcb[36], uint32_t len) {
    fcb[32] = (uint8_t)(len & 0xFFU);
    fcb[33] = (uint8_t)((len >> 8) & 0xFFU);
    fcb[34] = (uint8_t)((len >> 16) & 0xFFU);
    fcb[35] = (uint8_t)((len >> 24) & 0xFFU);
}

static uint32_t fcb_get_len32(const uint8_t fcb[36]) {
    return (uint32_t)fcb[32]
         | ((uint32_t)fcb[33] << 8)
         | ((uint32_t)fcb[34] << 16)
         | ((uint32_t)fcb[35] << 24);
}

typedef struct {
    uint8_t drv;           /* 0 = default, 1..16 = A..P */
    uint8_t has_dir;
    char    dir_buf[128];  /* optional "D:\SUB" for TDOS_CHDIR */
    uint8_t fcb[36];
} parsed_path_t;

static int parse_83_name(const char *fname, uint8_t drv, uint8_t fcb[36]) {
    if (!fname || !*fname) return -1;
    memset(fcb, 0, 36);
    memset(fcb + 1, ' ', 11);
    fcb[0] = drv;

    const char *p = fname;
    int i = 0;
    while (*p && *p != '.') {
        if (*p == '*' || *p == '?' || *p == ':' || *p == '/' || *p == '\\') {
            return -1;
        }
        if (i < 8) {
            fcb[1 + i++] = (uint8_t)toupper((unsigned char)*p);
        }
        p++;
    }
    if (*p == '.') {
        p++;
        i = 0;
        while (*p) {
            if (*p == '*' || *p == '?' || *p == ':' || *p == '/' || *p == '\\' || *p == '.') {
                return -1;
            }
            if (i < 3) {
                fcb[9 + i++] = (uint8_t)toupper((unsigned char)*p);
            }
            p++;
        }
    }
    return (fcb[1] != ' ') ? 0 : -1;
}

static int parse_path(const char *path, parsed_path_t *out) {
    if (!path || !*path) {
        errno = EINVAL;
        return -1;
    }
    const char *p = path;
    out->drv = 0;
    out->has_dir = 0;
    out->dir_buf[0] = '\0';

    if (p[0] && p[1] == ':') {
        int d = toupper((unsigned char)p[0]);
        if (d < 'A' || d > 'P') {
            errno = EINVAL;
            return -1;
        }
        out->drv = (uint8_t)(d - 'A' + 1);
        p += 2;
    }

    const char *last_sep = NULL;
    for (const char *s = p; *s; s++) {
        if (*s == '/' || *s == '\\') last_sep = s;
    }

    const char *fname = p;
    if (last_sep) {
        out->has_dir = 1;
        size_t pos = 0;
        if (out->drv != 0) {
            out->dir_buf[pos++] = (char)('A' + out->drv - 1);
            out->dir_buf[pos++] = ':';
        }
        if (last_sep == p) {
            out->dir_buf[pos++] = '\\';
        } else {
            size_t dlen = (size_t)(last_sep - p);
            if (pos + dlen >= sizeof(out->dir_buf)) {
                errno = ENAMETOOLONG;
                return -1;
            }
            for (size_t i = 0; i < dlen; i++) {
                char ch = p[i];
                out->dir_buf[pos++] = (ch == '/') ? '\\' : ch;
            }
        }
        out->dir_buf[pos] = '\0';
        fname = last_sep + 1;
    }

    if (parse_83_name(fname, out->drv, out->fcb) != 0) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}

static void leave_dir(const tdos_cwd_t *saved, int have_saved);

/* FATDIR function `bl` of T-function 41 for drive `drv` (0..15) */
static uint32_t fatdir(uint8_t drv, uint8_t bl, uint8_t rec[128], tdos_usrfn_t *fn) {
    memset(fn, 0, sizeof(*fn));
    fn->route_ch = TDOS_ROUTE_DRV(drv);
    fn->func_bl = bl;
    fn->dx = drv;
    fn->buf_ptr = (uint32_t)rec;
    return (uint32_t)(tdos_bdos(TDOS_USER_FUNC, (uint32_t)fn) & 0xFFU);
}

/* On a tdfsd drive only user 0 has directories: the files of the others are all in
   the user area, whatever the current directory is. So below the root a name would
   mean a file of the user area. A FAT drive (DH = 0xFA) has no user areas. */
static int dir_of_other_user(uint8_t drv) {
    if ((tdos_bdos(BDOS_F_USERNUM, 0xFFU) & 0xFFU) == 0U) return 0;
    uint8_t rec[128];
    tdos_usrfn_t fn;
    memset(rec, 0, sizeof(rec));
    memcpy(rec, "FATDIR  ", 8U);
    uint32_t base = fatdir(drv, 0U, rec, &fn);
    if (base == 0U || base == 0xFFU) return 0;
    memset(rec, 0, sizeof(rec));
    if (fatdir(drv, (uint8_t)(base + 1U), rec, &fn) != 0U) return 0;
    return (fn.dx_out >> 8) != 0xFAU && rec[1] != 0U;
}

static int enter_dir(const parsed_path_t *pp, tdos_cwd_t *saved, int *have_saved) {
    *have_saved = 0;
    if (!pp->has_dir) return 0;

    memset(saved, 0, sizeof(*saved));
    saved->drv = pp->drv;
    if ((tdos_bdos(TDOS_GETCWD, (uint32_t)saved) & 0xFFU) == 0U &&
        saved->drv >= 1U && saved->drv <= 16U) {
        *have_saved = 1;
    }
    if ((tdos_bdos(TDOS_CHDIR, (uint32_t)pp->dir_buf) & 0xFFU) != 0U) {
        errno = ENOENT;
        return -1;
    }
    if (*have_saved && dir_of_other_user((uint8_t)(saved->drv - 1U))) {
        leave_dir(saved, 1);
        errno = ENOENT;
        return -1;
    }
    return 0;
}

static void leave_dir(const tdos_cwd_t *saved, int have_saved) {
    if (!have_saved) return;
    char buf[128];
    buf[0] = (char)('A' + saved->drv - 1U);
    buf[1] = ':';
    size_t i = 0;
    while (i < sizeof(buf) - 3U && saved->path[i]) {
        buf[2U + i] = saved->path[i];
        i++;
    }
    if (i == 0) buf[2U + i++] = '\\';
    buf[2U + i] = '\0';
    (void)tdos_bdos(TDOS_CHDIR, (uint32_t)buf);
}

/* T-49 into FCB bytes 32-35; the FCB's own CR/R0-R2 are preserved.
 * Returns nonzero if the drive answered (the value may still be garbage). */
static int bdos_get_len(uint8_t fcb[36], uint32_t *len) {
    uint8_t saved[4];
    memcpy(saved, fcb + 32, 4U);
    uint32_t rc = tdos_bdos(TDOS_GET_LEN, (uint32_t)fcb);
    int ok = rc != 0xFFFFU && (rc & 0xFFU) == 0U;
    if (ok) *len = fcb_get_len32(fcb);
    memcpy(fcb + 32, saved, 4U);
    return ok;
}

/* Does len end within the last of recs 128-byte records? Older
 * FATMGRs give only the low 16 bits of the count for files of 8 MB and more. */
static int len_fits(uint32_t len, uint32_t recs) {
    uint32_t need = (len >> 7) + ((len & 127U) != 0U);
    return need == recs || (need > 0xFFFFU && (need & 0xFFFFU) == recs);
}

/* Returns 0 ok, -1 not found, -2 opened but the size could not be found. */
static int bdos_open_existing(uint8_t fcb[36], int ro, uint32_t *out_size,
                              uint8_t *exact) {
    int have_open_len = 0;
    uint32_t open_len = 0U;
    fcb[32] = ro ? 1U : 0U;
    uint32_t rc = tdos_bdos(TDOS_OPEN_LEN, (uint32_t)fcb);
    if (rc == 0xFFFFU) {
        fcb[32] = 0U;
        rc = tdos_bdos(15U /* F_OPEN */, (uint32_t)fcb);
        if ((rc & 0xFFU) == 0xFFU) return -1;
    } else if ((rc & 0xFFU) != 0U) {
        return -1;
    } else {
        open_len = fcb_get_len32(fcb);
        have_open_len = open_len != 0U;
    }

    uint32_t get_len = 0U;
    int have_get_len = bdos_get_len(fcb, &get_len);
    *exact = have_get_len ? 1U : 0U;

    /* A byte length is believed only if it agrees with F_SIZE: without a
     * recorded length, T-49 can return uninitialised bytes. */
    fcb[33] = 0U;
    fcb[34] = 0U;
    fcb[35] = 0U;
    if ((tdos_bdos(35U /* F_SIZE */, (uint32_t)fcb) & 0xFFU) != 0xFFU) {
        uint32_t recs = (uint32_t)fcb[33]
                      | ((uint32_t)fcb[34] << 8)
                      | ((uint32_t)fcb[35] << 16);
        if (have_get_len && len_fits(get_len, recs)) {
            *out_size = get_len;
        } else if (have_open_len && len_fits(open_len, recs)) {
            *out_size = open_len;
        } else {
            *out_size = recs * 128U;
        }
    } else if (have_get_len) {
        *out_size = get_len;
    } else if (have_open_len) {
        *out_size = open_len;
    } else {
        (void)tdos_bdos(16U /* F_CLOSE */, (uint32_t)fcb);
        return -2;
    }
    fcb[32] = 0U;
    return 0;
}

static int bdos_make_new(uint8_t fcb[36], uint8_t *exact) {
    uint32_t rc = tdos_bdos(TDOS_MAKE_LEN, (uint32_t)fcb);
    if (rc == 0xFFFFU) {
        rc = tdos_bdos(22U /* F_MAKE */, (uint32_t)fcb);
        if ((rc & 0xFFU) == 0xFFU) return -1;
    } else if ((rc & 0xFFU) != 0U) {
        return -1;
    }
    uint32_t len = 0U;
    fcb[32] = 0U;
    *exact = bdos_get_len(fcb, &len) ? 1U : 0U;
    return 0;
}

int open(const char *path, int flags, ...) {
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        (void)va_arg(ap, int);
        va_end(ap);
    }

    int fd = -1;
    for (int i = 3; i < MAX_FDS; i++) {
        if (!g_fds[i].used) {
            fd = i;
            break;
        }
    }
    if (fd < 0) {
        errno = EMFILE;
        return -1;
    }

    parsed_path_t pp;
    if (parse_path(path, &pp) != 0) {
        return -1;
    }

    int acc = flags & O_ACCMODE;
    uint8_t readable = (acc == O_RDONLY || acc == O_RDWR) ? 1U : 0U;
    uint8_t writable = (acc == O_WRONLY || acc == O_RDWR) ? 1U : 0U;

    tdos_cwd_t saved;
    int have_saved = 0;
    if (enter_dir(&pp, &saved, &have_saved) != 0) {
        return -1;
    }

    fd_slot_t *slot = &g_fds[fd];
    memset(slot, 0, sizeof(*slot));
    memcpy(slot->fcb, pp.fcb, 36U);

    if ((flags & (O_CREAT | O_EXCL)) == (O_CREAT | O_EXCL)) {
        uint8_t probe_fcb[36];
        memcpy(probe_fcb, pp.fcb, 36U);
        if ((tdos_bdos(15U /* F_OPEN */, (uint32_t)probe_fcb) & 0xFFU) != 0xFFU) {
            (void)tdos_bdos(16U /* F_CLOSE */, (uint32_t)probe_fcb);
            leave_dir(&saved, have_saved);
            errno = EEXIST;
            return -1;
        }
    }

    if (writable && (flags & O_TRUNC) && (flags & O_CREAT)) {
        uint8_t del_fcb[36];
        memcpy(del_fcb, pp.fcb, 36U);
        (void)tdos_bdos(19U /* F_DELETE */, (uint32_t)del_fcb);
        memcpy(slot->fcb, pp.fcb, 36U);
        if (bdos_make_new(slot->fcb, &slot->exact) != 0) {
            leave_dir(&saved, have_saved);
            errno = EIO;
            return -1;
        }
        slot->size = 0U;
        slot->dirty = 1U;
    } else {
        uint32_t sz = 0U;
        int ro_open = (!writable && !(flags & O_TRUNC)) ? 1 : 0;
        int orc = bdos_open_existing(slot->fcb, ro_open, &sz, &slot->exact);
        if (orc == -2) {
            leave_dir(&saved, have_saved);
            errno = EIO;
            return -1;
        }
        if (orc == 0) {
            if (writable && (flags & O_TRUNC)) {
                (void)tdos_bdos(16U /* F_CLOSE */, (uint32_t)slot->fcb);
                uint8_t del_fcb[36];
                memcpy(del_fcb, pp.fcb, 36U);
                (void)tdos_bdos(19U /* F_DELETE */, (uint32_t)del_fcb);
                memcpy(slot->fcb, pp.fcb, 36U);
                if (bdos_make_new(slot->fcb, &slot->exact) != 0) {
                    leave_dir(&saved, have_saved);
                    errno = EIO;
                    return -1;
                }
                slot->size = 0U;
                slot->dirty = 1U;
            } else {
                slot->size = sz;
                slot->dirty = 0U;
            }
        } else {
            if (!(flags & O_CREAT)) {
                leave_dir(&saved, have_saved);
                errno = ENOENT;
                return -1;
            }
            memcpy(slot->fcb, pp.fcb, 36U);
            if (bdos_make_new(slot->fcb, &slot->exact) != 0) {
                leave_dir(&saved, have_saved);
                errno = EIO;
                return -1;
            }
            slot->size = 0U;
            slot->dirty = 1U;
        }
    }

    leave_dir(&saved, have_saved);

    slot->used = 1U;
    slot->is_con = 0U;
    slot->readable = readable;
    slot->writable = writable;
    slot->append = (flags & O_APPEND) ? 1U : 0U;
    slot->pos = 0U; /* also with O_APPEND: only writes go to the end */
    register_io_cleanup();
    return fd;
}

int close(int fd) {
    if (fd < 0 || fd >= MAX_FDS || !g_fds[fd].used) {
        errno = EBADF;
        return -1;
    }
    fd_slot_t *slot = &g_fds[fd];
    if (slot->is_con) {
        slot->used = 0U;
        return 0;
    }
    int len_failed = 0;
    if (slot->dirty) {
        fcb_set_len32(slot->fcb, slot->size);
        uint32_t lrc = tdos_bdos(TDOS_SET_LEN, (uint32_t)slot->fcb);
        /* Not an error where exact lengths are unsupported. */
        len_failed = slot->exact && lrc != 0xFFFFU && (lrc & 0xFFU) != 0U;
    }
    uint32_t rc = tdos_bdos(16U /* F_CLOSE */, (uint32_t)slot->fcb);
    slot->used = 0U;
    if (len_failed || (rc & 0xFFU) == 0xFFU) {
        errno = EIO;
        return -1;
    }
    return 0;
}

ssize_t read(int fd, void *buf, size_t count) {
    if (fd < 0 || fd >= MAX_FDS || !g_fds[fd].used || !g_fds[fd].readable) {
        errno = EBADF;
        return -1;
    }
    if (count == 0U) return 0;

    fd_slot_t *slot = &g_fds[fd];
    uint8_t *dst = (uint8_t *)buf;

    if (slot->is_con) {
        size_t done = 0U;
        while (done < count) {
            uint8_t ch = (uint8_t)(tdos_bdos(1U /* C_READ */, 0U) & 0xFFU);
            if (ch == 0x1AU || ch == 0x04U) {
                break;
            }
            if (ch == '\r') {
                (void)tdos_bdos(2U /* C_WRITE */, (uint32_t)'\n');
                dst[done++] = '\n';
                break;
            }
            dst[done++] = ch;
            if (ch == '\n') break;
        }
        return (ssize_t)done;
    }

    if (slot->pos >= slot->size) return 0;
    size_t rem = (size_t)(slot->size - slot->pos);
    if (count > rem) count = rem;

    size_t done = 0U;
    (void)tdos_bdos(26U /* F_DMAOFF */, (uint32_t)g_dma);
    while (done < count) {
        uint32_t rec = slot->pos >> 7;
        uint32_t off = slot->pos & 127U;
        size_t chunk = 128U - off;
        if (chunk > count - done) chunk = count - done;

        fcb_set_rand(slot->fcb, rec);
        if ((tdos_bdos(33U /* F_READRAND */, (uint32_t)slot->fcb) & 0xFFU) != 0U) {
            if (done == 0U) {
                errno = EIO;
                return -1;
            }
            break;
        }
        memcpy(dst + done, g_dma + off, chunk);
        slot->pos += (uint32_t)chunk;
        done += chunk;
    }
    return (ssize_t)done;
}

static int write_record_rmw(fd_slot_t *slot, uint32_t rec, uint32_t off,
                            const uint8_t *src, size_t len) {
    uint32_t rec_base = rec << 7;
    if (off != 0U || len < 128U) {
        if (rec_base < slot->size) {
            fcb_set_rand(slot->fcb, rec);
            uint32_t rc = tdos_bdos(33U /* F_READRAND */, (uint32_t)slot->fcb) & 0xFFU;
            if (rc == 1U || rc == 4U) { /* hole: unwritten data or extent */
                memset(g_dma, 0, 128U);
            } else if (rc != 0U) {
                return -1; /* do not overwrite what could not be read */
            } else if (slot->size - rec_base < 128U) {
                uint32_t valid = slot->size - rec_base;
                memset(g_dma + valid, 0, 128U - valid);
            }
        } else {
            memset(g_dma, 0, 128U);
        }
    }
    memcpy(g_dma + off, src, len);
    fcb_set_rand(slot->fcb, rec);
    if ((tdos_bdos(34U /* F_WRITERAND */, (uint32_t)slot->fcb) & 0xFFU) != 0U) {
        return -1;
    }
    return 0;
}

static int zero_fill_gap(fd_slot_t *slot, uint32_t from, uint32_t to) {
    static const uint8_t zeros[128] = {0};
    uint32_t cur = from;
    while (cur < to) {
        uint32_t rec = cur >> 7;
        uint32_t off = cur & 127U;
        size_t chunk = 128U - off;
        if (chunk > to - cur) chunk = to - cur;
        if (write_record_rmw(slot, rec, off, zeros, chunk) != 0) {
            return -1;
        }
        cur += (uint32_t)chunk;
        if (cur > slot->size) slot->size = cur;
        slot->dirty = 1U;
    }
    return 0;
}

ssize_t write(int fd, const void *buf, size_t count) {
    if (fd < 0 || fd >= MAX_FDS || !g_fds[fd].used || !g_fds[fd].writable) {
        errno = EBADF;
        return -1;
    }
    if (count == 0U) return 0;

    fd_slot_t *slot = &g_fds[fd];
    const uint8_t *src = (const uint8_t *)buf;

    if (slot->is_con) {
        for (size_t i = 0; i < count; i++) {
            uint8_t c = src[i];
            if (c == '\n') {
                (void)tdos_bdos(2U /* C_WRITE */, (uint32_t)'\r');
            }
            (void)tdos_bdos(2U /* C_WRITE */, (uint32_t)c);
        }
        return (ssize_t)count;
    }

    if (slot->append) {
        slot->pos = slot->size;
    }

    (void)tdos_bdos(26U /* F_DMAOFF */, (uint32_t)g_dma);

    if (slot->pos > slot->size) {
        if (zero_fill_gap(slot, slot->size, slot->pos) != 0) {
            errno = EIO;
            return -1;
        }
    }

    size_t done = 0U;
    while (done < count) {
        uint32_t rec = slot->pos >> 7;
        uint32_t off = slot->pos & 127U;
        size_t chunk = 128U - off;
        if (chunk > count - done) chunk = count - done;

        if (write_record_rmw(slot, rec, off, src + done, chunk) != 0) {
            if (done == 0U) {
                errno = EIO;
                return -1;
            }
            break;
        }
        slot->pos += (uint32_t)chunk;
        if (slot->pos > slot->size) {
            slot->size = slot->pos;
        }
        slot->dirty = 1U;
        done += chunk;
    }
    return (ssize_t)done;
}

long __libc_append_end(int fd) {
    if (fd < 0 || fd >= MAX_FDS || !g_fds[fd].used || !g_fds[fd].append) {
        return -1L;
    }
    return (long)g_fds[fd].size;
}

off_t lseek(int fd, off_t offset, int whence) {
    if (fd < 0 || fd >= MAX_FDS || !g_fds[fd].used) {
        errno = EBADF;
        return (off_t)-1;
    }
    fd_slot_t *slot = &g_fds[fd];
    if (slot->is_con) {
        errno = ESPIPE;
        return (off_t)-1;
    }
    int64_t base;
    switch (whence) {
    case SEEK_SET: base = 0; break;
    case SEEK_CUR: base = (int64_t)slot->pos; break;
    case SEEK_END: base = (int64_t)slot->size; break;
    default:
        errno = EINVAL;
        return (off_t)-1;
    }
    int64_t next = base + (int64_t)offset;
    if (next < 0 || next > 0x7FFFFFFFLL) {
        errno = EINVAL;
        return (off_t)-1;
    }
    slot->pos = (uint32_t)next;
    return (off_t)slot->pos;
}

int unlink(const char *path) {
    parsed_path_t pp;
    if (parse_path(path, &pp) != 0) return -1;

    tdos_cwd_t saved;
    int have_saved = 0;
    if (enter_dir(&pp, &saved, &have_saved) != 0) return -1;

    uint32_t rc = tdos_bdos(19U /* F_DELETE */, (uint32_t)pp.fcb);
    leave_dir(&saved, have_saved);

    if ((rc & 0xFFU) == 0xFFU) {
        errno = ENOENT;
        return -1;
    }
    return 0;
}

int rename(const char *oldpath, const char *newpath) {
    parsed_path_t op, np;
    if (parse_path(oldpath, &op) != 0) return -1;
    if (parse_path(newpath, &np) != 0) return -1;

    if (op.drv != np.drv) {
        /* A name without a drive letter means the default drive. */
        uint8_t cur = (uint8_t)((tdos_bdos(25U /* DRV_GET */, 0U) & 0xFFU) + 1U);
        if ((op.drv ? op.drv : cur) != (np.drv ? np.drv : cur)) {
            errno = EXDEV;
            return -1;
        }
    }
    /* dir_buf starts with "X:" when a drive was given; compare past it. */
    if (op.has_dir != np.has_dir ||
        (op.has_dir && strcasecmp(op.dir_buf + (op.drv ? 2 : 0),
                                  np.dir_buf + (np.drv ? 2 : 0)) != 0)) {
        errno = EXDEV;
        return -1;
    }

    tdos_cwd_t saved;
    int have_saved = 0;
    if (enter_dir(&op, &saved, &have_saved) != 0) return -1;

    uint8_t ren_fcb[36];
    memset(ren_fcb, 0, sizeof(ren_fcb));
    memcpy(ren_fcb, op.fcb, 16U);
    memcpy(ren_fcb + 16U, np.fcb, 16U);
    ren_fcb[16] = ren_fcb[0];

    uint32_t rc = tdos_bdos(23U /* F_RENAME */, (uint32_t)ren_fcb);
    leave_dir(&saved, have_saved);

    if ((rc & 0xFFU) == 0xFFU) {
        errno = ENOENT;
        return -1;
    }
    return 0;
}

int chdir(const char *path) {
    if (!path || !*path) {
        errno = EINVAL;
        return -1;
    }
    char buf[128];
    size_t i = 0;
    while (i < sizeof(buf) - 1U && path[i]) {
        buf[i] = (path[i] == '/') ? '\\' : path[i];
        i++;
    }
    if (path[i] != '\0') {
        errno = ENAMETOOLONG;
        return -1;
    }
    buf[i] = '\0';
    if ((tdos_bdos(TDOS_CHDIR, (uint32_t)buf) & 0xFFU) != 0U) {
        errno = ENOENT;
        return -1;
    }
    return 0;
}

char *getcwd(char *buf, size_t size) {
    if (!buf || size == 0U) {
        errno = EINVAL;
        return NULL;
    }
    tdos_cwd_t cwd;
    memset(&cwd, 0, sizeof(cwd));
    if ((tdos_bdos(TDOS_GETCWD, (uint32_t)&cwd) & 0xFFU) != 0U) {
        errno = ENOSYS;
        return NULL;
    }
    size_t plen = strlen(cwd.path);
    if (2U + plen + 1U > size) {
        errno = ERANGE;
        return NULL;
    }
    buf[0] = (char)('A' + (cwd.drv ? (cwd.drv - 1U) : 0U));
    buf[1] = ':';
    memcpy(buf + 2U, cwd.path, plen + 1U);
    return buf;
}

int rmdir(const char *path) {
    if (!path || !*path) {
        errno = EINVAL;
        return -1;
    }
    char buf[128];
    size_t i = 0;
    while (i < sizeof(buf) - 1U && path[i]) {
        buf[i] = (path[i] == '/') ? '\\' : path[i];
        i++;
    }
    if (path[i] != '\0') {
        errno = ENAMETOOLONG;
        return -1;
    }
    buf[i] = '\0';
    if ((tdos_bdos(TDOS_RMDIR, (uint32_t)buf) & 0xFFU) != 0U) {
        errno = ENOENT;
        return -1;
    }
    return 0;
}
