/*
 * tlink16.c - Native 16-bit TurboDOS 86 linker (TLINK86.CMD).
 *
 * Compiled with `gcc -m16 -Os` (16-bit real/V86 mode with 32-bit prefixes)
 * and preceded by crt0_16.s (pure 8086 386+ CPU guard).
 *
 * Uses 2-pass streaming over TurboDOS .O files + two 64 KB far segments
 * allocated via TurboDOS BDOS MC_ALLOC (INT 0xE0, CL=55) for Code and Data,
 * keeping DS usage under ~32 KB while linking even the full 54 KB OSMASTFT.SYS.
 */
typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;
typedef int            i32;

#define MAX_MODS     128
#define MAX_SYMS     2048
#define MAX_SEGS     192
#define MAX_STRPOOL  14336
#define MAX_PREFIXES 48

enum seg_kind { SEG_ABS = 0, SEG_CODE = 1, SEG_DATA = 2, SEG_EXT = 3 };

typedef struct {
    u16 name_off;   /* offset in g_strpool */
    u16 val;
    u8  seg;
    u8  defined;
} sym_t;

typedef struct {
    u8  kind;
    u16 len;
    u16 name_off;   /* offset in g_modpool */
} td_fd_t;

typedef struct {
    char prefix[16];
    u8   count;
} wild_t;

typedef struct {
    u8  fcb[36];
    u8  buf[128];
    u32 rec;
    u16 pos;
    u16 valid;
    u8  eof;
} freader_t;

/* ---- Static DS data (~30 KB total) ---- */
static sym_t     g_syms[MAX_SYMS];
static u16       g_nsyms;
static char      g_strpool[MAX_STRPOOL];
static u16       g_strpos;

static char      g_modpool[4096];
static u16       g_modpos;
static td_fd_t   g_fd[MAX_SEGS];

static wild_t    g_wilds[MAX_PREFIXES];
static u16       g_nwilds;

static u16       g_mod_cbase[MAX_MODS];
static u16       g_mod_dbase[MAX_MODS];
static u16       g_nmods;

static char      g_mod_names[MAX_MODS][16];
static u16       g_nmod_list;

static u16       g_code_seg;
static u16       g_data_seg;
static u32       g_code_len;
static u32       g_data_len;
static u16       g_entry_off;
static u16       g_entry_mod;
static u8        g_has_entry;
static u8        g_flag_hb;
static u8        g_flag_8080;
static u8        g_is_cmd;
static u8        g_verbose;
static u8        g_warn_undef;

static freader_t g_fr;
static u8        g_wfcb[36];
static u8        g_wdma[128];
static char      g_cmdline[128];
static char     *g_argv[16];
u8               g_stack[4096];

/* ---- Direct TurboDOS / CP/M-86 INT 0xE0 BDOS ---- */
static u16 bdos(u8 func, u16 dx) {
    u16 ret;
    u16 c_reg = (u16)func;
    u16 d_reg = dx;
    __asm__ volatile (
        "pushl %%ebx\n\t"
        "pushl %%esi\n\t"
        "pushl %%edi\n\t"
        "pushl %%ebp\n\t"
        "pushw %%es\n\t"
        "int $0xE0\n\t"
        "popw %%es\n\t"
        "popl %%ebp\n\t"
        "popl %%edi\n\t"
        "popl %%esi\n\t"
        "popl %%ebx"
        : "=a"(ret), "+c"(c_reg), "+d"(d_reg)
        :
        : "memory", "cc"
    );
    return ret;
}

static u16 alloc_far_64k(void) {
    struct { u16 base; u16 len; u8 ext; } mcb;
    mcb.base = 0;
    mcb.len  = 0x1000; /* 4096 paragraphs = 64 KB */
    mcb.ext  = 0;
    if ((bdos(55, (u16)(u32)&mcb) & 0xFF) != 0) return 0;
    return mcb.base;
}

/* ---- Far-segment (ES) memory accessors ---- */
static void far_zero_64k(u16 seg) {
    __asm__ volatile (
        "pushw %%es\n\t"
        "movw %0, %%es\n\t"
        "xorl %%edi, %%edi\n\t"
        "xorw %%ax, %%ax\n\t"
        "movl $0x8000, %%ecx\n\t"
        "cld\n\t"
        "rep stosw\n\t"
        "popw %%es"
        :
        : "r"(seg)
        : "eax", "ecx", "edi", "memory", "cc"
    );
}

