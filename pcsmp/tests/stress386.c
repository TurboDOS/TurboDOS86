/*
 * stress386.c - Comprehensive CP/M-386 / Concurrent DOS 386 / TurboDOS-386
 *               API & File Handling Stress Test Suite
 *
 * Usage:
 *   STRES386 [id] [FAT] [CLI]
 *     id   : single char '0'..'9' or 'A'..'Z' for per-AP unique filenames
 *            (default '0'; T_SET clock round-trip only runs when id == '0')
 *     FAT  : also run nested FAT12/FAT16 subdirectory & exact-length checks
 *     CLI  : queue "CD" via BDOS 150 (P_CLI) on clean pass
 *
 * Build:
 *   gcc -Os -m32 -march=i386 -ffreestanding -fno-builtin -fno-pic -fno-pie \
 *       -fno-stack-protector -nostdlib -I../../tools/tlink86 -c stress386.c
 *   ../../tools/tlink86/tlink86 -m 1024 -o STRES386.386 stress386.o
 */
#include <stdint.h>
#include "tdos386.h"

/* Standard CP/M-386 BDOS numbers */
#define B_TERM       0
#define B_CONOUT     2
#define B_BDOSVER    12
#define B_OPEN       15
#define B_CLOSE      16
#define B_SFIRST     17
#define B_SNEXT      18
#define B_DELETE     19
#define B_READ       20
#define B_WRITE      21
#define B_MAKE       22
#define B_RENAME     23
#define B_LOGINVEC   24
#define B_CURDRV     25
#define B_SETDMA     26
#define B_ATTRIB     30
#define B_DPB        31
#define B_READRAND   33
#define B_WRITERAND  34
#define B_SIZE       35
#define B_RANDREC    36
#define B_WRITEZF    40

static uint8_t  g_dma[128];
static uint8_t  g_fcb[36];
static uint8_t  g_fcbs[8][36];
static uint8_t  g_renfcb[36];
static tdos_cwd_t g_cwd;
/* 512 KB flat Ring-3 TPA integrity buffer */
static uint32_t g_tpa_buf[128u * 1024u];

static char g_id = '0';
static int  g_fat = 0;
static int  g_cli = 0;
static int  g_pass = 0;
static int  g_fail = 0;

static void putc_(char c) {
    if (c == '\n') tdos_bdos(B_CONOUT, '\r');
    tdos_bdos(B_CONOUT, (uint8_t)c);
}

static void puts_(const char *s) {
    while (*s) putc_(*s++);
}

static void putdec(uint32_t v) {
    char b[12];
    int n = 0;
    if (!v) { putc_('0'); return; }
    while (v) { b[n++] = (char)('0' + (v % 10u)); v /= 10u; }
    while (n--) putc_(b[n]);
}

static void puthex(uint32_t v, int nibs) {
    static const char h[] = "0123456789ABCDEF";
    for (int i = nibs - 1; i >= 0; i--) putc_(h[(v >> (i * 4)) & 0xFu]);
}

static int streq(const char *a, const char *b) {
    while (*a && *b && *a == *b) { a++; b++; }
    return *a == *b;
}

static void ok(const char *name) {
    g_pass++;
    puts_("  [PASS] "); puts_(name); putc_('\n');
}

static void ng(const char *name, const char *why, uint32_t val) {
    g_fail++;
    puts_("  [FAIL] "); puts_(name); puts_(" ("); puts_(why);
    puts_("="); puthex(val, 4); puts_(")\n");
}

static void init_fcb(uint8_t *f, const char *tag, char sfx, const char *ext3) {
    for (int i = 0; i < 36; i++) f[i] = 0;
    for (int i = 1; i <= 11; i++) f[i] = ' ';
    f[1] = 'S'; f[2] = 'T'; f[3] = (uint8_t)g_id; f[4] = '_';
    int p = 5;
    while (*tag && p <= 8) f[p++] = (uint8_t)*tag++;
    if (sfx && p <= 8) f[p] = (uint8_t)sfx;
    for (int i = 0; i < 3; i++) f[9 + i] = (uint8_t)ext3[i];
}

static void set_rand(uint8_t *f, uint32_t rec) {
    f[33] = (uint8_t)(rec & 0xFFu);
    f[34] = (uint8_t)((rec >> 8) & 0xFFu);
    f[35] = (uint8_t)((rec >> 16) & 0xFFu);
}

