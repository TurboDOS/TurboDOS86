#include "termgfx.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct dynbuf {
    char *data;
    size_t len;
    size_t cap;
};

static int dynbuf_write(void *ctx, const char *data, size_t len)
{
    struct dynbuf *b = ctx;
    if (b->len + len + 1 > b->cap) {
        size_t ncap = b->cap ? b->cap * 2u : 4096u;
        while (ncap < b->len + len + 1) {
            ncap *= 2u;
        }
        char *nb = realloc(b->data, ncap);
        if (!nb) {
            return -1;
        }
        b->data = nb;
        b->cap = ncap;
    }
    memcpy(b->data + b->len, data, len);
    b->len += len;
    b->data[b->len] = '\0';
    return 0;
}

static void dynbuf_free(struct dynbuf *b)
{
    free(b->data);
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
}

static int feed_str(struct termgfx_probe *p, const char *s)
{
    int rc = 0;
    for (size_t i = 0; s[i] != '\0'; i++) {
        rc = termgfx_probe_feed(p, (uint8_t)s[i]);
    }
    return rc;
}

static void test_probe_kitty_and_da1(void)
{
    struct termgfx_probe p;

    /* Kitty + DA1 without param 4 */
    termgfx_probe_init(&p);
    assert(feed_str(&p, "\x1b_Gi=31;OK\x1b\\") == 0);
    assert(p.done == 0);
    assert(p.caps.has_kitty == 1);
    assert(feed_str(&p, "\x1b[?62;1;2;6;22c") == 1);
    assert(p.done == 1);
    assert(p.caps.has_kitty == 1);
    assert(p.caps.has_sixel == 0);
    assert(p.caps.mode == GFX_KITTY);

    /* Kitty + DA1 with param 4 */
    termgfx_probe_init(&p);
    assert(feed_str(&p, "\x1b_Gi=31;OK\x1b\\") == 0);
    assert(feed_str(&p, "\x1b[?64;1;4;6;22c") == 1);
    assert(p.done == 1);
    assert(p.caps.has_kitty == 1);
    assert(p.caps.has_sixel == 1);
    assert(p.caps.mode == GFX_KITTY);
}

static void test_probe_windows_terminal_sixel(void)
{
    struct termgfx_probe p;
    termgfx_probe_init(&p);
    const char *wt = "\x1bP>|Windows Terminal 1.22\x1b\\"
                     "\x1b[?61;4;6;7;14;21;22;23;24;28;32;42c";
    assert(feed_str(&p, wt) == 1);
    assert(p.done == 1);
    assert(p.caps.has_kitty == 0);
    assert(p.caps.has_sixel == 1);
    assert(p.caps.mode == GFX_SIXEL);
    assert(strcmp(p.caps.xtversion, "Windows Terminal 1.22") == 0);
}

static void test_probe_no_false_sixel_on_40_or_14(void)
{
    struct termgfx_probe p;
    termgfx_probe_init(&p);
    assert(feed_str(&p, "\x1b[?62;14;40;41;44;104c") == 1);
    assert(p.done == 1);
    assert(p.caps.has_sixel == 0);
    assert(p.caps.mode == GFX_HALFBLOCK);

    /* Also check param 4 at end, start, or alone */
    termgfx_probe_init(&p);
    assert(feed_str(&p, "\x1b[?62;14;4c") == 1);
    assert(p.caps.has_sixel == 1);
    assert(p.caps.mode == GFX_SIXEL);

    termgfx_probe_init(&p);
    assert(feed_str(&p, "\x1b[?4;14c") == 1);
    assert(p.caps.has_sixel == 1);

    termgfx_probe_init(&p);
    assert(feed_str(&p, "\x1b[?4c") == 1);
    assert(p.caps.has_sixel == 1);
}

