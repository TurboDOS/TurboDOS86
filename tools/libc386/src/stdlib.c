#include <stdlib.h>
#include <stdint.h>
#include <ctype.h>
#include <limits.h>
#include <errno.h>
#include <tdos386.h>

int errno = 0;

void (*__libc_atexit_stdio)(void) = NULL;
void (*__libc_atexit_io)(void) = NULL;

#define MAX_ARGV 32
static char  g_cmdline[128];
static char *g_argv[MAX_ARGV + 1];

extern int main(int argc, char **argv);

void __libc_init_and_run(void) {
    uintptr_t bp_addr = 0x00000080U;
    __asm__ volatile ("" : "+r"(bp_addr));
    const volatile uint8_t *bp = (const volatile uint8_t *)bp_addr;
    uint32_t tlen = bp[0];
    if (tlen > 125U) tlen = 125U;
    for (uint32_t i = 0; i < tlen; i++) {
        g_cmdline[i] = (char)bp[1U + i];
    }
    g_cmdline[tlen] = '\0';

    int argc = 0;
    g_argv[argc++] = (char *)"PROG";
    char *p = g_cmdline;
    while (*p && argc < MAX_ARGV) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        if (*p == '"') {
            p++;
            g_argv[argc++] = p;
            while (*p && *p != '"') p++;
            if (*p == '"') *p++ = '\0';
        } else {
            g_argv[argc++] = p;
            while (*p && *p != ' ' && *p != '\t') p++;
            if (*p) *p++ = '\0';
        }
    }
    g_argv[argc] = NULL;

    int rc = main(argc, g_argv);
    exit(rc);
}

void _exit(int status) {
    uint32_t code = (uint32_t)status & 0xFFFFU;
    /* Function 108 reads 0xFFFF as "get the code", which would leave success:
     * report it as 0xFF, what a shell shows for exit(-1). */
    if (code == 0xFFFFU) code = 0xFFU;
    (void)tdos_bdos(BDOS_P_CODE, code);
    (void)tdos_bdos(0U, 0U);
    for (;;) {}
}

void exit(int status) {
    if (__libc_atexit_stdio) __libc_atexit_stdio();
    if (__libc_atexit_io) __libc_atexit_io();
    _exit(status);
}

void abort(void) {
    _exit(134);
}

char *getenv(const char *name) {
    (void)name;
    return NULL;
}

int abs(int j) {
    return (j < 0) ? -j : j;
}

long labs(long j) {
    return (j < 0) ? -j : j;
}

long long llabs(long long j) {
    return (j < 0) ? -j : j;
}

static int digit_val(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return -1;
}

static unsigned long long strtox_core(const char *nptr, char **endptr, int base,
                                      int is_signed, int *neg_out, int *ovf_out) {
    const char *s = nptr;
    while (isspace((unsigned char)*s)) s++;

    int neg = 0;
    if (*s == '-') {
        neg = 1;
        s++;
    } else if (*s == '+') {
        s++;
    }

    if (base != 0 && (base < 2 || base > 36)) {
        if (endptr) *endptr = (char *)nptr;
        errno = EINVAL;
        *neg_out = 0;
        *ovf_out = 0;
        return 0ULL;
    }

    if (base == 0) {
        if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X') &&
            digit_val((unsigned char)s[2]) >= 0 &&
            digit_val((unsigned char)s[2]) < 16) {
            base = 16;
            s += 2;
        } else if (s[0] == '0') {
            base = 8;
        } else {
            base = 10;
        }
    } else if (base == 16) {
        if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X') &&
            digit_val((unsigned char)s[2]) >= 0 &&
            digit_val((unsigned char)s[2]) < 16) {
            s += 2;
        }
    }

    unsigned long long acc = 0;
    unsigned long long ubase = (unsigned long long)(unsigned int)base;
    unsigned long long cutoff = ULLONG_MAX / ubase;
    unsigned long long cutlim = ULLONG_MAX % ubase;
    int any = 0;
    int ovf = 0;

    for (;;) {
        int d = digit_val((unsigned char)*s);
        if (d < 0 || d >= base) break;
        any = 1;
        unsigned long long ud = (unsigned long long)(unsigned int)d;
        if (acc > cutoff || (acc == cutoff && ud > cutlim)) {
            ovf = 1;
        } else {
            acc = acc * ubase + ud;
        }
        s++;
    }

    if (endptr) {
        *endptr = (char *)(any ? s : nptr);
    }
    (void)is_signed;
    *neg_out = neg;
    *ovf_out = ovf;
    return acc;
}

unsigned long long strtoull(const char *nptr, char **endptr, int base) {
    int neg = 0, ovf = 0;
    unsigned long long acc = strtox_core(nptr, endptr, base, 0, &neg, &ovf);
    if (ovf) {
        errno = ERANGE;
        return ULLONG_MAX;
    }
    return neg ? (0ULL - acc) : acc;
}