static u8 far_rd8(u16 seg, u16 off) {
    u8 v;
    u32 o32 = (u32)off;
    __asm__ volatile (
        "pushw %%es\n\t"
        "movw %1, %%es\n\t"
        "movb %%es:(%2), %0\n\t"
        "popw %%es"
        : "=q"(v)
        : "r"(seg), "r"(o32)
        : "memory"
    );
    return v;
}

static void far_wr8(u16 seg, u16 off, u8 v) {
    u32 o32 = (u32)off;
    __asm__ volatile (
        "pushw %%es\n\t"
        "movw %0, %%es\n\t"
        "movb %2, %%es:(%1)\n\t"
        "popw %%es"
        :
        : "r"(seg), "r"(o32), "q"(v)
        : "memory"
    );
}

static void far_wr16(u16 seg, u16 off, u16 v) {
    far_wr8(seg, off, (u8)(v & 0xFF));
    far_wr8(seg, (u16)(off + 1u), (u8)((v >> 8) & 0xFF));
}

/* ---- Console & string helpers ---- */
static void putc_con(char c) {
    if (c == '\n') bdos(2, '\r');
    bdos(2, (u8)c);
}

static void puts_con(const char *s) {
    while (*s) putc_con(*s++);
}

static void puthex16(u16 v) {
    static const char hex[] = "0123456789ABCDEF";
    putc_con(hex[(v >> 12) & 0xF]);
    putc_con(hex[(v >> 8) & 0xF]);
    putc_con(hex[(v >> 4) & 0xF]);
    putc_con(hex[v & 0xF]);
}

static void putdec(u32 v) {
    char b[12];
    int i = 0;
    if (v == 0) { putc_con('0'); return; }
    while (v > 0) { b[i++] = (char)('0' + (v % 10u)); v /= 10u; }
    while (i > 0) putc_con(b[--i]);
}

static char upc(char c) {
    return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
}

static int is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static int is_alnum(char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') || c == '_' || c == '$';
}

static u16 slen(const char *s) {
    u16 n = 0;
    while (s[n]) n++;
    return n;
}

static int scmp_i(const char *a, const char *b) {
    while (*a && upc(*a) == upc(*b)) { a++; b++; }
    return (int)(u8)upc(*a) - (int)(u8)upc(*b);
}

static int parse_fcb(const char *path, u8 fcb[36]) {
    int i;
    for (i = 0; i < 36; i++) fcb[i] = 0;
    for (i = 1; i <= 11; i++) fcb[i] = ' ';
    const char *p = path;
    if (p[0] && p[1] == ':') {
        char d = upc(p[0]);
        if (d >= 'A' && d <= 'P') { fcb[0] = (u8)(d - 'A' + 1); p += 2; }
    }
    i = 0;
    while (*p && *p != '.' && i < 8) fcb[1 + i++] = (u8)upc(*p++);
    while (*p && *p != '.') p++;
    if (*p == '.') {
        p++;
        i = 0;
        while (*p && i < 3) fcb[9 + i++] = (u8)upc(*p++);
    }
    return (fcb[1] != ' ') ? 0 : -1;
}

/* ---- Streaming 128-byte record reader (F_READRAND=33) ---- */
static int fr_open(const char *path) {
    if (parse_fcb(path, g_fr.fcb) != 0) return -1;
    if ((bdos(15, (u16)(u32)g_fr.fcb) & 0xFF) == 0xFF) return -1;
    g_fr.fcb[32] = 0;
    g_fr.rec = 0;
    g_fr.pos = 0;
    g_fr.valid = 0;
    g_fr.eof = 0;
    return 0;
}

static void fr_close(void) {
    bdos(16, (u16)(u32)g_fr.fcb);
}

static int fr_getc(void) {
    if (g_fr.pos >= g_fr.valid) {
        if (g_fr.eof) return -1;
        g_fr.fcb[33] = (u8)(g_fr.rec & 0xFF);
        g_fr.fcb[34] = (u8)((g_fr.rec >> 8) & 0xFF);
        g_fr.fcb[35] = (u8)((g_fr.rec >> 16) & 0xFF);
        bdos(26, (u16)(u32)g_fr.buf);
        if ((bdos(33, (u16)(u32)g_fr.fcb) & 0xFF) != 0) {
            g_fr.eof = 1;
            return -1;
        }
        g_fr.rec++;
        g_fr.pos = 0;
        g_fr.valid = 128;
    }
    return (int)g_fr.buf[g_fr.pos++];
}

static int fr_peek(void) {
    if (g_fr.pos >= g_fr.valid) {
        int c = fr_getc();
        if (c < 0) return -1;
        g_fr.pos--;
        return c;
    }
    return (int)g_fr.buf[g_fr.pos];
}

