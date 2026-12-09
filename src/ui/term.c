// SPDX-License-Identifier: MIT
#include "term.h"

#include <stdlib.h>
#include <string.h>

Term zf_term;

static const uint32_t ansi16[16] = {
    0x1C2127, 0xE5534B, 0x57C26A, 0xE6C34F, 0x4C8FE6, 0xC46FD9, 0x4FC3D9, 0xC8CED6,
    0x5C6773, 0xFF7B72, 0x7EE787, 0xFFD866, 0x79B8FF, 0xE09CFF, 0x7DE3F0, 0xFFFFFF,
};

uint32_t term_ansi_color(int idx) {
    if (idx < 0) return TERM_DEFAULT_FG;
    if (idx < 16) return ansi16[idx];
    if (idx < 232) {
        idx -= 16;
        static const int lv[6] = {0, 95, 135, 175, 215, 255};
        return ((uint32_t)lv[idx / 36] << 16) | ((uint32_t)lv[(idx / 6) % 6] << 8) | (uint32_t)lv[idx % 6];
    }
    if (idx < 256) {
        uint32_t g = (uint32_t)(8 + (idx - 232) * 10);
        return (g << 16) | (g << 8) | g;
    }
    return TERM_DEFAULT_FG;
}

Cell *term_line(long abs_line) {
    long r = abs_line % TERM_LINES;
    if (r < 0) r += TERM_LINES;
    return zf_term.buf + r * TERM_MAXCOLS;
}

static void clear_cells(Cell *c, int n) {
    Term *t = &zf_term;
    Cell blank = {' ', rgb565(t->fg), rgb565(t->bg), 0, 0};
    for (int i = 0; i < n; i++) c[i] = blank;
}

static void clear_line(long abs_line) { clear_cells(term_line(abs_line), TERM_MAXCOLS); }

long term_oldest(void) {
    Term *t = &zf_term;
    long o = t->top + t->rows - TERM_LINES;
    return o < 0 ? 0 : o;
}

static void touch(void) { zf_term.version++; }

void term_init(int cols, int rows) {
    Term *t = &zf_term;
    pthread_mutex_init(&t->lock, NULL);
    t->buf = calloc((size_t)TERM_LINES * TERM_MAXCOLS, sizeof(Cell));
    t->fg = TERM_DEFAULT_FG;
    t->bg = TERM_DEFAULT_BG;
    t->cols = cols > TERM_MAXCOLS ? TERM_MAXCOLS : cols;
    t->rows = rows;
    for (long l = 0; l < TERM_LINES; l++) clear_line(l);
    t->top = 0;
    t->lines_used = 1;
}

void term_resize(int cols, int rows) {
    Term *t = &zf_term;
    pthread_mutex_lock(&t->lock);
    if (cols > TERM_MAXCOLS) cols = TERM_MAXCOLS;
    // Keep the cursor line and as much text as possible on screen.
    long cur_abs = t->top + t->cy;
    t->cols = cols;
    t->rows = rows;
    long last = t->lines_used - 1;
    if (last < cur_abs) last = cur_abs;
    long ntop = last - rows + 1;
    if (ntop < 0) ntop = 0;
    if (ntop > cur_abs) ntop = cur_abs;
    if (ntop < cur_abs - rows + 1) ntop = cur_abs - rows + 1;
    // New lines that become visible below the old bottom are blank already.
    t->top = ntop;
    t->cy = (int)(cur_abs - ntop);
    if (t->cx > cols) t->cx = cols;
    t->view = 0;
    touch();
    pthread_mutex_unlock(&t->lock);
}

static void scroll_up(void) {
    Term *t = &zf_term;
    t->top++;
    clear_line(t->top + t->rows - 1);
}

static void newline_nolock(void) {
    Term *t = &zf_term;
    t->cx = 0;
    if (t->cy < t->rows - 1)
        t->cy++;
    else
        scroll_up();
    long l = t->top + t->cy + 1;
    if (l > t->lines_used) t->lines_used = l;
}

