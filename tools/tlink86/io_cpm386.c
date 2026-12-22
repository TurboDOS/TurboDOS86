/*
 * io_cpm386.c - Freestanding CP/M-386 (.386) Ring-3 INT 0x30 BDOS backend.
 * Runs directly on a TurboDOS 86 PC SMP AP via CPM386.CMD (2 MB flat TPA).
 */
#include "tlink_io.h"

#define BDOS_INT 0x30

/* 1.25 MB static bump heap inside the 2 MB Ring-3 TPA */
#define HEAP_SIZE (1280u * 1024u)
static u8  g_heap[HEAP_SIZE];
static u32 g_heap_pos;

static u8  g_dma[128];
static u8  g_fcb[36];
static char g_cmdline[128];
static char *g_argv[16];

static u16 bdos(int func, u32 info) {
    u16 ret;
    __asm__ volatile ("int %2"
                      : "=a"(ret)
                      : "a"((u32)func), "i"(BDOS_INT), "d"(info)
                      : "memory", "cc");
    return ret;
}

void tl_putc(char c) {
    if (c == '\n') bdos(2, '\r');
    bdos(2, (u8)c);
}

void tl_puts(const char *s) {
    while (*s) tl_putc(*s++);
}

void tl_puthex16(u16 v) {
    static const char hex[] = "0123456789ABCDEF";
    tl_putc(hex[(v >> 12) & 0xF]);
    tl_putc(hex[(v >> 8) & 0xF]);
    tl_putc(hex[(v >> 4) & 0xF]);
    tl_putc(hex[v & 0xF]);
}

void tl_putdec(u32 v) {
    char buf[12];
    int i = 0;
    if (v == 0) { tl_putc('0'); return; }
    while (v > 0) { buf[i++] = (char)('0' + (v % 10)); v /= 10; }
    while (i > 0) tl_putc(buf[--i]);
}

void *tl_alloc(u32 size) {
    u32 n = (size + 3u) & ~3u;
    if (n == 0) n = 4;
    if (g_heap_pos + n > HEAP_SIZE) {
        tl_puts("tlink86: out of TPA memory\n");
        bdos(0, 0);
    }
    u8 *p = g_heap + g_heap_pos;
    g_heap_pos += n;
    for (u32 i = 0; i < n; i++) p[i] = 0;
    return p;
}

static char upc(char c) {
    return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
}

static int parse_cpm_fcb(const char *path, u8 fcb[36]) {
    int i;
    for (i = 0; i < 36; i++) fcb[i] = 0;
    for (i = 1; i <= 11; i++) fcb[i] = ' ';
    const char *p = path;
    /* Skip any leading directory prefix (take basename) */
    const char *sl = p;
    for (; *sl; sl++) {
        if (*sl == '/' || *sl == '\\') p = sl + 1;
    }
    if (p[0] && p[1] == ':') {
        char d = upc(p[0]);
        if (d >= 'A' && d <= 'P') {
            fcb[0] = (u8)(d - 'A' + 1);
            p += 2;
        }
    }
    i = 0;
    while (*p && *p != '.' && i < 8) {
        fcb[1 + i++] = (u8)upc(*p++);
    }
    while (*p && *p != '.') p++;
    if (*p == '.') {
        p++;
        i = 0;
        while (*p && i < 3) {
            fcb[9 + i++] = (u8)upc(*p++);
        }
    }
    return (fcb[1] != ' ') ? 0 : -1;
}

