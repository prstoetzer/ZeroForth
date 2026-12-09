// SPDX-License-Identifier: MIT
//
// Console I/O: EMIT TYPE CR KEY EKEY ACCEPT AT-XY PAGE, colours, key state.
#define _GNU_SOURCE
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "zf.h"

const ConsoleOps *zf_con;

// ---------------------------------------------------------------- output helpers
void zf_type(const char *s, size_t n) {
    cell out = vm.task->user[U_OUTFILE];
    if (out) {
        fwrite(s, 1, n, (FILE *)out);
        return;
    }
    if (zf_con) zf_con->type(s, n);
}

void zf_emit(int c) {
    char ch = (char)c;
    zf_type(&ch, 1);
}

void zf_cr(void) {
    cell out = vm.task->user[U_OUTFILE];
    if (out) {
        fputc('\n', (FILE *)out);
        return;
    }
    if (zf_con) zf_con->cr();
}

void zf_puts(const char *s) { zf_type(s, strlen(s)); }

// Start a new line unless the console cursor is already at the left edge.
void zf_fresh_line(void) {
    if (vm.task->user[U_OUTFILE]) return;
    int x = 0, y = 0;
    if (zf_con && zf_con->get_xy) zf_con->get_xy(&x, &y);
    if (x) zf_cr();
}

void zf_printf(const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n >= (int)sizeof buf) n = (int)sizeof buf - 1;
    zf_type(buf, (size_t)n);
}

void zf_spaces(cell n) {
    static const char sp[] = "                                                                ";
    while (n > 0) {
        cell k = n > 64 ? 64 : n;
        zf_type(sp, (size_t)k);
        n -= k;
    }
}

int zf_format(char *buf, size_t sz, cell n, int base, bool unsign) {
    char tmp[80];
    int i = 0;
    bool neg = !unsign && n < 0;
    ucell u = neg ? (ucell)0 - (ucell)n : (ucell)n;
    if (base < 2 || base > 36) base = 10;
    do {
        int d = (int)(u % (ucell)base);
        tmp[i++] = (char)(d < 10 ? '0' + d : 'A' + d - 10);
        u /= (ucell)base;
    } while (u && i < 78);
    if (neg) tmp[i++] = '-';
    int len = 0;
    while (i > 0 && (size_t)len + 1 < sz) buf[len++] = tmp[--i];
    buf[len] = 0;
    return len;
}

// ---------------------------------------------------------------- output words
static void w_emit(void) {
    NEED(1);
    zf_emit((int)DPOP());
}

static void w_type(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    if (u <= 0) return;
    // Copy first so a bad address faults here, not inside the console lock.
    char buf[512];
    while (u > 0) {
        cell k = u > (cell)sizeof buf ? (cell)sizeof buf : u;
        memcpy(buf, a, (size_t)k);
        zf_type(buf, (size_t)k);
        a += k;
        u -= k;
    }
}

static void w_cr(void) { zf_cr(); }
static void w_space(void) { zf_emit(' '); }
static void w_spaces(void) {
    NEED(1);
    zf_spaces(DPOP());
}
static void w_page(void) {
    if (zf_con) zf_con->page();
}
static void w_at_xy(void) {
    NEED(2);
    cell y = DPOP(), x = DPOP();
    if (zf_con) zf_con->at_xy((int)x, (int)y);
}
static void w_get_xy(void) {
    int x = 0, y = 0;
    if (zf_con && zf_con->get_xy) zf_con->get_xy(&x, &y);
    DPUSH(x);
    DPUSH(y);
}
static void w_form(void) {
    int c = 80, r = 24;
    if (zf_con && zf_con->size) zf_con->size(&c, &r);
    DPUSH(r);
    DPUSH(c);
}
static void w_cols(void) {
    int c = 80, r = 24;
    if (zf_con && zf_con->size) zf_con->size(&c, &r);
    DPUSH(c);
}
static void w_rows(void) {
    int c = 80, r = 24;
    if (zf_con && zf_con->size) zf_con->size(&c, &r);
    DPUSH(r);
}
static void w_emit_q(void) { DPUSH(-1); }
static void w_flush_out(void) {
    if (zf_con && zf_con->flush) zf_con->flush();
}