static u16 fr_get16(void) {
    int lo = fr_getc();
    int hi = fr_getc();
    if (lo < 0) lo = 0;
    if (hi < 0) hi = 0;
    return (u16)((u16)lo | ((u16)hi << 8));
}

static void fr_getstr(char *dst, u16 maxn) {
    u16 k = 0;
    for (;;) {
        int c = fr_getc();
        if (c <= 0) break;
        if (k + 1 < maxn) dst[k++] = (char)c;
    }
    dst[k] = 0;
}

/* ---- Symbol table ---- */
static u16 intern_str(const char *s) {
    u16 n = slen(s) + 1u;
    if ((u32)g_strpos + n > MAX_STRPOOL) return 0;
    u16 off = g_strpos;
    for (u16 i = 0; i < n; i++) g_strpool[off + i] = s[i];
    g_strpos = (u16)(g_strpos + n);
    return off;
}

static u16 intern_mod(const char *s) {
    u16 n = slen(s) + 1u;
    if ((u32)g_modpos + n > sizeof(g_modpool)) return 0;
    u16 off = g_modpos;
    for (u16 i = 0; i < n; i++) g_modpool[off + i] = s[i];
    g_modpos = (u16)(g_modpos + n);
    return off;
}

static sym_t *find_sym(const char *name) {
    for (u16 i = 0; i < g_nsyms; i++) {
        if (scmp_i(g_strpool + g_syms[i].name_off, name) == 0) return &g_syms[i];
    }
    return 0;
}

static void add_pub_sym(const char *raw, u8 seg, u16 val) {
    char buf[64];
    u16 n = slen(raw);
    if (n == 0 || n >= 63) return;
    for (u16 i = 0; i <= n; i++) buf[i] = raw[i];

    /* Trailing '_' auto-lettering (CKTDR_ -> CKTDRA, CKTDRB, ...) */
    if (n >= 2 && buf[n - 1] == '_') {
        buf[n - 1] = 0;
        u16 idx = g_nwilds;
        for (u16 k = 0; k < g_nwilds; k++) {
            if (scmp_i(g_wilds[k].prefix, buf) == 0) { idx = k; break; }
        }
        if (idx == g_nwilds && g_nwilds < MAX_PREFIXES) {
            u16 pl = slen(buf);
            if (pl > 15) pl = 15;
            for (u16 j = 0; j < pl; j++) g_wilds[idx].prefix[j] = buf[j];
            g_wilds[idx].prefix[pl] = 0;
            g_wilds[idx].count = 0;
            g_nwilds++;
        }
        buf[n - 1] = (char)('A' + g_wilds[idx].count++);
        buf[n] = 0;
    }

    sym_t *s = find_sym(buf);
    if (s) { s->seg = seg; s->val = val; s->defined = 1; return; }
    if (g_nsyms < MAX_SYMS) {
        g_syms[g_nsyms].name_off = intern_str(buf);
        g_syms[g_nsyms].seg      = seg;
        g_syms[g_nsyms].val      = val;
        g_syms[g_nsyms].defined  = 1;
        g_nsyms++;
    }
}

/* ---- Build module filename with default .O ---- */
static void make_obj_name(const char *mod, char *out) {
    u16 l = slen(mod);
    int has_d = 0;
    for (u16 i = 0; i < l; i++) { out[i] = mod[i]; if (mod[i] == '.') has_d = 1; }
    if (!has_d) { out[l] = '.'; out[l + 1] = 'O'; out[l + 2] = 0; }
    else out[l] = 0;
}