static void test_probe_plain_ansi_and_da2_ignored(void)
{
    struct termgfx_probe p;
    termgfx_probe_init(&p);
    /* DA2 (starts with >) must NOT finish the probe. */
    assert(feed_str(&p, "\x1b[>0;10;1c") == 0);
    assert(p.done == 0);
    /* Plain ANSI DA1 without Sixel finishes with GFX_HALFBLOCK. */
    assert(feed_str(&p, "\x1b[?1;2c") == 1);
    assert(p.done == 1);
    assert(p.caps.has_kitty == 0);
    assert(p.caps.has_sixel == 0);
    assert(p.caps.mode == GFX_HALFBLOCK);
}

static void test_probe_xtversion_and_byte_by_byte(void)
{
    struct termgfx_probe p;
    termgfx_probe_init(&p);

    const char *reply = "\x1b_Gi=31;OK\x1b\\"
                        "\x1bP>|kitty(0.35.2)\x1b\\"
                        "\x1b[?62;c";
    size_t n = strlen(reply);
    for (size_t i = 0; i < n; i++) {
        int rc = termgfx_probe_feed(&p, (uint8_t)reply[i]);
        if (i + 1 < n) {
            assert(rc == 0);
            assert(p.done == 0);
        } else {
            assert(rc == 1);
            assert(p.done == 1);
        }
    }
    assert(p.caps.has_kitty == 1);
    assert(p.caps.has_sixel == 0);
    assert(p.caps.mode == GFX_KITTY);
    assert(strcmp(p.caps.xtversion, "kitty(0.35.2)") == 0);
}

static void test_probe_malformed_and_oversized_garbage(void)
{
    struct termgfx_probe p;
    termgfx_probe_init(&p);

    /* Oversized XTVERSION (> 64 bytes and > 128 byte internal buf) */
    assert(feed_str(&p, "\x1bP>|") == 0);
    for (int i = 0; i < 500; i++) {
        assert(termgfx_probe_feed(&p, (uint8_t)('A' + (i % 26))) == 0);
    }
    assert(feed_str(&p, "\x1b\\") == 0);
    assert(strlen(p.caps.xtversion) == 63);
    assert(p.caps.xtversion[63] == '\0');

    /* Oversized APC garbage must not trigger kitty or overflow */
    assert(feed_str(&p, "\x1b_Gi=31;OK") == 0);
    for (int i = 0; i < 500; i++) {
        assert(termgfx_probe_feed(&p, 'X') == 0);
    }
    assert(feed_str(&p, "\x1b\\") == 0);
    assert(p.caps.has_kitty == 0);

    /* Kitty error reply must not trigger has_kitty */
    assert(feed_str(&p, "\x1b_Gi=31;ENOENT:bad\x1b\\") == 0);
    assert(p.caps.has_kitty == 0);

    /* Oversized CSI garbage followed by valid DA1 */
    assert(feed_str(&p, "\x1b[?9999999999999999999999;") == 0);
    for (int i = 0; i < 500; i++) {
        assert(feed_str(&p, "99;") == 0);
    }
    assert(feed_str(&p, "4c") == 1);
    assert(p.done == 1);
    assert(p.caps.has_sixel == 1);
    assert(p.caps.mode == GFX_SIXEL);
}

static void test_probe_empty_timeout_fallback(void)
{
    struct termgfx_probe p;
    termgfx_probe_init(&p);
    assert(p.done == 0);
    assert(p.caps.has_kitty == 0);
    assert(p.caps.has_sixel == 0);
    assert(p.caps.xtversion[0] == '\0');
    assert(p.caps.mode == GFX_ASCII);

    /* Random non-DA1 noise also stays done == 0 and fallback ASCII */
    assert(feed_str(&p, "hello\r\n\x1b[0m") == 0);
    assert(p.done == 0);
    assert(p.caps.mode == GFX_ASCII);
}

