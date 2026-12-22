#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include "libc_int.h"

#define _IO_OPEN       0x0001
#define _IO_READ       0x0002
#define _IO_WRITE      0x0004
#define _IO_EOF        0x0008
#define _IO_ERR        0x0010
#define _IO_UNBUF      0x0020
#define _IO_LINEBUF    0x0040
#define _IO_DIRTY      0x0080
#define _IO_LAST_READ  0x0100

struct _FILE {
    int            fd;
    unsigned int   flags;
    int            has_unget;
    unsigned char  unget_ch;
    unsigned char *buf;
    size_t         buf_size;
    size_t         buf_pos;
    size_t         buf_len;
    unsigned char  static_buf[BUFSIZ];
};

static struct _FILE _iob[FOPEN_MAX] = {
    { 0, _IO_OPEN | _IO_READ  | _IO_UNBUF,   0, 0, NULL,            0U,     0U, 0U, {0} },
    { 1, _IO_OPEN | _IO_WRITE | _IO_LINEBUF, 0, 0, _iob[1].static_buf, BUFSIZ, 0U, 0U, {0} },
    { 2, _IO_OPEN | _IO_WRITE | _IO_UNBUF,   0, 0, NULL,            0U,     0U, 0U, {0} }
};

FILE * const stdin  = &_iob[0];
FILE * const stdout = &_iob[1];
FILE * const stderr = &_iob[2];

extern void (*__libc_atexit_stdio)(void);

static void stdio_cleanup_all(void) {
    (void)fflush(NULL);
    for (int i = 3; i < FOPEN_MAX; i++) {
        if (_iob[i].flags & _IO_OPEN) {
            (void)fclose(&_iob[i]);
        }
    }
}

static void register_stdio_cleanup(void) {
    __libc_atexit_stdio = stdio_cleanup_all;
}

/* Returns the number of bytes written; less than n means an error. */
static size_t write_all(int fd, const unsigned char *p, size_t n) {
    size_t done = 0U;
    while (done < n) {
        ssize_t w = write(fd, p + done, n - done);
        if (w <= 0) break;
        done += (size_t)w;
    }
    return done;
}

int fflush(FILE *stream) {
    if (!stream) {
        int rc = 0;
        for (int i = 0; i < FOPEN_MAX; i++) {
            if ((_iob[i].flags & (_IO_OPEN | _IO_DIRTY)) == (_IO_OPEN | _IO_DIRTY)) {
                if (fflush(&_iob[i]) != 0) rc = EOF;
            }
        }
        return rc;
    }
    if (!(stream->flags & _IO_OPEN)) {
        errno = EBADF;
        return EOF;
    }
    if (stream->flags & _IO_DIRTY) {
        if (stream->buf_pos > 0U) {
            size_t done = write_all(stream->fd, stream->buf, stream->buf_pos);
            if (done < stream->buf_pos) {
                /* Keep only what was not written, for a later retry. */
                stream->buf_pos -= done;
                memmove(stream->buf, stream->buf + done, stream->buf_pos);
                stream->flags |= _IO_ERR;
                return EOF;
            }
        }
        stream->buf_pos = 0U;
        stream->flags &= ~_IO_DIRTY;
    }
    return 0;
}

FILE *fdopen(int fd, const char *mode) {
    if (fd < 0 || !mode) {
        errno = EINVAL;
        return NULL;
    }
    unsigned int rwf = 0U;
    switch (mode[0]) {
    case 'r': rwf = _IO_READ; break;
    case 'w': rwf = _IO_WRITE; break;
    case 'a': rwf = _IO_WRITE; break;
    default:
        errno = EINVAL;
        return NULL;
    }
    for (const char *m = mode + 1; *m; m++) {
        if (*m == '+') rwf = _IO_READ | _IO_WRITE;
    }

    FILE *f = NULL;
    for (int i = 3; i < FOPEN_MAX; i++) {
        if (!(_iob[i].flags & _IO_OPEN)) {
            f = &_iob[i];
            break;
        }
    }
    if (!f) {
        errno = ENFILE;
        return NULL;
    }
    f->fd = fd;
    f->flags = _IO_OPEN | rwf;
    f->has_unget = 0;
    f->unget_ch = 0;
    f->buf = f->static_buf;
    f->buf_size = BUFSIZ;
    f->buf_pos = 0U;
    f->buf_len = 0U;
    register_stdio_cleanup();
    return f;
}

