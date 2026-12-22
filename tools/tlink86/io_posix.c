/*
 * io_posix.c - POSIX/Linux host I/O backend for tlink86.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "tlink_io.h"

void tl_putc(char c) {
    putchar(c);
}

void tl_puts(const char *s) {
    fputs(s, stdout);
}

void tl_puthex16(u16 v) {
    printf("%04X", (unsigned)v);
}

void tl_putdec(u32 v) {
    printf("%u", (unsigned)v);
}

void *tl_alloc(u32 size) {
    void *p = calloc(1, size ? size : 1);
    if (!p) {
        fprintf(stderr, "tlink86: out of memory (%u bytes)\n", (unsigned)size);
        exit(1);
    }
    return p;
}

static FILE *open_case_insensitive(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) return f;
    /* Try uppercase and lowercase variants of basename */
    char tmp[512];
    size_t n = strlen(path);
    if (n >= sizeof(tmp)) return NULL;
    memcpy(tmp, path, n + 1);
    char *base = strrchr(tmp, '/');
    base = base ? base + 1 : tmp;
    for (char *p = base; *p; p++) *p = (char)toupper((unsigned char)*p);
    f = fopen(tmp, "rb");
    if (f) return f;
    for (char *p = base; *p; p++) *p = (char)tolower((unsigned char)*p);
    return fopen(tmp, "rb");
}

u8 *tl_read_file(const char *path, u32 *out_len) {
    FILE *f = open_case_insensitive(path);
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    rewind(f);
    u8 *buf = (u8 *)tl_alloc((u32)sz + 1);
    if (sz > 0 && fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        fclose(f);
        return NULL;
    }
    buf[sz] = 0;
    fclose(f);
    *out_len = (u32)sz;
    return buf;
}

int tl_write_file(const char *path, const u8 *buf, u32 len) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    if (len > 0 && fwrite(buf, 1, len, f) != len) {
        fclose(f);
        return -1;
    }
    fclose(f);
    return 0;
}

int main(int argc, char **argv) {
    return tlink_main(argc, argv);
}
