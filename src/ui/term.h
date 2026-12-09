// SPDX-License-Identifier: MIT
//
// The terminal shown on the LCD: a grid of cells with colours, a scrollback
// ring, UTF-8 (with CP437 fallback) and a subset of ANSI escape sequences.
// Written by the Forth thread, drawn by the UI thread; all calls lock.
#pragma once

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "fonts.h"

#define TERM_LINES 2000
#define TERM_MAXCOLS 128

typedef struct Cell {
    uint16_t cp;
    uint16_t fg, bg;  // RGB565
    uint8_t attr;     // 1 bold, 2 underline, 4 inverse
    uint8_t pad;
} Cell;

typedef struct Term {
    pthread_mutex_t lock;
    Cell *buf;
    long top;           // absolute line of screen row 0
    long lines_used;    // highest absolute line touched + 1
    int cols, rows;
    int cx, cy;
    uint32_t fg, bg;    // RGB888
    uint8_t attr;
    Utf8 utf;
    int esc;            // 0 none, 1 ESC, 2 CSI
    char escbuf[40];
    int esclen;
    int saved_cx, saved_cy;
    bool cursor_on;     // program asked for a visible cursor (CURSOR!)
    long view;          // lines scrolled back (0 = live)
    volatile unsigned version;
    volatile int bell;
} Term;

extern Term zf_term;

#define TERM_DEFAULT_FG 0xD8DEE6
#define TERM_DEFAULT_BG 0x0B1016

static inline uint16_t rgb565(uint32_t c) {
    return (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F));
}
static inline uint32_t rgb888(uint16_t c) {
    uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    return ((r * 255 / 31) << 16) | ((g * 255 / 63) << 8) | (b * 255 / 31);
}

void term_init(int cols, int rows);
void term_resize(int cols, int rows);
void term_write(const char *s, size_t n);
void term_newline(void);
void term_page(void);
void term_at_xy(int x, int y);
void term_get_xy(int *x, int *y);
void term_set_col(int x);
void term_clear_eol(void);
void term_color(int fg, int bg);    // -1 keep, -2 default
void term_attr(int a);              // -1 reset
void term_cursor(bool on);
void term_scroll_view(long lines);  // positive = back in history
void term_view_live(void);
Cell *term_line(long abs_line);     // caller holds the lock
long term_oldest(void);
uint32_t term_ansi_color(int idx);
