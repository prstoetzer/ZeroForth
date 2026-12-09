// SPDX-License-Identifier: MIT
//
// Graphics: the 320x170 canvas, drawing primitives, text, images, turtle
// graphics and display modes.
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "../ui/canvas.h"
#include "../ui/fonts.h"
#include "stb_image.h"
#include "stb_image_write.h"
#include "zf.h"

Canvas zf_canvas;
volatile int zf_display_mode = DISPLAY_TEXT;
volatile int zf_split_rows = 4;

#define W CANVAS_W
#define H CANVAS_H

static uint32_t pen = 0xFFFFFF, paper = 0x000000;
static int clx0 = 0, cly0 = 0, clx1 = W - 1, cly1 = H - 1;
static int posx, posy;
static int gfont = 1, gscale = 1;
static bool text_bg;
static double tx = W / 2.0, ty = H / 2.0, theading;
static bool tpen = true;

void canvas_init(void) {
    pthread_mutex_init(&zf_canvas.lock, NULL);
    for (int i = 0; i < W * H; i++) zf_canvas.back[i] = zf_canvas.front[i] = 0;
}

void canvas_touch(void) {
    zf_canvas.dirty = 1;
    zf_canvas.version++;
}

static inline void pset(int x, int y, uint32_t c) {
    if (x < clx0 || x > clx1 || y < cly0 || y > cly1) return;
    zf_canvas.back[y * W + x] = c;
}

static void hspan(int x0, int x1, int y, uint32_t c) {
    if (y < cly0 || y > cly1) return;
    if (x0 > x1) {
        int t = x0;
        x0 = x1;
        x1 = t;
    }
    if (x0 < clx0) x0 = clx0;
    if (x1 > clx1) x1 = clx1;
    uint32_t *p = &zf_canvas.back[y * W];
    for (int x = x0; x <= x1; x++) p[x] = c;
}

