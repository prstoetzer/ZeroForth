// SPDX-License-Identifier: MIT
//
// Glue between the Forth word sets and the platform (console, display,
// keyboard, audio).  Implemented in src/ui and src/hw.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "vm.h"

// ---------------------------------------------------------------- key events
// EKEY values: characters are 0..255; special keys are ZK_* codes ORed with
// modifier bits.  The constants are visible in Forth as K-UP, K-SHIFT-MASK...
enum {
    ZK_SPECIAL = 0x10000,
    ZK_UP = ZK_SPECIAL + 1,
    ZK_DOWN,
    ZK_LEFT,
    ZK_RIGHT,
    ZK_HOME,
    ZK_END,
    ZK_PRIOR,
    ZK_NEXT,
    ZK_INSERT,
    ZK_DELETE,
    ZK_F1,
    ZK_F2,
    ZK_F3,
    ZK_F4,
    ZK_F5,
    ZK_F6,
    ZK_F7,
    ZK_F8,
    ZK_F9,
    ZK_F10,
    ZK_F11,
    ZK_F12,
    ZK_HELP,
    ZK_PRINT,
    ZK_MUTE,
    ZK_VOLUP,
    ZK_VOLDOWN,
    ZK_BRIGHTUP,
    ZK_BRIGHTDOWN,
    ZK_PLAYPAUSE,
    ZK_PREVSONG,
    ZK_NEXTSONG,
    ZK_ESC_LONG,
    ZK_SHIFT = 0x100000,
    ZK_CTRL = 0x200000,
    ZK_ALT = 0x400000,
};

typedef struct ZfKey {
    int32_t code;     // EKEY value (char or ZK_*), modifiers included for specials
    uint16_t evcode;  // raw Linux key code (0 if synthetic)
    uint8_t ch;       // character (0 if none)
    uint8_t mods;     // 1 shift, 2 ctrl, 4 alt
} ZfKey;

// ---------------------------------------------------------------- console
// Implemented by the active front end (LCD terminal or TTY).
typedef struct ConsoleOps {
    void (*type)(const char *s, size_t n);
    void (*cr)(void);
    void (*page)(void);
    void (*at_xy)(int x, int y);
    void (*get_xy)(int *x, int *y);
    void (*size)(int *cols, int *rows);
    void (*color)(int fg, int bg);         // -1 keeps the current value
    void (*attr)(int attr);                 // bit 0 bold, 1 underline, 2 inverse
    void (*flush)(void);
    bool (*key_ready)(void);
    bool (*read_key)(ZfKey *k, int timeout_ms);   // timeout -1 = forever
    cell (*accept)(char *buf, cell max);    // line editor
    void (*cursor)(bool visible);
    void (*clear_eol)(void);
} ConsoleOps;

extern const ConsoleOps *zf_con;

// Output that honours OUTFILE redirection.
void zf_type(const char *s, size_t n);
void zf_emit(int c);
void zf_cr(void);
void zf_fresh_line(void);
const char *zf_short_path(const char *path);
void zf_puts(const char *s);
void zf_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void zf_spaces(cell n);

// Number formatting in the current base.
int zf_format(char *buf, size_t sz, cell n, int base, bool unsign);

// Line editor for ACCEPT (non-blocking steps so other tasks keep running).
void zf_accept_start(char *buf, cell max);
bool zf_accept_step(void);
cell zf_accept_end(void);
int zf_accept_column(void);

// Platform services.
void zf_bye(int code) __attribute__((noreturn));
bool zf_key_down(int evcode);           // physical key held (games)
void zf_status_update(void);            // push stack depth / base to the status bar
bool zf_is_lcd(void);                   // console is the LCD front end
void zf_wait_event(int ms);             // sleep until a key arrives or ms elapse
void zf_at_prompt(void);                // back at the prompt: auto-show, split view

// Editor bridge (LCD front end); returns false when unavailable.
typedef enum { ED_DONE, ED_RUN, ED_PREV_BLOCK, ED_NEXT_BLOCK, ED_LOAD_BLOCK, ED_GOTO_BLOCK, ED_SAVE } EdResult;
bool zf_edit_file_start(const char *path, int line, const char *message);
bool zf_edit_poll(int *result);         // true when the editor has closed
bool zf_block_edit_start(cell blk, char *data, const char *file, const char *message);
bool zf_block_edit_poll(int *result, cell *goto_blk, bool *modified);

// Help viewer.
void zf_show_text(const char *title, const char *text);
const char *zf_glossary(size_t *len);
const char *zf_help_text(void);

// Paths.
const char *zf_home_dir(void);          // ~/forth
const char *zf_data_dir(void);          // /usr/share/zeroforth (or build tree)
bool zf_resolve_file(const char *name, size_t n, char *out, size_t outsz);

// Block buffers (used by SOURCE when BLK is non-zero).
char *zf_block_address(cell blk);

// Extra detail for the next error message (undefined word, file name).
extern char zf_err_detail[512];

// Error report (also used by the editor's "run" command).
void zf_report_error(cell code);
void zf_clear_error(void);
