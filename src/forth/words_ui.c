// SPDX-License-Identifier: MIT
//
// Editor, LOCATE, block editor, fonts and the status bar.
#define _GNU_SOURCE
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "zf.h"

void __attribute__((weak)) zf_ui_set_font(int idx) { (void)idx; }
int __attribute__((weak)) zf_ui_font(void) { return 1; }
void __attribute__((weak)) zf_ui_status_bar(bool on) { (void)on; }
void __attribute__((weak)) zf_ui_toast(const char *m) { (void)m; }

static char edit_path[PATH_MAX];
static int edit_line;
static char block_scratch[1024];
static cell block_cur;
static cell block_goto;
static bool block_modified;

static void make_path(const char *s, size_t n, char *out, size_t outsz) {
    char name[PATH_MAX];
    snprintf(name, sizeof name, "%.*s", (int)n, s);
    if (zf_resolve_file(s, n, out, outsz)) return;
    // A new file: relative names go in the current directory; add .fs.
    char *dot = strrchr(name, '.');
    char *sl = strrchr(name, '/');
    bool ext = dot && (!sl || dot > sl);
    if (name[0] == '~' && name[1] == '/') {
        const char *h = getenv("HOME");
        snprintf(out, outsz, "%s%s%s", h ? h : "", name + 1, ext ? "" : ".fs");
    } else if (name[0] == '/') {
        snprintf(out, outsz, "%s%s", name, ext ? "" : ".fs");
    } else {
        char cwd[PATH_MAX];
        if (!getcwd(cwd, sizeof cwd)) snprintf(cwd, sizeof cwd, ".");
        snprintf(out, outsz, "%s/%s%s", cwd, name, ext ? "" : ".fs");
    }
}

// ( c-addr u -- ) remember the file to edit
static void w_edit_name(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    if (u == 0) {
        // No name: the file of the last error, else the last file edited.
        if (vm.last_error && vm.last_error_file[0]) {
            snprintf(edit_path, sizeof edit_path, "%s", vm.last_error_file);
            edit_line = (int)vm.last_error_line;
            return;
        }
        if (!edit_path[0]) make_path("scratch.fs", 10, edit_path, sizeof edit_path);
        return;
    }
    char p[PATH_MAX];
    make_path(a, (size_t)u, p, sizeof p);
    if (strcmp(p, edit_path) != 0) edit_line = 0;
    snprintf(edit_path, sizeof edit_path, "%s", p);
}

static bool error_in_edit_file(void) {
    return vm.last_error && vm.last_error_file[0] && strcmp(vm.last_error_file, edit_path) == 0;
}

static void w_edit_open(void) {
    char msg[300] = "";
    int line = edit_line;
    if (error_in_edit_file()) {
        char b[160];
        const char *t = vm_error_text(vm.last_error, b, sizeof b);
        if (vm.last_error == -13 && zf_err_detail[0])
            snprintf(msg, sizeof msg, "Line %ld: %s ? undefined word", (long)vm.last_error_line, zf_err_detail);
        else
            snprintf(msg, sizeof msg, "Line %ld: %s", (long)vm.last_error_line, t);
        line = (int)vm.last_error_line;
        vm.last_error = 0;
    }
    if (!zf_edit_file_start(edit_path, line, msg)) THROW(-21);
}

static void w_edit_poll(void) {
    int r;
    if (zf_edit_poll(&r)) {
        DPUSH(r);
        DPUSH(-1);
    } else {
        DPUSH(0);
    }
}

static void w_edit_path(void) {
    DPUSH(edit_path);
    DPUSH(strlen(edit_path));
}

static void w_edit_error_q(void) { DPUSH(error_in_edit_file() ? -1 : 0); }

static void w_clear_last_error(void) { vm.last_error = 0; }

static void w_locate(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    if (!n) THROW(-16);
    cell xt = vm_find(s, (size_t)n);
    if (!xt) {
        snprintf(zf_err_detail, sizeof zf_err_detail, "%.*s", (int)n, s);
        THROW(-13);
    }
    int file = H_FILE(xt);
    const char *fn = vm_file_name(file);
    if (file <= 0 || !strcmp(fn, "kernel.fs")) {
        zf_printf("%.*s is built in; try SEE %.*s or HELP %.*s", (int)n, s, (int)n, s, (int)n, s);
        zf_cr();
        DPUSH(0);
        return;
    }
    snprintf(edit_path, sizeof edit_path, "%s", fn);
    edit_line = H_LINE(xt);
    vm.last_error = 0;
    DPUSH(-1);
}