static void line(int x0, int y0, int x1, int y1, uint32_t c) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    // Clamp absurd lengths so a typo cannot hang the system.
    long guard = 0;
    for (;;) {
        pset(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        if (++guard > 4000000L) break;
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

static void fill_rect(int x, int y, int w, int h, uint32_t c) {
    if (w <= 0 || h <= 0) return;
    for (int r = y; r < y + h; r++) hspan(x, x + w - 1, r, c);
}

static void rect(int x, int y, int w, int h, uint32_t c) {
    if (w <= 0 || h <= 0) return;
    hspan(x, x + w - 1, y, c);
    hspan(x, x + w - 1, y + h - 1, c);
    for (int r = y; r < y + h; r++) {
        pset(x, r, c);
        pset(x + w - 1, r, c);
    }
}

static void ellipse(int xc, int yc, int rx, int ry, uint32_t c, bool fill) {
    if (rx < 0 || ry < 0) return;
    if (rx == 0 || ry == 0) {
        line(xc - rx, yc - ry, xc + rx, yc + ry, c);
        return;
    }
    long rx2 = (long)rx * rx, ry2 = (long)ry * ry;
    long x = 0, y = ry;
    long px = 0, py = 2 * rx2 * y;
    long p = ry2 - rx2 * ry + rx2 / 4;
    int lasty = -1;
    while (px < py) {
        if (fill) {
            if (y != lasty) {
                hspan(xc - (int)x, xc + (int)x, yc + (int)y, c);
                hspan(xc - (int)x, xc + (int)x, yc - (int)y, c);
            }
        } else {
            pset(xc + (int)x, yc + (int)y, c);
            pset(xc - (int)x, yc + (int)y, c);
            pset(xc + (int)x, yc - (int)y, c);
            pset(xc - (int)x, yc - (int)y, c);
        }
        x++;
        px += 2 * ry2;
        if (p < 0)
            p += ry2 + px;
        else {
            if (fill) {
                hspan(xc - (int)x + 1, xc + (int)x - 1, yc + (int)y, c);
                hspan(xc - (int)x + 1, xc + (int)x - 1, yc - (int)y, c);
                lasty = (int)y;
            }
            y--;
            py -= 2 * rx2;
            p += ry2 + px - py;
        }
    }
    p = (long)(ry2 * (x + 0.5) * (x + 0.5) + rx2 * (y - 1) * (y - 1) - rx2 * ry2);
    while (y >= 0) {
        if (fill) {
            hspan(xc - (int)x, xc + (int)x, yc + (int)y, c);
            hspan(xc - (int)x, xc + (int)x, yc - (int)y, c);
        } else {
            pset(xc + (int)x, yc + (int)y, c);
            pset(xc - (int)x, yc + (int)y, c);
            pset(xc + (int)x, yc - (int)y, c);
            pset(xc - (int)x, yc - (int)y, c);
        }
        y--;
        py -= 2 * rx2;
        if (p > 0)
            p += rx2 - py;
        else {
            x++;
            px += 2 * ry2;
            p += rx2 - py + px;
        }
    }
}

// Scanline polygon fill (even-odd).
static void fill_poly(const int *xs, const int *ys, int n, uint32_t c) {
    if (n < 3) return;
    int miny = ys[0], maxy = ys[0];
    for (int i = 1; i < n; i++) {
        if (ys[i] < miny) miny = ys[i];
        if (ys[i] > maxy) maxy = ys[i];
    }
    if (miny < cly0) miny = cly0;
    if (maxy > cly1) maxy = cly1;
    int *nodes = malloc((size_t)n * sizeof *nodes);
    if (!nodes) return;
    for (int y = miny; y <= maxy; y++) {
        int k = 0;
        double sy = y + 0.5;
        for (int i = 0, j = n - 1; i < n; j = i++) {
            double yi = ys[i], yj = ys[j];
            if ((yi <= sy && yj > sy) || (yj <= sy && yi > sy))
                nodes[k++] = (int)floor(xs[i] + (sy - yi) / (yj - yi) * (xs[j] - xs[i]) + 0.5);
        }
        for (int a = 1; a < k; a++)
            for (int b = a; b > 0 && nodes[b - 1] > nodes[b]; b--) {
                int t = nodes[b];
                nodes[b] = nodes[b - 1];
                nodes[b - 1] = t;
            }
        for (int a = 0; a + 1 < k; a += 2) hspan(nodes[a], nodes[a + 1] - 1, y, c);
    }
    free(nodes);
}

static void flood(int x, int y, uint32_t c) {
    if (x < clx0 || x > clx1 || y < cly0 || y > cly1) return;
    uint32_t target = zf_canvas.back[y * W + x];
    if (target == c) return;
    int cap = 4096, sp = 0;
    int *stack = malloc((size_t)cap * 2 * sizeof(int));
    if (!stack) return;
    stack[sp++] = x;
    stack[sp++] = y;
    while (sp > 0) {
        int py = stack[--sp], px = stack[--sp];
        if (zf_canvas.back[py * W + px] != target) continue;
        int l = px, r = px;
        while (l - 1 >= clx0 && zf_canvas.back[py * W + l - 1] == target) l--;
        while (r + 1 <= clx1 && zf_canvas.back[py * W + r + 1] == target) r++;
        for (int i = l; i <= r; i++) zf_canvas.back[py * W + i] = c;
        for (int d = -1; d <= 1; d += 2) {
            int ny = py + d;
            if (ny < cly0 || ny > cly1) continue;
            bool in = false;
            for (int i = l; i <= r; i++) {
                bool t = zf_canvas.back[ny * W + i] == target;
                if (t && !in) {
                    if (sp + 2 >= cap * 2) {
                        cap *= 2;
                        int *ns = realloc(stack, (size_t)cap * 2 * sizeof(int));
                        if (!ns) {
                            free(stack);
                            return;
                        }
                        stack = ns;
                    }
                    stack[sp++] = i;
                    stack[sp++] = ny;
                }
                in = t;
            }
        }
    }
    free(stack);
}

// Draws one code point; returns its advance.
static int draw_glyph(uint32_t cp, int x, int y, uint32_t fg, int scale) {
    const Font *f = &zf_fonts[gfont];
    const uint16_t *rows = font_glyph(f, cp);
    for (int r = 0; r < f->h; r++) {
        uint16_t bits = rows[r];
        for (int cx = 0; cx < f->w; cx++) {
            bool on = bits & (0x8000u >> cx);
            if (!on && !text_bg) continue;
            uint32_t col = on ? fg : paper;
            if (scale == 1)
                pset(x + cx, y + r, col);
            else
                for (int sy = 0; sy < scale; sy++) hspan(x + cx * scale, x + cx * scale + scale - 1, y + r * scale + sy, col);
        }
    }
    return f->w * scale;
}

static int draw_text(const char *s, size_t n, int x, int y) {
    Utf8 u = {0};
    int x0 = x;
    for (size_t i = 0; i < n; i++) {
        uint32_t cps[2];
        int k = utf8_feed(&u, (uint8_t)s[i], cps);
        for (int j = 0; j < k; j++) {
            if (cps[j] == '\n') {
                x = x0;
                y += zf_fonts[gfont].h * gscale;
                continue;
            }
            x += draw_glyph(cps[j], x, y, pen, gscale);
        }
    }
    return x;
}

// ---------------------------------------------------------------- images
typedef struct Image {
    int32_t w, h;
    uint32_t magic;
    uint32_t px[];
} Image;
#define IMG_MAGIC 0x494D4721u

static Image *img_new(int w, int h) {
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192) return NULL;
    Image *im = malloc(sizeof(Image) + (size_t)w * (size_t)h * 4);
    if (!im) return NULL;
    im->w = w;
    im->h = h;
    im->magic = IMG_MAGIC;
    memset(im->px, 0, (size_t)w * (size_t)h * 4);
    return im;
}

static Image *img_arg(cell x) {
    Image *im = (Image *)x;
    if (!im || im->magic != IMG_MAGIC) return NULL;
    return im;
}

static void blit(const Image *im, int x, int y, int dw, int dh) {
    if (dw <= 0 || dh <= 0) return;
    for (int r = 0; r < dh; r++) {
        int yy = y + r;
        if (yy < cly0 || yy > cly1) continue;
        int sy = (int)((long)r * im->h / dh);
        for (int c = 0; c < dw; c++) {
            int xx = x + c;
            if (xx < clx0 || xx > clx1) continue;
            int sx = (int)((long)c * im->w / dw);
            uint32_t p = im->px[sy * im->w + sx];
            uint32_t a = p >> 24;
            if (a == 0) continue;
            uint32_t *d = &zf_canvas.back[yy * W + xx];
            if (a == 255) {
                *d = p & 0xFFFFFF;
            } else {
                uint32_t q = *d;
                uint32_t rr = (((p >> 16) & 255) * a + ((q >> 16) & 255) * (255 - a)) / 255;
                uint32_t gg = (((p >> 8) & 255) * a + ((q >> 8) & 255) * (255 - a)) / 255;
                uint32_t bb = ((p & 255) * a + (q & 255) * (255 - a)) / 255;
                *d = (rr << 16) | (gg << 8) | bb;
            }
        }
    }
}

static bool save_png32(const char *path, const uint32_t *px, int w, int h, int stride, bool alpha) {
    unsigned char *rgb = malloc((size_t)w * (size_t)h * 4);
    if (!rgb) return false;
    int ch = alpha ? 4 : 3;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint32_t p = px[y * stride + x];
            unsigned char *o = &rgb[(y * w + x) * ch];
            o[0] = (unsigned char)(p >> 16);
            o[1] = (unsigned char)(p >> 8);
            o[2] = (unsigned char)p;
            if (alpha) o[3] = (unsigned char)(p >> 24);
        }
    int ok = stbi_write_png(path, w, h, ch, rgb, w * ch);
    free(rgb);
    return ok != 0;
}

