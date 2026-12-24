#ifndef TERMGFX_H
#define TERMGFX_H

#include <stddef.h>
#include <stdint.h>

enum term_gfx {
    GFX_ASCII = 0,
    GFX_HALFBLOCK = 1,
    GFX_SIXEL = 2,
    GFX_KITTY = 3
};

struct term_caps {
    enum term_gfx mode;
    int has_kitty;
    int has_sixel;
    char xtversion[64];
};

#define TERMGFX_PROBE_SEQ \
    "\x1b_Gi=31,s=1,v=1,a=q,t=d,f=24;AAAA\x1b\\\x1b[>0q\x1b[c"

struct termgfx_probe {
    struct term_caps caps;
    int done;
    int state;
    size_t buf_len;
    int buf_overflow;
    int csi_is_da1;
    int csi_first;
    int csi_in_num;
    int csi_cur_param;
    int csi_has_sixel;
    char buf[128];
};

/* Initialize streaming capability probe parser state. */
void termgfx_probe_init(struct termgfx_probe *st);

/* Feed one byte of terminal reply into the probe parser.
 * Returns 1 once DA1 has been received (st->done == 1), 0 otherwise. */
int termgfx_probe_feed(struct termgfx_probe *st, uint8_t byte);

/* Return canonical lowercase name for a graphics mode. */
const char *termgfx_mode_name(enum term_gfx mode);

/* Parse mode string ("auto", "ascii", "ansi", "halfblock", "sixel", "kitty").
 * Case-insensitive.
 * Returns:
 *   0  on explicit mode match (writes *out if out != NULL),
 *   1  when s is "auto" (caller should run probe),
 *  -1  if s is NULL or unrecognized. */
int termgfx_parse_mode(const char *s, enum term_gfx *out);

typedef int (*termgfx_write_fn)(void *ctx, const char *data, size_t len);

/* Render 24-bit RGB framebuffer as Unicode half-blocks with 24-bit SGR color. */
int termgfx_render_halfblock(const uint8_t *rgb, int w, int h,
                             termgfx_write_fn wr, void *ctx);

/* Render 24-bit RGB framebuffer as DEC Sixel graphics. */
int termgfx_render_sixel(const uint8_t *rgb, int w, int h,
                         termgfx_write_fn wr, void *ctx);

/* Render 24-bit RGB framebuffer using the Kitty Graphics Protocol. */
int termgfx_render_kitty(const uint8_t *rgb, int w, int h,
                         termgfx_write_fn wr, void *ctx);

#endif /* TERMGFX_H */