/* ---- 2-Pass TurboDOS .O streamer ---- */
static int stream_tdo(const char *fname, int pass, u16 *mod_cursor, u16 und_code, u16 und_data) {
    if (fr_open(fname) != 0) {
        puts_con("tlink86: cannot open ");
        puts_con(fname);
        puts_con("\n");
        return -1;
    }

    for (;;) {
        int b = fr_getc();
        if (b < 0 || b == 0xFF || b == 0x00 || b == 0x1A) break;
        if (b == 0xFE) { fr_get16(); fr_get16(); continue; }
        if (b == 0xF7) {
            char dir[32];
            fr_getstr(dir, sizeof(dir));
            if (pass == 1) {
                if (scmp_i(dir, "HB") == 0) g_flag_hb = 1;
                else if (scmp_i(dir, "8D") == 0 || scmp_i(dir, "H") == 0) g_flag_8080 = 1;
            }
            continue;
        }
        if (b != 0xFB) {
            puts_con("tlink86: bad .O ");
            puts_con(fname);
            puts_con("\n");
            fr_close();
            return -1;
        }
        char modname[32];
        fr_getstr(modname, sizeof(modname));

        u16 midx = (*mod_cursor)++;
        u16 cbase, dbase;
        if (pass == 1) {
            cbase = (u16)((g_code_len + 1u) & ~1u);
            dbase = (u16)((g_data_len + 1u) & ~1u);
            if (midx < MAX_MODS) {
                g_mod_cbase[midx] = cbase;
                g_mod_dbase[midx] = dbase;
            }
        } else {
            cbase = (midx < MAX_MODS) ? g_mod_cbase[midx] : 0;
            dbase = (midx < MAX_MODS) ? g_mod_dbase[midx] : 0;
        }

        g_modpos = 0;
        for (u16 k = 0; k < MAX_SEGS; k++) { g_fd[k].kind = SEG_ABS; g_fd[k].len = 0; g_fd[k].name_off = 0; }
        u16 mod_clen = 0, mod_dlen = 0;
        u16 cur_rel = 1;

        for (;;) {
            int t = fr_peek();
            if (t < 0 || t == 0xFE || t == 0xFF) break;
            fr_getc();

            if (t == 0xF7) {
                char dir[32];
                fr_getstr(dir, sizeof(dir));
                if (pass == 1) {
                    if (scmp_i(dir, "HB") == 0) g_flag_hb = 1;
                    else if (scmp_i(dir, "8D") == 0 || scmp_i(dir, "H") == 0) g_flag_8080 = 1;
                }
            } else if (t == 0xFD) {
                u16 ln  = fr_get16();
                u16 idx = fr_get16();
                char nm[64];
                fr_getstr(nm, sizeof(nm));
                if (idx < MAX_SEGS) {
                    g_fd[idx].len = ln;
                    if (scmp_i(nm, "Code") == 0) {
                        g_fd[idx].kind = SEG_CODE;
                        mod_clen = ln;
                    } else if (scmp_i(nm, "Data") == 0) {
                        g_fd[idx].kind = SEG_DATA;
                        mod_dlen = ln;
                    } else {
                        g_fd[idx].kind = SEG_EXT;
                        if (pass == 2) g_fd[idx].name_off = intern_mod(nm);
                    }
                }
            } else if (t == 0xFC) {
                u16 off = fr_get16();
                u16 seg = fr_get16();
                char nm[64];
                fr_getstr(nm, sizeof(nm));
                if (pass == 1) {
                    if (seg == 0) add_pub_sym(nm, SEG_ABS, off);
                    else if (seg < MAX_SEGS && g_fd[seg].kind == SEG_CODE)
                        add_pub_sym(nm, SEG_CODE, (u16)(cbase + off));
                    else if (seg < MAX_SEGS && g_fd[seg].kind == SEG_DATA)
                        add_pub_sym(nm, SEG_DATA, (u16)(dbase + off));
                }
            } else if (t == 0xFA) {
                u16 off = fr_get16();
                u16 seg = fr_get16();
                u8  sk  = (seg < MAX_SEGS) ? g_fd[seg].kind : SEG_ABS;
                u16 fseg = (sk == SEG_CODE) ? g_code_seg : g_data_seg;
                u16 base = (sk == SEG_CODE) ? cbase : dbase;
                u16 cur  = off;

                for (;;) {
                    int c = fr_peek();
                    if (c < 0 || c == 0xF7 || c == 0xFA || c == 0xFB ||
                        c == 0xFC || c == 0xFD || c == 0xFE || c == 0xFF) break;
                    fr_getc();
                    if (c == 0xF8) {
                        cur_rel = (u16)fr_getc();
                    } else if (c == 0xF9) {
                        cur_rel = fr_get16();
                    } else {
                        u8 kind = (u8)(c >> 5);
                        u8 cnt  = (u8)((c & 0x1F) + 1);
                        u8 sz   = ((kind & 1) == 0) ? 1 : 2;
                        for (u8 k = 0; k < cnt; k++) {
                            u16 val = (sz == 1) ? (u16)fr_getc() : fr_get16();
                            if (pass == 2) {
                                u16 dst = (u16)(base + cur);
                                if (kind >= 2 && kind <= 5 && cur_rel < MAX_SEGS) {
                                    u16 tgt = 0;
                                    u8 tk = g_fd[cur_rel].kind;
                                    if (tk == SEG_CODE) tgt = cbase;
                                    else if (tk == SEG_DATA) tgt = dbase;
                                    else if (tk == SEG_EXT) {
                                        const char *en = g_modpool + g_fd[cur_rel].name_off;
                                        sym_t *sy = find_sym(en);
                                        if (sy) tgt = sy->val;
                                        else {
                                            tgt = (kind == 4 || kind == 5) ? und_code : und_data;
                                            if (g_warn_undef) {
                                                puts_con("  [warn] undef: ");
                                                puts_con(en);
                                                puts_con("\n");
                                            }
                                        }
                                    }
                                    if (kind == 2) val = (u16)((val + tgt) & 0xFF);
                                    else if (kind == 3) val = (u16)(val + tgt);
                                    else if (kind == 4) val = (u16)((tgt + val - (dst + 1u)) & 0xFF);
                                    else if (kind == 5) val = (u16)(tgt + val - (dst + 2u));
                                }
                                if (sz == 1) far_wr8(fseg, dst, (u8)val);
                                else far_wr16(fseg, dst, val);
                            }
                            cur = (u16)(cur + sz);
                        }
                    }
                }
            } else {
                puts_con("tlink86: unknown rec in ");
                puts_con(modname);
                puts_con("\n");
                fr_close();
                return -1;
            }
        }

        if (fr_peek() == 0xFE) {
            fr_getc();
            u16 eoff = fr_get16();
            u16 eseg = fr_get16();
            if (pass == 1 && (eseg != 0 || eoff != 0)) {
                g_has_entry = 1;
                g_entry_off = eoff;
                g_entry_mod = midx;
            }
        }

        if (pass == 1) {
            g_code_len = (u32)cbase + mod_clen;
            g_data_len = (u32)dbase + mod_dlen;
            if (g_verbose) {
                puts_con("  [TDO] "); puts_con(modname);
                puts_con(" code=0x"); puthex16(mod_clen);
                puts_con(" data=0x"); puthex16(mod_dlen);
                puts_con("\n");
            }
        }
    }

    fr_close();
    return 0;
}

