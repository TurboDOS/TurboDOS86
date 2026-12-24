#include "termgfx.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

enum probe_state {
    PS_GROUND = 0,
    PS_ESC,
    PS_CSI,
    PS_APC,
    PS_APC_ESC,
    PS_DCS,
    PS_DCS_ESC
};

static void probe_update_mode(struct term_caps *caps)
{
    if (caps->has_kitty) {
        caps->mode = GFX_KITTY;
    } else if (caps->has_sixel) {
        caps->mode = GFX_SIXEL;
    } else {
        caps->mode = GFX_HALFBLOCK;
    }
}

void termgfx_probe_init(struct termgfx_probe *st)
{
    if (!st) {
        return;
    }
    memset(st, 0, sizeof(*st));
    st->caps.mode = GFX_ASCII;
    st->state = PS_GROUND;
}

static void probe_handle_apc(struct termgfx_probe *st)
{
    if (st->buf_overflow) {
        return;
    }
    st->buf[st->buf_len] = '\0';
    if (strcmp(st->buf, "Gi=31;OK") == 0) {
        st->caps.has_kitty = 1;
        st->caps.mode = GFX_KITTY;
    }
}

static void probe_handle_dcs(struct termgfx_probe *st)
{
    /* XTVERSION reply is ">|<version>", even if truncated past buf capacity. */
    if (st->buf_len >= 2 && st->buf[0] == '>' && st->buf[1] == '|') {
        size_t avail = st->buf_len - 2;
        size_t max_copy = sizeof(st->caps.xtversion) - 1;
        size_t out_len = 0;
        for (size_t i = 0; i < avail && out_len < max_copy; i++) {
            unsigned char ch = (unsigned char)st->buf[2 + i];
            if (ch >= 0x20 && ch < 0x7f) {
                st->caps.xtversion[out_len++] = (char)ch;
            }
        }
        st->caps.xtversion[out_len] = '\0';
    }
}

static void probe_enter_esc(struct termgfx_probe *st, uint8_t byte)
{
    switch (byte) {
    case '[':
        st->state = PS_CSI;
        st->csi_is_da1 = 0;
        st->csi_first = 1;
        st->csi_in_num = 0;
        st->csi_cur_param = 0;
        st->csi_has_sixel = 0;
        break;
    case '_':
        st->state = PS_APC;
        st->buf_len = 0;
        st->buf_overflow = 0;
        break;
    case 'P':
        st->state = PS_DCS;
        st->buf_len = 0;
        st->buf_overflow = 0;
        break;
    case '\x1b':
        st->state = PS_ESC;
        break;
    default:
        st->state = PS_GROUND;
        break;
    }
}

static void probe_feed_csi(struct termgfx_probe *st, uint8_t byte)
{
    if (byte == '\x1b') {
        st->state = PS_ESC;
        return;
    }
    if (byte == 0x18 || byte == 0x1a) {
        st->state = PS_GROUND;
        return;
    }

    if (st->csi_first) {
        st->csi_first = 0;
        if (byte == '?') {
            st->csi_is_da1 = 1;
            return;
        }
        /* Not a DA1 private sequence; fall through to check final byte. */
        st->csi_is_da1 = 0;
    }

    if (byte >= '0' && byte <= '9') {
        if (st->csi_is_da1) {
            st->csi_in_num = 1;
            if (st->csi_cur_param <= 1000000) {
                st->csi_cur_param = st->csi_cur_param * 10 + (byte - '0');
            }
        }
        return;
    }

    if (byte == ';') {
        if (st->csi_is_da1) {
            if (st->csi_in_num && st->csi_cur_param == 4) {
                st->csi_has_sixel = 1;
            }
            st->csi_cur_param = 0;
            st->csi_in_num = 0;
        }
        return;
    }

    if (byte >= 0x40 && byte <= 0x7e) {
        if (st->csi_is_da1 && byte == 'c') {
            if (st->csi_in_num && st->csi_cur_param == 4) {
                st->csi_has_sixel = 1;
            }
            if (st->csi_has_sixel) {
                st->caps.has_sixel = 1;
            }
            probe_update_mode(&st->caps);
            st->done = 1;
        }
        st->state = PS_GROUND;
        return;
    }

    if (byte >= 0x20 && byte <= 0x3f) {
        /* Unexpected parameter/intermediate byte invalidates DA1 match. */
        st->csi_is_da1 = 0;
        return;
    }

    st->state = PS_GROUND;
}

