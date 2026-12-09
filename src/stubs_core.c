// SPDX-License-Identifier: MIT
//
// Stand-ins for the screen, sound and hardware parts, for building just the
// Forth core with the terminal console (cmake -DZF_STUB_UI=ON).
#include "forth/zf.h"
#include "ui/ui.h"
#include <stdlib.h>
void words_gfx_init(void) {}
// The kernel's sound, editor and network words need these to compile.
static void w_drop2(void) {
    NEED(2);
    vm.sp -= 2;
}
static void w_false(void) { DPUSH(0); }
static void w_unsupported(void) { THROW(-21); }
static const CWord stub_words[] = {
    {"SOUND", w_drop2, 0},
    {"SOUND-BUSY?", w_false, 0},
    {"(EDIT-NAME)", w_unsupported, 0},
    {"(EDIT-OPEN)", w_unsupported, 0},
    {"(EDIT-POLL)", w_unsupported, 0},
    {"(EDIT-PATH)", w_unsupported, 0},
    {"(EDIT-ERROR?)", w_unsupported, 0},
    {"(CLEAR-LAST-ERROR)", w_unsupported, 0},
    {"(LOCATE)", w_unsupported, 0},
    {"(BLOCK-EDIT-OPEN)", w_unsupported, 0},
    {"(BLOCK-EDIT-POLL)", w_unsupported, 0},
    {"(BLOCK-EDIT-SAVE)", w_unsupported, 0},
    {"(BLOCK-EDIT-STORE)", w_unsupported, 0},
    {"(BEDIT-GOTO)", w_unsupported, 0},
    {"(TCP-ACCEPT)", w_unsupported, 0},
};
void words_sound_init(void) { VM_REGISTER(stub_words); }
void words_hw_init(void) {}
void words_net_init(void) {}
void words_ui_init(void) {}
void zf_audio_shutdown(void) {}
void zf_hw_shutdown(void) {}
bool ui_start(const UiOptions *o, char *err, size_t errsz) { (void)o; snprintf(err, errsz, "LCD front end not built"); return false; }
void ui_main_loop(void) {}
const ConsoleOps *ui_console(void) { return NULL; }
const LineTerm *ui_lineterm(void) { return NULL; }
void ui_wait_event(int ms) { (void)ms; }
bool ui_key_down(int e) { (void)e; return false; }
void ui_status(void) {}
void ui_exit(int code) { exit(code); }
bool ui_edit_file_start(const char *p, int l, const char *m) { (void)p; (void)l; (void)m; return false; }
bool ui_edit_poll(int *r) { *r = 0; return true; }
bool ui_block_edit_start(cell b, char *d, const char *f, const char *m) { (void)b; (void)d; (void)f; (void)m; return false; }
bool ui_block_edit_poll(int *r, cell *g, bool *m) { *r = 0; *g = 0; *m = false; return true; }
void ui_show_text(const char *t, const char *x) { (void)t; (void)x; }
void zf_at_prompt(void) {}
