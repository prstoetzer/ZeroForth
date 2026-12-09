// SPDX-License-Identifier: MIT
//
// The LCD front end: display (Linux framebuffer, SDL window or off-screen),
// keyboard, the terminal shown on the LCD, the editors and the help viewer.
// The UI runs on the main thread; Forth runs on its own thread.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "../forth/zf.h"
#include "lineedit.h"

enum { UI_FBDEV, UI_SDL, UI_HEADLESS };

typedef struct UiOptions {
    int backend;
    const char *fbdev;
    const char *kbd;
    int zoom;
    const char *script;     // headless: key script
    const char *shot_dir;   // headless: where SHOT writes PNGs
} UiOptions;

bool ui_start(const UiOptions *o, char *err, size_t errsz);
void ui_main_loop(void);            // returns when the program should exit
const ConsoleOps *ui_console(void);
const LineTerm *ui_lineterm(void);
void ui_wait_event(int ms);
bool ui_key_down(int evcode);
void ui_status(void);
void ui_exit(int code) __attribute__((noreturn));
bool ui_forth_ready(void);
void ui_forth_started(void);

// Editors (run on the UI thread while the Forth thread waits).
bool ui_edit_file_start(const char *path, int line, const char *message);
bool ui_edit_poll(int *result);
bool ui_block_edit_start(cell blk, char *data, const char *file, const char *message);
bool ui_block_edit_poll(int *result, cell *goto_blk, bool *modified);
void ui_show_text(const char *title, const char *text);
void ui_autosave(void);