static void w_fg(void) {
    NEED(1);
    cell c = DPOP();
    if (zf_con && zf_con->color) zf_con->color((int)(c & 0xffffff), -1);
}
static void w_bg(void) {
    NEED(1);
    cell c = DPOP();
    if (zf_con && zf_con->color) zf_con->color(-1, (int)(c & 0xffffff));
}
static void w_normal(void) {
    if (zf_con && zf_con->attr) zf_con->attr(-1);
}
static void w_attr(void) {
    NEED(1);
    cell a = DPOP();
    if (zf_con && zf_con->attr) zf_con->attr((int)a);
}
static void w_cursor(void) {
    NEED(1);
    cell f = DPOP();
    if (zf_con && zf_con->cursor) zf_con->cursor(f != 0);
}
static void w_clear_eol(void) {
    if (zf_con && zf_con->clear_eol) zf_con->clear_eol();
}

// ---------------------------------------------------------------- input
static ZfKey pending;
static bool have_pending;

// A game that polls KEY-DOWN? leaves its key presses queued as characters;
// they are thrown away when the next line is read, so they don't end up at
// the prompt.
static bool keys_polled;

static void drain_keys(void) {
    have_pending = false;
    if (!zf_con || !zf_con->read_key) return;
    ZfKey k;
    for (int i = 0; i < 4096 && zf_con->read_key(&k, 0); i++) {
    }
}


static bool fetch_event(int timeout) {
    if (have_pending) return true;
    if (!zf_con || !zf_con->read_key) return false;
    if (zf_con->read_key(&pending, timeout)) {
        have_pending = true;
        return true;
    }
    return false;
}

static void w_key_q(void) {
    while (fetch_event(0)) {
        if (pending.code < 256) {
            DPUSH(-1);
            return;
        }
        have_pending = false;  // non-character events are discarded
    }
    DPUSH(0);
}

static void w_ekey_q(void) { DPUSH(fetch_event(0) ? -1 : 0); }

// (KEY) and (EKEY) assume the caller already waited (with PAUSE) for input.
static void w_paren_key(void) {
    for (;;) {
        if (!fetch_event(-1)) {
            if (vm.irq) {
                vm.irq = 0;
                THROW(-28);
            }
            continue;
        }
        have_pending = false;
        if (pending.code < 256) {
            DPUSH(pending.code);
            return;
        }
    }
}

static void w_paren_ekey(void) {
    while (!fetch_event(-1)) {
        if (vm.irq) {
            vm.irq = 0;
            THROW(-28);
        }
    }
    have_pending = false;
    DPUSH(pending.code);
}

static void w_wait_event(void) {
    NEED(1);
    cell ms = DPOP();
    if (vm.irq) {
        vm.irq = 0;
        THROW(-28);
    }
    if (have_pending) return;
    zf_wait_event((int)ms);
    if (vm.irq) {
        vm.irq = 0;
        THROW(-28);
    }
}

static void w_ekey_to_char(void) {
    NEED(1);
    cell x = DS(0);
    if (x >= 0 && x < 256) {
        DPUSH(-1);
    } else {
        DPUSH(0);
    }
}

static void w_ekey_to_fkey(void) {
    NEED(1);
    cell x = DS(0);
    DPUSH((x & ZK_SPECIAL) ? -1 : 0);
}

static void w_accept_start(void) {
    if (keys_polled) {
        keys_polled = false;
        drain_keys();
    }
    NEED(2);
    cell n = DPOP();
    char *a = (char *)DPOP();
    zf_accept_start(a, n);
}
static void w_accept_step(void) { DPUSH(zf_accept_step() ? -1 : 0); }
static void w_accept_end(void) { DPUSH(zf_accept_end()); }

// Character or K-* code to a Linux key code for KEY-DOWN?.
static int key_to_evcode(cell k) {
    static const char row1[] = "1234567890";
    static const char rowq[] = "qwertyuiop";
    static const char rowa[] = "asdfghjkl";
    static const char rowz[] = "zxcvbnm";
    if (k >= 'A' && k <= 'Z') k += 32;
    for (int i = 0; row1[i]; i++)
        if (k == row1[i]) return 2 + i;
    for (int i = 0; rowq[i]; i++)
        if (k == rowq[i]) return 16 + i;
    for (int i = 0; rowa[i]; i++)
        if (k == rowa[i]) return 30 + i;
    for (int i = 0; rowz[i]; i++)
        if (k == rowz[i]) return 44 + i;
    switch (k & ~(ZK_SHIFT | ZK_CTRL | ZK_ALT)) {
        case ' ': return 57;
        case 13: case 10: return 28;
        case 8: case 127: return 14;
        case 9: return 15;
        case 27: return 1;
        case ZK_UP: return 103;
        case ZK_DOWN: return 108;
        case ZK_LEFT: return 105;
        case ZK_RIGHT: return 106;
        case ZK_HOME: return 102;
        case ZK_END: return 107;
        case ZK_PRIOR: return 104;
        case ZK_NEXT: return 109;
        case ZK_INSERT: return 110;
        case ZK_DELETE: return 111;
        default: break;
    }
    if ((k & ~0xff) == 0x20000) return (int)(k & 0x3ff);  // raw evcode: n $20000 OR
    return -1;
}