bool canvas_save_png(const char *path) { return save_png32(path, zf_canvas.back, W, H, W, false); }

// ---------------------------------------------------------------- words
static void set_mode(int m);

// Drawing while the text screen is showing brings up the canvas above a
// four-line command area, so results are visible straight away.
static void touch(void) {
    canvas_touch();
    if (zf_display_mode == DISPLAY_TEXT) {
        zf_split_rows = 4;
        set_mode(DISPLAY_SPLIT);
    }
}

static void w_gwidth(void) { DPUSH(W); }
static void w_gheight(void) { DPUSH(H); }
static void w_rgb(void) {
    NEED(3);
    cell b = DPOP(), g = DPOP(), r = DPOP();
    DPUSH(((r & 255) << 16) | ((g & 255) << 8) | (b & 255));
}
static void w_rgb_split(void) {
    NEED(1);
    cell c = DPOP();
    DPUSH((c >> 16) & 255);
    DPUSH((c >> 8) & 255);
    DPUSH(c & 255);
}
static void w_hsv(void) {
    // ( h s v -- color ) h 0..359, s and v 0..100
    NEED(3);
    double v = (double)DPOP() / 100.0, s = (double)DPOP() / 100.0, h = (double)DPOP();
    h = fmod(h, 360.0);
    if (h < 0) h += 360.0;
    double c = v * s, x = c * (1 - fabs(fmod(h / 60.0, 2) - 1)), m = v - c;
    double r, g, b;
    if (h < 60) r = c, g = x, b = 0;
    else if (h < 120) r = x, g = c, b = 0;
    else if (h < 180) r = 0, g = c, b = x;
    else if (h < 240) r = 0, g = x, b = c;
    else if (h < 300) r = x, g = 0, b = c;
    else r = c, g = 0, b = x;
    DPUSH(((cell)lround((r + m) * 255) << 16) | ((cell)lround((g + m) * 255) << 8) | (cell)lround((b + m) * 255));
}
static void w_color(void) {
    NEED(1);
    pen = (uint32_t)DPOP() & 0xFFFFFF;
}
static void w_paper(void) {
    NEED(1);
    paper = (uint32_t)DPOP() & 0xFFFFFF;
}
static void w_color_fetch(void) { DPUSH(pen); }
static void w_paper_fetch(void) { DPUSH(paper); }
static void w_cls(void) {
    for (int i = 0; i < W * H; i++) zf_canvas.back[i] = paper;
    tx = W / 2.0;
    ty = H / 2.0;
    theading = 0;
    touch();
}
static void w_plot(void) {
    NEED(2);
    cell y = DPOP(), x = DPOP();
    pset((int)x, (int)y, pen);
    posx = (int)x;
    posy = (int)y;
    touch();
}
static void w_pixel_store(void) {
    NEED(3);
    cell y = DPOP(), x = DPOP(), c = DPOP();
    pset((int)x, (int)y, (uint32_t)c & 0xFFFFFF);
    touch();
}
static void w_pixel_fetch(void) {
    NEED(2);
    cell y = DPOP(), x = DPOP();
    DPUSH((x >= 0 && x < W && y >= 0 && y < H) ? (cell)zf_canvas.back[y * W + x] : -1);
}
static void w_line(void) {
    NEED(4);
    cell y2 = DPOP(), x2 = DPOP(), y1 = DPOP(), x1 = DPOP();
    line((int)x1, (int)y1, (int)x2, (int)y2, pen);
    posx = (int)x2;
    posy = (int)y2;
    touch();
}
static void w_moveto(void) {
    NEED(2);
    posy = (int)DPOP();
    posx = (int)DPOP();
}
static void w_lineto(void) {
    NEED(2);
    int y = (int)DPOP(), x = (int)DPOP();
    line(posx, posy, x, y, pen);
    posx = x;
    posy = y;
    touch();
}
static void w_hline(void) {
    NEED(3);
    cell w = DPOP(), y = DPOP(), x = DPOP();
    if (w > 0) hspan((int)x, (int)(x + w - 1), (int)y, pen);
    touch();
}
static void w_vline(void) {
    NEED(3);
    cell h = DPOP(), y = DPOP(), x = DPOP();
    for (cell r = 0; r < h; r++) pset((int)x, (int)(y + r), pen);
    touch();
}
static void w_rect(void) {
    NEED(4);
    cell h = DPOP(), w = DPOP(), y = DPOP(), x = DPOP();
    rect((int)x, (int)y, (int)w, (int)h, pen);
    touch();
}
static void w_fill_rect(void) {
    NEED(4);
    cell h = DPOP(), w = DPOP(), y = DPOP(), x = DPOP();
    fill_rect((int)x, (int)y, (int)w, (int)h, pen);
    touch();
}
static void round_rect(int x, int y, int w, int h, int r, bool fill) {
    if (w <= 0 || h <= 0) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r < 0) r = 0;
    if (fill) {
        fill_rect(x, y + r, w, h - 2 * r, pen);
        for (int dy = 0; dy < r; dy++) {
            int dx = (int)floor(sqrt((double)r * r - (double)(r - dy - 0.5) * (r - dy - 0.5)) + 0.5);
            hspan(x + r - dx, x + w - 1 - r + dx, y + dy, pen);
            hspan(x + r - dx, x + w - 1 - r + dx, y + h - 1 - dy, pen);
        }
    } else {
        hspan(x + r, x + w - 1 - r, y, pen);
        hspan(x + r, x + w - 1 - r, y + h - 1, pen);
        for (int yy = y + r; yy < y + h - r; yy++) {
            pset(x, yy, pen);
            pset(x + w - 1, yy, pen);
        }
        for (int i = 0; i <= r * 2; i++) {
            double a = (M_PI / 2) * i / (r * 2 > 0 ? r * 2 : 1);
            int dx = (int)lround(r * cos(a)), dy = (int)lround(r * sin(a));
            pset(x + r - dx, y + r - dy, pen);
            pset(x + w - 1 - r + dx, y + r - dy, pen);
            pset(x + r - dx, y + h - 1 - r + dy, pen);
            pset(x + w - 1 - r + dx, y + h - 1 - r + dy, pen);
        }
    }
}
static void w_round_rect(void) {
    NEED(5);
    cell r = DPOP(), h = DPOP(), w = DPOP(), y = DPOP(), x = DPOP();
    round_rect((int)x, (int)y, (int)w, (int)h, (int)r, false);
    touch();
}
static void w_fill_round_rect(void) {
    NEED(5);
    cell r = DPOP(), h = DPOP(), w = DPOP(), y = DPOP(), x = DPOP();
    round_rect((int)x, (int)y, (int)w, (int)h, (int)r, true);
    touch();
}
static void w_circle(void) {
    NEED(3);
    cell r = DPOP(), y = DPOP(), x = DPOP();
    ellipse((int)x, (int)y, (int)r, (int)r, pen, false);
    touch();
}
static void w_fill_circle(void) {
    NEED(3);
    cell r = DPOP(), y = DPOP(), x = DPOP();
    ellipse((int)x, (int)y, (int)r, (int)r, pen, true);
    touch();
}
static void w_ellipse(void) {
    NEED(4);
    cell ry = DPOP(), rx = DPOP(), y = DPOP(), x = DPOP();
    ellipse((int)x, (int)y, (int)rx, (int)ry, pen, false);
    touch();
}
static void w_fill_ellipse(void) {
    NEED(4);
    cell ry = DPOP(), rx = DPOP(), y = DPOP(), x = DPOP();
    ellipse((int)x, (int)y, (int)rx, (int)ry, pen, true);
    touch();
}
static void w_triangle(void) {
    NEED(6);
    int y3 = (int)DPOP(), x3 = (int)DPOP(), y2 = (int)DPOP(), x2 = (int)DPOP(), y1 = (int)DPOP(), x1 = (int)DPOP();
    line(x1, y1, x2, y2, pen);
    line(x2, y2, x3, y3, pen);
    line(x3, y3, x1, y1, pen);
    touch();
}
static void w_fill_triangle(void) {
    NEED(6);
    int ys[3], xs[3];
    ys[2] = (int)DPOP();
    xs[2] = (int)DPOP();
    ys[1] = (int)DPOP();
    xs[1] = (int)DPOP();
    ys[0] = (int)DPOP();
    xs[0] = (int)DPOP();
    fill_poly(xs, ys, 3, pen);
    // Edges too, so thin triangles stay visible.
    line(xs[0], ys[0], xs[1], ys[1], pen);
    line(xs[1], ys[1], xs[2], ys[2], pen);
    line(xs[2], ys[2], xs[0], ys[0], pen);
    touch();
}
static void poly_common(bool fill) {
    NEED(2);
    cell n = DPOP();
    cell *a = (cell *)DPOP();
    if (n < 2 || n > 100000) return;
    int *xs = malloc((size_t)n * sizeof(int)), *ys = malloc((size_t)n * sizeof(int));
    if (!xs || !ys) {
        free(xs);
        free(ys);
        THROW(-59);
    }
    for (cell i = 0; i < n; i++) {
        xs[i] = (int)a[2 * i];
        ys[i] = (int)a[2 * i + 1];
    }
    if (fill) fill_poly(xs, ys, (int)n, pen);
    for (cell i = 0; i < n; i++) line(xs[i], ys[i], xs[(i + 1) % n], ys[(i + 1) % n], pen);
    free(xs);
    free(ys);
    touch();
}
static void w_polygon(void) { poly_common(false); }
static void w_fill_polygon(void) { poly_common(true); }
static void w_flood(void) {
    NEED(2);
    cell y = DPOP(), x = DPOP();
    flood((int)x, (int)y, pen);
    touch();
}
static void w_draw_text(void) {
    NEED(4);
    cell y = DPOP(), x = DPOP(), u = DPOP();
    char *a = (char *)DPOP();
    posx = draw_text(a, (size_t)(u > 0 ? u : 0), (int)x, (int)y);
    posy = (int)y;
    touch();
}
static void w_draw_char(void) {
    NEED(3);
    cell y = DPOP(), x = DPOP(), c = DPOP();
    uint32_t cp = (c >= 32 && c < 127) ? (uint32_t)c : cp437_to_unicode((uint8_t)c);
    draw_glyph(cp, (int)x, (int)y, pen, gscale);
    touch();
}
static void w_gfont(void) {
    NEED(1);
    cell n = DPOP();
    if (n < 0 || n >= ZF_NFONTS) THROW(-24);
    gfont = (int)n;
}
static void w_text_scale(void) {
    NEED(1);
    cell n = DPOP();
    gscale = n < 1 ? 1 : n > 16 ? 16 : (int)n;
}
static void w_text_width(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    int n = 0;
    Utf8 st = {0};
    for (cell i = 0; i < u; i++) {
        uint32_t cps[2];
        n += utf8_feed(&st, (uint8_t)a[i], cps);
    }
    DPUSH(n * zf_fonts[gfont].w * gscale);
}
static void w_text_height(void) { DPUSH(zf_fonts[gfont].h * gscale); }
static void w_text_bg(void) {
    NEED(1);
    text_bg = DPOP() != 0;
}
static void w_bitmap(void) {
    // ( addr w h x y -- ) one bit per pixel, MSB first, rows padded to bytes
    NEED(5);
    cell y = DPOP(), x = DPOP(), h = DPOP(), w = DPOP();
    unsigned char *a = (unsigned char *)DPOP();
    if (w <= 0 || h <= 0) return;
    cell stride = (w + 7) / 8;
    for (cell r = 0; r < h; r++)
        for (cell c = 0; c < w; c++)
            if (a[r * stride + c / 8] & (0x80 >> (c % 8))) pset((int)(x + c), (int)(y + r), pen);
    touch();
}
static void w_gscroll(void) {
    NEED(2);
    cell dy = DPOP(), dx = DPOP();
    static uint32_t tmp[W * H];
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int sx = x - (int)dx, sy = y - (int)dy;
            tmp[y * W + x] = (sx >= 0 && sx < W && sy >= 0 && sy < H) ? zf_canvas.back[sy * W + sx] : paper;
        }
    memcpy(zf_canvas.back, tmp, sizeof tmp);
    touch();
}
static void w_clip(void) {
    NEED(4);
    cell h = DPOP(), w = DPOP(), y = DPOP(), x = DPOP();
    clx0 = x < 0 ? 0 : (int)x;
    cly0 = y < 0 ? 0 : (int)y;
    clx1 = x + w - 1 >= W ? W - 1 : (int)(x + w - 1);
    cly1 = y + h - 1 >= H ? H - 1 : (int)(y + h - 1);
}
static void w_noclip(void) {
    clx0 = cly0 = 0;
    clx1 = W - 1;
    cly1 = H - 1;
}