u8 *tl_read_file(const char *path, u32 *out_len) {
    if (parse_cpm_fcb(path, g_fcb) != 0) return NULL;
    if ((bdos(15, (u32)g_fcb) & 0xFF) == 0xFF) return NULL;
    /* Query byte-exact length via TDOS_GET_LEN (239) if supported */
    u32 exact_len = 0xFFFFFFFFu;
    u16 gl = bdos(239, (u32)g_fcb);
    if (gl != 0xFFFFu && (gl & 0xFFu) == 0u) {
        exact_len = (u32)g_fcb[32] | ((u32)g_fcb[33] << 8) |
                    ((u32)g_fcb[34] << 16) | ((u32)g_fcb[35] << 24);
    }
    g_fcb[32] = 0; /* ensure CR=0 after F_OPEN */

    /* Reserve space in heap dynamically as records arrive (F_READRAND=33) */
    u32 start = (g_heap_pos + 3u) & ~3u;
    u32 pos = start;
    u32 rec = 0;
    bdos(26, (u32)g_dma);
    for (;;) {
        g_fcb[33] = (u8)(rec & 0xFF);
        g_fcb[34] = (u8)((rec >> 8) & 0xFF);
        g_fcb[35] = (u8)((rec >> 16) & 0xFF);
        if ((bdos(33, (u32)g_fcb) & 0xFF) != 0) break;
        if (pos + 128u + 4u > HEAP_SIZE) {
            bdos(16, (u32)g_fcb);
            return NULL;
        }
        for (u32 k = 0; k < 128u; k++) g_heap[pos + k] = g_dma[k];
        pos += 128u;
        rec++;
    }
    bdos(16, (u32)g_fcb);
    u32 got_len = pos - start;
    /* C-15 open does not set the T-function length, so on a non-FAT drive
     * TDOS_GET_LEN can return stale bytes. Trust it only when it ends inside
     * the last record read. */
    if (exact_len <= got_len && got_len - exact_len < 128u) {
        got_len = exact_len;
        pos = start + got_len;
    }
    g_heap[pos] = 0;
    g_heap_pos = (pos + 4u) & ~3u;
    *out_len = got_len;
    return g_heap + start;
}

int tl_write_file(const char *path, const u8 *buf, u32 len) {
    if (parse_cpm_fcb(path, g_fcb) != 0) return -1;
    bdos(19, (u32)g_fcb); /* delete existing */
    parse_cpm_fcb(path, g_fcb); /* re-init clean FCB before F_MAKE */
    if ((bdos(22, (u32)g_fcb) & 0xFF) == 0xFF) return -1;
    g_fcb[32] = 0; /* ensure CR=0 after F_MAKE */
    bdos(26, (u32)g_dma);
    u32 off = 0;
    while (off < len) {
        u32 k;
        for (k = 0; k < 128u; k++) {
            g_dma[k] = (off + k < len) ? buf[off + k] : 0;
        }
        u32 rec = off >> 7;
        g_fcb[33] = (u8)(rec & 0xFF);
        g_fcb[34] = (u8)((rec >> 8) & 0xFF);
        g_fcb[35] = (u8)((rec >> 16) & 0xFF);
        if ((bdos(34, (u32)g_fcb) & 0xFF) != 0) {
            bdos(16, (u32)g_fcb);
            return -1;
        }
        off += 128u;
    }
    /* Set byte-exact file length via TDOS_SET_LEN (238) if supported */
    g_fcb[32] = (u8)(len & 0xFF);
    g_fcb[33] = (u8)((len >> 8) & 0xFF);
    g_fcb[34] = (u8)((len >> 16) & 0xFF);
    g_fcb[35] = (u8)((len >> 24) & 0xFF);
    (void)bdos(238, (u32)g_fcb);
    bdos(16, (u32)g_fcb);
    return 0;
}

/* Linker symbols for zeroing BSS */
extern u8 __bss_start[];
extern u8 _end[];

void _start(void) __attribute__((section(".text._start")));
void _start(void) {
    for (u8 *p = __bss_start; p < _end; p++) *p = 0;

    /* Parse CP/M-386 command tail at TPA 0x0080 */
    volatile u32 bp_addr = 0x00000080UL;
    const u8 *bp = (const u8 *)bp_addr;
    u32 tlen = bp[0];
    if (tlen > 125) tlen = 125;
    for (u32 i = 0; i < tlen; i++) g_cmdline[i] = (char)bp[1 + i];
    g_cmdline[tlen] = 0;

    int argc = 0;
    g_argv[argc++] = (char *)"TLINK86";
    char *p = g_cmdline;
    while (*p && argc < 15) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        g_argv[argc++] = p;
        while (*p && *p != ' ' && *p != '\t') p++;
        if (*p) *p++ = 0;
    }

    (void)tlink_main(argc, g_argv);
    bdos(0, 0);
    for (;;) {}
}
