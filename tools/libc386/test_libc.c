#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <errno.h>
#include <setjmp.h>
#include <limits.h>
#include <fcntl.h>
#include <unistd.h>
#include <tdos386.h>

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

    snprintf(buf, sizeof(buf), "[%#x][%#o][%#.0o][%#04x][%#x]", 0, 0, 0, 0, 5);
    check(strcmp(buf, "[0][0][0][0000][0x5]") == 0, "snprintf # flag");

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

    /* / and % of the same operands: gcc 13 calls __divmoddi4 */
    volatile int64_t da = -100000000007LL;
    volatile int64_t db = 1000LL;
    int64_t x = da, y = db;
    int64_t q = x / y, r = x % y;
    check(q == -100000000LL && r == -7LL, "divmod64");

    volatile uint64_t bits = 0x00F0000000000100ULL;
    check(__builtin_popcountll(bits) == 5, "popcount64");
    check(__builtin_ctzll(bits) == 8, "ctz64");
    check(__builtin_clzll(bits) == 8, "clz64");
}

/* Directories belong to user 0. Under another user number a path into one must not
   reach a file of that name in the user area. Needs a drive with directories and a
   privileged user. */
static void test_dirs_of_user_0(void) {
    int fd;
    if ((tdos_bdos(BDOS_F_USERNUM, 0xFFU) & 0xFFU) != 0U) return;
    if ((tdos_bdos(TDOS_MKDIR, (uint32_t)"\\LIBCDIR") & 0xFFU) != 0U) return;
    fd = open("/LIBCDIR/U.TMP", O_RDWR | O_CREAT | O_TRUNC);
    check(fd >= 0 && write(fd, "user 0", 6) == 6 && close(fd) == 0, "user 0: file in a directory");
    (void)tdos_bdos(BDOS_F_USERNUM, 5U);
    if ((tdos_bdos(BDOS_F_USERNUM, 0xFFU) & 0xFFU) == 5U) {
        fd = open("U.TMP", O_RDWR | O_CREAT | O_TRUNC);      /* not on a FAT drive */
        if (fd >= 0) (void)close(fd);
        check(open("/LIBCDIR/U.TMP", O_RDONLY) < 0, "user 5: open below a directory");
        check(open("/LIBCDIR/U.TMP", O_RDWR | O_CREAT) < 0, "user 5: create below a directory");
        check(unlink("/LIBCDIR/U.TMP") != 0, "user 5: delete below a directory");
        if (fd >= 0) check(unlink("/U.TMP") == 0, "user 5: own file");
    }
    (void)tdos_bdos(BDOS_F_USERNUM, 0U);
    check(unlink("/LIBCDIR/U.TMP") == 0, "user 0: delete in a directory");
    check(rmdir("/LIBCDIR") == 0, "user 0: rmdir");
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

static void test_streams(void) {
    const char *fname = "LIBCTS2.TMP";
    char rbuf[16];

    FILE *f = fopen(fname, "wb");
    check(f != NULL, "fopen wb");
    if (!f) return;
    check(fputs("0123456789", f) == 0 && fclose(f) == 0, "write 10 bytes");

    f = fopen(fname, "rb");
    check(f != NULL, "reopen rb");
    if (!f) return;
    check(fseek(f, 5L, SEEK_SET) == 0 && ungetc('q', f) == 'q', "ungetc");
    check(ftell(f) == 4L, "ftell counts ungetc");
    check(fgetc(f) == 'q' && fgetc(f) == '5', "read after ungetc");
    check(fseek(f, -100L, SEEK_CUR) != 0, "fseek before start fails");
    check(ftell(f) == 6L && fgetc(f) == '6', "failed fseek keeps position");
    check(fclose(f) == 0, "fclose rb");

    f = fopen(fname, "ab");
    check(f != NULL, "fopen ab");
    if (!f) return;
    check(ftell(f) == 10L, "append ftell at open");
    check(fseek(f, 0L, SEEK_SET) == 0 && fputs("abc", f) == 0, "append write");
    check(ftell(f) == 13L, "append ftell after write");
    check(fclose(f) == 0, "fclose ab");

    int fd = open(fname, O_RDWR | O_APPEND);
    check(fd >= 0, "open O_APPEND");
    if (fd >= 0) {
        check(read(fd, rbuf, 3) == 3 && memcmp(rbuf, "012", 3) == 0,
              "O_APPEND reads from 0");
        check(write(fd, "Z", 1) == 1 && lseek(fd, 0L, SEEK_CUR) == 14L,
              "O_APPEND writes at end");
        check(close(fd) == 0, "close O_APPEND");
    }

    /* A name without a drive letter is on the default drive. */
    char other[] = "A:LIBCTS3.TMP";
    if ((tdos_bdos(25U /* DRV_GET */, 0U) & 0xFFU) == 0U) other[0] = 'B';
    errno = 0;
    check(rename(fname, other) != 0 && errno == EXDEV, "rename across drives");
    check(remove(fname) == 0, "unlink second temp file");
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
    test_dirs_of_user_0();
    test_streams();

    if (g_fails == 0) {
        printf("LIBC386_TEST:PASS\n");
        return 0;
    }
    printf("LIBC386_TEST:FAIL (%d)\n", g_fails);
    return 1;
}