static void w_key_down(void) {
    NEED(1);
    keys_polled = true;
    int ev = key_to_evcode(DS(0));
    DS(0) = (ev >= 0 && zf_key_down(ev)) ? -1 : 0;
}

static void w_status(void) { zf_status_update(); }

static const CWord io_words[] = {
    {"EMIT", w_emit, 0},
    {"TYPE", w_type, 0},
    {"CR", w_cr, 0},
    {"SPACE", w_space, 0},
    {"SPACES", w_spaces, 0},
    {"PAGE", w_page, 0},
    {"AT-XY", w_at_xy, 0},
    {"AT-XY?", w_get_xy, 0},
    {"FORM", w_form, 0},
    {"COLS", w_cols, 0},
    {"ROWS", w_rows, 0},
    {"EMIT?", w_emit_q, 0},
    {"FLUSH-OUTPUT", w_flush_out, 0},
    {"FG", w_fg, 0},
    {"BG", w_bg, 0},
    {"NORMAL", w_normal, 0},
    {"ATTR!", w_attr, 0},
    {"CURSOR!", w_cursor, 0},
    {"CLEAR-EOL", w_clear_eol, 0},
    {"KEY?", w_key_q, 0},
    {"EKEY?", w_ekey_q, 0},
    {"(KEY)", w_paren_key, 0},
    {"(EKEY)", w_paren_ekey, 0},
    {"(WAIT-EVENT)", w_wait_event, 0},
    {"EKEY>CHAR", w_ekey_to_char, 0},
    {"EKEY>FKEY", w_ekey_to_fkey, 0},
    {"(ACCEPT-START)", w_accept_start, 0},
    {"(ACCEPT-STEP)", w_accept_step, 0},
    {"(ACCEPT-END)", w_accept_end, 0},
    {"KEY-DOWN?", w_key_down, 0},
    {"(STATUS)", w_status, 0},
};

void words_io_init(void) {
    VM_REGISTER(io_words);
    vm.xt_type = vm_find("TYPE", 4);
    static const struct {
        const char *n;
        cell v;
    } k[] = {
        {"K-UP", ZK_UP},         {"K-DOWN", ZK_DOWN},       {"K-LEFT", ZK_LEFT},     {"K-RIGHT", ZK_RIGHT},
        {"K-HOME", ZK_HOME},     {"K-END", ZK_END},         {"K-PRIOR", ZK_PRIOR},   {"K-NEXT", ZK_NEXT},
        {"K-INSERT", ZK_INSERT}, {"K-DELETE", ZK_DELETE},   {"K-F1", ZK_F1},         {"K-F2", ZK_F2},
        {"K-F3", ZK_F3},         {"K-F4", ZK_F4},           {"K-F5", ZK_F5},         {"K-F6", ZK_F6},
        {"K-F7", ZK_F7},         {"K-F8", ZK_F8},           {"K-F9", ZK_F9},         {"K-F10", ZK_F10},
        {"K-F11", ZK_F11},       {"K-F12", ZK_F12},         {"K-HELP", ZK_HELP},     {"K-PRINT", ZK_PRINT},
        {"K-MUTE", ZK_MUTE},     {"K-VOLUME-UP", ZK_VOLUP}, {"K-VOLUME-DOWN", ZK_VOLDOWN},
        {"K-BRIGHTNESS-UP", ZK_BRIGHTUP}, {"K-BRIGHTNESS-DOWN", ZK_BRIGHTDOWN},
        {"K-PLAY", ZK_PLAYPAUSE}, {"K-PREV", ZK_PREVSONG}, {"K-NEXT-TRACK", ZK_NEXTSONG},
        {"K-SHIFT-MASK", ZK_SHIFT}, {"K-CTRL-MASK", ZK_CTRL}, {"K-ALT-MASK", ZK_ALT},
        {"K-ENTER", 13},         {"K-ESC", 27},             {"K-BACKSPACE", 8},      {"K-TAB", 9},
    };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) vm_define_constant(k[i].n, k[i].v);
}