int termgfx_probe_feed(struct termgfx_probe *st, uint8_t byte)
{
    if (!st) {
        return 0;
    }

    switch (st->state) {
    case PS_GROUND:
        if (byte == '\x1b') {
            st->state = PS_ESC;
        }
        break;

    case PS_ESC:
        probe_enter_esc(st, byte);
        break;

    case PS_CSI:
        probe_feed_csi(st, byte);
        break;

    case PS_APC:
        if (byte == '\x1b') {
            st->state = PS_APC_ESC;
        } else if (st->buf_len + 1 < sizeof(st->buf)) {
            st->buf[st->buf_len++] = (char)byte;
        } else {
            st->buf_overflow = 1;
        }
        break;

    case PS_APC_ESC:
        if (byte == '\\') {
            probe_handle_apc(st);
            st->state = PS_GROUND;
        } else {
            probe_enter_esc(st, byte);
        }
        break;

    case PS_DCS:
        if (byte == '\x1b') {
            st->state = PS_DCS_ESC;
        } else if (st->buf_len + 1 < sizeof(st->buf)) {
            st->buf[st->buf_len++] = (char)byte;
        } else {
            st->buf_overflow = 1;
        }
        break;

    case PS_DCS_ESC:
        if (byte == '\\') {
            probe_handle_dcs(st);
            st->state = PS_GROUND;
        } else {
            probe_enter_esc(st, byte);
        }
        break;
    }

    return st->done;
}

const char *termgfx_mode_name(enum term_gfx mode)
{
    switch (mode) {
    case GFX_ASCII:
        return "ascii";
    case GFX_HALFBLOCK:
        return "halfblock";
    case GFX_SIXEL:
        return "sixel";
    case GFX_KITTY:
        return "kitty";
    }
    return "unknown";
}