static void w_load_image(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    char path[PATH_MAX];
    if (!zf_resolve_file(a, (size_t)u, path, sizeof path)) {
        snprintf(path, sizeof path, "%.*s", (int)u, a);
    }
    int w, h, n;
    unsigned char *d = stbi_load(path, &w, &h, &n, 4);
    if (!d) {
        snprintf(zf_err_detail, sizeof zf_err_detail, "%s", path);
        THROW(-2051);
    }
    Image *im = img_new(w, h);
    if (!im) {
        stbi_image_free(d);
        THROW(-59);
    }
    for (int i = 0; i < w * h; i++) {
        unsigned char *p = &d[i * 4];
        im->px[i] = ((uint32_t)p[3] << 24) | ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
    }
    stbi_image_free(d);
    DPUSH(im);
}
static void w_new_image(void) {
    NEED(2);
    cell h = DPOP(), w = DPOP();
    Image *im = img_new((int)w, (int)h);
    if (!im) THROW(-59);
    DPUSH(im);
}
static void w_free_image(void) {
    NEED(1);
    Image *im = img_arg(DPOP());
    if (!im) THROW(-2051);
    im->magic = 0;
    free(im);
}
static void w_image_size(void) {
    NEED(1);
    Image *im = img_arg(DPOP());
    if (!im) THROW(-2051);
    DPUSH(im->w);
    DPUSH(im->h);
}
static void w_image_pixels(void) {
    NEED(1);
    Image *im = img_arg(DPOP());
    if (!im) THROW(-2051);
    DPUSH(im->px);
}
static void w_draw_image(void) {
    NEED(3);
    cell y = DPOP(), x = DPOP();
    Image *im = img_arg(DPOP());
    if (!im) THROW(-2051);
    blit(im, (int)x, (int)y, im->w, im->h);
    touch();
}
static void w_draw_image_scaled(void) {
    NEED(5);
    cell h = DPOP(), w = DPOP(), y = DPOP(), x = DPOP();
    Image *im = img_arg(DPOP());
    if (!im) THROW(-2051);
    blit(im, (int)x, (int)y, (int)w, (int)h);
    touch();
}
static void w_grab_image(void) {
    NEED(4);
    cell h = DPOP(), w = DPOP(), y = DPOP(), x = DPOP();
    Image *im = img_new((int)w, (int)h);
    if (!im) THROW(-59);
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) {
            int sx = (int)x + c, sy = (int)y + r;
            uint32_t p = (sx >= 0 && sx < W && sy >= 0 && sy < H) ? zf_canvas.back[sy * W + sx] : 0;
            im->px[r * w + c] = 0xFF000000u | p;
        }
    DPUSH(im);
}
static void w_save_image(void) {
    NEED(3);
    cell u = DPOP();
    char *a = (char *)DPOP();
    Image *im = img_arg(DPOP());
    if (!im) THROW(-2051);
    char *p = vm_cstr(a, u);
    bool ok = p && save_png32(p, im->px, im->w, im->h, im->w, true);
    free(p);
    if (!ok) THROW(-37);
}
static void w_save_canvas(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    char *p = vm_cstr(a, u);
    bool ok = p && canvas_save_png(p);
    free(p);
    if (!ok) THROW(-37);
}

