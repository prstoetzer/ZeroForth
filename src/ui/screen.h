// SPDX-License-Identifier: MIT
//
// Drawing into the 320x170 RGB565 frame that goes to the display.
#pragma once

#include <stdint.h>

#include "display.h"
#include "fonts.h"
#include "term.h"

typedef struct Theme {
    uint32_t bg, fg, dim, accent, title_bg, title_fg, status_bg, status_fg, sel_bg, cursor, error, ok, warn;
    uint32_t comment, string, number, control, defining, name, gutter, gutter_bg;
} Theme;
extern const Theme zf_theme;

void scr_fill(uint16_t *fb, int x, int y, int w, int h, uint32_t rgb);
void scr_glyph(uint16_t *fb, int x, int y, const Font *f, uint32_t cp, uint16_t fg, int bg565, int attr);
// Draws UTF-8 text; bg < 0 = transparent.  Stops at max_x.  Returns the end x.
int scr_text(uint16_t *fb, int x, int y, const Font *f, const char *s, int n, uint32_t fg, int64_t bg, int max_x);
int scr_utf8_len(const char *s, int n);
void scr_render_term(uint16_t *fb, int y0, int height, const Font *f, int rows_from_bottom, bool cursor_visible);
