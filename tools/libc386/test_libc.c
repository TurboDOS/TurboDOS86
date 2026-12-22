#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <errno.h>
#include <setjmp.h>
#include <limits.h>

static int g_fails = 0;

static void check(int cond, const char *name) {
    if (!cond) {
        g_fails++;
        printf("FAIL: %s\n", name);
    }
}

static int cmp_int(const void *a, const void *b) {
    int va = *(const int *)a;
    int vb = *(const int *)b;
    return (va > vb) - (va < vb);
}

static jmp_buf g_jb;

static void do_jump(int val) {
    longjmp(g_jb, val);
}

static void test_malloc(void) {
    void *a = malloc(100);
    void *b = malloc(200);
    void *c = malloc(300);
    check(a != NULL && b != NULL && c != NULL, "malloc basic");
    check(((uintptr_t)a & 15U) == 0 && ((uintptr_t)b & 15U) == 0, "malloc 16B align");

    memset(a, 0xA5, 100);
    void *a2 = realloc(a, 500);
    check(a2 != NULL, "realloc grow");
    int ok = 1;
    for (int i = 0; i < 100; i++) {
        if (((unsigned char *)a2)[i] != 0xA5) ok = 0;
    }
    check(ok, "realloc preserves data");

    free(b);
    free(c);
    free(a2);

    /* Coalescing check: large allocation should succeed after freeing all */
    void *big = calloc(1024, 64);
    check(big != NULL, "calloc 64KB after free");
    if (big) {
        check(((unsigned char *)big)[65535] == 0, "calloc zeroed");
        free(big);
    }
}

static void test_setjmp(void) {
    volatile int state = 10;
    int r = setjmp(g_jb);
    if (r == 0) {
        state = 20;
        do_jump(42);
        check(0, "longjmp unreachable 1");
    } else {
        check(r == 42 && state == 20, "longjmp val=42");
    }

    r = setjmp(g_jb);
    if (r == 0) {
        do_jump(0);
        check(0, "longjmp unreachable 2");
    } else {
        check(r == 1, "longjmp val=0 returns 1");
    }
}

static void test_snprintf(void) {
    char buf[64];
    int n = snprintf(buf, sizeof(buf), "%d %i %u %x %X %o",
                     -12, 34, 56U, 0xabu, 0xCDu, 077U);
    check(strcmp(buf, "-12 34 56 ab CD 77") == 0 && n == 18, "snprintf ints");

    snprintf(buf, sizeof(buf), "[%05d][%-5s][%.3s][%%]", 7, "hi", "abcdef");
    check(strcmp(buf, "[00007][hi   ][abc][%]") == 0, "snprintf width/prec");

    snprintf(buf, sizeof(buf), "%lld %llu %zu %p",
             -1234567890123LL, 9876543210987ULL, (size_t)4096, (void *)0x1234);
    check(strcmp(buf, "-1234567890123 9876543210987 4096 0x1234") == 0,
          "snprintf ll/z/p");

    char small[5];
    n = snprintf(small, sizeof(small), "ABCDEFGH");
    check(n == 8 && strcmp(small, "ABCD") == 0, "snprintf truncation");
}

static void test_qsort_strtol(void) {
    int arr[8] = { 42, -5, 19, 0, 100, -99, 19, 7 };
    qsort(arr, 8, sizeof(int), cmp_int);
    int sorted = 1;
    for (int i = 1; i < 8; i++) {
        if (arr[i - 1] > arr[i]) sorted = 0;
    }
    check(sorted && arr[0] == -99 && arr[7] == 100, "qsort");

    int key = 19;
    int *found = (int *)bsearch(&key, arr, 8, sizeof(int), cmp_int);
    check(found != NULL && *found == 19, "bsearch found");

    char *end = NULL;
    errno = 0;
    long v1 = strtol("  -0x1aZ", &end, 0);
    check(v1 == -26L && *end == 'Z' && errno == 0, "strtol hex");

    long v2 = strtol("0xZZ", &end, 16);
    check(v2 == 0L && *end == 'x', "strtol 0xZZ");

    errno = 0;
    unsigned long v3 = strtoul("999999999999999", &end, 10);
    check(v3 == ULONG_MAX && errno == ERANGE, "strtoul overflow");
}

static void test_div64(void) {
    volatile uint64_t ua = 1000000000000ULL;
    volatile uint64_t ub = 1234567ULL;
    check(ua / ub == 810000ULL, "udiv64");
    check(ua % ub == 730000ULL, "umod64");

    volatile int64_t sa = -1000000000000LL;
    volatile int64_t sb = 1234567LL;
    check(sa / sb == -810000LL, "sdiv64");
    check(sa % sb == -730000LL, "smod64");
}

static void test_file_io(void) {
    const char *fname = "LIBCTST.TMP";
    unsigned char wbuf[200];
    unsigned char rbuf[200];
    for (int i = 0; i < 200; i++) {
        wbuf[i] = (unsigned char)((i * 37 + 13) & 0xFF);
    }

    FILE *f = fopen(fname, "w+b");
    check(f != NULL, "fopen w+b");
    if (!f) return;

    size_t nw = fwrite(wbuf, 1, sizeof(wbuf), f);
    check(nw == sizeof(wbuf), "fwrite 200 bytes");
    check(ftell(f) == 200L, "ftell after write");

    /* Overwrite 10 bytes at offset 125 (straddling 128-byte record boundary) */
    for (int i = 0; i < 10; i++) wbuf[125 + i] = (unsigned char)(0xAA ^ i);
    check(fseek(f, 125L, SEEK_SET) == 0, "fseek 125");
    check(fwrite(wbuf + 125, 1, 10, f) == 10U, "fwrite straddle");
    check(fclose(f) == 0, "fclose write");

    f = fopen(fname, "rb");
    check(f != NULL, "fopen rb");
    if (!f) {
        remove(fname);
        return;
    }
    check(fseek(f, 0L, SEEK_END) == 0, "fseek end");
    check(ftell(f) == 200L, "exact byte length == 200");
    rewind(f);

    memset(rbuf, 0, sizeof(rbuf));
    size_t nr = fread(rbuf, 1, sizeof(rbuf), f);
    check(nr == 200U && memcmp(wbuf, rbuf, 200) == 0, "fread verify");
    check(fgetc(f) == EOF && feof(f), "eof after 200 bytes");
    check(fclose(f) == 0, "fclose read");

    check(remove(fname) == 0, "unlink temp file");
    check(fopen(fname, "rb") == NULL, "deleted file gone");
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    test_malloc();
    test_setjmp();
    test_snprintf();
    test_qsort_strtol();
    test_div64();
    test_file_io();

    if (g_fails == 0) {
        printf("LIBC386_TEST:PASS\n");
        return 0;
    }
    printf("LIBC386_TEST:FAIL (%d)\n", g_fails);
    return 1;
}