static void put_cp(uint32_t cp) {
    Term *t = &zf_term;
    if (t->cx >= t->cols) newline_nolock();
    Cell *line = term_line(t->top + t->cy);
    Cell *c = &line[t->cx];
    c->cp = (uint16_t)(cp > 0xFFFF ? '?' : cp);
    c->fg = rgb565(t->fg);
    c->bg = rgb565(t->bg);
    c->attr = t->attr;
    t->cx++;
    long l = t->top + t->cy + 1;
    if (l > t->lines_used) t->lines_used = l;
}

static int csi_param(const char *s, int idx, int def) {
    int k = 0, v = 0;
    bool any = false;
    for (const char *p = s; *p; p++) {
        if (*p == ';') {
            if (k == idx) return any ? v : def;
            k++;
            v = 0;
            any = false;
        } else if (*p >= '0' && *p <= '9') {
            v = v * 10 + (*p - '0');
            any = true;
        }
    }
    return (k == idx && any) ? v : def;
}

static void sgr(const char *s) {
    Term *t = &zf_term;
    int vals[16], n = 0;
    {
        int v = 0;
        bool any = false;
        for (const char *p = s;; p++) {
            if (*p >= '0' && *p <= '9') {
                v = v * 10 + (*p - '0');
                any = true;
            } else {
                if (n < 16) vals[n++] = any ? v : 0;
                v = 0;
                any = false;
                if (!*p) break;
            }
        }
    }
    for (int i = 0; i < n; i++) {
        int v = vals[i];
        if (v == 0) {
            t->fg = TERM_DEFAULT_FG;
            t->bg = TERM_DEFAULT_BG;
            t->attr = 0;
        } else if (v == 1)
            t->attr |= 1;
        else if (v == 4)
            t->attr |= 2;
        else if (v == 7)
            t->attr |= 4;
        else if (v == 22)
            t->attr &= (uint8_t)~1;
        else if (v == 24)
            t->attr &= (uint8_t)~2;
        else if (v == 27)
            t->attr &= (uint8_t)~4;
        else if (v >= 30 && v <= 37)
            t->fg = ansi16[v - 30 + ((t->attr & 1) ? 8 : 0)];
        else if (v == 39)
            t->fg = TERM_DEFAULT_FG;
        else if (v >= 40 && v <= 47)
            t->bg = ansi16[v - 40];
        else if (v == 49)
            t->bg = TERM_DEFAULT_BG;
        else if (v >= 90 && v <= 97)
            t->fg = ansi16[v - 90 + 8];
        else if (v >= 100 && v <= 107)
            t->bg = ansi16[v - 100 + 8];
        else if ((v == 38 || v == 48) && i + 1 < n) {
            uint32_t c;
            if (vals[i + 1] == 5 && i + 2 < n) {
                c = term_ansi_color(vals[i + 2]);
                i += 2;
            } else if (vals[i + 1] == 2 && i + 4 < n) {
                c = ((uint32_t)(vals[i + 2] & 255) << 16) | ((uint32_t)(vals[i + 3] & 255) << 8) |
                    (uint32_t)(vals[i + 4] & 255);
                i += 4;
            } else
                continue;
            if (v == 38)
                t->fg = c;
            else
                t->bg = c;
        }
    }
}

