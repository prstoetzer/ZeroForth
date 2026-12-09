// SPDX-License-Identifier: MIT
#include "screen.h"

#include <stdio.h>
#include <string.h>

const Theme zf_theme = {
    .bg = TERM_DEFAULT_BG,
    .fg = TERM_DEFAULT_FG,
    .dim = 0x6B7785,
    .accent = 0xFFAF00,
    .title_bg = 0x1F3A5F,
    .title_fg = 0xFFFFFF,
    .status_bg = 0x172430,
    .status_fg = 0xAFC2D6,
    .sel_bg = 0x2C4F7C,
    .cursor = 0xFFAF00,
    .error = 0xFF6B6B,
    .ok = 0x5FD75F,
    .warn = 0xFFD166,
    .comment = 0x7F9F7F,
    .string = 0xE6A86B,
    .number = 0xB5E48C,
    .control = 0x6FC3FF,
    .defining = 0xE493FF,
    .name = 0xFFE066,
    .gutter = 0x55616E,
    .gutter_bg = 0x0F151C,
};

void scr_fill(uint16_t *fb, int x, int y, int w, int h, uint32_t rgb) {
    uint16_t c = rgb565(rgb);
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    for (int r = 0; r < h; r++) {
        uint16_t *p = fb + (y + r) * SCREEN_W + x;
        for (int i = 0; i < w; i++) p[i] = c;
    }
}

void scr_glyph(uint16_t *fb, int x, int y, const Font *f, uint32_t cp, uint16_t fg, int bg565, int attr) {
    const uint16_t *rows = font_glyph(f, cp);
    bool inv = attr & 4;
    uint16_t cfg = fg, cbg = bg565 < 0 ? 0 : (uint16_t)bg565;
    if (inv) {
        uint16_t t = cfg;
        cfg = cbg;
        cbg = t;
    }
    for (int r = 0; r < f->h; r++) {
        int yy = y + r;
        if (yy < 0 || yy >= SCREEN_H) continue;
        uint16_t bits = rows[r];
        if ((attr & 2) && r == f->h - 1) bits = 0xFFFF;
        if ((attr & 1) && f->w > 5) bits |= bits >> 1;  // bold
        uint16_t *p = fb + yy * SCREEN_W;
        for (int c = 0; c < f->w; c++) {
            int xx = x + c;
            if (xx < 0 || xx >= SCREEN_W) continue;
            bool on = bits & (0x8000u >> c);
            if (on)
                p[xx] = cfg;
            else if (bg565 >= 0 || inv)
                p[xx] = cbg;
        }
    }
}

int scr_utf8_len(const char *s, int n) {
    int k = 0;
    for (int i = 0; i < n; i++)
        if (((unsigned char)s[i] & 0xC0) != 0x80) k++;
    return k;
}

int scr_text(uint16_t *fb, int x, int y, const Font *f, const char *s, int n, uint32_t fg, int64_t bg, int max_x) {
    Utf8 u = {0};
    uint16_t f565 = rgb565(fg);
    int b565 = bg < 0 ? -1 : rgb565((uint32_t)bg);
    for (int i = 0; i < n; i++) {
        uint32_t cps[2];
        int k = utf8_feed(&u, (uint8_t)s[i], cps);
        for (int j = 0; j < k; j++) {
            if (x + f->w > max_x) return x;
            scr_glyph(fb, x, y, f, cps[j] < 32 ? ' ' : cps[j], f565, b565, 0);
            x += f->w;
        }
    }
    return x;
}

// Draws the terminal: the last `height / f->h` screen rows (or fewer when
// rows_from_bottom > 0, for the split view).
void scr_render_term(uint16_t *fb, int y0, int height, const Font *f, int rows_from_bottom, bool cursor_visible) {
    Term *t = &zf_term;
    pthread_mutex_lock(&t->lock);
    int rows = t->rows;
    int first = 0, n = rows;
    if (rows_from_bottom > 0 && rows_from_bottom < rows) {
        // Split view: show the rows around the cursor at the bottom.
        int last = t->cy;
        first = last - rows_from_bottom + 1;
        if (first < 0) first = 0;
        n = rows_from_bottom;
    }
    int maxrows = height / f->h;
    if (n > maxrows) {
        first += n - maxrows;
        n = maxrows;
    }
    scr_fill(fb, 0, y0, SCREEN_W, height, TERM_DEFAULT_BG);
    int ytop = y0 + (height - n * f->h);
    if (rows_from_bottom <= 0) ytop = y0;
    for (int r = 0; r < n; r++) {
        long abs_line = t->top + first + r - t->view;
        if (abs_line < term_oldest()) continue;
        Cell *line = term_line(abs_line);
        int y = ytop + r * f->h;
        for (int c = 0; c < t->cols && c * f->w < SCREEN_W; c++) {
            Cell *ce = &line[c];
            scr_glyph(fb, c * f->w, y, f, ce->cp ? ce->cp : ' ', ce->fg, ce->bg, ce->attr);
        }
    }
    if (cursor_visible && t->view == 0) {
        int cy = t->cy - first;
        int cx = t->cx >= t->cols ? t->cols - 1 : t->cx;
        if (cy >= 0 && cy < n) {
            int x = cx * f->w, y = ytop + cy * f->h;
            Cell *ce = &term_line(t->top + t->cy)[cx];
            scr_glyph(fb, x, y, f, ce->cp ? ce->cp : ' ', rgb565(TERM_DEFAULT_BG), rgb565(zf_theme.cursor), 0);
        }
    }
    if (t->view) {
        // Scrollback indicator.
        char buf[32];
        int len = snprintf(buf, sizeof buf, " -%ld ", t->view);
        const Font *sf = &zf_fonts[0];
        scr_text(fb, SCREEN_W - len * sf->w - 2, y0 + 1, sf, buf, len, 0x000000, zf_theme.warn, SCREEN_W);
    }
    pthread_mutex_unlock(&t->lock);
}
