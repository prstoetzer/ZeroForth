// SPDX-License-Identifier: MIT
#include "fonts.h"

#include <string.h>

#include "fonts_data.h"

const Font zf_fonts[ZF_NFONTS] = {
    {5, 8, (int)(sizeof font_5_8_cps / 2), font_5_8_cps, font_5_8_rows},
    {6, 12, (int)(sizeof font_6_12_cps / 2), font_6_12_cps, font_6_12_rows},
    {8, 16, (int)(sizeof font_8_16_cps / 2), font_8_16_cps, font_8_16_rows},
    {12, 24, (int)(sizeof font_12_24_cps / 2), font_12_24_cps, font_12_24_rows},
};

uint32_t cp437_to_unicode(uint8_t b) { return b ? cp437_map[b] : 0x20; }

static int find(const Font *f, uint32_t cp) {
    int lo = 0, hi = f->n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        uint32_t c = f->cps[mid];
        if (c == cp) return mid;
        if (c < cp)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

bool font_has(const Font *f, uint32_t cp) { return find(f, cp) >= 0; }

// ---------------------------------------------------------------- box drawing
// Segment weights for U+2500..U+257F: up, right, down, left; 0 none, 1 light,
// 2 heavy, 3 double.  Packed as 4 two-bit fields: u | r<<2 | d<<4 | l<<6.
#define B(u, r, d, l) ((u) | ((r) << 2) | ((d) << 4) | ((l) << 6))
static const uint8_t box_tab[128] = {
    B(0, 1, 0, 1), B(0, 2, 0, 2), B(1, 0, 1, 0), B(2, 0, 2, 0),  // 2500 ─ ━ │ ┃
    B(0, 1, 0, 1), B(0, 2, 0, 2), B(1, 0, 1, 0), B(2, 0, 2, 0),  // 2504 dashed -> solid
    B(0, 1, 0, 1), B(0, 2, 0, 2), B(1, 0, 1, 0), B(2, 0, 2, 0),  // 2508
    B(0, 1, 1, 0), B(0, 2, 1, 0), B(0, 1, 2, 0), B(0, 2, 2, 0),  // 250C ┌ ┍ ┎ ┏
    B(0, 0, 1, 1), B(0, 0, 1, 2), B(0, 0, 2, 1), B(0, 0, 2, 2),  // 2510 ┐
    B(1, 1, 0, 0), B(1, 2, 0, 0), B(2, 1, 0, 0), B(2, 2, 0, 0),  // 2514 └
    B(1, 0, 0, 1), B(1, 0, 0, 2), B(2, 0, 0, 1), B(2, 0, 0, 2),  // 2518 ┘
    B(1, 1, 1, 0), B(1, 2, 1, 0), B(2, 1, 1, 0), B(1, 1, 2, 0),  // 251C ├
    B(2, 1, 2, 0), B(2, 2, 1, 0), B(1, 2, 2, 0), B(2, 2, 2, 0),  // 2520
    B(1, 0, 1, 1), B(1, 0, 1, 2), B(2, 0, 1, 1), B(1, 0, 2, 1),  // 2524 ┤
    B(2, 0, 2, 1), B(2, 0, 1, 2), B(1, 0, 2, 2), B(2, 0, 2, 2),  // 2528
    B(0, 1, 1, 1), B(0, 1, 1, 2), B(0, 2, 1, 1), B(0, 2, 1, 2),  // 252C ┬
    B(0, 1, 2, 1), B(0, 1, 2, 2), B(0, 2, 2, 1), B(0, 2, 2, 2),  // 2530
    B(1, 1, 0, 1), B(1, 1, 0, 2), B(1, 2, 0, 1), B(1, 2, 0, 2),  // 2534 ┴
    B(2, 1, 0, 1), B(2, 1, 0, 2), B(2, 2, 0, 1), B(2, 2, 0, 2),  // 2538
    B(1, 1, 1, 1), B(1, 1, 1, 2), B(1, 2, 1, 1), B(1, 2, 1, 2),  // 253C ┼
    B(2, 1, 1, 1), B(1, 1, 2, 1), B(2, 1, 2, 1), B(2, 1, 1, 2),  // 2540
    B(2, 2, 1, 1), B(1, 1, 2, 2), B(1, 2, 2, 1), B(2, 2, 1, 2),  // 2544
    B(1, 2, 2, 2), B(2, 2, 2, 1), B(2, 1, 2, 2), B(2, 2, 2, 2),  // 2548
    B(0, 1, 0, 1), B(0, 2, 0, 2), B(1, 0, 1, 0), B(2, 0, 2, 0),  // 254C dashed
    B(0, 3, 0, 3), B(3, 0, 3, 0), B(0, 3, 1, 0), B(0, 1, 3, 0),  // 2550 ═ ║ ╒ ╓
    B(0, 3, 3, 0), B(0, 0, 1, 3), B(0, 0, 3, 1), B(0, 0, 3, 3),  // 2554 ╔ ╕ ╖ ╗
    B(1, 3, 0, 0), B(3, 1, 0, 0), B(3, 3, 0, 0), B(1, 0, 0, 3),  // 2558 ╘ ╙ ╚ ╛
    B(3, 0, 0, 1), B(3, 0, 0, 3), B(1, 3, 1, 0), B(3, 1, 3, 0),  // 255C ╜ ╝ ╞ ╟
    B(3, 3, 3, 0), B(1, 0, 1, 3), B(3, 0, 3, 1), B(3, 0, 3, 3),  // 2560 ╠ ╡ ╢ ╣
    B(0, 3, 1, 3), B(0, 1, 3, 1), B(0, 3, 3, 3), B(1, 3, 0, 3),  // 2564 ╤ ╥ ╦ ╧
    B(3, 1, 0, 1), B(3, 3, 0, 3), B(1, 3, 1, 3), B(3, 1, 3, 1),  // 2568 ╨ ╩ ╪ ╫
    B(3, 3, 3, 3), B(0, 1, 1, 0), B(0, 0, 1, 1), B(1, 0, 0, 1),  // 256C ╬ ╭ ╮ ╯
    B(1, 1, 0, 0), 0, 0, 0,                                      // 2570 ╰ ╱ ╲ ╳
    B(0, 0, 0, 1), B(1, 0, 0, 0), B(0, 1, 0, 0), B(0, 0, 1, 0),  // 2574 ╴ ╵ ╶ ╷
    B(0, 0, 0, 2), B(2, 0, 0, 0), B(0, 2, 0, 0), B(0, 0, 2, 0),  // 2578
    B(0, 2, 0, 1), B(1, 0, 2, 0), B(0, 1, 0, 2), B(2, 0, 1, 0),  // 257C
};
#undef B

static void hseg(uint16_t *rows, int x0, int x1, int y, int t) {
    for (int r = y; r < y + t; r++)
        for (int x = x0; x <= x1; x++) rows[r] |= (uint16_t)(0x8000u >> x);
}
static void vseg(uint16_t *rows, int y0, int y1, int x, int t) {
    for (int r = y0; r <= y1; r++)
        for (int k = 0; k < t; k++) rows[r] |= (uint16_t)(0x8000u >> (x + k));
}

static bool box_glyph(uint32_t cp, int w, int h, uint16_t *rows) {
    memset(rows, 0, (size_t)h * sizeof *rows);
    if (cp >= 0x2580 && cp <= 0x259F) {
        uint16_t full = (uint16_t)(0xFFFF << (16 - w));
        switch (cp) {
            case 0x2580:  // upper half
                for (int r = 0; r < h / 2; r++) rows[r] = full;
                return true;
            case 0x2584:  // lower half
                for (int r = h / 2; r < h; r++) rows[r] = full;
                return true;
            case 0x2588:
                for (int r = 0; r < h; r++) rows[r] = full;
                return true;
            case 0x258C:  // left half
                for (int r = 0; r < h; r++) rows[r] = (uint16_t)(0xFFFF << (16 - w / 2));
                return true;
            case 0x2590:  // right half
                for (int r = 0; r < h; r++) rows[r] = full & (uint16_t)~(0xFFFF << (16 - w / 2));
                return true;
            case 0x2591:
            case 0x2592:
            case 0x2593:
                for (int r = 0; r < h; r++)
                    for (int x = 0; x < w; x++) {
                        bool on = cp == 0x2591 ? ((x + 2 * r) % 4 == 0)
                                               : cp == 0x2592 ? ((x + r) % 2 == 0) : ((x + 2 * r) % 4 != 0);
                        if (on) rows[r] |= (uint16_t)(0x8000u >> x);
                    }
                return true;
            default:
                if (cp >= 0x2581 && cp <= 0x2587) {  // lower eighths
                    int k = (int)(cp - 0x2580);
                    for (int r = h - h * k / 8; r < h; r++) rows[r] = full;
                    return true;
                }
                if (cp >= 0x2589 && cp <= 0x258F) {  // left eighths
                    int k = 8 - (int)(cp - 0x2588);
                    uint16_t m = (uint16_t)(0xFFFF << (16 - (w * k + 4) / 8));
                    for (int r = 0; r < h; r++) rows[r] = m;
                    return true;
                }
                return false;
        }
    }
    if (cp < 0x2500 || cp > 0x257F) return false;
    uint8_t s = box_tab[cp - 0x2500];
    if (!s) return false;
    int cx = (w - 1) / 2, cy = (h - 1) / 2;
    int seg[4] = {s & 3, (s >> 2) & 3, (s >> 4) & 3, (s >> 6) & 3};  // u r d l
    bool dbl_h = seg[1] == 3 || seg[3] == 3, dbl_v = seg[0] == 3 || seg[2] == 3;
    for (int d = 0; d < 4; d++) {
        int wt = seg[d];
        if (!wt) continue;
        int t = wt == 2 ? 2 : 1;
        if (wt == 3) {
            // Double line: two strokes either side of the centre.
            if (d == 1 || d == 3) {
                int x0 = d == 1 ? cx : 0, x1 = d == 1 ? w - 1 : cx;
                int ya = cy - 1, yb = cy + 1;
                if (dbl_v) {
                    // Corners: shorten the inner stroke.
                    hseg(rows, d == 1 ? (seg[0] ? cx + 1 : cx - 1) : 0, d == 1 ? w - 1 : (seg[0] ? cx - 1 : cx + 1), ya,
                         1);
                    hseg(rows, d == 1 ? (seg[2] ? cx + 1 : cx - 1) : 0, d == 1 ? w - 1 : (seg[2] ? cx - 1 : cx + 1), yb,
                         1);
                } else {
                    hseg(rows, x0, x1, ya, 1);
                    hseg(rows, x0, x1, yb, 1);
                }
            } else {
                int y0 = d == 0 ? 0 : cy, y1 = d == 0 ? cy : h - 1;
                int xa = cx - 1, xb = cx + 1;
                if (dbl_h) {
                    vseg(rows, d == 0 ? 0 : (seg[3] ? cy + 1 : cy - 1), d == 0 ? (seg[3] ? cy - 1 : cy + 1) : h - 1, xa,
                         1);
                    vseg(rows, d == 0 ? 0 : (seg[1] ? cy + 1 : cy - 1), d == 0 ? (seg[1] ? cy - 1 : cy + 1) : h - 1, xb,
                         1);
                } else {
                    vseg(rows, y0, y1, xa, 1);
                    vseg(rows, y0, y1, xb, 1);
                }
            }
            continue;
        }
        int ext = (dbl_h || dbl_v) ? 1 : 0;
        switch (d) {
            case 0: vseg(rows, 0, cy + ext, cx, t); break;
            case 2: vseg(rows, cy - ext, h - 1, cx, t); break;
            case 1: hseg(rows, cx - ext, w - 1, cy, t); break;
            case 3: hseg(rows, 0, cx + ext, cy, t); break;
        }
    }
    return true;
}

static uint16_t scratch[24];

const uint16_t *font_glyph(const Font *f, uint32_t cp) {
    if ((cp >= 0x2500 && cp <= 0x259F) && box_glyph(cp, f->w, f->h, scratch)) return scratch;
    int i = find(f, cp);
    if (i >= 0) return f->rows + (size_t)i * (size_t)f->h;
    // Substitutes for common characters the small fonts lack.
    static const struct {
        uint16_t from, to;
    } sub[] = {
        {0x00A0, ' '}, {0x2018, '\''}, {0x2019, '\''}, {0x201C, '"'}, {0x201D, '"'}, {0x2013, '-'},
        {0x2014, '-'}, {0x2022, '*'},  {0x00B7, '.'},  {0x2026, '.'}, {0x00D7, 'x'}, {0x2219, '.'},
        {0x2190, '<'}, {0x2192, '>'},  {0x2191, '^'},  {0x2193, 'v'},
    };
    for (size_t k = 0; k < sizeof sub / sizeof sub[0]; k++)
        if (sub[k].from == cp) {
            i = find(f, sub[k].to);
            if (i >= 0) return f->rows + (size_t)i * (size_t)f->h;
        }
    // Accented Latin letters fall back to the base letter.
    if (cp >= 0xC0 && cp <= 0xFF) {
        static const char base[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
        i = find(f, (uint8_t)base[cp - 0xC0]);
        if (i >= 0) return f->rows + (size_t)i * (size_t)f->h;
    }
    i = find(f, '?');
    return i >= 0 ? f->rows + (size_t)i * (size_t)f->h : f->rows;
}

int utf8_feed(Utf8 *u, uint8_t b, uint32_t out[2]) {
    int n = 0;
    if (u->need) {
        if ((b & 0xC0) == 0x80) {
            u->cp = (u->cp << 6) | (b & 0x3F);
            if (--u->need == 0) out[n++] = u->cp;
            return n;
        }
        // Broken sequence: show the lead byte as CP437 and carry on.
        out[n++] = cp437_to_unicode(u->lead);
        u->need = 0;
    }
    if (b < 0x80) {
        out[n++] = b;
    } else if ((b & 0xE0) == 0xC0 && b >= 0xC2) {
        u->cp = b & 0x1F;
        u->need = 1;
        u->lead = b;
    } else if ((b & 0xF0) == 0xE0) {
        u->cp = b & 0x0F;
        u->need = 2;
        u->lead = b;
    } else if ((b & 0xF8) == 0xF0 && b <= 0xF4) {
        u->cp = b & 0x07;
        u->need = 3;
        u->lead = b;
    } else {
        out[n++] = cp437_to_unicode(b);
    }
    return n;
}
