// SPDX-License-Identifier: MIT
//
// Full-screen editors on the UI thread: a source-file editor with Forth
// syntax colouring, a 16x64 block editor and a scrolling text viewer.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "../forth/zf.h"

void ed_open_file(const char *path, int line, int col, const char *message);
void ed_open_block(cell blk, const char *data, const char *file, const char *message);
void ed_open_viewer(const char *title, const char *text);
bool ed_active(void);
bool ed_is_viewer(void);
void ed_key(const ZfKey *k);
void ed_render(uint16_t *fb, uint64_t now_ms);
void ed_set_font(int font);
int ed_font(void);
// Results for the Forth side.
bool ed_take_result(int *result, cell *goto_blk, bool *modified, char *block_out);
void ed_autosave(void);
bool ed_dirty(void);   // needs a redraw
