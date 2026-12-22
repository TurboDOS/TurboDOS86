/*
 * tlink86.c - Portable open-source TurboDOS 86 linker (host & CP/M-386 .386).
 *
 * Features:
 *   - Reads TurboDOS .O relocatable objects (including PACKAGE.CMD archives)
 *   - Reads 16-bit ELF32 .o objects (from FASM 'format ELF', NASM '-f elf32', etc.)
 *   - Processes TurboDOS .GEN module lists and .PAR parameter patch files
 *   - Handles trailing '_' auto-lettering (CKTDR_ -> CKTDRA, CKTDRB, ...)
 *   - Synthesizes EndCode, EndData, Mod8080; resolves optional undefined externs to 0
 *   - Emits byte-compatible TurboDOS .SYS and CP/M-86 .CMD executables
 *   - Zero libc dependency: compiles natively on POSIX and as TLINK86.386
 */
#include "tlink_io.h"

#define MAX_MODS     128
#define MAX_SYMS     4096
#define MAX_SEGS     256
#define MAX_RELOCS   24576
#define MAX_PREFIXES 64
#define MAX_CODE     65536u
#define MAX_DATA     65536u

/* ---- Freestanding string/memory helpers ---- */
static u32 tl_strlen(const char *s) {
    u32 n = 0;
    while (s[n]) n++;
    return n;
}

static void tl_memcpy(void *dst, const void *src, u32 n) {
    u8 *d = (u8 *)dst;
    const u8 *s = (const u8 *)src;
    while (n--) *d++ = *s++;
}

static void tl_memset(void *dst, u8 v, u32 n) {
    u8 *d = (u8 *)dst;
    while (n--) *d++ = v;
}

static int tl_strcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return (int)(u8)*a - (int)(u8)*b;
}

static char tl_upper(char c) {
    return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
}

static int tl_strcasecmp(const char *a, const char *b) {
    while (*a && tl_upper(*a) == tl_upper(*b)) { a++; b++; }
    return (int)(u8)tl_upper(*a) - (int)(u8)tl_upper(*b);
}

static char *tl_strdup(const char *s) {
    u32 n = tl_strlen(s) + 1;
    char *p = (char *)tl_alloc(n);
    tl_memcpy(p, s, n);
    return p;
}

