// SPDX-License-Identifier: MIT
//
// Line editor for ACCEPT, shared by the terminal (TTY) and LCD consoles.
// Non-blocking: le_start() then le_step() until it returns true, then le_end().
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "../forth/zf.h"

typedef struct LineTerm {
    void (*write)(const char *s, size_t n);  // text at the cursor, no wrapping
    void (*move_col)(int col);               // cursor to a column of the current row
    void (*clear_eol)(void);
    int (*col)(void);
    int (*cols)(void);
    void (*newline)(void);
    bool (*read_key)(ZfKey *k, int timeout_ms);
    void (*flush)(void);
    void (*clear_screen)(void);
    void (*scroll_view)(int pages);          // optional: scrollback (LCD)
    void (*set_color)(int fg);               // optional: -2 default
    bool batch;                              // stdin is not a terminal
    bool (*read_line)(char *buf, size_t max, size_t *len);  // batch mode
} LineTerm;

void le_start(const LineTerm *t, char *buf, cell max);
bool le_step(void);          // true when the line is complete
cell le_end(void);           // length, or -1 at end of input
cell le_accept_blocking(const LineTerm *t, char *buf, cell max);
int le_start_col(void);
bool le_active(void);

void le_history_load(const char *path);
void le_history_save(const char *path);