long long strtoll(const char *nptr, char **endptr, int base) {
    int neg = 0, ovf = 0;
    unsigned long long acc = strtox_core(nptr, endptr, base, 1, &neg, &ovf);
    unsigned long long limit = neg ? (0ULL - (unsigned long long)LLONG_MIN)
                                   : (unsigned long long)LLONG_MAX;
    if (ovf || acc > limit) {
        errno = ERANGE;
        return neg ? LLONG_MIN : LLONG_MAX;
    }
    return neg ? (long long)(0ULL - acc) : (long long)acc;
}

unsigned long strtoul(const char *nptr, char **endptr, int base) {
    int neg = 0, ovf = 0;
    unsigned long long acc = strtox_core(nptr, endptr, base, 0, &neg, &ovf);
    if (ovf || acc > (unsigned long long)ULONG_MAX) {
        errno = ERANGE;
        return ULONG_MAX;
    }
    unsigned long v = (unsigned long)acc;
    return neg ? (0UL - v) : v;
}

long strtol(const char *nptr, char **endptr, int base) {
    int neg = 0, ovf = 0;
    unsigned long long acc = strtox_core(nptr, endptr, base, 1, &neg, &ovf);
    unsigned long long limit = neg ? (0ULL - (unsigned long long)LONG_MIN)
                                   : (unsigned long long)LONG_MAX;
    if (ovf || acc > limit) {
        errno = ERANGE;
        return neg ? LONG_MIN : LONG_MAX;
    }
    return neg ? (long)(0UL - (unsigned long)acc) : (long)acc;
}

int atoi(const char *nptr) {
    return (int)strtol(nptr, NULL, 10);
}

long atol(const char *nptr) {
    return strtol(nptr, NULL, 10);
}

long long atoll(const char *nptr) {
    return strtoll(nptr, NULL, 10);
}

static void swap_bytes(unsigned char *a, unsigned char *b, size_t size) {
    if (a == b) return;
    while (size--) {
        unsigned char t = *a;
        *a++ = *b;
        *b++ = t;
    }
}

static void qsort_range(unsigned char *base, size_t left, size_t right, size_t size,
                        int (*compar)(const void *, const void *)) {
    while (left < right) {
        size_t len = right - left + 1U;
        if (len <= 16U) {
            for (size_t i = left + 1U; i <= right; i++) {
                size_t j = i;
                while (j > left && compar(base + j * size, base + (j - 1U) * size) < 0) {
                    swap_bytes(base + j * size, base + (j - 1U) * size, size);
                    j--;
                }
            }
            return;
        }

        size_t mid = left + (right - left) / 2U;
        if (compar(base + mid * size, base + left * size) < 0)
            swap_bytes(base + mid * size, base + left * size, size);
        if (compar(base + right * size, base + left * size) < 0)
            swap_bytes(base + right * size, base + left * size, size);
        if (compar(base + right * size, base + mid * size) < 0)
            swap_bytes(base + right * size, base + mid * size, size);

        swap_bytes(base + mid * size, base + (right - 1U) * size, size);
        unsigned char *pivot = base + (right - 1U) * size;

        size_t i = left;
        size_t j = right - 1U;
        for (;;) {
            while (compar(base + (++i) * size, pivot) < 0) {}
            while (j > left && compar(base + (--j) * size, pivot) > 0) {}
            if (i >= j) break;
            swap_bytes(base + i * size, base + j * size, size);
        }
        swap_bytes(base + i * size, base + (right - 1U) * size, size);

        /* Recurse on smaller partition, loop on larger for O(log N) stack */
        size_t left_len = (i > left) ? (i - left) : 0U;
        size_t right_len = (right > i) ? (right - i) : 0U;
        if (left_len < right_len) {
            if (i > left + 1U) qsort_range(base, left, i - 1U, size, compar);
            left = i + 1U;
        } else {
            if (right > i + 1U) qsort_range(base, i + 1U, right, size, compar);
            if (i == 0U) return;
            right = i - 1U;
        }
    }
}

void qsort(void *base, size_t nmemb, size_t size,
           int (*compar)(const void *, const void *)) {
    if (!base || nmemb < 2U || size == 0U || !compar) return;
    qsort_range((unsigned char *)base, 0U, nmemb - 1U, size, compar);
}

void *bsearch(const void *key, const void *base, size_t nmemb, size_t size,
              int (*compar)(const void *, const void *)) {
    if (!key || !base || nmemb == 0U || size == 0U || !compar) return NULL;
    const unsigned char *b = (const unsigned char *)base;
    size_t lo = 0U;
    size_t hi = nmemb;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2U;
        const void *elem = b + mid * size;
        int cmp = compar(key, elem);
        if (cmp == 0) return (void *)elem;
        if (cmp < 0) hi = mid;
        else lo = mid + 1U;
    }
    return NULL;
}