static int eq_ci(const char *a, const char *b)
{
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

int termgfx_parse_mode(const char *s, enum term_gfx *out)
{
    if (!s) {
        return -1;
    }
    if (eq_ci(s, "auto")) {
        return 1;
    }
    if (eq_ci(s, "ascii")) {
        if (out) {
            *out = GFX_ASCII;
        }
        return 0;
    }
    if (eq_ci(s, "ansi") || eq_ci(s, "halfblock")) {
        if (out) {
            *out = GFX_HALFBLOCK;
        }
        return 0;
    }
    if (eq_ci(s, "sixel")) {
        if (out) {
            *out = GFX_SIXEL;
        }
        return 0;
    }
    if (eq_ci(s, "kitty")) {
        if (out) {
            *out = GFX_KITTY;
        }
        return 0;
    }
    return -1;
}

struct wr_buf {
    termgfx_write_fn wr;
    void *ctx;
    size_t len;
    char data[4096];
};

static int wr_flush(struct wr_buf *b)
{
    if (b->len > 0) {
        if (b->wr(b->ctx, b->data, b->len) < 0) {
            return -1;
        }
        b->len = 0;
    }
    return 0;
}

static int wr_bytes(struct wr_buf *b, const char *s, size_t n)
{
    while (n > 0) {
        size_t avail = sizeof(b->data) - b->len;
        if (avail == 0) {
            if (wr_flush(b) < 0) {
                return -1;
            }
            avail = sizeof(b->data);
        }
        size_t chunk = n < avail ? n : avail;
        memcpy(b->data + b->len, s, chunk);
        b->len += chunk;
        s += chunk;
        n -= chunk;
    }
    return 0;
}

static int wr_str(struct wr_buf *b, const char *s)
{
    return wr_bytes(b, s, strlen(s));
}

static int wr_char(struct wr_buf *b, char c)
{
    return wr_bytes(b, &c, 1);
}

static int validate_fb(const uint8_t *rgb, int w, int h, termgfx_write_fn wr)
{
    if (!rgb || !wr || w <= 0 || h <= 0) {
        return -1;
    }
    if ((size_t)w > SIZE_MAX / (size_t)h / 3u) {
        return -1;
    }
    return 0;
}

int termgfx_render_halfblock(const uint8_t *rgb, int w, int h,
                             termgfx_write_fn wr, void *ctx)
{
    if (validate_fb(rgb, w, h, wr) < 0) {
        return -1;
    }

    struct wr_buf out = { .wr = wr, .ctx = ctx, .len = 0 };
    const size_t stride = (size_t)w * 3u;

    for (int y = 0; y < h; y += 2) {
        const uint8_t *top_row = rgb + (size_t)y * stride;
        const uint8_t *bot_row = (y + 1 < h) ? (top_row + stride) : NULL;

        int have_prev = 0;
        uint8_t prev_tr = 0, prev_tg = 0, prev_tb = 0;
        uint8_t prev_br = 0, prev_bg = 0, prev_bb = 0;

        for (int x = 0; x < w; x++) {
            size_t off = (size_t)x * 3u;
            uint8_t tr = top_row[off + 0];
            uint8_t tg = top_row[off + 1];
            uint8_t tb = top_row[off + 2];
            uint8_t br = bot_row ? bot_row[off + 0] : 0;
            uint8_t bg = bot_row ? bot_row[off + 1] : 0;
            uint8_t bb = bot_row ? bot_row[off + 2] : 0;

            if (!have_prev || tr != prev_tr || tg != prev_tg || tb != prev_tb) {
                char seq[48];
                int n = snprintf(seq, sizeof(seq), "\x1b[38;2;%u;%u;%um",
                                 tr, tg, tb);
                if (n < 0 || wr_bytes(&out, seq, (size_t)n) < 0) {
                    return -1;
                }
                prev_tr = tr;
                prev_tg = tg;
                prev_tb = tb;
            }
            if (!have_prev || br != prev_br || bg != prev_bg || bb != prev_bb) {
                char seq[48];
                int n = snprintf(seq, sizeof(seq), "\x1b[48;2;%u;%u;%um",
                                 br, bg, bb);
                if (n < 0 || wr_bytes(&out, seq, (size_t)n) < 0) {
                    return -1;
                }
                prev_br = br;
                prev_bg = bg;
                prev_bb = bb;
            }
            have_prev = 1;

            /* U+2580 UPPER HALF BLOCK */
            if (wr_bytes(&out, "\xE2\x96\x80", 3) < 0) {
                return -1;
            }
        }
        if (wr_bytes(&out, "\x1b[0m\n", 5) < 0) {
            return -1;
        }
    }

    return wr_flush(&out);
}

struct sixel_pal {
    uint32_t colors[64];
    int count;
    int use_cube;
    uint64_t used_mask;
    int8_t hash[256];
};

static uint8_t cube_index(uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t rq = (uint8_t)((r * 3u + 127u) / 255u);
    uint8_t gq = (uint8_t)((g * 3u + 127u) / 255u);
    uint8_t bq = (uint8_t)((b * 3u + 127u) / 255u);
    return (uint8_t)((rq << 4) | (gq << 2) | bq);
}

static uint8_t sixel_lookup(const struct sixel_pal *pal,
                            uint8_t r, uint8_t g, uint8_t b)
{
    if (pal->use_cube) {
        return cube_index(r, g, b);
    }
    uint32_t key = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
    uint32_t h = ((r * 37u) ^ (g * 73u) ^ (b * 131u)) & 255u;
    while (pal->hash[h] >= 0) {
        int idx = pal->hash[h];
        if (pal->colors[idx] == key) {
            return (uint8_t)idx;
        }
        h = (h + 1u) & 255u;
    }
    return 0;
}

static void sixel_build_palette(struct sixel_pal *pal,
                                const uint8_t *rgb, int w, int h)
{
    memset(pal->hash, -1, sizeof(pal->hash));
    pal->count = 0;
    pal->use_cube = 0;
    pal->used_mask = 0;

    size_t total = (size_t)w * (size_t)h;
    for (size_t i = 0; i < total; i++) {
        const uint8_t *p = rgb + i * 3u;
        uint32_t key = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
        uint32_t slot = ((p[0] * 37u) ^ (p[1] * 73u) ^ (p[2] * 131u)) & 255u;
        while (pal->hash[slot] >= 0) {
            if (pal->colors[pal->hash[slot]] == key) {
                goto found;
            }
            slot = (slot + 1u) & 255u;
        }
        if (pal->count >= 64) {
            pal->use_cube = 1;
            break;
        }
        pal->colors[pal->count] = key;
        pal->hash[slot] = (int8_t)pal->count;
        pal->used_mask |= (1ULL << pal->count);
        pal->count++;
    found:
        ;
    }

    if (pal->use_cube) {
        static const uint8_t levels[4] = { 0, 85, 170, 255 };
        pal->count = 64;
        pal->used_mask = 0;
        for (int idx = 0; idx < 64; idx++) {
            uint8_t r = levels[(idx >> 4) & 3];
            uint8_t g = levels[(idx >> 2) & 3];
            uint8_t b = levels[idx & 3];
            pal->colors[idx] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        }
        for (size_t i = 0; i < total; i++) {
            const uint8_t *p = rgb + i * 3u;
            uint8_t idx = cube_index(p[0], p[1], p[2]);
            pal->used_mask |= (1ULL << idx);
        }
    }
}

static int sixel_emit_run(struct wr_buf *out, char ch, int run)
{
    if (run <= 0) {
        return 0;
    }
    if (run >= 4) {
        char seq[32];
        int n = snprintf(seq, sizeof(seq), "!%d%c", run, ch);
        if (n < 0) {
            return -1;
        }
        return wr_bytes(out, seq, (size_t)n);
    }
    for (int i = 0; i < run; i++) {
        if (wr_char(out, ch) < 0) {
            return -1;
        }
    }
    return 0;
}

int termgfx_render_sixel(const uint8_t *rgb, int w, int h,
                         termgfx_write_fn wr, void *ctx)
{
    if (validate_fb(rgb, w, h, wr) < 0) {
        return -1;
    }

    struct sixel_pal pal;
    sixel_build_palette(&pal, rgb, w, h);

    struct wr_buf out = { .wr = wr, .ctx = ctx, .len = 0 };
    char hdr[64];
    int hn = snprintf(hdr, sizeof(hdr), "\x1bPq\"1;1;%d;%d", w, h);
    if (hn < 0 || wr_bytes(&out, hdr, (size_t)hn) < 0) {
        return -1;
    }

    for (int c = 0; c < pal.count; c++) {
        if (!(pal.used_mask & (1ULL << c))) {
            continue;
        }
        uint8_t r = (uint8_t)((pal.colors[c] >> 16) & 0xffu);
        uint8_t g = (uint8_t)((pal.colors[c] >> 8) & 0xffu);
        uint8_t b = (uint8_t)(pal.colors[c] & 0xffu);
        unsigned rp = (r * 100u + 127u) / 255u;
        unsigned gp = (g * 100u + 127u) / 255u;
        unsigned bp = (b * 100u + 127u) / 255u;
        char cdef[48];
        int cn = snprintf(cdef, sizeof(cdef), "#%d;2;%u;%u;%u", c, rp, gp, bp);
        if (cn < 0 || wr_bytes(&out, cdef, (size_t)cn) < 0) {
            return -1;
        }
    }

    const size_t stride = (size_t)w * 3u;
    for (int y = 0; y < h; y += 6) {
        int rows = h - y;
        if (rows > 6) {
            rows = 6;
        }

        uint64_t band_mask = 0;
        for (int dy = 0; dy < rows; dy++) {
            const uint8_t *row = rgb + (size_t)(y + dy) * stride;
            for (int x = 0; x < w; x++) {
                const uint8_t *p = row + (size_t)x * 3u;
                band_mask |= (1ULL << sixel_lookup(&pal, p[0], p[1], p[2]));
            }
        }

        int first_color = 1;
        for (int c = 0; c < pal.count; c++) {
            if (!(band_mask & (1ULL << c))) {
                continue;
            }
            if (!first_color) {
                if (wr_char(&out, '$') < 0) {
                    return -1;
                }
            }
            first_color = 0;

            char csel[16];
            int sn = snprintf(csel, sizeof(csel), "#%d", c);
            if (sn < 0 || wr_bytes(&out, csel, (size_t)sn) < 0) {
                return -1;
            }

            char run_ch = '\0';
            int run_len = 0;
            for (int x = 0; x < w; x++) {
                uint8_t bits = 0;
                for (int dy = 0; dy < rows; dy++) {
                    const uint8_t *p = rgb + (size_t)(y + dy) * stride +
                                       (size_t)x * 3u;
                    if (sixel_lookup(&pal, p[0], p[1], p[2]) == (uint8_t)c) {
                        bits |= (uint8_t)(1u << dy);
                    }
                }
                char ch = (char)(63 + bits);
                if (ch == run_ch) {
                    run_len++;
                } else {
                    if (sixel_emit_run(&out, run_ch, run_len) < 0) {
                        return -1;
                    }
                    run_ch = ch;
                    run_len = 1;
                }
            }
            /* Omit trailing empty '?' columns at end of color pass. */
            if (run_ch != '?' && sixel_emit_run(&out, run_ch, run_len) < 0) {
                return -1;
            }
        }

        if (y + 6 < h) {
            if (wr_char(&out, '-') < 0) {
                return -1;
            }
        }
    }

    if (wr_str(&out, "\x1b\\") < 0) {
        return -1;
    }
    return wr_flush(&out);
}

static size_t base64_encode_chunk(const uint8_t *in, size_t len, char *out)
{
    static const char tbl[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t j = 0;
    size_t i = 0;

    while (i + 3u <= len) {
        uint32_t v = ((uint32_t)in[i] << 16) |
                     ((uint32_t)in[i + 1u] << 8) |
                     (uint32_t)in[i + 2u];
        out[j + 0u] = tbl[(v >> 18) & 0x3fu];
        out[j + 1u] = tbl[(v >> 12) & 0x3fu];
        out[j + 2u] = tbl[(v >> 6) & 0x3fu];
        out[j + 3u] = tbl[v & 0x3fu];
        i += 3u;
        j += 4u;
    }

    if (i < len) {
        size_t rem = len - i;
        uint32_t v = (uint32_t)in[i] << 16;
        if (rem == 2u) {
            v |= (uint32_t)in[i + 1u] << 8;
        }
        out[j + 0u] = tbl[(v >> 18) & 0x3fu];
        out[j + 1u] = tbl[(v >> 12) & 0x3fu];
        out[j + 2u] = (rem == 2u) ? tbl[(v >> 6) & 0x3fu] : '=';
        out[j + 3u] = '=';
        j += 4u;
    }

    return j;
}

int termgfx_render_kitty(const uint8_t *rgb, int w, int h,
                         termgfx_write_fn wr, void *ctx)
{
    if (validate_fb(rgb, w, h, wr) < 0) {
        return -1;
    }

    /* 3072 raw bytes encode to exactly 4096 base64 characters. */
    const size_t max_raw_chunk = 3072u;
    const size_t total = (size_t)w * (size_t)h * 3u;
    struct wr_buf out = { .wr = wr, .ctx = ctx, .len = 0 };
    char b64[4096];

    size_t off = 0;
    int first = 1;
    while (off < total) {
        size_t rem = total - off;
        size_t chunk = rem > max_raw_chunk ? max_raw_chunk : rem;
        int more = (off + chunk < total) ? 1 : 0;

        char hdr[96];
        int hn;
        if (first) {
            hn = snprintf(hdr, sizeof(hdr),
                          "\x1b_Ga=T,f=24,s=%d,v=%d,t=d,m=%d;", w, h, more);
            first = 0;
        } else {
            hn = snprintf(hdr, sizeof(hdr), "\x1b_Gm=%d;", more);
        }
        if (hn < 0 || wr_bytes(&out, hdr, (size_t)hn) < 0) {
            return -1;
        }

        size_t b64_len = base64_encode_chunk(rgb + off, chunk, b64);
        if (wr_bytes(&out, b64, b64_len) < 0 ||
            wr_str(&out, "\x1b\\") < 0) {
            return -1;
        }

        off += chunk;
    }

    return wr_flush(&out);
}