static void test_mode_names_and_parse(void)
{
    enum term_gfx m = GFX_ASCII;
    assert(strcmp(termgfx_mode_name(GFX_ASCII), "ascii") == 0);
    assert(strcmp(termgfx_mode_name(GFX_HALFBLOCK), "halfblock") == 0);
    assert(strcmp(termgfx_mode_name(GFX_SIXEL), "sixel") == 0);
    assert(strcmp(termgfx_mode_name(GFX_KITTY), "kitty") == 0);

    assert(termgfx_parse_mode("auto", &m) == 1);
    assert(termgfx_parse_mode("AUTO", &m) == 1);
    assert(termgfx_parse_mode("ascii", &m) == 0 && m == GFX_ASCII);
    assert(termgfx_parse_mode("ansi", &m) == 0 && m == GFX_HALFBLOCK);
    assert(termgfx_parse_mode("halfblock", &m) == 0 && m == GFX_HALFBLOCK);
    assert(termgfx_parse_mode("sixel", &m) == 0 && m == GFX_SIXEL);
    assert(termgfx_parse_mode("Kitty", &m) == 0 && m == GFX_KITTY);
    assert(termgfx_parse_mode("unknown", &m) == -1);
    assert(termgfx_parse_mode(NULL, &m) == -1);
}

static void build_test_rgb(uint8_t *rgb, int w, int h)
{
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint8_t *p = rgb + ((size_t)y * (size_t)w + (size_t)x) * 3u;
            p[0] = (uint8_t)((x * 255) / (w > 1 ? w - 1 : 1));
            p[1] = (uint8_t)((y * 255) / (h > 1 ? h - 1 : 1));
            p[2] = (uint8_t)(((x + y) & 1) ? 200 : 40);
        }
    }
}

static void test_render_halfblock(void)
{
    uint8_t rgb[4 * 5 * 3]; /* odd height 5 to test odd bottom padding too */
    build_test_rgb(rgb, 4, 5);

    struct dynbuf b = { 0 };
    assert(termgfx_render_halfblock(rgb, 4, 5, dynbuf_write, &b) == 0);
    assert(b.len > 0);
    assert(strstr(b.data, "\x1b[38;2;") != NULL);
    assert(strstr(b.data, "\x1b[48;2;") != NULL);
    assert(strstr(b.data, "\xE2\x96\x80") != NULL);
    assert(strstr(b.data, "\x1b[0m\n") != NULL);

    /* Count 3 rows (ceil(5/2) = 3) of "\x1b[0m\n" */
    int rows = 0;
    const char *cur = b.data;
    while ((cur = strstr(cur, "\x1b[0m\n")) != NULL) {
        rows++;
        cur += 5;
    }
    assert(rows == 3);
    dynbuf_free(&b);
}

static void test_render_sixel(void)
{
    /* 12x12 image -> 2 vertical 6-pixel bands, multiple colors -> has $ and - */
    uint8_t rgb[12 * 12 * 3];
    build_test_rgb(rgb, 12, 12);

    struct dynbuf b = { 0 };
    assert(termgfx_render_sixel(rgb, 12, 12, dynbuf_write, &b) == 0);
    assert(b.len > 10);
    assert(strncmp(b.data, "\x1bPq\"1;1;12;12", 13) == 0);
    assert(strcmp(b.data + b.len - 2, "\x1b\\") == 0);
    assert(strchr(b.data, '#') != NULL);
    assert(strchr(b.data, '$') != NULL);
    assert(strchr(b.data, '-') != NULL);
    dynbuf_free(&b);

    /* Also test >64 unique colors (cube fallback) on 16x16 gradient */
    uint8_t big[16 * 16 * 3];
    build_test_rgb(big, 16, 16);
    assert(termgfx_render_sixel(big, 16, 16, dynbuf_write, &b) == 0);
    assert(strncmp(b.data, "\x1bPq\"1;1;16;16", 13) == 0);
    assert(strcmp(b.data + b.len - 2, "\x1b\\") == 0);
    dynbuf_free(&b);
}