extern bool zf_screenshot(const char *path);
bool __attribute__((weak)) zf_screenshot(const char *path) { return canvas_save_png(path); }

static void w_screenshot(void) {
    char dir[PATH_MAX], path[PATH_MAX + 64];
    snprintf(dir, sizeof dir, "%s/screenshots", zf_home_dir());
    mkdir(dir, 0755);
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(path, sizeof path, "%s/zeroforth-%04d%02d%02d-%02d%02d%02d.png", dir, tm.tm_year + 1900,
             tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    if (!zf_screenshot(path)) THROW(-37);
    zf_puts(path);
    zf_emit(' ');
}
static void w_save_screen(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    char *p = vm_cstr(a, u);
    bool ok = p && zf_screenshot(p);
    free(p);
    if (!ok) THROW(-37);
}

extern void zf_ui_mode_changed(void);
void __attribute__((weak)) zf_ui_mode_changed(void) {}

static void set_mode(int m) {
    zf_display_mode = m;
    canvas_touch();
    zf_ui_mode_changed();
}
static void w_text_mode(void) { set_mode(DISPLAY_TEXT); }
static void w_graphics_mode(void) { set_mode(DISPLAY_GRAPHICS); }
static void w_split_mode(void) {
    NEED(1);
    cell n = DPOP();
    zf_split_rows = n < 1 ? 1 : n > 12 ? 12 : (int)n;
    set_mode(DISPLAY_SPLIT);
}
static void w_display_mode(void) { DPUSH(zf_display_mode); }

static void w_show(void) {
    pthread_mutex_lock(&zf_canvas.lock);
    memcpy(zf_canvas.front, zf_canvas.back, sizeof zf_canvas.front);
    zf_canvas.manual = 1;
    pthread_mutex_unlock(&zf_canvas.lock);
    touch();
}
static void w_auto_show(void) {
    NEED(1);
    zf_canvas.manual = DPOP() ? 0 : 1;
    canvas_touch();
}

void zf_at_prompt(void) {
    if (zf_canvas.manual) {
        zf_canvas.manual = 0;
        canvas_touch();
    }
    if (zf_display_mode == DISPLAY_GRAPHICS) {
        zf_split_rows = 4;
        set_mode(DISPLAY_SPLIT);
    }
}

// ---------------------------------------------------------------- turtle
static void turtle_move(double dist) {
    double rad = theading * M_PI / 180.0;
    double nx = tx + dist * sin(rad), ny = ty - dist * cos(rad);
    if (tpen) line((int)lround(tx), (int)lround(ty), (int)lround(nx), (int)lround(ny), pen);
    tx = nx;
    ty = ny;
    touch();
}
static void w_forward(void) {
    NEED(1);
    turtle_move((double)DPOP());
}
static void w_back(void) {
    NEED(1);
    turtle_move(-(double)DPOP());
}
static void w_left(void) {
    NEED(1);
    theading = fmod(theading - (double)DPOP(), 360.0);
}
static void w_right(void) {
    NEED(1);
    theading = fmod(theading + (double)DPOP(), 360.0);
}
static void w_fforward(void) {
    FNEED(1);
    turtle_move(FPOP());
}
static void w_fleft(void) {
    FNEED(1);
    theading = fmod(theading - FPOP(), 360.0);
}
static void w_fright(void) {
    FNEED(1);
    theading = fmod(theading + FPOP(), 360.0);
}
static void w_penup(void) { tpen = false; }
static void w_pendown(void) { tpen = true; }
static void w_home(void) {
    tx = W / 2.0;
    ty = H / 2.0;
    theading = 0;
}
static void w_setxy(void) {
    NEED(2);
    double y = (double)DPOP(), x = (double)DPOP();
    if (tpen) line((int)lround(tx), (int)lround(ty), (int)lround(x), (int)lround(y), pen);
    tx = x;
    ty = y;
    touch();
}
static void w_setheading(void) {
    NEED(1);
    theading = (double)DPOP();
}
static void w_heading(void) { DPUSH((cell)lround(fmod(theading + 360.0, 360.0))); }
static void w_turtle_xy(void) {
    DPUSH((cell)lround(tx));
    DPUSH((cell)lround(ty));
}

static const CWord gfx_words[] = {
    {"GWIDTH", w_gwidth, 0},
    {"GHEIGHT", w_gheight, 0},
    {"RGB", w_rgb, 0},
    {"RGB>", w_rgb_split, 0},
    {"HSV", w_hsv, 0},
    {"COLOR", w_color, 0},
    {"INK", w_color, 0},
    {"PAPER", w_paper, 0},
    {"COLOR@", w_color_fetch, 0},
    {"PAPER@", w_paper_fetch, 0},
    {"CLS", w_cls, 0},
    {"PLOT", w_plot, 0},
    {"PIXEL!", w_pixel_store, 0},
    {"PIXEL@", w_pixel_fetch, 0},
    {"LINE", w_line, 0},
    {"MOVETO", w_moveto, 0},
    {"LINETO", w_lineto, 0},
    {"HLINE", w_hline, 0},
    {"VLINE", w_vline, 0},
    {"RECT", w_rect, 0},
    {"FILL-RECT", w_fill_rect, 0},
    {"ROUND-RECT", w_round_rect, 0},
    {"FILL-ROUND-RECT", w_fill_round_rect, 0},
    {"CIRCLE", w_circle, 0},
    {"FILL-CIRCLE", w_fill_circle, 0},
    {"ELLIPSE", w_ellipse, 0},
    {"FILL-ELLIPSE", w_fill_ellipse, 0},
    {"TRIANGLE", w_triangle, 0},
    {"FILL-TRIANGLE", w_fill_triangle, 0},
    {"POLYGON", w_polygon, 0},
    {"FILL-POLYGON", w_fill_polygon, 0},
    {"FLOOD", w_flood, 0},
    {"DRAW-TEXT", w_draw_text, 0},
    {"DRAW-CHAR", w_draw_char, 0},
    {"GFONT", w_gfont, 0},
    {"TEXT-SCALE", w_text_scale, 0},
    {"TEXT-WIDTH", w_text_width, 0},
    {"TEXT-HEIGHT", w_text_height, 0},
    {"TEXT-BACKGROUND", w_text_bg, 0},
    {"BITMAP", w_bitmap, 0},
    {"GSCROLL", w_gscroll, 0},
    {"CLIP", w_clip, 0},
    {"NOCLIP", w_noclip, 0},
    {"LOAD-IMAGE", w_load_image, 0},
    {"NEW-IMAGE", w_new_image, 0},
    {"FREE-IMAGE", w_free_image, 0},
    {"IMAGE-SIZE", w_image_size, 0},
    {"IMAGE-PIXELS", w_image_pixels, 0},
    {"DRAW-IMAGE", w_draw_image, 0},
    {"DRAW-IMAGE-SCALED", w_draw_image_scaled, 0},
    {"GRAB-IMAGE", w_grab_image, 0},
    {"SAVE-IMAGE", w_save_image, 0},
    {"SAVE-CANVAS", w_save_canvas, 0},
    {"SCREENSHOT", w_screenshot, 0},
    {"SAVE-SCREEN", w_save_screen, 0},
    {"TEXT", w_text_mode, 0},
    {"GRAPHICS", w_graphics_mode, 0},
    {"SPLIT", w_split_mode, 0},
    {"DISPLAY-MODE", w_display_mode, 0},
    {"SHOW", w_show, 0},
    {"AUTO-SHOW", w_auto_show, 0},
    {"FORWARD", w_forward, 0},
    {"FD", w_forward, 0},
    {"BACK", w_back, 0},
    {"BK", w_back, 0},
    {"LEFT", w_left, 0},
    {"LT", w_left, 0},
    {"RIGHT", w_right, 0},
    {"RT", w_right, 0},
    {"FFORWARD", w_fforward, 0},
    {"FLEFT", w_fleft, 0},
    {"FRIGHT", w_fright, 0},
    {"PENUP", w_penup, 0},
    {"PU", w_penup, 0},
    {"PENDOWN", w_pendown, 0},
    {"PD", w_pendown, 0},
    {"HOME", w_home, 0},
    {"SETXY", w_setxy, 0},
    {"SETHEADING", w_setheading, 0},
    {"SETH", w_setheading, 0},
    {"HEADING", w_heading, 0},
    {"TURTLE-XY", w_turtle_xy, 0},
};

void words_gfx_init(void) {
    VM_REGISTER(gfx_words);
    static const struct {
        const char *n;
        cell v;
    } colors[] = {
        {"BLACK", 0x000000},     {"WHITE", 0xFFFFFF},      {"RED", 0xFF3B30},     {"GREEN", 0x34C759},
        {"BLUE", 0x2F7BFF},      {"YELLOW", 0xFFD60A},     {"CYAN", 0x32D7F0},    {"MAGENTA", 0xFF2DCC},
        {"ORANGE", 0xFF9500},    {"PURPLE", 0xAF52DE},     {"PINK", 0xFF6FA8},    {"BROWN", 0xA2845E},
        {"GRAY", 0x8E8E93},      {"GREY", 0x8E8E93},       {"DARK-GRAY", 0x3A3A3C}, {"LIGHT-GRAY", 0xC7C7CC},
        {"NAVY", 0x0A2A66},      {"TEAL", 0x30B0C7},       {"OLIVE", 0x808000},   {"MAROON", 0x800000},
        {"LIME", 0xA4E400},      {"SKY", 0x87CEEB},        {"GOLD", 0xFFC107},
    };
    for (size_t i = 0; i < sizeof colors / sizeof colors[0]; i++) vm_define_constant(colors[i].n, colors[i].v);
    vm_define_constant("TEXT-MODE", DISPLAY_TEXT);
    vm_define_constant("SPLIT-MODE", DISPLAY_SPLIT);
    vm_define_constant("GRAPHICS-MODE", DISPLAY_GRAPHICS);
    static bool once;
    if (!once) {
        once = true;
        canvas_init();
    }
}