/* ---- .PAR expression parser & patcher ---- */
static int parse_num(const char *s, u16 *out) {
    u16 n = slen(s);
    if (n == 0) return -1;
    if (n > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        u16 v = 0;
        for (u16 i = 2; i < n; i++) {
            char c = upc(s[i]);
            u16 d = (c >= '0' && c <= '9') ? (u16)(c - '0') :
                    (c >= 'A' && c <= 'F') ? (u16)(c - 'A' + 10) : 99;
            if (d == 99) return -1;
            v = (u16)((v << 4) | d);
        }
        *out = v;
        return 0;
    }
    if (s[0] >= '0' && s[0] <= '9') {
        if (upc(s[n - 1]) == 'H') {
            u16 v = 0;
            for (u16 i = 0; i < n - 1; i++) {
                char c = upc(s[i]);
                u16 d = (c >= '0' && c <= '9') ? (u16)(c - '0') :
                        (c >= 'A' && c <= 'F') ? (u16)(c - 'A' + 10) : 99;
                if (d == 99) return -1;
                v = (u16)((v << 4) | d);
            }
            *out = v;
            return 0;
        }
        u16 v = 0;
        for (u16 i = 0; i < n; i++) {
            if (s[i] < '0' || s[i] > '9') return -1;
            v = (u16)(v * 10u + (u16)(s[i] - '0'));
        }
        *out = v;
        return 0;
    }
    sym_t *sy = find_sym(s);
    if (sy) { *out = sy->val; return 0; }
    return -1;
}

static int eval_par_expr(const char *p, u16 *out) {
    u16 acc = 0;
    int first = 1;
    char op = '+';
    while (*p) {
        while (is_space(*p)) p++;
        if (!*p) break;
        char tok[48];
        u16 tl = 0;
        while (*p && is_alnum(*p) && tl < 47) tok[tl++] = *p++;
        tok[tl] = 0;
        u16 val = 0;
        if (parse_num(tok, &val) != 0) return -1;
        if (first) { acc = val; first = 0; }
        else if (op == '+') acc = (u16)(acc + val);
        else if (op == '-') acc = (u16)(acc - val);
        else if (op == '*') acc = (u16)(acc * val);
        while (is_space(*p)) p++;
        if (*p == '+' || *p == '-' || *p == '*') op = *p++;
        else break;
    }
    *out = acc;
    return 0;
}