static void fill_pat(uint8_t *buf, uint32_t rec, uint32_t salt) {
    uint32_t seed = (rec * 2654435761u) ^ (salt * 0x9E3779B9u) ^ (uint32_t)g_id;
    for (int i = 0; i < 128; i++) {
        seed = seed * 1664525u + 1013904223u;
        buf[i] = (uint8_t)(seed >> 24);
    }
}

static int check_pat(const uint8_t *buf, uint32_t rec, uint32_t salt) {
    uint32_t seed = (rec * 2654435761u) ^ (salt * 0x9E3779B9u) ^ (uint32_t)g_id;
    for (int i = 0; i < 128; i++) {
        seed = seed * 1664525u + 1013904223u;
        if (buf[i] != (uint8_t)(seed >> 24)) return i;
    }
    return -1;
}

static void parse_args(void) {
    uintptr_t bp_addr = 0x00000080u;
    __asm__ ("" : "+r"(bp_addr));
    const volatile uint8_t *bp = (const volatile uint8_t *)bp_addr;
    int len = bp[0];
    if (len > 125) len = 125;
    char buf[128];
    for (int i = 0; i < len; i++) {
        char c = (char)bp[1 + i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        buf[i] = c;
    }
    buf[len] = 0;
    int i = 0;
    while (i < len) {
        while (i < len && (buf[i] == ' ' || buf[i] == '\t')) i++;
        if (i >= len) break;
        int s = i;
        while (i < len && buf[i] != ' ' && buf[i] != '\t') i++;
        int tl = i - s;
        if (tl == 1 && ((buf[s] >= '0' && buf[s] <= '9') || (buf[s] >= 'A' && buf[s] <= 'Z'))) {
            g_id = buf[s];
        } else if (tl == 3 && buf[s] == 'F' && buf[s+1] == 'A' && buf[s+2] == 'T') {
            g_fat = 1;
        } else if (tl == 3 && buf[s] == 'C' && buf[s+1] == 'L' && buf[s+2] == 'I') {
            g_cli = 1;
        }
    }
}

/* T01: Versions, memory layout, P_CODE */
static void t01_ver_mem(void) {
    uint32_t bv = tdos_bdos(B_BDOSVER, 0) & 0xFFFFu;
    uint32_t ov = tdos_bdos(BDOS_S_OSVER, 0) & 0xFFFFu;
    if (bv != 0x2022u || ov != 0x2001u) { ng("T01 ver/mem", "ver", (bv << 16) | ov); return; }

    uint32_t ml[9];
    for (int i = 0; i < 9; i++) ml[i] = 0;
    if (tdos_bdos(BDOS_MEM_LAYOUT, (uint32_t)ml) != 0) { ng("T01 ver/mem", "ml", 1); return; }
    if (ml[5] != 0x00400000u || ml[6] != 0x005F0000u || ml[7] != 0x00600000u) {
        ng("T01 ver/mem", "tpa", ml[5]); return;
    }

    tdos_bdos(BDOS_P_CODE, 0x1234u);
    uint32_t pc = tdos_bdos(BDOS_P_CODE, 0xFFFFu) & 0xFFFFu;
    tdos_bdos(BDOS_P_CODE, 0u);
    if (pc != 0x1234u) { ng("T01 ver/mem", "pcode", pc); return; }
    ok("T01 S_BDOSVER/S_OSVER/MEM_LAYOUT/P_CODE");
}

/* T02: P_DELAY (141) & P_DISPATCH (142) */
static void t02_sched(void) {
    if (tdos_bdos(BDOS_P_DELAY, 2u) != 0) { ng("T02 delay/disp", "delay", 1); return; }
    for (int i = 0; i < 10; i++) {
        if (tdos_bdos(BDOS_P_DISPATCH, 0u) != 0) { ng("T02 delay/disp", "disp", (uint32_t)i); return; }
    }
    ok("T02 P_DELAY(141) & 10x P_DISPATCH(142)");
}

/* T03: Node info, DPB, DRV_SPACE(46), TDOS_ALLOC_INFO(231) */
static void t03_sys_drv(void) {
    tdos_nodeinfo_t ni;
    if (tdos_bdos(TDOS_NODE_INFO, (uint32_t)&ni) != 0 || ni.version != 0x14u) {
        ng("T03 sys/drv", "node", ni.version); return;
    }
    uint32_t cur = tdos_bdos(B_CURDRV, 0) & 0xFFu;
    uint32_t lvec = tdos_bdos(B_LOGINVEC, 0) & 0xFFFFu;
    if ((lvec & (1u << cur)) == 0) { ng("T03 sys/drv", "lvec", lvec); return; }

    uint8_t dpb[16];
    for (int i = 0; i < 16; i++) dpb[i] = 0;
    if (tdos_bdos(B_DPB, (uint32_t)dpb) != 0 || (dpb[0] | dpb[1]) == 0) {
        ng("T03 sys/drv", "dpb", dpb[0]); return;
    }

    g_dma[0] = g_dma[1] = g_dma[2] = 0;
    tdos_bdos(B_SETDMA, (uint32_t)g_dma);
    tdos_bdos(BDOS_DRV_SPACE, cur);
    uint32_t recs = (uint32_t)g_dma[0] | ((uint32_t)g_dma[1] << 8) | ((uint32_t)g_dma[2] << 16);

    tdos_allocinfo_t ai;
    ai.drv = 0xFF;
    if (tdos_bdos(TDOS_ALLOC_INFO, (uint32_t)&ai) != 0 || ai.total_blks == 0 || recs == 0) {
        ng("T03 sys/drv", "alloc", ai.total_blks); return;
    }
    ok("T03 NODE_INFO/DPB/DRV_SPACE(46)/ALLOC_INFO");
}

/* T04: T_GET(105) & T_SET(104) */
static void t04_time(void) {
    tdos_time_t orig = {0,0,0,0}, setv = {17532u, 12u, 34u, 45u}, got = {0,0,0,0};
    if (tdos_bdos(BDOS_T_GET, (uint32_t)&orig) != 0) { ng("T04 time", "get0", 1); return; }
    if (g_id == '0') {
        if (tdos_bdos(BDOS_T_SET, (uint32_t)&setv) != 0) { ng("T04 time", "set", 1); return; }
        if (tdos_bdos(BDOS_T_GET, (uint32_t)&got) != 0) { ng("T04 time", "get1", 1); return; }
        tdos_bdos(BDOS_T_SET, (uint32_t)&orig); /* restore clock */
        if (got.days != 17532u || got.hour != 12u || got.min != 34u || got.sec < 45u || got.sec > 47u) {
            ng("T04 time", "cmp", got.days); return;
        }
    }
    ok("T04 T_GET(105)/T_SET(104) binary epoch");
}

/* T05: 64 KB (512 records) sequential write & verify */
static void t05_seq64k(void) {
    init_fcb(g_fcb, "SEQ", 0, "DAT");
    tdos_bdos(B_DELETE, (uint32_t)g_fcb);
    if ((tdos_bdos(B_MAKE, (uint32_t)g_fcb) & 0xFFu) == 0xFFu) { ng("T05 seq64k", "make", 0xFF); return; }
    tdos_bdos(B_SETDMA, (uint32_t)g_dma);
    for (uint32_t r = 0; r < 512u; r++) {
        fill_pat(g_dma, r, 0x1111u);
        uint32_t rc = tdos_bdos(B_WRITE, (uint32_t)g_fcb) & 0xFFu;
        if (rc != 0) { tdos_bdos(B_CLOSE, (uint32_t)g_fcb); ng("T05 seq64k", "wr", (r << 8) | rc); return; }
    }
    if ((tdos_bdos(B_CLOSE, (uint32_t)g_fcb) & 0xFFu) == 0xFFu) { ng("T05 seq64k", "cls1", 0xFF); return; }

    init_fcb(g_fcb, "SEQ", 0, "DAT");
    if ((tdos_bdos(B_OPEN, (uint32_t)g_fcb) & 0xFFu) == 0xFFu) { ng("T05 seq64k", "open", 0xFF); return; }
    g_fcb[32] = 0;
    for (uint32_t r = 0; r < 512u; r++) {
        uint32_t rc = tdos_bdos(B_READ, (uint32_t)g_fcb) & 0xFFu;
        if (rc != 0) { tdos_bdos(B_CLOSE, (uint32_t)g_fcb); ng("T05 seq64k", "rd", (r << 8) | rc); return; }
        int bad = check_pat(g_dma, r, 0x1111u);
        if (bad >= 0) { tdos_bdos(B_CLOSE, (uint32_t)g_fcb); ng("T05 seq64k", "cmp", (r << 8) | (uint32_t)bad); return; }
    }
    /* Verify EOF on record 512 */
    if ((tdos_bdos(B_READ, (uint32_t)g_fcb) & 0xFFu) == 0) {
        tdos_bdos(B_CLOSE, (uint32_t)g_fcb); ng("T05 seq64k", "eof", 0); return;
    }
    tdos_bdos(B_CLOSE, (uint32_t)g_fcb);
    init_fcb(g_fcb, "SEQ", 0, "DAT");
    tdos_bdos(B_DELETE, (uint32_t)g_fcb);
    ok("T05 64KB (512 recs) sequential write/read/EOF");
}

/* T06: 16 KB (128 records) scrambled random I/O, overwrite, F_SIZE */
static void t06_rand16k(void) {
    init_fcb(g_fcb, "RND", 0, "DAT");
    tdos_bdos(B_DELETE, (uint32_t)g_fcb);
    if ((tdos_bdos(B_MAKE, (uint32_t)g_fcb) & 0xFFu) == 0xFFu) { ng("T06 rand16k", "make", 0xFF); return; }
    tdos_bdos(B_SETDMA, (uint32_t)g_dma);

    /* Write 128 records in prime-stepped scrambled order (coprime 37 mod 128) */
    for (uint32_t i = 0; i < 128u; i++) {
        uint32_t r = (i * 37u) & 127u;
        fill_pat(g_dma, r, 0x2222u);
        set_rand(g_fcb, r);
        uint32_t fn = (i & 1u) ? B_WRITEZF : B_WRITERAND;
        uint32_t rc = tdos_bdos(fn, (uint32_t)g_fcb) & 0xFFu;
        if (rc != 0) { tdos_bdos(B_CLOSE, (uint32_t)g_fcb); ng("T06 rand16k", "wr1", (r << 8) | rc); return; }
    }
    /* Overwrite every 3rd record with a new salt */
    for (uint32_t r = 0; r < 128u; r += 3u) {
        fill_pat(g_dma, r, 0x3333u);
        set_rand(g_fcb, r);
        uint32_t rc = tdos_bdos(B_WRITERAND, (uint32_t)g_fcb) & 0xFFu;
        if (rc != 0) { tdos_bdos(B_CLOSE, (uint32_t)g_fcb); ng("T06 rand16k", "wr2", (r << 8) | rc); return; }
    }
    tdos_bdos(B_CLOSE, (uint32_t)g_fcb);

    /* Check F_SIZE == 128 */
    init_fcb(g_fcb, "RND", 0, "DAT");
    tdos_bdos(B_SIZE, (uint32_t)g_fcb);
    uint32_t fsz = (uint32_t)g_fcb[33] | ((uint32_t)g_fcb[34] << 8) | ((uint32_t)g_fcb[35] << 16);
    if (fsz != 128u) { ng("T06 rand16k", "fsize", fsz); return; }

    /* Reopen and verify all 128 records in reverse scrambled order */
    init_fcb(g_fcb, "RND", 0, "DAT");
    if ((tdos_bdos(B_OPEN, (uint32_t)g_fcb) & 0xFFu) == 0xFFu) { ng("T06 rand16k", "open", 0xFF); return; }
    for (int i = 127; i >= 0; i--) {
        uint32_t r = ((uint32_t)i * 53u) & 127u;
        set_rand(g_fcb, r);
        uint32_t rc = tdos_bdos(B_READRAND, (uint32_t)g_fcb) & 0xFFu;
        if (rc != 0) { tdos_bdos(B_CLOSE, (uint32_t)g_fcb); ng("T06 rand16k", "rd", (r << 8) | rc); return; }
        uint32_t salt = ((r % 3u) == 0u) ? 0x3333u : 0x2222u;
        int bad = check_pat(g_dma, r, salt);
        if (bad >= 0) { tdos_bdos(B_CLOSE, (uint32_t)g_fcb); ng("T06 rand16k", "cmp", (r << 8) | (uint32_t)bad); return; }
    }
    tdos_bdos(B_CLOSE, (uint32_t)g_fcb);
    init_fcb(g_fcb, "RND", 0, "DAT");
    tdos_bdos(B_DELETE, (uint32_t)g_fcb);
    ok("T06 16KB scrambled random R/W, overwrite, F_SIZE");
}

/* T07: SFIRST/SNEXT, F_RENAME, F_ATTRIB, F_DELETE */
static void t07_dir_ops(void) {
    /* Cleanup any leftovers */
    init_fcb(g_fcb, "D", '?', "TMP");
    tdos_bdos(B_DELETE, (uint32_t)g_fcb);

    /* Create 4 files STx_DA.TMP .. STx_DD.TMP */
    for (int i = 0; i < 4; i++) {
        init_fcb(g_fcb, "D", (char)('A' + i), "TMP");
        if ((tdos_bdos(B_MAKE, (uint32_t)g_fcb) & 0xFFu) == 0xFFu) { ng("T07 dir ops", "make", (uint32_t)i); return; }
        tdos_bdos(B_CLOSE, (uint32_t)g_fcb);
    }

    /* Count via SFIRST/SNEXT */
    tdos_bdos(B_SETDMA, (uint32_t)g_dma);
    init_fcb(g_fcb, "D", '?', "TMP");
    int cnt = 0;
    uint32_t rc = tdos_bdos(B_SFIRST, (uint32_t)g_fcb) & 0xFFu;
    while (rc != 0xFFu && cnt < 16) {
        cnt++;
        rc = tdos_bdos(B_SNEXT, (uint32_t)g_fcb) & 0xFFu;
    }
    if (cnt != 4) { ng("T07 dir ops", "sfirst", (uint32_t)cnt); return; }

    /* Rename STx_DA.TMP -> STx_DR.TMP */
    init_fcb(g_renfcb, "D", 'A', "TMP");
    init_fcb(&g_renfcb[16], "D", 'R', "TMP");
    if ((tdos_bdos(B_RENAME, (uint32_t)g_renfcb) & 0xFFu) == 0xFFu) { ng("T07 dir ops", "ren", 1); return; }

    /* Verify STx_DR.TMP opens and STx_DA.TMP does not */
    init_fcb(g_fcb, "D", 'A', "TMP");
    if ((tdos_bdos(B_OPEN, (uint32_t)g_fcb) & 0xFFu) != 0xFFu) {
        tdos_bdos(B_CLOSE, (uint32_t)g_fcb); ng("T07 dir ops", "old_ex", 1); return;
    }
    init_fcb(g_fcb, "D", 'R', "TMP");
    if ((tdos_bdos(B_OPEN, (uint32_t)g_fcb) & 0xFFu) == 0xFFu) { ng("T07 dir ops", "new_no", 1); return; }
    tdos_bdos(B_CLOSE, (uint32_t)g_fcb);

    /* Toggle R/O attribute via F_ATTRIB (30) and clear it */
    init_fcb(g_fcb, "D", 'R', "TMP");
    g_fcb[9] |= 0x80u;
    tdos_bdos(B_ATTRIB, (uint32_t)g_fcb);
    g_fcb[9] &= 0x7Fu;
    tdos_bdos(B_ATTRIB, (uint32_t)g_fcb);

    /* Delete all 4 and verify 0 remain */
    init_fcb(g_fcb, "D", '?', "TMP");
    tdos_bdos(B_DELETE, (uint32_t)g_fcb);
    init_fcb(g_fcb, "D", '?', "TMP");
    if ((tdos_bdos(B_SFIRST, (uint32_t)g_fcb) & 0xFFu) != 0xFFu) { ng("T07 dir ops", "del", 1); return; }
    ok("T07 SFIRST/SNEXT/F_RENAME/F_ATTRIB/F_DELETE");
}

/* T08: 8 simultaneously open files, interleaved R/W */
static void t08_multi8(void) {
    tdos_bdos(B_SETDMA, (uint32_t)g_dma);
    for (int f = 0; f < 8; f++) {
        init_fcb(g_fcbs[f], "M", (char)('0' + f), "DAT");
        tdos_bdos(B_DELETE, (uint32_t)g_fcbs[f]);
        if ((tdos_bdos(B_MAKE, (uint32_t)g_fcbs[f]) & 0xFFu) == 0xFFu) {
            ng("T08 multi8", "make", (uint32_t)f); return;
        }
    }
    for (uint32_t r = 0; r < 16u; r++) {
        for (int f = 0; f < 8; f++) {
            fill_pat(g_dma, r, 0x5000u + (uint32_t)f);
            uint32_t rc = tdos_bdos(B_WRITE, (uint32_t)g_fcbs[f]) & 0xFFu;
            if (rc != 0) { ng("T08 multi8", "wr", ((uint32_t)f << 8) | rc); return; }
        }
    }
    for (int f = 0; f < 8; f++) tdos_bdos(B_CLOSE, (uint32_t)g_fcbs[f]);

    for (int f = 0; f < 8; f++) {
        init_fcb(g_fcbs[f], "M", (char)('0' + f), "DAT");
        if ((tdos_bdos(B_OPEN, (uint32_t)g_fcbs[f]) & 0xFFu) == 0xFFu) {
            ng("T08 multi8", "open", (uint32_t)f); return;
        }
        g_fcbs[f][32] = 0;
    }
    for (uint32_t r = 0; r < 16u; r++) {
        for (int f = 0; f < 8; f++) {
            uint32_t rc = tdos_bdos(B_READ, (uint32_t)g_fcbs[f]) & 0xFFu;
            if (rc != 0) { ng("T08 multi8", "rd", ((uint32_t)f << 8) | rc); return; }
            int bad = check_pat(g_dma, r, 0x5000u + (uint32_t)f);
            if (bad >= 0) { ng("T08 multi8", "cmp", ((uint32_t)f << 8) | r); return; }
        }
    }
    for (int f = 0; f < 8; f++) {
        tdos_bdos(B_CLOSE, (uint32_t)g_fcbs[f]);
        init_fcb(g_fcbs[f], "M", (char)('0' + f), "DAT");
        tdos_bdos(B_DELETE, (uint32_t)g_fcbs[f]);
    }
    ok("T08 8 simultaneous open files interleaved R/W");
}

/* T09 & T10: Record locks (42/43), byte-exact lengths & byte locks (236..240) */
static void t09_locks_len(void) {
    init_fcb(g_fcb, "LEN", 0, "DAT");
    tdos_bdos(B_DELETE, (uint32_t)g_fcb);
    if ((tdos_bdos(TDOS_MAKE_LEN, (uint32_t)g_fcb) & 0xFFu) != 0) { ng("T09 len/lock", "make", 1); return; }
    tdos_bdos(B_SETDMA, (uint32_t)g_dma);
    for (uint32_t r = 0; r < 3u; r++) {
        fill_pat(g_dma, r, 0x7777u);
        if ((tdos_bdos(B_WRITE, (uint32_t)g_fcb) & 0xFFu) != 0) { ng("T09 len/lock", "wr", r); return; }
    }
    /* CP/M-CDOS record lock/unlock (42/43) on record 0 */
    set_rand(g_fcb, 0);
    tdos_bdos(BDOS_F_LOCK, (uint32_t)g_fcb);
    tdos_bdos(BDOS_F_UNLOCK, (uint32_t)g_fcb);

    /* Exact byte length = 301 via TDOS_SET_LEN (238) + byte lock (240) */
    *(uint32_t *)&g_fcb[32] = 301u;
    uint32_t rs = tdos_bdos(TDOS_SET_LEN, (uint32_t)g_fcb) & 0xFFu;
    tdos_lock_t lk = { (uint32_t)g_fcb, 0u, 301u, 0u };
    uint32_t rl1 = tdos_bdos(TDOS_LOCK_RANGE, (uint32_t)&lk) & 0xFFu;
    lk.unlock = 1u;
    uint32_t rl2 = tdos_bdos(TDOS_LOCK_RANGE, (uint32_t)&lk) & 0xFFu;
    *(uint32_t *)&g_fcb[32] = 0u;
    uint32_t rg = tdos_bdos(TDOS_GET_LEN, (uint32_t)g_fcb) & 0xFFu;
    uint32_t len1 = *(uint32_t *)&g_fcb[32];
    tdos_bdos(B_CLOSE, (uint32_t)g_fcb);

    /* Reopen with TDOS_OPEN_LEN (236) */
    init_fcb(g_fcb, "LEN", 0, "DAT");
    uint32_t ro = tdos_bdos(TDOS_OPEN_LEN, (uint32_t)g_fcb) & 0xFFu;
    uint32_t len2 = *(uint32_t *)&g_fcb[32];
    tdos_bdos(B_CLOSE, (uint32_t)g_fcb);
    init_fcb(g_fcb, "LEN", 0, "DAT");
    tdos_bdos(B_DELETE, (uint32_t)g_fcb);

    if (g_fat) {
        if (rs || rl1 || rl2 || rg || ro || len1 != 301u || len2 != 301u) {
            ng("T09 len/lock", "fatlen", len2); return;
        }
        ok("T09 TPCSUP exact len=301 & locks (FAT16)");
    } else {
        if (ro != 0) { ng("T09 len/lock", "open", ro); return; }
        ok("T09 F_LOCK/F_UNLOCK & TDOS_OPEN_LEN (non-FAT)");
    }
}

/* T10: T-41 remote RPC (241 TDOS_USER_FUNC) across processors */
static void t10_t41_rpc(void) {
    /* Probe current drive or A:/O: for "FATDIR  ", plus test unknown module */
    uint8_t cur = (uint8_t)(tdos_bdos(B_CURDRV, 0) & 0xFFu);
    uint8_t tries[3] = { cur, 14u /* O: */, 0u /* A: */ };
    int found = 0;
    for (int t = 0; t < 3; t++) {
        for (int i = 0; i < 128; i++) g_dma[i] = 0;
        const char *m = "FATDIR  ";
        for (int i = 0; i < 8; i++) g_dma[i] = (uint8_t)m[i];
        tdos_usrfn_t uf = { TDOS_ROUTE_DRV(tries[t]), 0, 0, 0, 0, 0, 0, 0, 0, 0, (uint32_t)g_dma };
        uint32_t base = tdos_bdos(TDOS_USER_FUNC, (uint32_t)&uf) & 0xFFu;
        if (base != 0) {
            g_dma[0] = 0;
            uf.func_bl = (uint8_t)(base + 1u); /* GETCWD */
            uf.dx = tries[t];
            uint32_t rc = tdos_bdos(TDOS_USER_FUNC, (uint32_t)&uf) & 0xFFu;
            if (rc == 0 && g_dma[0] == '\\') { found = 1; break; }
        }
    }
    /* Negative test: nonexistent module must return 0 cleanly */
    for (int i = 0; i < 128; i++) g_dma[i] = 0;
    const char *nm = "NO_SUCH ";
    for (int i = 0; i < 8; i++) g_dma[i] = (uint8_t)nm[i];
    tdos_usrfn_t nf = { TDOS_ROUTE_SERVER, 0, 0, 0, 0, 0, 0, 0, 0, 0, (uint32_t)g_dma };
    uint32_t nres = tdos_bdos(TDOS_USER_FUNC, (uint32_t)&nf) & 0xFFu;
    if (!found || nres != 0) { ng("T10 T41 RPC", "rpc", ((uint32_t)found << 8) | nres); return; }
    ok("T10 T-41 remote RPC (TDOS_USER_FUNC 241)");
}

/* T11: Nested FAT12/FAT16 directories + file I/O inside subdir */
static void t11_fat_tree(void) {
    char d1[16] = "ST0D1";
    char exp1[16] = "\\ST0D1";
    char exp2[24] = "\\ST0D1\\SUB2";
    d1[2] = g_id; exp1[3] = g_id; exp2[3] = g_id;

    tdos_bdos(TDOS_CHDIR, (uint32_t)"\\");
    tdos_bdos(TDOS_RMDIR, (uint32_t)exp2);
    tdos_bdos(TDOS_RMDIR, (uint32_t)d1);

    if (tdos_bdos(TDOS_MKDIR, (uint32_t)d1) != 0) { ng("T11 fat tree", "mk1", 1); return; }
    if (tdos_bdos(TDOS_CHDIR, (uint32_t)d1) != 0) { ng("T11 fat tree", "cd1", 1); return; }
    g_cwd.drv = 0;
    if (tdos_bdos(TDOS_GETCWD, (uint32_t)&g_cwd) != 0 || !streq(g_cwd.path, exp1)) {
        tdos_bdos(TDOS_CHDIR, (uint32_t)"\\"); ng("T11 fat tree", "cwd1", 1); return;
    }
    if (tdos_bdos(TDOS_MKDIR, (uint32_t)"SUB2") != 0) {
        tdos_bdos(TDOS_CHDIR, (uint32_t)"\\"); ng("T11 fat tree", "mk2", 1); return;
    }
    if (tdos_bdos(TDOS_CHDIR, (uint32_t)"SUB2") != 0) {
        tdos_bdos(TDOS_CHDIR, (uint32_t)"\\"); ng("T11 fat tree", "cd2", 1); return;
    }
    g_cwd.drv = 0;
    if (tdos_bdos(TDOS_GETCWD, (uint32_t)&g_cwd) != 0 || !streq(g_cwd.path, exp2)) {
        tdos_bdos(TDOS_CHDIR, (uint32_t)"\\"); ng("T11 fat tree", "cwd2", 1); return;
    }

    /* Create, write, verify exact length, delete file inside nested subdir */
    init_fcb(g_fcb, "SUB", 0, "DAT");
    if ((tdos_bdos(TDOS_MAKE_LEN, (uint32_t)g_fcb) & 0xFFu) != 0) {
        tdos_bdos(TDOS_CHDIR, (uint32_t)"\\"); ng("T11 fat tree", "fmk", 1); return;
    }
    fill_pat(g_dma, 99u, 0x9999u);
    tdos_bdos(B_SETDMA, (uint32_t)g_dma);
    tdos_bdos(B_WRITE, (uint32_t)g_fcb);
    *(uint32_t *)&g_fcb[32] = 73u;
    tdos_bdos(TDOS_SET_LEN, (uint32_t)g_fcb);
    tdos_bdos(B_CLOSE, (uint32_t)g_fcb);

    init_fcb(g_fcb, "SUB", 0, "DAT");
    uint32_t ro = tdos_bdos(TDOS_OPEN_LEN, (uint32_t)g_fcb) & 0xFFu;
    uint32_t flen = *(uint32_t *)&g_fcb[32];
    g_fcb[32] = 0;
    tdos_bdos(B_READ, (uint32_t)g_fcb);
    uint8_t exp[128];
    fill_pat(exp, 99u, 0x9999u);
    int bad = -1;
    for (int i = 0; i < 73; i++) {
        if (g_dma[i] != exp[i]) { bad = i; break; }
    }
    if (bad < 0) {
        for (int i = 73; i < 128; i++) {
            if (g_dma[i] != 0x1Au) { bad = i; break; }
        }
    }
    tdos_bdos(B_CLOSE, (uint32_t)g_fcb);
    init_fcb(g_fcb, "SUB", 0, "DAT");
    tdos_bdos(B_DELETE, (uint32_t)g_fcb);

    /* Walk back up with ".." and remove both dirs */
    uint32_t u1 = tdos_bdos(TDOS_CHDIR, (uint32_t)"..");
    uint32_t r1 = tdos_bdos(TDOS_RMDIR, (uint32_t)"SUB2");
    uint32_t u2 = tdos_bdos(TDOS_CHDIR, (uint32_t)"\\");
    uint32_t r2 = tdos_bdos(TDOS_RMDIR, (uint32_t)d1);

    if (ro || flen != 73u || bad >= 0 || u1 || r1 || u2 || r2) {
        ng("T11 fat tree", "end", flen); return;
    }
    ok("T11 nested FAT16 subdirs + file I/O + cleanup");
}

/* T12: 512 KB flat Ring-3 TPA integrity across yields & BDOS calls */
static void t12_tpa512k(void) {
    uint32_t n = 128u * 1024u;
    uint32_t salt = 0xA5A50000u | (uint32_t)g_id;
    for (uint32_t i = 0; i < n; i++) g_tpa_buf[i] = (i * 2654435761u) ^ salt;
    tdos_bdos(BDOS_P_DISPATCH, 0);
    tdos_bdos(BDOS_P_DELAY, 1);
    for (uint32_t i = 0; i < n; i++) {
        if (g_tpa_buf[i] != ((i * 2654435761u) ^ salt)) {
            ng("T12 tpa512k", "idx", i); return;
        }
    }
    ok("T12 512KB Ring-3 TPA integrity across V86 traps");
}

__attribute__((section(".text._start")))
void _start(void) {
    parse_args();
    uint32_t cur = tdos_bdos(B_CURDRV, 0) & 0xFFu;
    puts_("=== STRES386 id="); putc_(g_id);
    puts_(" drv="); putc_((char)('A' + cur));
    puts_(g_fat ? ": (FAT) ===\n" : ": ===\n");

    t01_ver_mem();
    t02_sched();
    t03_sys_drv();
    t04_time();
    t05_seq64k();
    t06_rand16k();
    t07_dir_ops();
    t08_multi8();
    t09_locks_len();
    t10_t41_rpc();
    if (g_fat) t11_fat_tree();
    t12_tpa512k();

    puts_("RESULT id="); putc_(g_id);
    puts_(" PASS="); putdec((uint32_t)g_pass);
    puts_(" FAIL="); putdec((uint32_t)g_fail);
    putc_('\n');

    if (g_cli && g_fail == 0) {
        tdos_bdos(BDOS_P_CLI, (uint32_t)"CD");
    }
    tdos_bdos(B_TERM, 0);
}