// ---------------------------------------------------------------- blocks
extern char *zf_block_address(cell blk);

static void w_block_edit_open(void) {
    NEED(1);
    cell blk = DPOP();
    char *b = zf_block_address(blk);
    if (!b) THROW(-35);
    memcpy(block_scratch, b, 1024);
    block_cur = blk;
    block_modified = false;
    extern void zf_block_file_name(char *out, size_t sz);
    char file[PATH_MAX];
    zf_block_file_name(file, sizeof file);
    if (!zf_block_edit_start(blk, block_scratch, file, "")) {
        zf_puts("The block editor needs the LCD. Use LIST, or EDIT a source file.");
        zf_cr();
        THROW(-21);
    }
}

static void w_block_edit_poll(void) {
    int r;
    cell g;
    bool m;
    if (zf_block_edit_poll(&r, &g, &m)) {
        block_goto = g;
        block_modified = block_modified || m;
        DPUSH(r);
        DPUSH(-1);
    } else {
        DPUSH(0);
    }
}

static void store_block(void) {
    char *b = zf_block_address(block_cur);
    if (!b) THROW(-35);
    memcpy(b, block_scratch, 1024);
    extern void zf_block_mark_updated(cell blk);
    zf_block_mark_updated(block_cur);
}

static void w_block_edit_save(void) {
    store_block();
    block_modified = false;
}

static void w_block_edit_store(void) {
    if (block_modified) store_block();
    block_modified = false;
}

static void w_bedit_goto(void) { DPUSH(block_goto > 0 ? block_goto : 1); }

// ---------------------------------------------------------------- display settings
static void w_font(void) {
    NEED(1);
    cell n = DPOP();
    if (n < 0 || n > 2) THROW(-24);
    zf_ui_set_font((int)n);
}
static void w_font_fetch(void) { DPUSH(zf_ui_font()); }
static void w_status_bar(void) {
    NEED(1);
    zf_ui_status_bar(DPOP() != 0);
}
static void w_toast(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    char buf[96];
    snprintf(buf, sizeof buf, "%.*s", (int)(u > 90 ? 90 : u), a);
    zf_ui_toast(buf);
}
// The keyboard part of the help text: from "KEYBOARD" to the next heading.
static void w_keys(void) {
    const char *t = zf_help_text();
    const char *k = strstr(t, "\nKEYBOARD\n");
    if (!k) {
        zf_show_text("ZeroForth help", t);
        return;
    }
    k++;
    const char *e = strstr(k, "\nTHE SCREEN\n");
    size_t n = e ? (size_t)(e - k) : strlen(k);
    char *part = vm_cstr(k, (cell)n);
    if (!part) THROW(-59);
    zf_show_text("Keys", part);
    free(part);
}
static void w_lcd_q(void) { DPUSH(zf_is_lcd() ? -1 : 0); }

static const CWord ui_words[] = {
    {"(EDIT-NAME)", w_edit_name, 0},
    {"(EDIT-OPEN)", w_edit_open, 0},
    {"(EDIT-POLL)", w_edit_poll, 0},
    {"(EDIT-PATH)", w_edit_path, 0},
    {"(EDIT-ERROR?)", w_edit_error_q, 0},
    {"(CLEAR-LAST-ERROR)", w_clear_last_error, 0},
    {"(LOCATE)", w_locate, 0},
    {"(BLOCK-EDIT-OPEN)", w_block_edit_open, 0},
    {"(BLOCK-EDIT-POLL)", w_block_edit_poll, 0},
    {"(BLOCK-EDIT-SAVE)", w_block_edit_save, 0},
    {"(BLOCK-EDIT-STORE)", w_block_edit_store, 0},
    {"(BEDIT-GOTO)", w_bedit_goto, 0},
    {"FONT", w_font, 0},
    {"FONT@", w_font_fetch, 0},
    {"STATUS-BAR", w_status_bar, 0},
    {"TOAST", w_toast, 0},
    {"KEYS", w_keys, 0},
    {"LCD?", w_lcd_q, 0},
};

void words_ui_init(void) { VM_REGISTER(ui_words); }