FILE *fopen(const char *path, const char *mode) {
    if (!path || !mode) {
        errno = EINVAL;
        return NULL;
    }
    int oflags = 0;
    int plus = 0;
    for (const char *m = mode + 1; *m; m++) {
        if (*m == '+') plus = 1;
    }
    switch (mode[0]) {
    case 'r':
        oflags = plus ? O_RDWR : O_RDONLY;
        break;
    case 'w':
        oflags = (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_TRUNC;
        break;
    case 'a':
        oflags = (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_APPEND;
        break;
    default:
        errno = EINVAL;
        return NULL;
    }

    int fd = open(path, oflags, 0666);
    if (fd < 0) return NULL;
    FILE *f = fdopen(fd, mode);
    if (!f) {
        int saved_err = errno;
        (void)close(fd);
        errno = saved_err;
        return NULL;
    }
    /* O_APPEND opens at offset 0; a write-only "a" stream reports the end. */
    if (mode[0] == 'a' && !plus) (void)lseek(fd, 0L, SEEK_END);
    return f;
}

int fclose(FILE *stream) {
    if (!stream || !(stream->flags & _IO_OPEN)) {
        errno = EBADF;
        return EOF;
    }
    int rc = 0;
    if (fflush(stream) == EOF) rc = EOF;
    if (close(stream->fd) < 0) rc = EOF;
    stream->flags = 0U;
    stream->fd = -1;
    stream->buf_pos = 0U;
    stream->buf_len = 0U;
    stream->has_unget = 0;
    return rc;
}

int fileno(FILE *stream) {
    if (!stream || !(stream->flags & _IO_OPEN)) {
        errno = EBADF;
        return -1;
    }
    return stream->fd;
}

int feof(FILE *stream) {
    return stream ? ((stream->flags & _IO_EOF) != 0U) : 0;
}

int ferror(FILE *stream) {
    return stream ? ((stream->flags & _IO_ERR) != 0U) : 0;
}

void clearerr(FILE *stream) {
    if (stream) stream->flags &= ~(_IO_EOF | _IO_ERR);
}

/* A prompt written to stdout must be visible before input is awaited. */
static void flush_before_input(const FILE *stream) {
    if (stream->fd == STDIN_FILENO && (stdout->flags & _IO_DIRTY)) {
        (void)fflush(stdout);
    }
}

int fgetc(FILE *stream) {
    if (!stream || !(stream->flags & _IO_READ)) {
        errno = EBADF;
        return EOF;
    }
    if (stream->flags & _IO_DIRTY) {
        if (fflush(stream) == EOF) return EOF;
    }
    flush_before_input(stream);
    if (stream->has_unget) {
        stream->has_unget = 0;
        stream->flags &= ~_IO_EOF;
        return (int)stream->unget_ch;
    }
    if (stream->flags & _IO_EOF) return EOF;

    if (!(stream->flags & _IO_UNBUF) && stream->buf_pos < stream->buf_len) {
        stream->flags |= _IO_LAST_READ;
        return (int)stream->buf[stream->buf_pos++];
    }

    if (stream->flags & _IO_UNBUF) {
        unsigned char c = 0;
        ssize_t n = read(stream->fd, &c, 1U);
        if (n < 0) {
            stream->flags |= _IO_ERR;
            return EOF;
        }
        if (n == 0) {
            stream->flags |= _IO_EOF;
            return EOF;
        }
        return (int)c;
    }

    ssize_t n = read(stream->fd, stream->buf, stream->buf_size);
    if (n < 0) {
        stream->flags |= _IO_ERR;
        return EOF;
    }
    if (n == 0) {
        stream->flags |= _IO_EOF;
        return EOF;
    }
    stream->buf_len = (size_t)n;
    stream->buf_pos = 1U;
    stream->flags |= _IO_LAST_READ;
    return (int)stream->buf[0];
}

int getc(FILE *stream) {
    return fgetc(stream);
}

int getchar(void) {
    return fgetc(stdin);
}

int ungetc(int c, FILE *stream) {
    if (c == EOF || !stream || !(stream->flags & _IO_READ)) {
        return EOF;
    }
    if (stream->flags & _IO_DIRTY) {
        return EOF;
    }
    if (!(stream->flags & _IO_UNBUF) && stream->buf_pos > 0U) {
        stream->buf[--stream->buf_pos] = (unsigned char)c;
        stream->flags &= ~_IO_EOF;
        return (unsigned char)c;
    }
    if (stream->has_unget) return EOF;
    stream->unget_ch = (unsigned char)c;
    stream->has_unget = 1;
    stream->flags &= ~_IO_EOF;
    return (unsigned char)c;
}

char *fgets(char *s, int size, FILE *stream) {
    if (!s || size <= 0 || !stream) return NULL;
    int i = 0;
    while (i < size - 1) {
        int c = fgetc(stream);
        if (c == EOF) {
            if (i == 0) return NULL;
            break;
        }
        s[i++] = (char)c;
        if (c == '\n') break;
    }
    s[i] = '\0';
    return s;
}

int fputc(int c, FILE *stream) {
    if (!stream || !(stream->flags & _IO_WRITE)) {
        errno = EBADF;
        return EOF;
    }
    register_stdio_cleanup();
    if (stream->flags & _IO_LAST_READ) {
        stream->buf_pos = 0U;
        stream->buf_len = 0U;
        stream->has_unget = 0;
        stream->flags &= ~_IO_LAST_READ;
    }
    unsigned char ch = (unsigned char)c;
    if (stream->flags & _IO_UNBUF) {
        if (write_all(stream->fd, &ch, 1U) != 1U) {
            stream->flags |= _IO_ERR;
            return EOF;
        }
        return (int)ch;
    }
    /* Never store into a full buffer. */
    if (stream->buf_pos >= stream->buf_size && fflush(stream) == EOF) return EOF;
    stream->buf[stream->buf_pos++] = ch;
    stream->flags |= _IO_DIRTY;
    if (stream->buf_pos >= stream->buf_size ||
        ((stream->flags & _IO_LINEBUF) && ch == '\n')) {
        if (fflush(stream) == EOF) {
            /* ch is the last unwritten byte: drop it, as EOF reports it
             * was not accepted. Earlier bytes stay buffered. */
            if (--stream->buf_pos == 0U) stream->flags &= ~_IO_DIRTY;
            return EOF;
        }
    }
    return (int)ch;
}

int putc(int c, FILE *stream) {
    return fputc(c, stream);
}

int putchar(int c) {
    return fputc(c, stdout);
}

int fputs(const char *s, FILE *stream) {
    if (!s || !stream) return EOF;
    while (*s) {
        if (fputc((unsigned char)*s++, stream) == EOF) return EOF;
    }
    return 0;
}

int puts(const char *s) {
    if (fputs(s, stdout) == EOF) return EOF;
    if (putchar('\n') == EOF) return EOF;
    return 0;
}

size_t fread(void *ptr, size_t size, size_t nmemb, FILE *stream) {
    if (!ptr || !stream || size == 0U || nmemb == 0U) return 0U;
    if (!(stream->flags & _IO_READ)) {
        errno = EBADF;
        return 0U;
    }
    if (stream->flags & _IO_DIRTY) {
        if (fflush(stream) == EOF) return 0U;
    }
    size_t total = size * nmemb;
    unsigned char *dst = (unsigned char *)ptr;
    size_t got = 0U;

    if (stream->has_unget && got < total) {
        dst[got++] = stream->unget_ch;
        stream->has_unget = 0;
        stream->flags &= ~_IO_EOF;
    }
    flush_before_input(stream);

    if (!(stream->flags & _IO_UNBUF) && stream->buf_pos < stream->buf_len && got < total) {
        size_t avail = stream->buf_len - stream->buf_pos;
        size_t take = (total - got < avail) ? (total - got) : avail;
        memcpy(dst + got, stream->buf + stream->buf_pos, take);
        stream->buf_pos += take;
        got += take;
        stream->flags |= _IO_LAST_READ;
    }

    while (got < total) {
        size_t rem = total - got;
        if ((stream->flags & _IO_UNBUF) || rem >= stream->buf_size) {
            ssize_t n = read(stream->fd, dst + got, rem);
            if (n < 0) {
                stream->flags |= _IO_ERR;
                break;
            }
            if (n == 0) {
                stream->flags |= _IO_EOF;
                break;
            }
            got += (size_t)n;
        } else {
            int c = fgetc(stream);
            if (c == EOF) break;
            dst[got++] = (unsigned char)c;
            if (stream->buf_pos < stream->buf_len && got < total) {
                size_t avail = stream->buf_len - stream->buf_pos;
                size_t take = (total - got < avail) ? (total - got) : avail;
                memcpy(dst + got, stream->buf + stream->buf_pos, take);
                stream->buf_pos += take;
                got += take;
            }
        }
    }
    return got / size;
}

size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream) {
    if (!ptr || !stream || size == 0U || nmemb == 0U) return 0U;
    if (!(stream->flags & _IO_WRITE)) {
        errno = EBADF;
        return 0U;
    }
    register_stdio_cleanup();
    if (stream->flags & _IO_LAST_READ) {
        stream->buf_pos = 0U;
        stream->buf_len = 0U;
        stream->has_unget = 0;
        stream->flags &= ~_IO_LAST_READ;
    }

    size_t total = size * nmemb;
    const unsigned char *src = (const unsigned char *)ptr;

    if (stream->flags & _IO_UNBUF) {
        size_t w = write_all(stream->fd, src, total);
        if (w < total) stream->flags |= _IO_ERR;
        return w / size;
    }

    size_t sent = 0U;
    while (sent < total) {
        size_t rem = total - sent;
        if (stream->buf_pos == 0U && rem >= stream->buf_size &&
            !(stream->flags & _IO_LINEBUF)) {
            ssize_t w = write(stream->fd, src + sent, rem);
            if (w <= 0) {
                stream->flags |= _IO_ERR;
                break;
            }
            sent += (size_t)w;
        } else {
            if (fputc(src[sent], stream) == EOF) break;
            sent++;
        }
    }
    return sent / size;
}

int fseek(FILE *stream, long offset, int whence) {
    if (!stream || !(stream->flags & _IO_OPEN)) {
        errno = EBADF;
        return -1;
    }
    if (fflush(stream) == EOF) return -1;

    if (whence == SEEK_CUR) {
        if (stream->flags & _IO_LAST_READ) {
            offset -= (long)(stream->buf_len - stream->buf_pos);
        }
        if (stream->has_unget) {
            offset -= 1L;
        }
    }

    /* Seek first: on failure the buffer and position must stay as they are. */
    if (lseek(stream->fd, (off_t)offset, whence) == (off_t)-1) return -1;

    stream->buf_pos = 0U;
    stream->buf_len = 0U;
    stream->has_unget = 0;
    stream->flags &= ~(_IO_EOF | _IO_LAST_READ);
    return 0;
}

long ftell(FILE *stream) {
    if (!stream || !(stream->flags & _IO_OPEN)) {
        errno = EBADF;
        return -1L;
    }
    off_t pos = lseek(stream->fd, 0L, SEEK_CUR);
    if (pos == (off_t)-1) return -1L;

    if (stream->flags & _IO_DIRTY) {
        /* Buffered data of an append stream goes to the end of the file. */
        long end = __libc_append_end(stream->fd);
        if (end >= 0L) pos = (off_t)end;
        pos += (off_t)stream->buf_pos;
    } else {
        if (stream->flags & _IO_LAST_READ) {
            pos -= (off_t)(stream->buf_len - stream->buf_pos);
        }
        if (stream->has_unget) pos -= 1L;
        if (pos < 0) {
            errno = EINVAL; /* ungetc() at the start of the file */
            return -1L;
        }
    }
    return (long)pos;
}

void rewind(FILE *stream) {
    if (stream) {
        (void)fseek(stream, 0L, SEEK_SET);
        clearerr(stream);
    }
}

int remove(const char *path) {
    return unlink(path);
}

void perror(const char *s) {
    const char *msg = strerror(errno);
    if (s && *s) {
        (void)fprintf(stderr, "%s: %s\n", s, msg);
    } else {
        (void)fprintf(stderr, "%s\n", msg);
    }
}

/* ---- Formatted output (vsnprintf & family) ---- */

typedef struct {
    char  *dst;
    size_t cap;
    size_t len;
} fmt_buf_t;

static void fmt_putc(fmt_buf_t *b, char c) {
    if (b->cap > 0U && b->len + 1U < b->cap) {
        b->dst[b->len] = c;
    }
    b->len++;
}

static void fmt_pad(fmt_buf_t *b, char c, int count) {
    while (count-- > 0) fmt_putc(b, c);
}

int vsnprintf(char *str, size_t size, const char *format, va_list ap) {
    fmt_buf_t out;
    out.dst = str;
    out.cap = size;
    out.len = 0U;

    const char *p = format;
    while (*p) {
        if (*p != '%') {
            fmt_putc(&out, *p++);
            continue;
        }
        p++;

        /* Flags */
        int left = 0, plus = 0, space = 0, alt = 0, zero = 0;
        for (;;) {
            if (*p == '-') left = 1;
            else if (*p == '+') plus = 1;
            else if (*p == ' ') space = 1;
            else if (*p == '#') alt = 1;
            else if (*p == '0') zero = 1;
            else break;
            p++;
        }
        if (left) zero = 0;

        /* Width */
        int width = 0;
        if (*p == '*') {
            p++;
            width = va_arg(ap, int);
            if (width < 0) {
                left = 1;
                zero = 0;
                width = -width;
            }
        } else {
            while (*p >= '0' && *p <= '9') {
                width = width * 10 + (*p - '0');
                p++;
            }
        }

        /* Precision */
        int prec = -1;
        if (*p == '.') {
            p++;
            if (*p == '*') {
                p++;
                prec = va_arg(ap, int);
                if (prec < 0) prec = -1;
            } else {
                prec = 0;
                while (*p >= '0' && *p <= '9') {
                    prec = prec * 10 + (*p - '0');
                    p++;
                }
            }
        }

        /* Length modifier */
        int len_mod = 0; /* 0=int, 1=hh, 2=h, 3=l, 4=ll, 5=z */
        if (*p == 'h') {
            p++;
            if (*p == 'h') { p++; len_mod = 1; }
            else len_mod = 2;
        } else if (*p == 'l') {
            p++;
            if (*p == 'l') { p++; len_mod = 4; }
            else len_mod = 3;
        } else if (*p == 'z') {
            p++;
            len_mod = 5;
        }

        char spec = *p;
        if (!spec) break;
        p++;

        if (spec == '%') {
            fmt_putc(&out, '%');
            continue;
        }

        if (spec == 'c') {
            char ch = (char)va_arg(ap, int);
            int pad = (width > 1) ? (width - 1) : 0;
            if (!left) fmt_pad(&out, ' ', pad);
            fmt_putc(&out, ch);
            if (left) fmt_pad(&out, ' ', pad);
            continue;
        }

        if (spec == 's') {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            int slen = 0;
            while (s[slen] && (prec < 0 || slen < prec)) slen++;
            int pad = (width > slen) ? (width - slen) : 0;
            if (!left) fmt_pad(&out, ' ', pad);
            for (int i = 0; i < slen; i++) fmt_putc(&out, s[i]);
            if (left) fmt_pad(&out, ' ', pad);
            continue;
        }

        /* Integer / pointer formatting */
        uint64_t uval = 0;
        int is_signed = 0;
        int neg = 0;
        unsigned int base = 10U;
        int upper = 0;

        if (spec == 'p') {
            uintptr_t ptr = (uintptr_t)va_arg(ap, void *);
            uval = (uint64_t)ptr;
            base = 16U;
            alt = 1;
        } else {
            if (spec == 'd' || spec == 'i') {
                is_signed = 1;
                base = 10U;
            } else if (spec == 'u') {
                base = 10U;
            } else if (spec == 'o') {
                base = 8U;
            } else if (spec == 'x') {
                base = 16U;
            } else if (spec == 'X') {
                base = 16U;
                upper = 1;
            } else {
                fmt_putc(&out, '%');
                fmt_putc(&out, spec);
                continue;
            }

            if (is_signed) {
                int64_t sval = 0;
                if (len_mod == 4)      sval = va_arg(ap, long long);
                else if (len_mod == 3) sval = (int64_t)va_arg(ap, long);
                else if (len_mod == 5) sval = (int64_t)va_arg(ap, ssize_t);
                else                   sval = (int64_t)va_arg(ap, int);
                if (len_mod == 1) sval = (int64_t)(signed char)sval;
                else if (len_mod == 2) sval = (int64_t)(short)sval;
                if (sval < 0) {
                    neg = 1;
                    uval = 0ULL - (uint64_t)sval;
                } else {
                    uval = (uint64_t)sval;
                }
            } else {
                if (len_mod == 4)      uval = va_arg(ap, unsigned long long);
                else if (len_mod == 3) uval = (uint64_t)va_arg(ap, unsigned long);
                else if (len_mod == 5) uval = (uint64_t)va_arg(ap, size_t);
                else                   uval = (uint64_t)va_arg(ap, unsigned int);
                if (len_mod == 1) uval = (uint64_t)(unsigned char)uval;
                else if (len_mod == 2) uval = (uint64_t)(unsigned short)uval;
            }
        }

        const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
        char numbuf[24];
        int ndig = 0;
        int nonzero = (uval != 0ULL);
        if (uval == 0ULL) {
            if (prec != 0) numbuf[ndig++] = '0';
        } else {
            while (uval > 0ULL) {
                numbuf[ndig++] = digits[uval % base];
                uval /= base;
            }
        }

        int zprec = (prec > ndig) ? (prec - ndig) : 0;
        if (prec >= 0) zero = 0;

        char pfx[2];
        int npfx = 0;
        if (is_signed) {
            if (neg) pfx[npfx++] = '-';
            else if (plus) pfx[npfx++] = '+';
            else if (space) pfx[npfx++] = ' ';
        } else if (alt) {
            if (base == 16U && (spec == 'p' || nonzero)) {
                pfx[npfx++] = '0';
                pfx[npfx++] = upper ? 'X' : 'x';
            } else if (base == 8U && zprec == 0 &&
                       (ndig == 0 || numbuf[ndig - 1] != '0')) {
                pfx[npfx++] = '0'; /* the first digit must be a 0 */
            }
        }

        int tot = npfx + zprec + ndig;
        int pad = (width > tot) ? (width - tot) : 0;

        if (!left && !zero) fmt_pad(&out, ' ', pad);
        for (int i = 0; i < npfx; i++) fmt_putc(&out, pfx[i]);
        if (!left && zero) fmt_pad(&out, '0', pad);
        fmt_pad(&out, '0', zprec);
        while (ndig > 0) fmt_putc(&out, numbuf[--ndig]);
        if (left) fmt_pad(&out, ' ', pad);
    }

    if (size > 0U && str) {
        size_t nul_pos = (out.len < size) ? out.len : (size - 1U);
        str[nul_pos] = '\0';
    }
    return (int)out.len;
}

int snprintf(char *str, size_t size, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int r = vsnprintf(str, size, format, ap);
    va_end(ap);
    return r;
}

int vsprintf(char *str, const char *format, va_list ap) {
    return vsnprintf(str, (size_t)0x7FFFFFFFU, format, ap);
}

int sprintf(char *str, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int r = vsprintf(str, format, ap);
    va_end(ap);
    return r;
}

int vfprintf(FILE *stream, const char *format, va_list ap) {
    char sbuf[256];
    va_list ap2;
    va_copy(ap2, ap);
    int n = vsnprintf(sbuf, sizeof(sbuf), format, ap);
    if (n < 0) {
        va_end(ap2);
        return -1;
    }
    if ((size_t)n < sizeof(sbuf)) {
        va_end(ap2);
        size_t w = fwrite(sbuf, 1U, (size_t)n, stream);
        return (w == (size_t)n) ? n : -1;
    }
    char *dyn = (char *)malloc((size_t)n + 1U);
    if (!dyn) {
        va_end(ap2);
        return -1;
    }
    (void)vsnprintf(dyn, (size_t)n + 1U, format, ap2);
    va_end(ap2);
    size_t w = fwrite(dyn, 1U, (size_t)n, stream);
    free(dyn);
    return (w == (size_t)n) ? n : -1;
}

int fprintf(FILE *stream, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int r = vfprintf(stream, format, ap);
    va_end(ap);
    return r;
}

int vprintf(const char *format, va_list ap) {
    return vfprintf(stdout, format, ap);
}

int printf(const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int r = vfprintf(stdout, format, ap);
    va_end(ap);
    return r;
}