static u16 rd16(const u8 *p) {
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static u32 rd32(const u8 *p) {
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static void wr16(u8 *p, u16 v) {
    p[0] = (u8)(v & 0xFF);
    p[1] = (u8)((v >> 8) & 0xFF);
}

static void wr32(u8 *p, u32 v) {
    p[0] = (u8)(v & 0xFF);
    p[1] = (u8)((v >> 8) & 0xFF);
    p[2] = (u8)((v >> 16) & 0xFF);
    p[3] = (u8)((v >> 24) & 0xFF);
}

/* ---- Linker data structures ---- */
enum seg_kind {
    SEG_ABS  = 0,
    SEG_CODE = 1,
    SEG_DATA = 2,
    SEG_EXT  = 3
};

enum reloc_kind {
    REL_ABS8  = 2,  /* byte += target */
    REL_ABS16 = 3,  /* word += target */
    REL_PC8   = 4,  /* byte += target - (pc + 1) */
    REL_PC16  = 5,  /* word += target - (pc + 2) */
    REL_ABS32 = 6,  /* dword += target (gcc -m16 R_386_32) */
    REL_PC32  = 7   /* dword += target - pc (gcc -m16 R_386_PC32/PLT32) */
};

typedef struct {
    char *name;
    u8    seg;      /* SEG_ABS, SEG_CODE, SEG_DATA */
    u16   val;      /* final resolved offset/value */
    u8    defined;
} sym_t;

typedef struct {
    u8    in_seg;   /* SEG_CODE or SEG_DATA */
    u16   off;      /* offset within Code or Data output buffer */
    u8    kind;     /* reloc_kind */
    u8    tgt_kind; /* SEG_CODE, SEG_DATA, SEG_EXT */
    u16   tgt_base; /* module's code/data base if local seg reloc */
    char *tgt_sym;  /* symbol name if SEG_EXT */
} reloc_t;

typedef struct {
    char prefix[32];
    int  count;
} wild_t;

/* Global linker state (allocated in static/heap so .386 stack stays tiny) */
static sym_t   *g_syms;
static u32      g_nsyms;
static reloc_t *g_relocs;
static u32      g_nrelocs;
static wild_t   g_wilds[MAX_PREFIXES];
static int      g_nwilds;

static u8      *g_code;
static u8      *g_data;
static u32      g_code_len;
static u32      g_data_len;

static int      g_has_entry;
static u16      g_entry_off;
static int      g_entry_mod_idx;
static int      g_flag_hb;      /* TLINK "HB" (raw binary, no stub) */
static int      g_flag_8080;    /* TLINK "8D" / "H" */
static int      g_is_cmd;       /* output is .CMD (else .SYS) */
static int      g_verbose;
static int      g_warn_undef;
static char     g_inc_dir[256];

/* Record where each module starts (needed for entry point resolution) */
static u16      g_mod_code_base[MAX_MODS];
static u16      g_mod_data_base[MAX_MODS];
static int      g_nmods;

/* ---- Symbol table ---- */
static sym_t *find_sym(const char *name) {
    for (u32 i = 0; i < g_nsyms; i++) {
        if (tl_strcmp(g_syms[i].name, name) == 0) return &g_syms[i];
    }
    return 0;
}

static void add_pub_sym(const char *raw_name, u8 seg, u16 val) {
    char buf[64];
    u32 len = tl_strlen(raw_name);
    if (len >= sizeof(buf)) len = sizeof(buf) - 1;
    tl_memcpy(buf, raw_name, len);
    buf[len] = 0;

    /* Trailing '_' auto-lettering (CKTDR_ -> CKTDRA, CKTDRB, ...) */
    if (len > 1 && buf[len - 1] == '_') {
        buf[len - 1] = 0;
        int w = -1;
        for (int i = 0; i < g_nwilds; i++) {
            if (tl_strcmp(g_wilds[i].prefix, buf) == 0) { w = i; break; }
        }
        if (w < 0 && g_nwilds < MAX_PREFIXES) {
            w = g_nwilds++;
            tl_memcpy(g_wilds[w].prefix, buf, len);
            g_wilds[w].count = 0;
        }
        if (w >= 0) {
            buf[len - 1] = (char)('A' + g_wilds[w].count++);
            buf[len] = 0;
        }
    }

    sym_t *s = find_sym(buf);
    if (s) {
        /* First definition wins (or ignore duplicate Origin/Unit serials) */
        if (!s->defined) {
            s->seg = seg;
            s->val = val;
            s->defined = 1;
        }
        return;
    }
    if (g_nsyms >= MAX_SYMS) {
        tl_puts("tlink86: symbol table overflow\n");
        return;
    }
    s = &g_syms[g_nsyms++];
    s->name = tl_strdup(buf);
    s->seg = seg;
    s->val = val;
    s->defined = 1;
}

static void add_reloc(u8 in_seg, u16 off, u8 kind, u8 tgt_kind, u16 tgt_base, const char *tgt_sym) {
    if (g_nrelocs >= MAX_RELOCS) {
        tl_puts("tlink86: relocation table overflow\n");
        return;
    }
    reloc_t *r = &g_relocs[g_nrelocs++];
    r->in_seg = in_seg;
    r->off = off;
    r->kind = kind;
    r->tgt_kind = tgt_kind;
    r->tgt_base = tgt_base;
    r->tgt_sym = tgt_sym ? tl_strdup(tgt_sym) : 0;
}

/* ---- TurboDOS .O loader ---- */
typedef struct {
    u8    kind;
    u16   len;
    char *name;
} td_fd_t;

static int load_tdo(const u8 *d, u32 n, const char *fname) {
    u32 i = 0;
    while (i < n) {
        u8 b = d[i];
        if (b == 0xFF || b == 0x00 || b == 0x1A) break;
        if (b == 0xFE) {
            i += 5;
            continue;
        }
        if (b == 0xF7) {
            i++;
            const char *dir = (const char *)(d + i);
            while (i < n && d[i] != 0) i++;
            i++;
            if (tl_strcasecmp(dir, "HB") == 0) g_flag_hb = 1;
            else if (tl_strcasecmp(dir, "8D") == 0 || tl_strcasecmp(dir, "H") == 0) g_flag_8080 = 1;
            continue;
        }
        if (b != 0xFB) {
            tl_puts("tlink86: unexpected byte in .O ");
            tl_puts(fname);
            tl_puts("\n");
            return -1;
        }
        /* Start of module: 0xFB <name>\0 */
        i++;
        const char *modname = (const char *)(d + i);
        while (i < n && d[i] != 0) i++;
        i++;

        /* Word-align Code and Data before each module */
        u16 cbase = (u16)((g_code_len + 1u) & ~1u);
        u16 dbase = (u16)((g_data_len + 1u) & ~1u);
        if (g_nmods < MAX_MODS) {
            g_mod_code_base[g_nmods] = cbase;
            g_mod_data_base[g_nmods] = dbase;
        }
        int midx = g_nmods++;

        td_fd_t fd[MAX_SEGS];
        tl_memset(fd, 0, sizeof(fd));
        u16 mod_clen = 0, mod_dlen = 0;
        u16 cur_rel = 1;

        while (i < n && d[i] != 0xFE && d[i] != 0xFF) {
            u8 t = d[i];
            if (t == 0xF7) {
                i++;
                const char *dir = (const char *)(d + i);
                while (i < n && d[i] != 0) i++;
                i++;
                if (tl_strcasecmp(dir, "HB") == 0) g_flag_hb = 1;
                else if (tl_strcasecmp(dir, "8D") == 0 || tl_strcasecmp(dir, "H") == 0) g_flag_8080 = 1;
            } else if (t == 0xFD) {
                u16 ln  = rd16(d + i + 1);
                u16 idx = rd16(d + i + 3);
                i += 5;
                const char *nm = (const char *)(d + i);
                while (i < n && d[i] != 0) i++;
                i++;
                if (idx < MAX_SEGS) {
                    fd[idx].len = ln;
                    fd[idx].name = (char *)nm;
                    if (tl_strcasecmp(nm, "Code") == 0) {
                        fd[idx].kind = SEG_CODE;
                        mod_clen = ln;
                    } else if (tl_strcasecmp(nm, "Data") == 0) {
                        fd[idx].kind = SEG_DATA;
                        mod_dlen = ln;
                    } else {
                        fd[idx].kind = SEG_EXT;
                    }
                }
            } else if (t == 0xFC) {
                u16 off = rd16(d + i + 1);
                u16 seg = rd16(d + i + 3);
                i += 5;
                const char *nm = (const char *)(d + i);
                while (i < n && d[i] != 0) i++;
                i++;
                if (seg == 0) {
                    add_pub_sym(nm, SEG_ABS, off);
                } else if (seg < MAX_SEGS && fd[seg].kind == SEG_CODE) {
                    add_pub_sym(nm, SEG_CODE, (u16)(cbase + off));
                } else if (seg < MAX_SEGS && fd[seg].kind == SEG_DATA) {
                    add_pub_sym(nm, SEG_DATA, (u16)(dbase + off));
                }
            } else if (t == 0xFA) {
                u16 off = rd16(d + i + 1);
                u16 seg = rd16(d + i + 3);
                i += 5;
                u8 sk = (seg < MAX_SEGS) ? fd[seg].kind : SEG_ABS;
                u8 *buf = (sk == SEG_CODE) ? g_code : g_data;
                u16 base = (sk == SEG_CODE) ? cbase : dbase;
                u16 cur = off;

                while (i < n) {
                    u8 c = d[i];
                    if (c == 0xF7 || c == 0xFA || c == 0xFB || c == 0xFC ||
                        c == 0xFD || c == 0xFE || c == 0xFF) break;
                    if (c == 0xF8) {
                        cur_rel = d[i + 1];
                        i += 2;
                    } else if (c == 0xF9) {
                        cur_rel = rd16(d + i + 1);
                        i += 3;
                    } else {
                        u8 kind = (u8)(c >> 5);
                        u8 cnt  = (u8)((c & 0x1F) + 1);
                        u8 sz   = ((kind & 1) == 0) ? 1 : 2;
                        i++;
                        for (u8 k = 0; k < cnt; k++) {
                            u16 dst = (u16)(base + cur);
                            if (sz == 1) {
                                buf[dst] = d[i];
                            } else {
                                buf[dst]     = d[i];
                                buf[dst + 1] = d[i + 1];
                            }
                            if (kind >= 2 && kind <= 5 && cur_rel < MAX_SEGS) {
                                u8 tk = fd[cur_rel].kind;
                                if (tk == SEG_CODE) {
                                    add_reloc(sk, dst, kind, SEG_CODE, cbase, 0);
                                } else if (tk == SEG_DATA) {
                                    add_reloc(sk, dst, kind, SEG_DATA, dbase, 0);
                                } else if (tk == SEG_EXT) {
                                    add_reloc(sk, dst, kind, SEG_EXT, 0, fd[cur_rel].name);
                                }
                            }
                            i += sz;
                            cur = (u16)(cur + sz);
                        }
                    }
                }
            } else {
                tl_puts("tlink86: unknown record in ");
                tl_puts(modname);
                tl_puts("\n");
                return -1;
            }
        }
        if (i < n && d[i] == 0xFE) {
            u16 eoff = rd16(d + i + 1);
            u16 eseg = rd16(d + i + 3);
            i += 5;
            if (eseg != 0 || eoff != 0) {
                g_has_entry = 1;
                g_entry_off = eoff;
                g_entry_mod_idx = midx;
            }
        }

        g_code_len = (u32)cbase + mod_clen;
        g_data_len = (u32)dbase + mod_dlen;
        if (g_verbose) {
            tl_puts("  [TDO] ");
            tl_puts(modname);
            tl_puts(" code=0x"); tl_puthex16(mod_clen);
            tl_puts(" data=0x"); tl_puthex16(mod_dlen);
            tl_puts("\n");
        }
    }
    return 0;
}

/* ---- ELF32 16-bit relocatable .o loader (FASM / NASM / GCC -m16) ---- */
static int load_elf32(const u8 *d, u32 n, const char *fname) {
    if (n < 52 || d[4] != 1 || d[5] != 1 || rd16(d + 16) != 1 || rd16(d + 18) != 3) {
        tl_puts("tlink86: unsupported ELF32 object: ");
        tl_puts(fname);
        tl_puts("\n");
        return -1;
    }
    u32 shoff    = rd32(d + 32);
    u16 shentsz  = rd16(d + 46);
    u16 shnum    = rd16(d + 48);
    u16 shstrndx = rd16(d + 50);
    if (shnum > MAX_SEGS || shoff + (u32)shnum * shentsz > n) return -1;

    const u8 *shstr_hdr = d + shoff + (u32)shstrndx * shentsz;
    const char *shstr = (const char *)(d + rd32(shstr_hdr + 16));

    u8  sec_kind[MAX_SEGS];
    u16 sec_base[MAX_SEGS];
    tl_memset(sec_kind, 0, sizeof(sec_kind));
    tl_memset(sec_base, 0, sizeof(sec_base));

    u16 cbase = (u16)((g_code_len + 1u) & ~1u);
    u16 dbase = (u16)((g_data_len + 1u) & ~1u);
    if (g_nmods < MAX_MODS) {
        g_mod_code_base[g_nmods] = cbase;
        g_mod_data_base[g_nmods] = dbase;
    }
    g_nmods++;

    u32 ccur = cbase, dcur = dbase;
    int symtab_idx = -1, strtab_idx = -1;

    /* Pass 1: place PROGBITS/NOBITS sections into Code or Data */
    for (u16 s = 1; s < shnum; s++) {
        const u8 *sh = d + shoff + (u32)s * shentsz;
        u32 sh_name  = rd32(sh + 0);
        u32 sh_type  = rd32(sh + 4);
        u32 sh_flags = rd32(sh + 8);
        u32 sh_off   = rd32(sh + 16);
        u32 sh_size  = rd32(sh + 20);
        u32 sh_link  = rd32(sh + 24);
        const char *nm = shstr + sh_name;

        if (sh_type == 2) { /* SHT_SYMTAB */
            symtab_idx = s;
            strtab_idx = (int)sh_link;
            continue;
        }
        if ((sh_flags & 2u) == 0 || sh_size == 0) continue; /* not SHF_ALLOC */

        if ((sh_flags & 4u) != 0 || tl_strcasecmp(nm, ".text") == 0) {
            /* SHF_EXECINSTR -> Code */
            ccur = (ccur + 1u) & ~1u;
            sec_kind[s] = SEG_CODE;
            sec_base[s] = (u16)ccur;
            if (sh_type == 1 && sh_off + sh_size <= n) {
                tl_memcpy(g_code + ccur, d + sh_off, sh_size);
            }
            ccur += sh_size;
        } else {
            /* Data / rodata / bss -> Data */
            dcur = (dcur + 1u) & ~1u;
            sec_kind[s] = SEG_DATA;
            sec_base[s] = (u16)dcur;
            if (sh_type == 1 && sh_off + sh_size <= n) {
                tl_memcpy(g_data + dcur, d + sh_off, sh_size);
            }
            dcur += sh_size;
        }
    }

    /* Pass 2: symbols */
    const u8 *syms = 0;
    u32 nsyms = 0, syment = 16;
    const char *strtab = "";
    if (symtab_idx >= 0 && strtab_idx >= 0) {
        const u8 *sh  = d + shoff + (u32)symtab_idx * shentsz;
        const u8 *str = d + shoff + (u32)strtab_idx * shentsz;
        syms   = d + rd32(sh + 16);
        syment = rd32(sh + 36);
        if (syment < 16) syment = 16;
        nsyms  = rd32(sh + 20) / syment;
        strtab = (const char *)(d + rd32(str + 16));

        for (u32 k = 1; k < nsyms; k++) {
            const u8 *sy = syms + k * syment;
            u32 st_name = rd32(sy + 0);
            u32 st_val  = rd32(sy + 4);
            u8  st_info = sy[12];
            u16 st_shndx = rd16(sy + 14);
            u8  bind = (u8)(st_info >> 4);
            if (bind != 1 && bind != 2) continue; /* GLOBAL or WEAK */
            const char *nm = strtab + st_name;
            if (!*nm) continue;
            if (st_shndx == 0xFFF1) { /* SHN_ABS */
                add_pub_sym(nm, SEG_ABS, (u16)st_val);
            } else if (st_shndx > 0 && st_shndx < shnum && sec_kind[st_shndx]) {
                add_pub_sym(nm, sec_kind[st_shndx], (u16)(sec_base[st_shndx] + st_val));
            }
        }
    }

    /* Pass 3: SHT_REL (type 9) relocations */
    for (u16 s = 1; s < shnum; s++) {
        const u8 *sh = d + shoff + (u32)s * shentsz;
        u32 sh_type = rd32(sh + 4);
        if (sh_type != 9) continue; /* SHT_REL */
        u32 sh_off  = rd32(sh + 16);
        u32 sh_size = rd32(sh + 20);
        u32 sh_info = rd32(sh + 28); /* target section */
        if (sh_info >= shnum || !sec_kind[sh_info]) continue;
        u8  in_seg  = sec_kind[sh_info];
        u16 in_base = sec_base[sh_info];

        for (u32 off = 0; off + 8 <= sh_size; off += 8) {
            u32 r_off  = rd32(d + sh_off + off);
            u32 r_info = rd32(d + sh_off + off + 4);
            u32 r_sym  = r_info >> 8;
            u8  r_type = (u8)(r_info & 0xFF);
            if (!syms || r_sym >= nsyms) continue;
            const u8 *sy = syms + r_sym * syment;
            u32 st_name  = rd32(sy + 0);
            u32 st_val   = rd32(sy + 4);
            u16 st_shndx = rd16(sy + 14);
            u8  rk;
            if      (r_type == 20)                rk = REL_ABS16; /* R_386_16 */
            else if (r_type == 21)                rk = REL_PC16;  /* R_386_PC16 */
            else if (r_type == 22)                rk = REL_ABS8;  /* R_386_8 */
            else if (r_type == 23)                rk = REL_PC8;   /* R_386_PC8 */
            else if (r_type == 1)                 rk = REL_ABS32; /* R_386_32 */
            else if (r_type == 2 || r_type == 4)  rk = REL_PC32;  /* R_386_PC32 / R_386_PLT32 */
            else continue;

            u16 dst = (u16)(in_base + r_off);
            /* Note: ELF R_386_PC16 uses addend -2 (already stored in memory),
             * whereas our REL_PC16 subtracts (pc+2) automatically. Adjust +2! */
            if (rk == REL_PC16) {
                u8 *buf = (in_seg == SEG_CODE) ? g_code : g_data;
                wr16(buf + dst, (u16)(rd16(buf + dst) + 2));
            } else if (rk == REL_PC8) {
                u8 *buf = (in_seg == SEG_CODE) ? g_code : g_data;
                buf[dst] = (u8)(buf[dst] + 1);
            }

            if (st_shndx == 0) {
                add_reloc(in_seg, dst, rk, SEG_EXT, 0, strtab + st_name);
            } else if (st_shndx < shnum && sec_kind[st_shndx]) {
                add_reloc(in_seg, dst, rk, sec_kind[st_shndx], (u16)(sec_base[st_shndx] + st_val), 0);
            }
        }
    }

    g_code_len = ccur;
    g_data_len = dcur;
    if (g_verbose) {
        tl_puts("  [ELF] ");
        tl_puts(fname);
        tl_puts(" code=0x"); tl_puthex16((u16)(ccur - cbase));
        tl_puts(" data=0x"); tl_puthex16((u16)(dcur - dbase));
        tl_puts("\n");
    }
    return 0;
}

static int load_object_file(const char *modname) {
    char path[300];
    u32 len = 0;
    u8 *buf = 0;

    /* Try <modname>.O, then <inc_dir>/<modname>.O, then <modname> verbatim */
    int has_dot = 0;
    for (const char *p = modname; *p; p++) if (*p == '.') has_dot = 1;

    if (g_inc_dir[0]) {
        u32 dl = tl_strlen(g_inc_dir), ml = tl_strlen(modname);
        tl_memcpy(path, g_inc_dir, dl);
        path[dl] = '/';
        tl_memcpy(path + dl + 1, modname, ml);
        if (!has_dot) { path[dl + 1 + ml] = '.'; path[dl + 2 + ml] = 'O'; path[dl + 3 + ml] = 0; }
        else path[dl + 1 + ml] = 0;
        buf = tl_read_file(path, &len);
    }
    if (!buf) {
        u32 ml = tl_strlen(modname);
        tl_memcpy(path, modname, ml);
        if (!has_dot) { path[ml] = '.'; path[ml + 1] = 'O'; path[ml + 2] = 0; }
        else path[ml] = 0;
        buf = tl_read_file(path, &len);
    }
    if (!buf) {
        tl_puts("tlink86: cannot open object ");
        tl_puts(modname);
        tl_puts("\n");
        return -1;
    }

    if (len >= 4 && buf[0] == 0x7F && buf[1] == 'E' && buf[2] == 'L' && buf[3] == 'F') {
        return load_elf32(buf, len, path);
    }
    return load_tdo(buf, len, path);
}

/* ---- .PAR parser & patcher ---- */
static int is_space(char c) { return c == ' ' || c == '\t' || c == '\r'; }
static int is_alnum(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '_';
}

static int parse_num(const char *s, u16 *out) {
    u32 v = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
        if (!*s) return -1;
        while (*s) {
            char c = tl_upper(*s++);
            u32 d;
            if (c >= '0' && c <= '9') d = (u32)(c - '0');
            else if (c >= 'A' && c <= 'F') d = (u32)(c - 'A' + 10);
            else return -1;
            v = (v << 4) | d;
        }
        *out = (u16)v;
        return 0;
    }
    u32 n = tl_strlen(s);
    if (n > 1 && tl_upper(s[n - 1]) == 'H' && s[0] >= '0' && s[0] <= '9') {
        for (u32 i = 0; i < n - 1; i++) {
            char c = tl_upper(s[i]);
            u32 d;
            if (c >= '0' && c <= '9') d = (u32)(c - '0');
            else if (c >= 'A' && c <= 'F') d = (u32)(c - 'A' + 10);
            else return -1;
            v = (v << 4) | d;
        }
        *out = (u16)v;
        return 0;
    }
    if (s[0] < '0' || s[0] > '9') return -1;
    while (*s) {
        if (*s < '0' || *s > '9') return -1;
        v = v * 10u + (u32)(*s++ - '0');
    }
    *out = (u16)v;
    return 0;
}

static int eval_par_expr(const char *expr, u16 *out) {
    /* Supports single number or symbol, or A+B / A-B */
    u16 acc = 0;
    char op = '+';
    const char *p = expr;
    while (*p) {
        while (is_space(*p)) p++;
        if (!*p) break;
        char tok[64];
        u32 tl = 0;
        while (*p && !is_space(*p) && *p != '+' && *p != '-' && tl < 63) {
            tok[tl++] = *p++;
        }
        tok[tl] = 0;
        u16 val = 0;
        if (parse_num(tok, &val) != 0) {
            sym_t *sy = find_sym(tok);
            if (!sy) {
                tl_puts("tlink86: .PAR undefined symbol: ");
                tl_puts(tok);
                tl_puts("\n");
                return -1;
            }
            val = sy->val;
        }
        if (op == '+') acc = (u16)(acc + val);
        else acc = (u16)(acc - val);
        while (is_space(*p)) p++;
        if (*p == '+' || *p == '-') op = *p++;
        else break;
    }
    *out = acc;
    return 0;
}

static int apply_par_file(const char *path) {
    u32 len = 0;
    u8 *buf = tl_read_file(path, &len);
    if (!buf) return 0; /* .PAR is optional */

    if (g_verbose) {
        tl_puts("Applying parameters from ");
        tl_puts(path);
        tl_puts("\n");
    }

    u8  *cur_buf = 0;
    u32  cur_off = 0;
    u32  i = 0;

    while (i < len && buf[i] != 0 && buf[i] != 0x1A) {
        /* Read one line */
        char line[256];
        u32 ll = 0;
        while (i < len && buf[i] != '\n' && buf[i] != 0 && buf[i] != 0x1A) {
            if (buf[i] != '\r' && ll < 255) line[ll++] = (char)buf[i];
            i++;
        }
        if (i < len && buf[i] == '\n') i++;
        line[ll] = 0;

        /* Strip ; comments */
        for (u32 k = 0; k < ll; k++) {
            if (line[k] == ';') { line[k] = 0; break; }
        }

        const char *p = line;
        while (is_space(*p)) p++;
        if (!*p) continue;

        /* Check if this line has '=' (new symbol assignment) */
        const char *eq = 0;
        for (const char *q = p; *q; q++) {
            if (*q == '=') { eq = q; break; }
        }
        if (eq) {
            char sname[64];
            u32 sl = 0;
            const char *q = p;
            while (q < eq && is_alnum(*q) && sl < 63) sname[sl++] = *q++;
            sname[sl] = 0;
            sym_t *sy = find_sym(sname);
            if (!sy) {
                tl_puts("tlink86: .PAR target not found: ");
                tl_puts(sname);
                tl_puts("\n");
                cur_buf = 0;
                continue;
            }
            cur_buf = (sy->seg == SEG_CODE) ? g_code : g_data;
            cur_off = sy->val;
            p = eq + 1;
        }

        if (!cur_buf) continue;

        /* Parse comma-separated items: (expr) = 16-bit LE word, bare = 8-bit byte */
        while (*p) {
            while (is_space(*p) || *p == ',') p++;
            if (!*p) break;
            if (*p == '(') {
                p++;
                char expr[64];
                u32 el = 0;
                while (*p && *p != ')' && el < 63) expr[el++] = *p++;
                expr[el] = 0;
                if (*p == ')') p++;
                u16 val = 0;
                if (eval_par_expr(expr, &val) == 0 && cur_off + 2 <= MAX_DATA) {
                    wr16(cur_buf + cur_off, val);
                    cur_off += 2;
                }
            } else {
                char expr[64];
                u32 el = 0;
                while (*p && *p != ',' && !is_space(*p) && el < 63) expr[el++] = *p++;
                expr[el] = 0;
                u16 val = 0;
                if (eval_par_expr(expr, &val) == 0 && cur_off + 1 <= MAX_DATA) {
                    cur_buf[cur_off++] = (u8)(val & 0xFF);
                }
            }
        }
    }
    return 0;
}

/* ---- CP/M-386 (.386) flat 32-bit ELF32 linker ---- */
#define MAX_386_OBJS 256
#define MAX_SYMS32   8192
#define MAX_VMA      0x40000000u

typedef struct {
    const u8 *data;
    u32       len;
    u32       shoff;
    u16       shentsz;
    u16       shnum;
    u16       shstrndx;
    u32      *sec_vma;
    u8       *sec_grp; /* 0=none, 1=.text._start, 2=.text, 3=.rodata, 4=.data, 5=.bss */
    const u8 *syms;
    u32       nsyms;
    u32       syment;
    const char *strtab;
} elf386_obj_t;

/* Definition strength: a higher rank overrides a lower one. */
enum def_rank {
    DEF_NONE   = 0, /* strong reference, not defined yet */
    DEF_WEAK   = 1,
    DEF_COMMON = 2,
    DEF_STRONG = 3
};

typedef struct {
    const char *name;
    u32         val;    /* address; size of a COMMON until it is allocated */
    u8          rank;   /* enum def_rank */
    u8          alog;   /* COMMON: log2 of the alignment */
    u8          abs;    /* SHN_ABS definition */
} sym32_t;

typedef struct {
    const u8   *data;
    u32         len;
    const u8   *syms;
    u32         nsyms;
    u32         syment;
    const char *strtab;
    u8          loaded;
} ar_mem_t;

static sym32_t *g_syms32;
static u32      g_nsyms32;
static u8       g_sym32_full;

static sym32_t *find_sym32(const char *name) {
    for (u32 i = 0; i < g_nsyms32; i++) {
        if (tl_strcmp(g_syms32[i].name, name) == 0) return &g_syms32[i];
    }
    return 0;
}

static sym32_t *new_sym32(const char *name) {
    if (g_nsyms32 >= MAX_SYMS32) {
        if (!g_sym32_full) tl_puts("tlink86: 32-bit symbol table overflow\n");
        g_sym32_full = 1;
        return 0;
    }
    sym32_t *s = &g_syms32[g_nsyms32++];
    s->name = name;
    s->val  = 0;
    s->rank = DEF_NONE;
    s->alog = 0;
    s->abs  = 0;
    return s;
}

/* Returns -1 if this is a second strong definition of the name (two absolute
 * definitions with the same value are allowed, as in ld). */
static int add_sym32(const char *name, u32 val, u8 rank, u8 alog, u8 abs) {
    sym32_t *s = find_sym32(name);
    if (!s) s = new_sym32(name);
    if (!s) return 0;
    if (rank > s->rank) {
        s->val  = val;
        s->rank = rank;
        s->alog = alog;
        s->abs  = abs;
    } else if (rank == DEF_COMMON && s->rank == DEF_COMMON) {
        if (val > s->val) s->val = val;     /* largest size */
        if (alog > s->alog) s->alog = alog; /* largest alignment */
    } else if (rank == DEF_STRONG && s->rank == DEF_STRONG) {
        if (!(abs && s->abs && val == s->val)) return -1;
    }
    return 0;
}

static void add_undef_sym32(const char *name) {
    if (!find_sym32(name)) new_sym32(name);
}

static int is_elf32_rel(const u8 *buf, u32 len) {
    return len >= 52u &&
           buf[0] == 0x7F && buf[1] == 'E' && buf[2] == 'L' && buf[3] == 'F' &&
           buf[4] == 1 && buf[5] == 1 &&
           rd16(buf + 16) == 1 && rd16(buf + 18) == 3;
}

static int is_ar_magic(const u8 *buf, u32 len) {
    static const char magic[8] = "!<arch>\n";
    if (len < 8u) return 0;
    for (u32 i = 0; i < 8u; i++) {
        if (buf[i] != (u8)magic[i]) return 0;
    }
    return 1;
}

static int is_ar_special(const u8 *hdr) {
    if (hdr[0] == '/' && hdr[1] == ' ') return 1;
    if (hdr[0] == '/' && hdr[1] == '/' && hdr[2] == ' ') return 1;
    if (hdr[0] == '/' && hdr[1] == 'S' && hdr[2] == 'Y' && hdr[3] == 'M' &&
        hdr[4] == '6' && hdr[5] == '4' && hdr[6] == '/' &&
        (hdr[7] == ' ' || hdr[7] == 0)) return 1;
    return 0;
}

static u32 parse_ar_size(const u8 *p) {
    u32 sz = 0;
    int i = 0;
    while (i < 10 && p[i] == ' ') i++;
    while (i < 10 && p[i] >= '0' && p[i] <= '9') {
        if (sz > 429496728u) return 0xFFFFFFFFu; /* would overflow */
        sz = sz * 10u + (u32)(p[i] - '0');
        i++;
    }
    return sz;
}

static int bad_elf(const char *name, const char *what) {
    tl_puts("tlink86: malformed ELF32 object ");
    tl_puts(name);
    tl_puts(": ");
    tl_puts(what);
    tl_puts("\n");
    return -1;
}

/* A section that is copied into the image (groups 1..4) */
static int is_image_sec(const u8 *sh) {
    return rd32(sh + 4) == 1 && (rd32(sh + 8) & 2u) && rd32(sh + 20) != 0;
}

/* Size of the string table section sh, or 0 if it is not a terminated one */
static u32 strtab_size(const u8 *d, const u8 *sh) {
    u32 off = rd32(sh + 16), size = rd32(sh + 20);
    if (rd32(sh + 4) != 3 || size == 0 || d[off + size - 1u] != 0) return 0;
    return size;
}

/* Check every offset and index that the .386 linker follows, so that the
 * rest of it can trust them. d/n is a whole object or archive member. */
static int check_elf386(const u8 *d, u32 n, const char *name) {
    u32 shoff    = rd32(d + 32);
    u16 shentsz  = rd16(d + 46);
    u16 shnum    = rd16(d + 48);
    u16 shstrndx = rd16(d + 50);
    if (shnum == 0) return 0;
    if (shentsz < 40 || shoff > n || (u32)shnum * shentsz > n - shoff)
        return bad_elf(name, "section header table out of range");
    if (shstrndx >= shnum) return bad_elf(name, "bad section name table index");

    const u8 *symsh = 0;
    for (u16 s = 0; s < shnum; s++) {
        const u8 *sh = d + shoff + (u32)s * shentsz;
        u32 type = rd32(sh + 4), off = rd32(sh + 16), size = rd32(sh + 20);
        if (type != 0 && type != 8 && (off > n || size > n - off)) /* NULL, NOBITS */
            return bad_elf(name, "section out of range");
        if (type == 2 && s && !symsh) symsh = sh;
    }

    u32 shstrsz = strtab_size(d, d + shoff + (u32)shstrndx * shentsz);
    for (u16 s = 1; s < shnum; s++) {
        const u8 *sh = d + shoff + (u32)s * shentsz;
        if (!(rd32(sh + 8) & 2u) || rd32(sh + 20) == 0) continue;
        u32 al = rd32(sh + 32);
        if (rd32(sh) >= shstrsz) return bad_elf(name, "bad section name");
        if (al & (al - 1u)) return bad_elf(name, "bad section alignment");
    }

    u32 nsyms = 0, syment = 16;
    const u8 *syms = 0;
    if (symsh) {
        u32 link = rd32(symsh + 24);
        if (link >= shnum) return bad_elf(name, "bad string table index");
        const u8 *str = d + shoff + link * shentsz;
        u32 strsz = strtab_size(d, str);
        syment = rd32(symsh + 36);
        if (!strsz) return bad_elf(name, "bad string table");
        if (syment < 16) return bad_elf(name, "bad symbol entry size");
        syms  = d + rd32(symsh + 16);
        nsyms = rd32(symsh + 20) / syment;
        for (u32 k = 0; k < nsyms; k++) {
            const u8 *sy = syms + k * syment;
            u32 val = rd32(sy + 4);
            u16 ndx = rd16(sy + 14);
            if (rd32(sy) >= strsz) return bad_elf(name, "symbol name out of range");
            if (ndx >= shnum && ndx < 0xFF00)
                return bad_elf(name, "symbol section index out of range");
            if (ndx == 0xFFF2 && (val & (val - 1u)))
                return bad_elf(name, "bad COMMON alignment");
        }
    }

    for (u16 s = 1; s < shnum; s++) {
        const u8 *sh = d + shoff + (u32)s * shentsz;
        if (rd32(sh + 4) != 9) continue; /* SHT_REL */
        u32 info = rd32(sh + 28);
        if (info >= shnum) continue;
        const u8 *tgt = d + shoff + info * shentsz;
        if (!is_image_sec(tgt)) continue;
        u32 off = rd32(sh + 16), size = rd32(sh + 20), tsize = rd32(tgt + 20);
        for (u32 ro = 0; size - ro >= 8; ro += 8) {
            u32 r_off  = rd32(d + off + ro);
            u32 r_info = rd32(d + off + ro + 4);
            u8  r_type = (u8)(r_info & 0xFF);
            if (r_type == 0) continue;
            if ((r_info >> 8) >= nsyms)
                return bad_elf(name, "relocation symbol index out of range");
            if ((r_type == 1 || r_type == 2 || r_type == 4 || r_type == 43) &&
                (r_off > tsize || tsize - r_off < 4))
                return bad_elf(name, "relocation offset out of range");
        }
    }
    return 0;
}

static void find_elf32_symtab(const u8 *fbuf, u32 shoff, u16 shentsz, u16 shnum,
                              const u8 **out_syms, u32 *out_nsyms, u32 *out_syment,
                              const char **out_strtab) {
    *out_syms = 0;
    *out_nsyms = 0;
    *out_syment = 16;
    *out_strtab = "";
    int sym_idx = -1, str_idx = -1;
    for (u16 s = 1; s < shnum; s++) {
        const u8 *sh = fbuf + shoff + (u32)s * shentsz;
        if (rd32(sh + 4) == 2) {
            sym_idx = s;
            str_idx = (int)rd32(sh + 24);
            break;
        }
    }
    if (sym_idx >= 0 && str_idx >= 0 && str_idx < shnum) {
        const u8 *sh  = fbuf + shoff + (u32)sym_idx * shentsz;
        const u8 *str = fbuf + shoff + (u32)str_idx * shentsz;
        *out_syms   = fbuf + rd32(sh + 16);
        *out_syment = rd32(sh + 36);
        if (*out_syment < 16) *out_syment = 16;
        *out_nsyms  = rd32(sh + 20) / *out_syment;
        *out_strtab = (const char *)(fbuf + rd32(str + 16));
    }
}

static void init_elf386_obj(elf386_obj_t *o, const u8 *fbuf, u32 flen) {
    o->data     = fbuf;
    o->len      = flen;
    o->shoff    = rd32(fbuf + 32);
    o->shentsz  = rd16(fbuf + 46);
    o->shnum    = rd16(fbuf + 48);
    o->shstrndx = rd16(fbuf + 50);
    o->sec_vma  = (u32 *)tl_alloc((u32)o->shnum * (u32)sizeof(u32));
    o->sec_grp  = (u8 *)tl_alloc((u32)o->shnum * (u32)sizeof(u8));

    const char *shstr = "";
    if (o->shstrndx < o->shnum) {
        const u8 *sh = fbuf + o->shoff + (u32)o->shstrndx * o->shentsz;
        shstr = (const char *)(fbuf + rd32(sh + 16));
    }

    for (u16 s = 1; s < o->shnum; s++) {
        const u8 *sh = fbuf + o->shoff + (u32)s * o->shentsz;
        u32 sh_name  = rd32(sh + 0);
        u32 sh_type  = rd32(sh + 4);
        u32 sh_flags = rd32(sh + 8);
        u32 sh_size  = rd32(sh + 20);
        if (!(sh_flags & 2u) || sh_size == 0) continue; /* SHF_ALLOC */
        const char *sn = shstr + sh_name;
        if (sh_type == 8) { /* SHT_NOBITS (.bss) */
            o->sec_grp[s] = 5;
        } else if (sh_type == 1) { /* SHT_PROGBITS */
            if (tl_strcmp(sn, ".text._start") == 0) o->sec_grp[s] = 1;
            else if (sh_flags & 4u) o->sec_grp[s] = 2; /* SHF_EXECINSTR */
            else if (sh_flags & 1u) o->sec_grp[s] = 4; /* SHF_WRITE (.data) */
            else o->sec_grp[s] = 3; /* .rodata */
        }
    }
    find_elf32_symtab(fbuf, o->shoff, o->shentsz, o->shnum,
                      &o->syms, &o->nsyms, &o->syment, &o->strtab);
}

static void collect_obj386_syms(const elf386_obj_t *o) {
    if (!o->syms) return;
    for (u32 k = 1; k < o->nsyms; k++) {
        const u8 *sy = o->syms + k * o->syment;
        u32 st_name  = rd32(sy + 0);
        u8  bind     = (u8)(sy[12] >> 4);
        u16 st_shndx = rd16(sy + 14);
        if (bind != 1 && bind != 2) continue;
        const char *nm = o->strtab + st_name;
        if (!*nm) continue;
        if (st_shndx == 0xFFF1 || st_shndx == 0xFFF2 ||
            (st_shndx > 0 && st_shndx < o->shnum && o->sec_grp[st_shndx])) {
            /* only "defined or not" matters for archive resolution here */
            add_sym32(nm, 0, bind == 2 ? DEF_WEAK : DEF_STRONG, 0, 1);
        }
    }
    for (u16 s = 1; s < o->shnum; s++) {
        const u8 *sh = o->data + o->shoff + (u32)s * o->shentsz;
        if (rd32(sh + 4) != 9) continue; /* SHT_REL */
        u32 sh_off  = rd32(sh + 16);
        u32 sh_size = rd32(sh + 20);
        u32 sh_info = rd32(sh + 28);
        if (sh_info >= o->shnum || o->sec_grp[sh_info] < 1 || o->sec_grp[sh_info] > 4) continue;
        for (u32 ro = 0; ro + 8 <= sh_size; ro += 8) {
            u32 r_info = rd32(o->data + sh_off + ro + 4);
            u32 r_sym  = r_info >> 8;
            u8  r_type = (u8)(r_info & 0xFF);
            if (r_type == 0 || r_sym >= o->nsyms) continue;
            const u8 *sy = o->syms + r_sym * o->syment;
            u16 st_shndx = rd16(sy + 14);
            /* a weak reference does not pull archive members */
            if (st_shndx == 0 && (sy[12] >> 4) != 2) {
                const char *nm = o->strtab + rd32(sy + 0);
                if (*nm) add_undef_sym32(nm);
            }
        }
    }
}

/* Put size bytes at the next multiple of al at or after *vma */
static int place386(u32 *vma, u32 al, u32 size, u32 *at) {
    u32 v = 0;
    if (al <= MAX_VMA) v = (*vma + al - 1u) & ~(al - 1u);
    if (al > MAX_VMA || size > MAX_VMA || v > MAX_VMA - size) {
        tl_puts("tlink86: .386 image too large\n");
        return -1;
    }
    *at = v;
    *vma = v + size;
    return 0;
}

static int link_cpm386(const char *out_name, char **mod_list, int n_mods, u32 min_kb_opt) {
    elf386_obj_t *objs = (elf386_obj_t *)tl_alloc(MAX_386_OBJS * (u32)sizeof(elf386_obj_t));
    int n_objs = 0;
    g_syms32  = (sym32_t *)tl_alloc(MAX_SYMS32 * (u32)sizeof(sym32_t));
    g_nsyms32 = 0;
    g_sym32_full = 0;

    const u8 **ar_bufs = (const u8 **)tl_alloc((u32)(n_mods > 0 ? n_mods : 1) * (u32)sizeof(const u8 *));
    u32 *ar_lens = (u32 *)tl_alloc((u32)(n_mods > 0 ? n_mods : 1) * (u32)sizeof(u32));
    const char **ar_names = (const char **)tl_alloc((u32)(n_mods > 0 ? n_mods : 1) * (u32)sizeof(const char *));
    int n_ars = 0;
    u32 n_ar_mems_est = 0;

    /* Load all non-archive .o files and collect archive buffers */
    for (int m = 0; m < n_mods; m++) {
        char path[512];
        u32 ml = tl_strlen(mod_list[m]);
        int has_dot = 0;
        for (u32 k = 0; k < ml; k++) if (mod_list[m][k] == '.') has_dot = 1;
        if (g_inc_dir[0]) {
            u32 dl = tl_strlen(g_inc_dir);
            if (dl + 1u + ml + 3u >= sizeof(path)) return 1;
            tl_memcpy(path, g_inc_dir, dl);
            path[dl] = '/';
            tl_memcpy(path + dl + 1, mod_list[m], ml);
            if (!has_dot) { path[dl+1+ml] = '.'; path[dl+2+ml] = 'o'; path[dl+3+ml] = 0; }
            else path[dl+1+ml] = 0;
        } else {
            if (ml + 3u >= sizeof(path)) return 1;
            tl_memcpy(path, mod_list[m], ml);
            if (!has_dot) { path[ml] = '.'; path[ml+1] = 'o'; path[ml+2] = 0; }
            else path[ml] = 0;
        }
        u32 flen = 0;
        u8 *fbuf = tl_read_file(path, &flen);
        if (!fbuf) {
            tl_puts("tlink86: cannot open ");
            tl_puts(path);
            tl_puts("\n");
            return 1;
        }
        if (is_ar_magic(fbuf, flen)) {
            u32 pos = 8u;
            while (pos + 60u <= flen) {
                const u8 *hdr = fbuf + pos;
                if (hdr[0] == 0) break; /* CP/M 128-byte trailing NUL padding */
                if (hdr[58] != '`' || hdr[59] != '\n') {
                    tl_puts("tlink86: corrupt archive header: ");
                    tl_puts(path);
                    tl_puts("\n");
                    return 1;
                }
                u32 msize = parse_ar_size(hdr + 48);
                if (msize > flen - pos - 60u) {
                    tl_puts("tlink86: truncated archive: ");
                    tl_puts(path);
                    tl_puts("\n");
                    return 1;
                }
                n_ar_mems_est++;
                pos += 60u + ((msize + 1u) & ~1u);
            }
            ar_bufs[n_ars] = fbuf;
            ar_lens[n_ars] = flen;
            ar_names[n_ars] = tl_strdup(path);
            n_ars++;
            continue;
        }
        if (!is_elf32_rel(fbuf, flen)) {
            tl_puts("tlink86: .386 requires ELF32 i386 .o: ");
            tl_puts(path);
            tl_puts("\n");
            return 1;
        }
        if (n_objs >= MAX_386_OBJS) {
            tl_puts("tlink86: too many 386 objects\n");
            return 1;
        }
        if (check_elf386(fbuf, flen, path) != 0) return 1;
        init_elf386_obj(&objs[n_objs], fbuf, flen);
        collect_obj386_syms(&objs[n_objs]);
        n_objs++;
    }

    /* Index archive members and run iterative archive resolution */
    if (n_ar_mems_est > 0) {
        ar_mem_t *ar_mems = (ar_mem_t *)tl_alloc(n_ar_mems_est * (u32)sizeof(ar_mem_t));
        u32 n_ar_mems = 0;
        for (int a = 0; a < n_ars; a++) {
            const u8 *fbuf = ar_bufs[a];
            u32 flen = ar_lens[a];
            u32 pos = 8u;
            while (pos + 60u <= flen) {
                const u8 *hdr = fbuf + pos;
                if (hdr[0] == 0) break; /* CP/M 128-byte trailing NUL padding */
                u32 msize = parse_ar_size(hdr + 48);
                const u8 *mdata = fbuf + pos + 60u;
                pos += 60u + ((msize + 1u) & ~1u);
                if (is_ar_special(hdr)) continue;
                if (!is_elf32_rel(mdata, msize)) continue;
                if (check_elf386(mdata, msize, ar_names[a]) != 0) return 1;
                u32 shoff   = rd32(mdata + 32);
                u16 shentsz = rd16(mdata + 46);
                u16 shnum   = rd16(mdata + 48);
                ar_mem_t *am = &ar_mems[n_ar_mems++];
                am->data   = mdata;
                am->len    = msize;
                am->loaded = 0;
                find_elf32_symtab(mdata, shoff, shentsz, shnum,
                                  &am->syms, &am->nsyms, &am->syment, &am->strtab);
            }
        }

        int changed = 1;
        while (changed) {
            changed = 0;
            for (u32 a = 0; a < n_ar_mems; a++) {
                ar_mem_t *am = &ar_mems[a];
                if (am->loaded || !am->syms) continue;
                int needed = 0;
                for (u32 k = 1; k < am->nsyms; k++) {
                    const u8 *sy = am->syms + k * am->syment;
                    u8  bind     = (u8)(sy[12] >> 4);
                    u16 st_shndx = rd16(sy + 14);
                    if ((bind != 1 && bind != 2) || st_shndx == 0) continue;
                    const char *nm = am->strtab + rd32(sy + 0);
                    if (!*nm) continue;
                    sym32_t *gs = find_sym32(nm);
                    if (gs && gs->rank == DEF_NONE) {
                        needed = 1;
                        break;
                    }
                }
                if (needed) {
                    if (n_objs >= MAX_386_OBJS) {
                        tl_puts("tlink86: too many 386 objects\n");
                        return 1;
                    }
                    init_elf386_obj(&objs[n_objs], am->data, am->len);
                    collect_obj386_syms(&objs[n_objs]);
                    n_objs++;
                    am->loaded = 1;
                    changed = 1;
                }
            }
        }
    }

    if (g_sym32_full) return 1;

    /* Pass 1: assign flat 32-bit VMAs starting at TPA+0x100 */
    u32 vma = 0x00000100u;
    u32 img_end = 0x00000100u;
    u32 bss_start = 0x00000100u;

    for (u8 grp = 1; grp <= 5; grp++) {
        if (grp == 5) {
            img_end = vma;
            vma = (vma + 15u) & ~15u;
            bss_start = vma;
        }
        for (int m = 0; m < n_objs; m++) {
            elf386_obj_t *o = &objs[m];
            for (u16 s = 1; s < o->shnum; s++) {
                if (o->sec_grp[s] != grp) continue;
                const u8 *sh = o->data + o->shoff + (u32)s * o->shentsz;
                u32 sh_size  = rd32(sh + 20);
                u32 sh_align = rd32(sh + 32);
                if (sh_align < 1) sh_align = 1;
                if (place386(&vma, sh_align, sh_size, &o->sec_vma[s]) != 0) return 1;
            }
        }
    }

    /* Pass 2: register defined global/weak symbols */
    g_nsyms32 = 0;
    int dup_err = 0;
    for (int m = 0; m < n_objs; m++) {
        elf386_obj_t *o = &objs[m];
        if (!o->syms) continue;
        for (u32 k = 1; k < o->nsyms; k++) {
            const u8 *sy = o->syms + k * o->syment;
            u32 st_name  = rd32(sy + 0);
            u32 st_val   = rd32(sy + 4);
            u32 st_size  = rd32(sy + 8);
            u8  bind     = (u8)(sy[12] >> 4);
            u16 st_shndx = rd16(sy + 14);
            if (bind != 1 && bind != 2) continue;
            const char *nm = o->strtab + st_name;
            if (!*nm) continue;
            u8 rank = (bind == 2) ? DEF_WEAK : DEF_STRONG;
            int dup = 0;
            if (st_shndx == 0xFFF1) { /* SHN_ABS */
                dup = add_sym32(nm, st_val, rank, 0, 1);
            } else if (st_shndx == 0xFFF2) { /* SHN_COMMON */
                u32 al = (st_val > 1) ? st_val : 4;
                u8 alog = 0;
                while (alog < 31 && (1u << alog) < al) alog++;
                add_sym32(nm, st_size, DEF_COMMON, alog, 0);
            } else if (st_shndx > 0 && st_shndx < o->shnum && o->sec_grp[st_shndx]) {
                /* copies in a COMDAT group (SHF_GROUP) may repeat */
                const u8 *sh = o->data + o->shoff + (u32)st_shndx * o->shentsz;
                if (rd32(sh + 8) & 0x200u) rank = DEF_WEAK;
                dup = add_sym32(nm, o->sec_vma[st_shndx] + st_val, rank, 0, 0);
            }
            if (dup) {
                tl_puts("tlink86: multiple definition of ");
                tl_puts(nm);
                tl_puts("\n");
                dup_err = 1;
            }
        }
    }
    if (dup_err) return 1;

    /* Allocate the COMMON symbols that no strong definition replaced */
    for (u32 i = 0; i < g_nsyms32; i++) {
        sym32_t *c = &g_syms32[i];
        if (c->rank != DEF_COMMON) continue;
        if (place386(&vma, 1u << c->alog, c->val, &c->val) != 0) return 1;
    }

    /* Linker symbols; an object's own strong definition wins */
    u32 end_vma = (vma + 15u) & ~15u;
    add_sym32("__bss_start", bss_start, DEF_STRONG, 0, 0);
    add_sym32("_end", end_vma, DEF_STRONG, 0, 0);
    if (g_sym32_full) return 1;

    u32 img_size = img_end - 0x00000100u;
    u32 out_len  = 32u + img_size;
    u8 *out_buf  = (u8 *)tl_alloc(out_len);

    /* Copy PROGBITS sections (groups 1..4) into output image */
    for (int m = 0; m < n_objs; m++) {
        elf386_obj_t *o = &objs[m];
        for (u16 s = 1; s < o->shnum; s++) {
            if (o->sec_grp[s] < 1 || o->sec_grp[s] > 4) continue;
            const u8 *sh = o->data + o->shoff + (u32)s * o->shentsz;
            u32 sh_off   = rd32(sh + 16);
            u32 sh_size  = rd32(sh + 20);
            tl_memcpy(out_buf + 32u + (o->sec_vma[s] - 0x00000100u), o->data + sh_off, sh_size);
        }
    }

    /* Pass 3: apply SHT_REL 32-bit relocations */
    int undef_err = 0;
    for (int m = 0; m < n_objs; m++) {
        elf386_obj_t *o = &objs[m];
        if (!o->syms) continue;
        for (u16 s = 1; s < o->shnum; s++) {
            const u8 *sh = o->data + o->shoff + (u32)s * o->shentsz;
            if (rd32(sh + 4) != 9) continue; /* SHT_REL */
            u32 sh_off  = rd32(sh + 16);
            u32 sh_size = rd32(sh + 20);
            u32 sh_info = rd32(sh + 28);
            if (sh_info >= o->shnum || o->sec_grp[sh_info] < 1 || o->sec_grp[sh_info] > 4) continue;
            u32 in_vma = o->sec_vma[sh_info];

            for (u32 ro = 0; ro + 8 <= sh_size; ro += 8) {
                u32 r_off  = rd32(o->data + sh_off + ro);
                u32 r_info = rd32(o->data + sh_off + ro + 4);
                u32 r_sym  = r_info >> 8;
                u8  r_type = (u8)(r_info & 0xFF);
                if (r_type == 0) continue; /* R_386_NONE */
                if (r_sym >= o->nsyms) continue;
                const u8 *sy = o->syms + r_sym * o->syment;
                u32 st_name  = rd32(sy + 0);
                u32 st_val   = rd32(sy + 4);
                u16 st_shndx = rd16(sy + 14);
                const char *nm = o->strtab + st_name;

                /* Global and weak symbols resolve through the global table,
                 * even when this object has its own (weak) definition. */
                u8 bind = (u8)(sy[12] >> 4);
                sym32_t *g = 0;
                if (bind == 1 || bind == 2 || st_shndx == 0 || st_shndx == 0xFFF2) {
                    if (*nm) g = find_sym32(nm);
                }
                u32 S = 0;
                if (g && g->rank != DEF_NONE) {
                    S = g->val;
                } else if (st_shndx == 0 || st_shndx == 0xFFF2) {
                    if (bind != 2) { /* an undefined weak symbol is 0 */
                        tl_puts("tlink86: undefined symbol: ");
                        tl_puts(nm);
                        tl_puts("\n");
                        undef_err = 1;
                        continue;
                    }
                } else if (st_shndx == 0xFFF1) {
                    S = st_val;
                } else if (st_shndx < o->shnum && o->sec_grp[st_shndx]) {
                    S = o->sec_vma[st_shndx] + st_val;
                }

                if (r_type != 1 && r_type != 2 && r_type != 4 && r_type != 43) {
                    tl_puts("tlink86: unsupported ELF32 reloc type ");
                    tl_putdec(r_type);
                    tl_puts("\n");
                    return 1;
                }

                u32 P = in_vma + r_off;
                u8 *loc = out_buf + 32u + (P - 0x00000100u);
                u32 A = rd32(loc);
                if (r_type == 1) { /* R_386_32 */
                    wr32(loc, A + S);
                } else if (r_type == 2 || r_type == 4) { /* R_386_PC32 / R_386_PLT32 */
                    wr32(loc, A + S - P);
                } else if (r_type == 43 && r_off >= 2 && loc[-2] == 0xFF && loc[-1] == 0x15) {
                    /* R_386_GOT32X: relax 'call *sym@GOT' (FF 15 disp32) -> '67 E8 rel32' */
                    loc[-2] = 0x67;
                    loc[-1] = 0xE8;
                    wr32(loc, S - (P + 4u));
                } else if (r_type == 43 && r_off >= 2 && loc[-2] == 0xFF && loc[-1] == 0x25) {
                    /* R_386_GOT32X: relax 'jmp *sym@GOT' (FF 25 disp32) -> 'E9 rel32 90' */
                    loc[-2] = 0xE9;
                    wr32(loc - 1, S - (P + 3u));
                    loc[3] = 0x90;
                } else {
                    tl_puts("tlink86: unsupported ELF32 reloc type ");
                    tl_putdec(r_type);
                    tl_puts("\n");
                    return 1;
                }
            }
        }
    }
    if (undef_err) return 1;

    /* Pass 4: write 32-byte CP/M-386 ("M386") header */
    sym32_t *ent = find_sym32("_start");
    u32 entry_vma = (ent && ent->rank != DEF_NONE) ? ent->val : 0x00000100u;
    u32 min_kb = min_kb_opt ? min_kb_opt : ((end_vma + 65536u + 1023u) >> 10);

    wr32(out_buf + 0,  0x3638334Du); /* "M386" */
    out_buf[4] = 1;                  /* version */
    out_buf[5] = 32;                 /* header size */
    wr32(out_buf + 8,  0x00000100u); /* load_off */
    wr32(out_buf + 12, img_size);    /* image_size */
    wr32(out_buf + 16, entry_vma);   /* entry_off */
    wr32(out_buf + 20, min_kb);      /* min_kb */

    if (tl_write_file(out_name, out_buf, out_len) != 0) {
        tl_puts("tlink86: write failed: ");
        tl_puts(out_name);
        tl_puts("\n");
        return 1;
    }

    tl_puts("tlink86: ");
    tl_puts(out_name);
    tl_puts(" (");
    tl_putdec(out_len);
    tl_puts(" bytes, img=0x"); tl_puthex16((u16)img_size);
    tl_puts(", bss="); tl_putdec(end_vma - bss_start);
    tl_puts(", min_kb="); tl_putdec(min_kb);
    tl_puts(")\n");
    return 0;
}

/* ---- Main link driver ---- */
int tlink_main(int argc, char **argv) {
    const char *out_name = 0;
    const char *direct_objs[MAX_MODS];
    int n_direct = 0;
    u32 min_kb_opt = 0;
    int is_386 = 0;

    g_syms   = (sym_t *)tl_alloc(MAX_SYMS * sizeof(sym_t));
    g_relocs = (reloc_t *)tl_alloc(MAX_RELOCS * sizeof(reloc_t));
    g_code   = (u8 *)tl_alloc(MAX_CODE);
    g_data   = (u8 *)tl_alloc(MAX_DATA);
    g_nsyms = g_nrelocs = g_nwilds = g_nmods = 0;
    g_code_len = g_data_len = 0;
    g_has_entry = g_flag_hb = g_flag_8080 = g_is_cmd = 0;
    g_verbose = g_warn_undef = 0;
    g_inc_dir[0] = 0;

    for (int a = 1; a < argc; a++) {
        if (tl_strcasecmp(argv[a], "-v") == 0) g_verbose = 1;
        else if (tl_strcasecmp(argv[a], "-w") == 0) g_warn_undef = 1;
        else if (tl_strcasecmp(argv[a], "-I") == 0 && a + 1 < argc) {
            a++;
            u32 l = tl_strlen(argv[a]);
            if (l >= sizeof(g_inc_dir)) l = sizeof(g_inc_dir) - 1;
            tl_memcpy(g_inc_dir, argv[a], l + 1);
        } else if (tl_strcasecmp(argv[a], "-m") == 0 && a + 1 < argc) {
            a++;
            u32 v = 0;
            for (const char *p = argv[a]; *p >= '0' && *p <= '9'; p++) v = v * 10u + (u32)(*p - '0');
            min_kb_opt = v;
        } else if (tl_strcasecmp(argv[a], "-o") == 0 && a + 1 < argc) {
            out_name = argv[++a];
        } else if (!out_name) {
            out_name = argv[a];
        } else if (n_direct < MAX_MODS) {
            direct_objs[n_direct++] = argv[a];
        }
    }

    if (!out_name) {
        tl_puts("Usage: tlink86 [-v] [-w] [-I dir] [-m kb] <output.SYS|CMD|386>\n");
        tl_puts("       tlink86 [-v] [-w] [-m kb] -o <output.SYS|CMD|386> <mod1> [mod2 ...]\n");
        return 1;
    }

    /* Split stem and extension */
    char stem[256];
    u32 ol = tl_strlen(out_name);
    if (ol >= sizeof(stem) - 8) return 1;
    tl_memcpy(stem, out_name, ol + 1);
    char *dot = 0;
    for (char *p = stem; *p; p++) if (*p == '.') dot = p;
    if (dot) {
        if (tl_strcasecmp(dot, ".CMD") == 0) g_is_cmd = 1;
        else if (tl_strcasecmp(dot, ".386") == 0) is_386 = 1;
        *dot = 0;
    } else {
        g_is_cmd = 1;
    }

    /* Build module list from direct args or <stem>.GEN */
    char *mod_list[MAX_MODS];
    int n_mod_list = 0;

    if (n_direct > 0) {
        for (int i = 0; i < n_direct; i++) mod_list[n_mod_list++] = tl_strdup(direct_objs[i]);
    } else {
        char gen_path[272];
        u32 sl = tl_strlen(stem);
        tl_memcpy(gen_path, stem, sl);
        tl_memcpy(gen_path + sl, ".GEN", 5);
        u32 glen = 0;
        u8 *gbuf = tl_read_file(gen_path, &glen);
        if (!gbuf) {
            tl_puts("tlink86: cannot open ");
            tl_puts(gen_path);
            tl_puts("\n");
            return 1;
        }
        u32 i = 0;
        while (i < glen && gbuf[i] != 0 && gbuf[i] != 0x1A) {
            char line[256];
            u32 ll = 0;
            while (i < glen && gbuf[i] != '\n' && gbuf[i] != 0 && gbuf[i] != 0x1A) {
                if (gbuf[i] != '\r' && ll < 255) line[ll++] = (char)gbuf[i];
                i++;
            }
            if (i < glen && gbuf[i] == '\n') i++;
            line[ll] = 0;
            for (u32 k = 0; k < ll; k++) if (line[k] == ';') { line[k] = 0; break; }
            const char *p = line;
            while (*p) {
                while (is_space(*p) || *p == ',') p++;
                if (!*p) break;
                char tok[64];
                u32 tl = 0;
                while (*p && !is_space(*p) && *p != ',' && tl < 63) tok[tl++] = *p++;
                tok[tl] = 0;
                if (tl > 0 && n_mod_list < MAX_MODS) {
                    mod_list[n_mod_list++] = tl_strdup(tok);
                }
            }
        }
    }

    if (is_386) {
        return link_cpm386(out_name, mod_list, n_mod_list, min_kb_opt);
    }

    /* Reserve 4-byte entry stub for .SYS (we'll check after loading if HB or entry==0) */
    /* First pass: reserve 0 for .CMD, 4 for .SYS? Better: check if first module has HB! */
    /* Actually, load into temp or peek: if !.CMD, check if any module sets HB! */
    /* Cleanest: for .SYS, check if first object has F7 "HB" before setting initial g_code_len! */
    int use_stub = 0;
    if (!g_is_cmd && n_mod_list > 0) {
        /* Peek first module for F7 "HB" */
        char peekp[300];
        u32 pl = 0;
        u32 ml = tl_strlen(mod_list[0]);
        int has_d = 0;
        for (u32 k = 0; k < ml; k++) if (mod_list[0][k] == '.') has_d = 1;
        if (g_inc_dir[0]) {
            u32 dl = tl_strlen(g_inc_dir);
            tl_memcpy(peekp, g_inc_dir, dl); peekp[dl] = '/';
            tl_memcpy(peekp + dl + 1, mod_list[0], ml);
            if (!has_d) { peekp[dl+1+ml]='.'; peekp[dl+2+ml]='O'; peekp[dl+3+ml]=0; }
            else peekp[dl+1+ml]=0;
        } else {
            tl_memcpy(peekp, mod_list[0], ml);
            if (!has_d) { peekp[ml]='.'; peekp[ml+1]='O'; peekp[ml+2]=0; }
            else peekp[ml]=0;
        }
        u8 *pb = tl_read_file(peekp, &pl);
        if (pb && pl >= 4 && pb[0] == 0xF7 && pb[1] == 'H' && pb[2] == 'B' && pb[3] == 0) {
            g_flag_hb = 1;
        } else {
            use_stub = 1;
            g_code_len = 4; /* reserve 4-byte JMP entry; NOP */
        }
    }

    /* For .CMD, Data offsets start at 0x0100 (256-byte CP/M-86 basepage) */
    if (g_is_cmd) {
        g_data_len = 0x0100u;
    }

    /* Load all modules */
    for (int m = 0; m < n_mod_list; m++) {
        if (load_object_file(mod_list[m]) != 0) return 1;
    }

    /* Word-align final Code and Data lengths */
    u32 code_final = (g_code_len + 1u) & ~1u;
    u32 data_final = (g_data_len + 1u) & ~1u;

    /* Synthesize TLINK special symbols (paragraph-aligned EndCode / EndData) */
    add_pub_sym("EndCode", SEG_ABS, (u16)((code_final + 15u) & ~15u));
    add_pub_sym("EndData", SEG_ABS, (u16)((data_final + 15u) & ~15u));
    add_pub_sym("Mod8080", SEG_ABS, g_flag_8080 ? 0xFFFFu : 0x0000u);

    /* Fill 4-byte entry stub for .SYS */
    if (use_stub) {
        u16 ent = 0;
        if (g_has_entry && g_entry_mod_idx < MAX_MODS) {
            ent = (u16)(g_mod_code_base[g_entry_mod_idx] + g_entry_off);
        }
        g_code[0] = 0xE9; /* JMP rel16 */
        wr16(g_code + 1, (u16)(ent - 3u));
        g_code[3] = 0x90; /* NOP */
    }

    /* Apply all relocations */
    sym_t *sym_und_code = find_sym("UndCode");
    sym_t *sym_und_data = find_sym("UndData");
    for (u32 r = 0; r < g_nrelocs; r++) {
        reloc_t *rl = &g_relocs[r];
        u16 target = 0;
        if (rl->tgt_kind == SEG_CODE || rl->tgt_kind == SEG_DATA) {
            target = rl->tgt_base;
        } else if (rl->tgt_kind == SEG_EXT && rl->tgt_sym) {
            sym_t *sy = find_sym(rl->tgt_sym);
            if (sy) {
                target = sy->val;
            } else {
                if (rl->kind == REL_PC8 || rl->kind == REL_PC16) {
                    target = sym_und_code ? sym_und_code->val : 0;
                } else {
                    target = sym_und_data ? sym_und_data->val : 0;
                }
                if (g_warn_undef) {
                    tl_puts("  [warn] undef: ");
                    tl_puts(rl->tgt_sym);
                    tl_puts("\n");
                }
            }
        }
        u8 *buf = (rl->in_seg == SEG_CODE) ? g_code : g_data;
        if (rl->kind == REL_ABS8) {
            buf[rl->off] = (u8)((buf[rl->off] + target) & 0xFF);
        } else if (rl->kind == REL_ABS16) {
            wr16(buf + rl->off, (u16)(rd16(buf + rl->off) + target));
        } else if (rl->kind == REL_PC8) {
            u16 v = (u16)(target + (u8)buf[rl->off] - (rl->off + 1u));
            buf[rl->off] = (u8)(v & 0xFF);
        } else if (rl->kind == REL_PC16) {
            u16 v = (u16)(target + rd16(buf + rl->off) - (rl->off + 2u));
            wr16(buf + rl->off, v);
        } else if (rl->kind == REL_ABS32) {
            wr32(buf + rl->off, rd32(buf + rl->off) + (u32)target);
        } else if (rl->kind == REL_PC32) {
            wr32(buf + rl->off, rd32(buf + rl->off) + (u32)target - (u32)rl->off);
        }
    }

    /* Apply optional <stem>.PAR patches */
    {
        char par_path[272];
        u32 sl = tl_strlen(stem);
        tl_memcpy(par_path, stem, sl);
        tl_memcpy(par_path + sl, ".PAR", 5);
        if (apply_par_file(par_path) != 0) return 1;
    }

    /* Emit output file (.CMD or .SYS) */
    u32 out_len = 0;
    u8 *out_buf = 0;

    if (g_is_cmd && !g_flag_hb) {
        u16 cparas = (u16)((code_final + 15u) >> 4);
        int has_data = (data_final > 0x0100u);
        u16 dparas = has_data ? (u16)((data_final + 15u) >> 4) : 0;
        u32 raw = 128u + ((u32)cparas << 4) + ((u32)dparas << 4);
        out_len = (raw + 127u) & ~127u;
        out_buf = (u8 *)tl_alloc(out_len);

        /* CP/M-86 128-byte .CMD header */
        out_buf[0] = 0x01; /* Code group */
        wr16(out_buf + 1, cparas);
        wr16(out_buf + 5, cparas);
        if (has_data) {
            out_buf[9] = 0x02; /* Data group */
            wr16(out_buf + 10, dparas);
            wr16(out_buf + 14, dparas);
        }
        tl_memcpy(out_buf + 128u, g_code, code_final);
        if (has_data) {
            /* g_data[0..0xFF] is already zeroed basepage, g_data[0x100..] is Data */
            tl_memcpy(out_buf + 128u + ((u32)cparas << 4), g_data, data_final);
        }
    } else {
        /* .SYS or HB raw binary */
        u32 cpad = (data_final > 0) ? ((code_final + 15u) & ~15u) : code_final;
        u32 raw  = cpad + data_final;
        out_len  = (raw + 127u) & ~127u;
        out_buf  = (u8 *)tl_alloc(out_len);
        tl_memcpy(out_buf, g_code, code_final);
        if (data_final > 0) {
            tl_memcpy(out_buf + cpad, g_data, data_final);
        }
    }

    if (tl_write_file(out_name, out_buf, out_len) != 0) {
        tl_puts("tlink86: write failed: ");
        tl_puts(out_name);
        tl_puts("\n");
        return 1;
    }

    tl_puts("tlink86: ");
    tl_puts(out_name);
    tl_puts(" (");
    tl_putdec(out_len);
    tl_puts(" bytes, code=0x"); tl_puthex16((u16)code_final);
    tl_puts(", data=0x"); tl_puthex16((u16)(g_is_cmd ? (data_final > 0x100u ? data_final - 0x100u : 0) : data_final));
    tl_puts(")\n");
    return 0;
}
