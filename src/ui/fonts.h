// SPDX-License-Identifier: MIT
//
// Bitmap fonts (Spleen 5x8, 6x12, 8x16, 12x24) with procedurally drawn box
// drawing and block elements, plus the CP437 upper half.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct Font {
    int w, h;
    int n;
    const uint16_t *cps;
    const uint16_t *rows;
} Font;

#define ZF_NFONTS 4
extern const Font zf_fonts[ZF_NFONTS];

// Rows of the glyph for a code point (leftmost pixel in bit 15).  Missing
// glyphs get a substitute; box drawing is generated to fit the cell.
const uint16_t *font_glyph(const Font *f, uint32_t cp);
bool font_has(const Font *f, uint32_t cp);
uint32_t cp437_to_unicode(uint8_t b);

// Incremental UTF-8 decoder with CP437 fallback for stray high bytes.
typedef struct Utf8 {
    uint32_t cp;
    int need;
    uint8_t lead;
} Utf8;

// Feeds one byte; returns the number of code points written to out (0-2).
int utf8_feed(Utf8 *u, uint8_t b, uint32_t out[2]);