static void csi(char fin) {
    Term *t = &zf_term;
    t->escbuf[t->esclen] = 0;
    const char *p = t->escbuf;
    switch (fin) {
        case 'm': sgr(p); break;
        case 'H':
        case 'f': {
            int r = csi_param(p, 0, 1) - 1, c = csi_param(p, 1, 1) - 1;
            t->cy = r < 0 ? 0 : r >= t->rows ? t->rows - 1 : r;
            t->cx = c < 0 ? 0 : c >= t->cols ? t->cols - 1 : c;
            break;
        }
        case 'A': t->cy -= csi_param(p, 0, 1); if (t->cy < 0) t->cy = 0; break;
        case 'B': t->cy += csi_param(p, 0, 1); if (t->cy >= t->rows) t->cy = t->rows - 1; break;
        case 'C': t->cx += csi_param(p, 0, 1); if (t->cx >= t->cols) t->cx = t->cols - 1; break;
        case 'D': t->cx -= csi_param(p, 0, 1); if (t->cx < 0) t->cx = 0; break;
        case 'G': t->cx = csi_param(p, 0, 1) - 1; if (t->cx < 0) t->cx = 0; if (t->cx >= t->cols) t->cx = t->cols - 1; break;
        case 'J': {
            int m = csi_param(p, 0, 0);
            if (m == 2 || m == 3) {
                for (int r = 0; r < t->rows; r++) clear_line(t->top + r);
            } else if (m == 0) {
                Cell *l = term_line(t->top + t->cy);
                clear_cells(l + t->cx, TERM_MAXCOLS - t->cx);
                for (int r = t->cy + 1; r < t->rows; r++) clear_line(t->top + r);
            } else if (m == 1) {
                for (int r = 0; r < t->cy; r++) clear_line(t->top + r);
                clear_cells(term_line(t->top + t->cy), t->cx + 1);
            }
            break;
        }
        case 'K': {
            int m = csi_param(p, 0, 0);
            Cell *l = term_line(t->top + t->cy);
            int cx = t->cx >= t->cols ? t->cols : t->cx;
            if (m == 0)
                clear_cells(l + cx, TERM_MAXCOLS - cx);
            else if (m == 1)
                clear_cells(l, cx + 1 > TERM_MAXCOLS ? TERM_MAXCOLS : cx + 1);
            else
                clear_cells(l, TERM_MAXCOLS);
            break;
        }
        case 's': t->saved_cx = t->cx; t->saved_cy = t->cy; break;
        case 'u': t->cx = t->saved_cx; t->cy = t->saved_cy; break;
        case 'h':
        case 'l':
            if (strcmp(p, "?25") == 0) t->cursor_on = fin == 'h';
            break;
        default: break;
    }
}

void term_write(const char *s, size_t n) {
    Term *t = &zf_term;
    pthread_mutex_lock(&t->lock);
    for (size_t i = 0; i < n; i++) {
        uint8_t b = (uint8_t)s[i];
        if (t->esc == 1) {
            if (b == '[') {
                t->esc = 2;
                t->esclen = 0;
            } else {
                t->esc = 0;
                if (b == '7') t->saved_cx = t->cx, t->saved_cy = t->cy;
                if (b == '8') t->cx = t->saved_cx, t->cy = t->saved_cy;
            }
            continue;
        }
        if (t->esc == 2) {
            if (b >= 0x40 && b <= 0x7E) {
                t->esc = 0;
                csi((char)b);
            } else if (t->esclen < (int)sizeof t->escbuf - 1) {
                t->escbuf[t->esclen++] = (char)b;
            }
            continue;
        }
        uint32_t cps[2];
        int k = utf8_feed(&t->utf, b, cps);
        for (int j = 0; j < k; j++) {
            uint32_t cp = cps[j];
            switch (cp) {
                case '\n': newline_nolock(); break;
                case '\r': t->cx = 0; break;
                case 8:
                    if (t->cx > 0) t->cx--;
                    break;
                case '\t': {
                    int nx = (t->cx + 8) & ~7;
                    while (t->cx < nx && t->cx < t->cols) put_cp(' ');
                    break;
                }
                case 7: t->bell++; break;
                case 12:
                    for (int r = 0; r < t->rows; r++) clear_line(t->top + r);
                    t->cx = t->cy = 0;
                    break;
                case 27: t->esc = 1; break;
                default:
                    if (cp >= 32 || cp == 0) put_cp(cp ? cp : ' ');
                    else put_cp(cp437_to_unicode((uint8_t)cp));
                    break;
            }
        }
    }
    if (t->view) t->view = 0;
    touch();
    pthread_mutex_unlock(&t->lock);
}