static void verify_kitty_frames(const char *s, size_t len, size_t expected_b64)
{
    size_t pos = 0;
    size_t total_b64 = 0;
    int frames = 0;
    int saw_final = 0;

    while (pos < len) {
        assert(!saw_final);
        assert(pos + 3 < len && s[pos] == '\x1b' && s[pos + 1] == '_' &&
               s[pos + 2] == 'G');
        const char *semi = memchr(s + pos, ';', len - pos);
        assert(semi != NULL);
        const char *st = NULL;
        for (size_t k = (size_t)(semi - s) + 1; k + 1 < len; k++) {
            if (s[k] == '\x1b' && s[k + 1] == '\\') {
                st = s + k;
                break;
            }
        }
        assert(st != NULL);

        size_t hdr_len = (size_t)(semi - (s + pos));
        char hdr[128];
        assert(hdr_len < sizeof(hdr));
        memcpy(hdr, s + pos, hdr_len);
        hdr[hdr_len] = '\0';

        if (frames == 0) {
            assert(strstr(hdr, "a=T,f=24,") != NULL);
            assert(strstr(hdr, ",t=d,m=") != NULL);
        }

        size_t payload_len = (size_t)(st - (semi + 1));
        assert(payload_len > 0 && payload_len <= 4096);
        assert(payload_len % 4 == 0);

        if (strstr(hdr, "m=0") != NULL) {
            saw_final = 1;
        } else {
            assert(strstr(hdr, "m=1") != NULL);
            assert(payload_len == 4096);
        }

        total_b64 += payload_len;
        frames++;
        pos = (size_t)(st - s) + 2;
    }

    assert(saw_final == 1);
    assert(total_b64 == expected_b64);
}

static void test_render_kitty(void)
{
    /* Small image: single frame m=0 */
    uint8_t small[4 * 4 * 3];
    build_test_rgb(small, 4, 4);
    struct dynbuf b = { 0 };
    assert(termgfx_render_kitty(small, 4, 4, dynbuf_write, &b) == 0);
    const char *exp_small = "\x1b_Ga=T,f=24,s=4,v=4,t=d,m=0;";
    assert(strncmp(b.data, exp_small, strlen(exp_small)) == 0);
    /* 48 bytes -> 64 base64 chars */
    verify_kitty_frames(b.data, b.len, 64);
    dynbuf_free(&b);

    /* Exact 1-chunk boundary: 32x32x3 = 3072 bytes -> 4096 b64 in 1 frame */
    uint8_t exact[32 * 32 * 3];
    build_test_rgb(exact, 32, 32);
    assert(termgfx_render_kitty(exact, 32, 32, dynbuf_write, &b) == 0);
    const char *exp_exact = "\x1b_Ga=T,f=24,s=32,v=32,t=d,m=0;";
    assert(strncmp(b.data, exp_exact, strlen(exp_exact)) == 0);
    verify_kitty_frames(b.data, b.len, 4096);
    dynbuf_free(&b);

    /* Large image (> 3072 raw bytes): 50x40x3 = 6000 bytes -> 2 frames */
    uint8_t large[50 * 40 * 3];
    build_test_rgb(large, 50, 40);
    assert(termgfx_render_kitty(large, 50, 40, dynbuf_write, &b) == 0);
    const char *exp_large = "\x1b_Ga=T,f=24,s=50,v=40,t=d,m=1;";
    assert(strncmp(b.data, exp_large, strlen(exp_large)) == 0);
    /* 6000 bytes -> 8000 base64 chars (4096 + 3904) */
    verify_kitty_frames(b.data, b.len, 8000);
    dynbuf_free(&b);
}

int main(void)
{
    test_probe_kitty_and_da1();
    test_probe_windows_terminal_sixel();
    test_probe_no_false_sixel_on_40_or_14();
    test_probe_plain_ansi_and_da2_ignored();
    test_probe_xtversion_and_byte_by_byte();
    test_probe_malformed_and_oversized_garbage();
    test_probe_empty_timeout_fallback();
    test_mode_names_and_parse();
    test_render_halfblock();
    test_render_sixel();
    test_render_kitty();

    printf("ALL termgfx tests passed!\n");
    return 0;
}