static void apply_par_file(const char *path) {
    if (fr_open(path) != 0) return; /* .PAR is optional */
    u16 cur_seg = 0;
    u16 cur_off = 0;

    for (;;) {
        char line[160];
        u16 ll = 0;
        int c;
        while ((c = fr_getc()) >= 0 && c != '\n' && c != 0 && c != 0x1A) {
            if (c != '\r' && ll < 159) line[ll++] = (char)c;
        }
        line[ll] = 0;
        if (ll == 0 && (c < 0 || c == 0 || c == 0x1A)) break;

        for (u16 k = 0; k < ll; k++) if (line[k] == ';') { line[k] = 0; break; }
        const char *p = line;
        while (is_space(*p)) p++;
        if (!*p) { if (c < 0 || c == 0 || c == 0x1A) break; continue; }

        const char *eq = 0;
        for (const char *q = p; *q; q++) if (*q == '=') { eq = q; break; }
        if (eq) {
            char sn[48];
            u16 sl = 0;
            const char *q = p;
            while (q < eq && is_alnum(*q) && sl < 47) sn[sl++] = *q++;
            sn[sl] = 0;
            sym_t *sy = find_sym(sn);
            if (!sy) {
                puts_con("tlink86: .PAR target not found: ");
                puts_con(sn);
                puts_con("\n");
                cur_seg = 0;
                continue;
            }
            cur_seg = (sy->seg == SEG_CODE) ? g_code_seg : g_data_seg;
            cur_off = sy->val;
            p = eq + 1;
        }
        if (!cur_seg) continue;

        while (*p) {
            while (is_space(*p) || *p == ',') p++;
            if (!*p) break;
            if (*p == '(') {
                p++;
                char expr[48];
                u16 el = 0;
                while (*p && *p != ')' && el < 47) expr[el++] = *p++;
                expr[el] = 0;
                if (*p == ')') p++;
                u16 val = 0;
                if (eval_par_expr(expr, &val) == 0) {
                    far_wr16(cur_seg, cur_off, val);
                    cur_off = (u16)(cur_off + 2u);
                }
            } else {
                char expr[48];
                u16 el = 0;
                while (*p && *p != ',' && !is_space(*p) && el < 47) expr[el++] = *p++;
                expr[el] = 0;
                u16 val = 0;
                if (eval_par_expr(expr, &val) == 0) {
                    far_wr8(cur_seg, cur_off++, (u8)(val & 0xFF));
                }
            }
        }
        if (c < 0 || c == 0 || c == 0x1A) break;
    }
    fr_close();
}

/* ---- Streaming 128-byte output writer (F_WRITERAND=34) ---- */
static u32 g_wrec;

static int wr_open(const char *path) {
    if (parse_fcb(path, g_wfcb) != 0) return -1;
    bdos(19, (u16)(u32)g_wfcb);
    parse_fcb(path, g_wfcb);
    if ((bdos(22, (u16)(u32)g_wfcb) & 0xFF) == 0xFF) return -1;
    g_wfcb[32] = 0;
    g_wrec = 0;
    return 0;
}

static int wr_rec(void) {
    g_wfcb[33] = (u8)(g_wrec & 0xFF);
    g_wfcb[34] = (u8)((g_wrec >> 8) & 0xFF);
    g_wfcb[35] = (u8)((g_wrec >> 16) & 0xFF);
    bdos(26, (u16)(u32)g_wdma);
    if ((bdos(34, (u16)(u32)g_wfcb) & 0xFF) != 0) return -1;
    g_wrec++;
    return 0;
}

static void wr_close(void) {
    bdos(16, (u16)(u32)g_wfcb);
}

static u8 out_byte_at(u32 pos, int is_cmd_fmt, u32 cpad, u32 code_final, u32 data_final,
                      u16 cparas, int has_data, u16 dparas) {
    if (is_cmd_fmt) {
        if (pos < 128u) {
            if (pos == 0)  return 0x01;
            if (pos == 1)  return (u8)(cparas & 0xFF);
            if (pos == 2)  return (u8)(cparas >> 8);
            if (pos == 5)  return (u8)(cparas & 0xFF);
            if (pos == 6)  return (u8)(cparas >> 8);
            if (has_data) {
                if (pos == 9)  return 0x02;
                if (pos == 10) return (u8)(dparas & 0xFF);
                if (pos == 11) return (u8)(dparas >> 8);
                if (pos == 14) return (u8)(dparas & 0xFF);
                if (pos == 15) return (u8)(dparas >> 8);
            }
            return 0;
        }
        u32 body = pos - 128u;
        u32 cbytes = (u32)cparas << 4;
        if (body < cbytes) {
            return (body < code_final) ? far_rd8(g_code_seg, (u16)body) : 0;
        }
        if (has_data) {
            u32 doff = body - cbytes;
            return (doff < data_final) ? far_rd8(g_data_seg, (u16)doff) : 0;
        }
        return 0;
    } else {
        if (pos < cpad) {
            return (pos < code_final) ? far_rd8(g_code_seg, (u16)pos) : 0;
        }
        u32 doff = pos - cpad;
        return (doff < data_final) ? far_rd8(g_data_seg, (u16)doff) : 0;
    }
}