void term_newline(void) {
    pthread_mutex_lock(&zf_term.lock);
    newline_nolock();
    zf_term.view = 0;
    touch();
    pthread_mutex_unlock(&zf_term.lock);
}

void term_page(void) {
    Term *t = &zf_term;
    pthread_mutex_lock(&t->lock);
    // Keep the old screen in the scrollback.
    long used = t->lines_used - t->top;
    if (used > 0) {
        t->top += used < t->rows ? used : t->rows;
        if (t->top < t->lines_used) t->top = t->lines_used;
    }
    for (int r = 0; r < t->rows; r++) clear_line(t->top + r);
    t->cx = t->cy = 0;
    t->lines_used = t->top + 1;
    t->view = 0;
    touch();
    pthread_mutex_unlock(&t->lock);
}

void term_at_xy(int x, int y) {
    Term *t = &zf_term;
    pthread_mutex_lock(&t->lock);
    t->cx = x < 0 ? 0 : x >= t->cols ? t->cols - 1 : x;
    t->cy = y < 0 ? 0 : y >= t->rows ? t->rows - 1 : y;
    long l = t->top + t->cy + 1;
    if (l > t->lines_used) t->lines_used = l;
    touch();
    pthread_mutex_unlock(&t->lock);
}

void term_get_xy(int *x, int *y) {
    Term *t = &zf_term;
    pthread_mutex_lock(&t->lock);
    *x = t->cx >= t->cols ? t->cols : t->cx;
    *y = t->cy;
    pthread_mutex_unlock(&t->lock);
}

void term_set_col(int x) {
    Term *t = &zf_term;
    pthread_mutex_lock(&t->lock);
    t->cx = x < 0 ? 0 : x > t->cols ? t->cols : x;
    touch();
    pthread_mutex_unlock(&t->lock);
}

void term_clear_eol(void) {
    Term *t = &zf_term;
    pthread_mutex_lock(&t->lock);
    int cx = t->cx > t->cols ? t->cols : t->cx;
    clear_cells(term_line(t->top + t->cy) + cx, TERM_MAXCOLS - cx);
    touch();
    pthread_mutex_unlock(&t->lock);
}

void term_color(int fg, int bg) {
    Term *t = &zf_term;
    pthread_mutex_lock(&t->lock);
    if (fg == -2) t->fg = TERM_DEFAULT_FG;
    else if (fg >= 0) t->fg = (uint32_t)fg & 0xFFFFFF;
    if (bg == -2) t->bg = TERM_DEFAULT_BG;
    else if (bg >= 0) t->bg = (uint32_t)bg & 0xFFFFFF;
    pthread_mutex_unlock(&t->lock);
}

void term_attr(int a) {
    Term *t = &zf_term;
    pthread_mutex_lock(&t->lock);
    if (a < 0) {
        t->attr = 0;
        t->fg = TERM_DEFAULT_FG;
        t->bg = TERM_DEFAULT_BG;
    } else {
        t->attr = (uint8_t)(a & 7);
    }
    pthread_mutex_unlock(&t->lock);
}

void term_cursor(bool on) {
    pthread_mutex_lock(&zf_term.lock);
    zf_term.cursor_on = on;
    touch();
    pthread_mutex_unlock(&zf_term.lock);
}

void term_scroll_view(long lines) {
    Term *t = &zf_term;
    pthread_mutex_lock(&t->lock);
    long maxv = t->top - term_oldest();
    t->view += lines;
    if (t->view > maxv) t->view = maxv;
    if (t->view < 0) t->view = 0;
    touch();
    pthread_mutex_unlock(&t->lock);
}

void term_view_live(void) {
    Term *t = &zf_term;
    if (!t->view) return;
    pthread_mutex_lock(&t->lock);
    t->view = 0;
    touch();
    pthread_mutex_unlock(&t->lock);
}