/* ---- Main entry called from crt0_16.s after 386+ CPU check ---- */
void tlink16_main(void) {
    /* Parse CP/M-86 / TurboDOS command tail at DS:0080 */
    volatile u16 bp_off = 0x0080u;
    const u8 *bp = (const u8 *)(u32)bp_off;
    u16 tlen = bp[0];
    if (tlen > 125) tlen = 125;
    for (u16 i = 0; i < tlen; i++) g_cmdline[i] = (char)bp[1 + i];
    g_cmdline[tlen] = 0;

    int argc = 0;
    g_argv[argc++] = (char *)"TLINK86";
    char *p = g_cmdline;
    while (*p && argc < 15) {
        while (is_space(*p)) p++;
        if (!*p) break;
        g_argv[argc++] = p;
        while (*p && !is_space(*p)) p++;
        if (*p) *p++ = 0;
    }

    const char *out_name = 0;
    g_nmod_list = 0;
    for (int a = 1; a < argc; a++) {
        if (scmp_i(g_argv[a], "-v") == 0) g_verbose = 1;
        else if (scmp_i(g_argv[a], "-w") == 0) g_warn_undef = 1;
        else if (scmp_i(g_argv[a], "-o") == 0 && a + 1 < argc) out_name = g_argv[++a];
        else if (!out_name) out_name = g_argv[a];
        else if (g_nmod_list < MAX_MODS) {
            u16 l = slen(g_argv[a]);
            if (l > 15) l = 15;
            for (u16 k = 0; k < l; k++) g_mod_names[g_nmod_list][k] = g_argv[a][k];
            g_mod_names[g_nmod_list][l] = 0;
            g_nmod_list++;
        }
    }

    if (!out_name) {
        puts_con("Usage: TLINK86 [-v] [-w] <output.SYS|CMD>\n");
        puts_con("       TLINK86 [-v] [-w] -o <output.SYS|CMD> <mod1.O> [mod2.O ...]\n");
        return;
    }

    char stem[16];
    u16 ol = slen(out_name);
    if (ol > 15) ol = 15;
    for (u16 i = 0; i <= ol; i++) stem[i] = out_name[i];
    char *dot = 0;
    for (char *q = stem; *q; q++) if (*q == '.') dot = q;
    if (dot) {
        if (scmp_i(dot, ".CMD") == 0) g_is_cmd = 1;
        *dot = 0;
    } else {
        g_is_cmd = 1;
    }

    /* Read <stem>.GEN if no direct modules given */
    if (g_nmod_list == 0) {
        char genp[20];
        u16 sl = slen(stem);
        for (u16 i = 0; i < sl; i++) genp[i] = stem[i];
        genp[sl] = '.'; genp[sl+1] = 'G'; genp[sl+2] = 'E'; genp[sl+3] = 'N'; genp[sl+4] = 0;
        if (fr_open(genp) != 0) {
            puts_con("tlink86: cannot open ");
            puts_con(genp);
            puts_con("\n");
            return;
        }
        for (;;) {
            char line[160];
            u16 ll = 0;
            int c;
            while ((c = fr_getc()) >= 0 && c != '\n' && c != 0 && c != 0x1A) {
                if (c != '\r' && ll < 159) line[ll++] = (char)c;
            }
            line[ll] = 0;
            if (ll == 0 && (c < 0 || c == 0 || c == 0x1A)) break;
            for (u16 k = 0; k < ll; k++) if (line[k] == ';') { line[k] = 0; break; }
            const char *q = line;
            while (*q) {
                while (is_space(*q) || *q == ',') q++;
                if (!*q) break;
                u16 tl = 0;
                char tok[16];
                while (*q && !is_space(*q) && *q != ',' && tl < 15) tok[tl++] = *q++;
                tok[tl] = 0;
                if (tl > 0 && g_nmod_list < MAX_MODS) {
                    for (u16 k = 0; k <= tl; k++) g_mod_names[g_nmod_list][k] = tok[k];
                    g_nmod_list++;
                }
            }
            if (c < 0 || c == 0 || c == 0x1A) break;
        }
        fr_close();
    }

    /* Allocate 64 KB far Code and Data segments via TurboDOS MC_ALLOC */
    g_code_seg = alloc_far_64k();
    g_data_seg = alloc_far_64k();
    if (!g_code_seg || !g_data_seg) {
        puts_con("tlink86: insufficient memory (need 128 KB free)\n");
        return;
    }
    far_zero_64k(g_code_seg);
    far_zero_64k(g_data_seg);

    /* Peek first module for F7 "HB" to decide 4-byte .SYS entry stub */
    int use_stub = 0;
    if (!g_is_cmd && g_nmod_list > 0) {
        char fp[20];
        make_obj_name(g_mod_names[0], fp);
        if (fr_open(fp) == 0) {
            int b0 = fr_getc(), b1 = fr_getc(), b2 = fr_getc(), b3 = fr_getc();
            fr_close();
            if (b0 == 0xF7 && b1 == 'H' && b2 == 'B' && b3 == 0) g_flag_hb = 1;
            else use_stub = 1;
        }
    }
    g_code_len = use_stub ? 4u : 0u;
    g_data_len = g_is_cmd ? 0x0100u : 0u;

    /* Pass 1: collect module bases & public symbols */
    u16 mcur = 0;
    for (u16 m = 0; m < g_nmod_list; m++) {
        char fp[20];
        make_obj_name(g_mod_names[m], fp);
        if (stream_tdo(fp, 1, &mcur, 0, 0) != 0) return;
    }
    g_nmods = mcur;

    u32 code_final = (g_code_len + 1u) & ~1u;
    u32 data_final = (g_data_len + 1u) & ~1u;

    add_pub_sym("EndCode", SEG_ABS, (u16)((code_final + 15u) & ~15u));
    add_pub_sym("EndData", SEG_ABS, (u16)((data_final + 15u) & ~15u));
    add_pub_sym("Mod8080", SEG_ABS, g_flag_8080 ? 0xFFFFu : 0x0000u);

    if (use_stub) {
        u16 ent = 0;
        if (g_has_entry && g_entry_mod < MAX_MODS) {
            ent = (u16)(g_mod_cbase[g_entry_mod] + g_entry_off);
        }
        far_wr8(g_code_seg, 0, 0xE9);
        far_wr16(g_code_seg, 1, (u16)(ent - 3u));
        far_wr8(g_code_seg, 3, 0x90);
    }

    sym_t *suc = find_sym("UndCode");
    sym_t *sud = find_sym("UndData");
    u16 und_code = suc ? suc->val : 0;
    u16 und_data = sud ? sud->val : 0;

    /* Pass 2: stream code/data and resolve relocations on the fly */
    mcur = 0;
    for (u16 m = 0; m < g_nmod_list; m++) {
        char fp[20];
        make_obj_name(g_mod_names[m], fp);
        if (stream_tdo(fp, 2, &mcur, und_code, und_data) != 0) return;
    }

    /* Pass 3: apply optional <stem>.PAR */
    {
        char parp[20];
        u16 sl = slen(stem);
        for (u16 i = 0; i < sl; i++) parp[i] = stem[i];
        parp[sl] = '.'; parp[sl+1] = 'P'; parp[sl+2] = 'A'; parp[sl+3] = 'R'; parp[sl+4] = 0;
        apply_par_file(parp);
    }

    /* Pass 4: stream .CMD or .SYS directly from far segments to disk */
    int is_cmd_fmt = (g_is_cmd && !g_flag_hb);
    u16 cparas = (u16)((code_final + 15u) >> 4);
    int has_data = (data_final > 0x0100u);
    u16 dparas = has_data ? (u16)((data_final + 15u) >> 4) : 0;
    u32 cpad = (data_final > 0) ? ((code_final + 15u) & ~15u) : code_final;
    u32 raw = is_cmd_fmt ? (128u + ((u32)cparas << 4) + ((u32)dparas << 4)) : (cpad + data_final);
    u32 out_len = (raw + 127u) & ~127u;

    if (wr_open(out_name) != 0) {
        puts_con("tlink86: cannot create ");
        puts_con(out_name);
        puts_con("\n");
        return;
    }
    for (u32 off = 0; off < out_len; off += 128u) {
        for (u32 k = 0; k < 128u; k++) {
            g_wdma[k] = out_byte_at(off + k, is_cmd_fmt, cpad, code_final, data_final, cparas, has_data, dparas);
        }
        if (wr_rec() != 0) {
            wr_close();
            puts_con("tlink86: write error\n");
            return;
        }
    }
    wr_close();

    puts_con("tlink86: ");
    puts_con(out_name);
    puts_con(" (");
    putdec(out_len);
    puts_con(" bytes, code=0x"); puthex16((u16)code_final);
    puts_con(", data=0x"); puthex16((u16)(g_is_cmd ? (data_final > 0x100u ? data_final - 0x100u : 0) : data_final));
    puts_con(")\n");
}
