// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "editor.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "screen.h"

#define UNDO_MAX 100

typedef struct {
    char *s;
    int len, cap;
} Line;

enum { M_NONE, M_TEXT, M_BLOCK, M_VIEW };
enum { P_NONE, P_FIND, P_REPL1, P_REPL2, P_GOTO, P_SAVEAS, P_QUIT, P_GOTO_BLOCK };
enum { K_OTHER, K_TYPE, K_DEL };

static struct {
    int mode;
    char path[PATH_MAX];
    Line *L;
    int n, cap;
    int cy, cx, want, top, left;
    bool modified, overwrite, numbers;
    bool mark;
    int my, mx;
    char *undo[UNDO_MAX];
    int ucy[UNDO_MAX], ucx[UNDO_MAX], nundo;
    char *redo[UNDO_MAX];
    int rcy[UNDO_MAX], rcx[UNDO_MAX], nredo;
    int last_kind, last_y, last_x;
    int prompt;
    char plabel[48], pbuf[256];
    int plen;
    char find[256], repl[256];
    char msg[200];
    uint32_t msg_col;
    uint64_t msg_until;
    cell blk;
    char bdata[1024], bfile[256];
    bool bins;
    int bcx, bcy;  // block cursor (kept between blocks)
    char vtitle[64];
    char **vl;
    int vn, vtop;
    char *vtext;
    bool overlay;  // viewer shown over the text or block editor
    bool has_result;
    int result;
    cell goto_blk;
    bool result_modified;
    int font;
    bool dirty;
    uint64_t now;
} E = {.font = 1, .numbers = true};

static char *clip;
static size_t clip_len;

bool ed_active(void) { return E.mode != M_NONE; }
bool ed_is_viewer(void) { return E.mode == M_VIEW; }
bool ed_dirty(void) { return E.dirty; }
int ed_font(void) { return E.font; }

static void message(uint32_t col, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void message(uint32_t col, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(E.msg, sizeof E.msg, fmt, ap);
    va_end(ap);
    E.msg_col = col;
    E.msg_until = E.now + 4000;
    E.dirty = true;
}

// ---------------------------------------------------------------- buffer
static void line_reserve(Line *l, int n) {
    if (n + 1 <= l->cap) return;
    int c = l->cap ? l->cap : 16;
    while (c < n + 1) c *= 2;
    l->s = realloc(l->s, (size_t)c);
    l->cap = c;
}

static void lines_reserve(int n) {
    if (n <= E.cap) return;
    int c = E.cap ? E.cap : 64;
    while (c < n) c *= 2;
    E.L = realloc(E.L, (size_t)c * sizeof *E.L);
    memset(E.L + E.cap, 0, (size_t)(c - E.cap) * sizeof *E.L);
    E.cap = c;
}

static void insert_line(int at, const char *s, int len) {
    lines_reserve(E.n + 1);
    memmove(E.L + at + 1, E.L + at, (size_t)(E.n - at) * sizeof *E.L);
    Line *l = &E.L[at];
    memset(l, 0, sizeof *l);
    line_reserve(l, len);
    if (len) memcpy(l->s, s, (size_t)len);
    l->len = len;
    l->s[len] = 0;
    E.n++;
}

static void delete_line(int at) {
    free(E.L[at].s);
    memmove(E.L + at, E.L + at + 1, (size_t)(E.n - at - 1) * sizeof *E.L);
    E.n--;
    memset(&E.L[E.n], 0, sizeof E.L[E.n]);
    if (E.n == 0) insert_line(0, "", 0);
}

static void free_buffer(void) {
    for (int i = 0; i < E.n; i++) free(E.L[i].s);
    E.n = 0;
}

static void clear_history(void) {
    for (int i = 0; i < E.nundo; i++) free(E.undo[i]);
    for (int i = 0; i < E.nredo; i++) free(E.redo[i]);
    E.nundo = E.nredo = 0;
    E.last_kind = K_OTHER;
}

static char *serialize(size_t *len) {
    size_t total = 0;
    for (int i = 0; i < E.n; i++) total += (size_t)E.L[i].len + 1;
    char *s = malloc(total + 1);
    size_t o = 0;
    for (int i = 0; i < E.n; i++) {
        memcpy(s + o, E.L[i].s, (size_t)E.L[i].len);
        o += (size_t)E.L[i].len;
        s[o++] = '\n';
    }
    s[o] = 0;
    if (len) *len = o;
    return s;
}

static void load_text(const char *s, size_t n) {
    free_buffer();
    size_t start = 0;
    for (size_t i = 0; i <= n; i++) {
        if (i == n || s[i] == '\n') {
            if (i == n && i == start && E.n > 0) break;  // final newline
            int len = (int)(i - start);
            if (len > 0 && s[start + (size_t)len - 1] == '\r') len--;
            insert_line(E.n, s + start, len);
            start = i + 1;
        }
    }
    if (E.n == 0) insert_line(0, "", 0);
}

static bool load_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        free_buffer();
        insert_line(0, "", 0);
        return errno == ENOENT;
    }
    size_t cap = 8192, n = 0;
    char *buf = malloc(cap);
    size_t k;
    while ((k = fread(buf + n, 1, cap - n, f)) > 0) {
        n += k;
        if (n == cap) {
            cap *= 2;
            buf = realloc(buf, cap);
        }
    }
    fclose(f);
    load_text(buf, n);
    free(buf);
    return true;
}

static bool save_file(const char *path) {
    char tmp[PATH_MAX + 8];
    snprintf(tmp, sizeof tmp, "%s.tmp~", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) {
        message(zf_theme.error, "Cannot save: %s", strerror(errno));
        return false;
    }
    size_t len;
    char *s = serialize(&len);
    // A buffer that is one empty line is an empty file.
    if (E.n == 1 && E.L[0].len == 0) len = 0;
    bool ok = fwrite(s, 1, len, f) == len;
    free(s);
    ok = fclose(f) == 0 && ok;
    struct stat st;
    if (ok && stat(path, &st) == 0) chmod(tmp, st.st_mode & 07777);
    if (ok && rename(tmp, path) != 0) ok = false;
    if (!ok) {
        unlink(tmp);
        message(zf_theme.error, "Cannot save: %s", strerror(errno));
        return false;
    }
    E.modified = false;
    message(zf_theme.ok, "Saved %d lines", E.n);
    return true;
}

// ---------------------------------------------------------------- UTF-8 columns
static int dcol(const Line *l, int b) {
    int c = 0;
    for (int i = 0; i < b && i < l->len; i++)
        if (((unsigned char)l->s[i] & 0xC0) != 0x80) c++;
    return c;
}

static int bidx(const Line *l, int col) {
    int c = 0, i = 0;
    while (i < l->len) {
        if (((unsigned char)l->s[i] & 0xC0) != 0x80) {
            if (c == col) return i;
            c++;
        }
        i++;
    }
    return l->len;
}

static int next_b(const Line *l, int b) {
    if (b >= l->len) return l->len;
    b++;
    while (b < l->len && ((unsigned char)l->s[b] & 0xC0) == 0x80) b++;
    return b;
}

static int prev_b(const Line *l, int b) {
    if (b <= 0) return 0;
    b--;
    while (b > 0 && ((unsigned char)l->s[b] & 0xC0) == 0x80) b--;
    return b;
}

// ---------------------------------------------------------------- undo
static void snapshot(int kind) {
    if (kind != K_OTHER && kind == E.last_kind && E.cy == E.last_y) {
        E.last_x = E.cx;
        return;
    }
    E.last_kind = kind;
    E.last_y = E.cy;
    E.last_x = E.cx;
    if (E.nundo == UNDO_MAX) {
        free(E.undo[0]);
        memmove(E.undo, E.undo + 1, (UNDO_MAX - 1) * sizeof E.undo[0]);
        memmove(E.ucy, E.ucy + 1, (UNDO_MAX - 1) * sizeof E.ucy[0]);
        memmove(E.ucx, E.ucx + 1, (UNDO_MAX - 1) * sizeof E.ucx[0]);
        E.nundo--;
    }
    E.undo[E.nundo] = serialize(NULL);
    E.ucy[E.nundo] = E.cy;
    E.ucx[E.nundo] = E.cx;
    E.nundo++;
    for (int i = 0; i < E.nredo; i++) free(E.redo[i]);
    E.nredo = 0;
}

static void restore_state(const char *s, int cy, int cx) {
    load_text(s, strlen(s));
    if (E.n > 1 && E.L[E.n - 1].len == 0) delete_line(E.n - 1);
    E.cy = cy < E.n ? cy : E.n - 1;
    E.cx = cx <= E.L[E.cy].len ? cx : E.L[E.cy].len;
    E.mark = false;
    E.modified = true;
}

static void undo(void) {
    if (!E.nundo) {
        message(zf_theme.warn, "Nothing to undo");
        return;
    }
    if (E.nredo < UNDO_MAX) {
        E.redo[E.nredo] = serialize(NULL);
        E.rcy[E.nredo] = E.cy;
        E.rcx[E.nredo] = E.cx;
        E.nredo++;
    }
    E.nundo--;
    restore_state(E.undo[E.nundo], E.ucy[E.nundo], E.ucx[E.nundo]);
    free(E.undo[E.nundo]);
    E.last_kind = K_OTHER;
}

static void redo(void) {
    if (!E.nredo) {
        message(zf_theme.warn, "Nothing to redo");
        return;
    }
    if (E.nundo < UNDO_MAX) {
        E.undo[E.nundo] = serialize(NULL);
        E.ucy[E.nundo] = E.cy;
        E.ucx[E.nundo] = E.cx;
        E.nundo++;
    }
    E.nredo--;
    restore_state(E.redo[E.nredo], E.rcy[E.nredo], E.rcx[E.nredo]);
    free(E.redo[E.nredo]);
    E.last_kind = K_OTHER;
}

// ---------------------------------------------------------------- editing primitives
static void sel_bounds(int *y1, int *x1, int *y2, int *x2) {
    if (E.my < E.cy || (E.my == E.cy && E.mx <= E.cx)) {
        *y1 = E.my;
        *x1 = E.mx;
        *y2 = E.cy;
        *x2 = E.cx;
    } else {
        *y1 = E.cy;
        *x1 = E.cx;
        *y2 = E.my;
        *x2 = E.mx;
    }
}

static char *get_range(int y1, int x1, int y2, int x2, size_t *len) {
    size_t cap = 64, n = 0;
    char *s = malloc(cap);
    for (int y = y1; y <= y2; y++) {
        int a = y == y1 ? x1 : 0, b = y == y2 ? x2 : E.L[y].len;
        size_t need = n + (size_t)(b - a) + 2;
        if (need > cap) {
            while (cap < need) cap *= 2;
            s = realloc(s, cap);
        }
        memcpy(s + n, E.L[y].s + a, (size_t)(b - a));
        n += (size_t)(b - a);
        if (y < y2) s[n++] = '\n';
    }
    s[n] = 0;
    *len = n;
    return s;
}

static void delete_range(int y1, int x1, int y2, int x2) {
    Line *a = &E.L[y1];
    Line *b = &E.L[y2];
    int tail = b->len - x2;
    line_reserve(a, x1 + tail);
    memmove(a->s + x1, b->s + x2, (size_t)tail);
    a->len = x1 + tail;
    a->s[a->len] = 0;
    for (int y = y2; y > y1; y--) delete_line(y);
    E.cy = y1;
    E.cx = x1;
    E.modified = true;
}

static void insert_text(const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) {
        Line *l = &E.L[E.cy];
        if (s[i] == '\n') {
            insert_line(E.cy + 1, l->s + E.cx, l->len - E.cx);
            l = &E.L[E.cy];
            l->len = E.cx;
            l->s[l->len] = 0;
            E.cy++;
            E.cx = 0;
            continue;
        }
        if (s[i] == '\r') continue;
        line_reserve(l, l->len + 1);
        memmove(l->s + E.cx + 1, l->s + E.cx, (size_t)(l->len - E.cx));
        l->s[E.cx] = s[i];
        l->len++;
        l->s[l->len] = 0;
        E.cx++;
    }
    E.modified = true;
}

static bool delete_selection(void) {
    if (!E.mark) return false;
    int y1, x1, y2, x2;
    sel_bounds(&y1, &x1, &y2, &x2);
    E.mark = false;
    if (y1 == y2 && x1 == x2) return false;
    delete_range(y1, x1, y2, x2);
    return true;
}

static void set_clip(char *s, size_t n) {
    free(clip);
    clip = s;
    clip_len = n;
}

static void fix_cursor(void) {
    if (E.cy >= E.n) E.cy = E.n - 1;
    if (E.cy < 0) E.cy = 0;
    if (E.cx > E.L[E.cy].len) E.cx = E.L[E.cy].len;
    if (E.cx < 0) E.cx = 0;
}

// ---------------------------------------------------------------- geometry
static const Font *efont(void) { return &zf_fonts[(E.mode == M_BLOCK && !E.overlay) ? 0 : E.font]; }
static int ecols(void) { return SCREEN_W / efont()->w; }
static int erows(void) { return SCREEN_H / efont()->h; }
static int body_rows(void) { return erows() - 2; }
static int gutter(void) {
    if (!E.numbers) return 0;
    int d = 1, n = E.n;
    while (n >= 10) {
        n /= 10;
        d++;
    }
    return (d < 3 ? 3 : d) + 1;
}
static int text_cols(void) { return ecols() - gutter(); }

static void scroll_to_cursor(void) {
    int br = body_rows();
    if (E.cy < E.top) E.top = E.cy;
    if (E.cy >= E.top + br) E.top = E.cy - br + 1;
    if (E.top < 0) E.top = 0;
    int c = dcol(&E.L[E.cy], E.cx), tc = text_cols();
    if (c < E.left) E.left = c;
    if (c >= E.left + tc) E.left = c - tc + 1;
    if (E.left < 0) E.left = 0;
}

// ---------------------------------------------------------------- search
static bool ci_match(const char *s, const char *p, int n) {
    for (int i = 0; i < n; i++)
        if (tolower((unsigned char)s[i]) != tolower((unsigned char)p[i])) return false;
    return true;
}

static bool find_next(bool forward, bool from_next) {
    int plen = (int)strlen(E.find);
    if (!plen) return false;
    int y = E.cy, x = E.cx;
    if (forward && from_next) x = E.cx + 1;
    for (int pass = 0; pass <= E.n; pass++) {
        Line *l = &E.L[y];
        if (forward) {
            for (int i = x; i + plen <= l->len; i++)
                if (ci_match(l->s + i, E.find, plen)) {
                    E.cy = y;
                    E.cx = i;
                    E.mark = true;
                    E.my = y;
                    E.mx = i + plen;
                    return true;
                }
            y = (y + 1) % E.n;
            x = 0;
        } else {
            for (int i = (x - 1 < l->len - plen ? x - 1 : l->len - plen); i >= 0; i--)
                if (ci_match(l->s + i, E.find, plen)) {
                    E.cy = y;
                    E.cx = i;
                    E.mark = true;
                    E.my = y;
                    E.mx = i + plen;
                    return true;
                }
            y = (y - 1 + E.n) % E.n;
            x = E.L[y].len;
        }
    }
    return false;
}

static int replace_all(void) {
    int plen = (int)strlen(E.find), rlen = (int)strlen(E.repl), count = 0;
    if (!plen) return 0;
    snapshot(K_OTHER);
    for (int y = 0; y < E.n; y++) {
        Line *l = &E.L[y];
        for (int i = 0; i + plen <= l->len;) {
            if (ci_match(l->s + i, E.find, plen)) {
                line_reserve(l, l->len - plen + rlen);
                memmove(l->s + i + rlen, l->s + i + plen, (size_t)(l->len - i - plen));
                memcpy(l->s + i, E.repl, (size_t)rlen);
                l->len += rlen - plen;
                l->s[l->len] = 0;
                i += rlen;
                count++;
            } else {
                i++;
            }
        }
    }
    if (count) E.modified = true;
    fix_cursor();
    return count;
}

// ---------------------------------------------------------------- open / close
static void reset_common(void) {
    E.overlay = false;
    E.prompt = P_NONE;
    E.msg[0] = 0;
    E.mark = false;
    E.has_result = false;
    E.dirty = true;
}

void ed_open_file(const char *path, int line, int col, const char *msg) {
    reset_common();
    clear_history();
    snprintf(E.path, sizeof E.path, "%s", path);
    bool ok = load_file(path);
    E.mode = M_TEXT;
    E.modified = false;
    E.overwrite = false;
    E.cy = line > 0 ? line - 1 : 0;
    E.cx = 0;
    fix_cursor();
    if (col > 0) E.cx = bidx(&E.L[E.cy], col);
    fix_cursor();
    E.top = E.cy - body_rows() / 2;
    if (E.top < 0) E.top = 0;
    E.left = 0;
    if (msg && *msg)
        message(zf_theme.error, "%s", msg);
    else if (!ok)
        message(zf_theme.error, "Cannot read %s", path);
    else if (access(path, F_OK) != 0)
        message(zf_theme.warn, "New file");
    E.msg_until = E.now + 8000;
}

void ed_open_block(cell blk, const char *data, const char *file, const char *msg) {
    reset_common();
    E.mode = M_BLOCK;
    E.blk = blk;
    memcpy(E.bdata, data, 1024);
    for (int i = 0; i < 1024; i++)
        if ((unsigned char)E.bdata[i] < ' ') E.bdata[i] = ' ';
    snprintf(E.bfile, sizeof E.bfile, "%s", file ? file : "");
    E.modified = false;
    E.cy = E.bcy;
    E.cx = E.bcx;
    if (msg && *msg) message(zf_theme.error, "%s", msg);
}

static void wrap_viewer(void) {
    for (int i = 0; i < E.vn; i++) free(E.vl[i]);
    free(E.vl);
    E.vl = NULL;
    E.vn = 0;
    int cols = ecols() - 1;
    int cap = 0;
    const char *p = E.vtext;
    while (*p) {
        const char *nl = strchr(p, '\n');
        int len = nl ? (int)(nl - p) : (int)strlen(p);
        int start = 0;
        do {
            // Break at the last space that fits.
            int take = len - start, cut = take;
            int chars = scr_utf8_len(p + start, take);
            if (chars > cols) {
                int c = 0, i = 0, lastsp = -1;
                while (i < take && c < cols) {
                    if (p[start + i] == ' ') lastsp = i;
                    if (((unsigned char)p[start + i] & 0xC0) != 0x80) c++;
                    i++;
                }
                while (i < take && ((unsigned char)p[start + i] & 0xC0) == 0x80) i++;
                cut = lastsp > cols / 3 ? lastsp + 1 : i;
            }
            if (E.vn == cap) {
                cap = cap ? cap * 2 : 128;
                E.vl = realloc(E.vl, (size_t)cap * sizeof *E.vl);
            }
            int l = cut;
            while (l > 0 && p[start + l - 1] == ' ' && cut != take) l--;
            E.vl[E.vn++] = vm_cstr(p + start, l);
            start += cut;
        } while (start < len);
        p = nl ? nl + 1 : p + len;
    }
}

static void set_viewer_text(const char *title, const char *text) {
    snprintf(E.vtitle, sizeof E.vtitle, "%s", title ? title : "");
    free(E.vtext);
    E.vtext = strdup(text ? text : "");
    E.vtop = 0;
    wrap_viewer();
}

void ed_open_viewer(const char *title, const char *text) {
    if (E.mode == M_TEXT || E.mode == M_BLOCK) {
        E.overlay = true;
        set_viewer_text(title, text);
        E.dirty = true;
        return;
    }
    reset_common();
    E.mode = M_VIEW;
    set_viewer_text(title, text);
}

void ed_set_font(int font) {
    if (font < 0 || font > 2) return;
    E.font = font;
    if (E.mode == M_VIEW) wrap_viewer();
    E.dirty = true;
}

static void close_with(int result) {
    if (E.mode == M_BLOCK) {
        E.bcy = E.cy;
        E.bcx = E.cx;
    }
    E.overlay = false;
    E.has_result = true;
    E.result = result;
    E.result_modified = E.modified;
    if (E.mode == M_TEXT) clear_history();
    E.mode = M_NONE;
    E.dirty = true;
}

bool ed_take_result(int *result, cell *goto_blk, bool *modified, char *block_out) {
    if (!E.has_result) return false;
    *result = E.result;
    if (goto_blk) *goto_blk = E.goto_blk;
    if (modified) *modified = E.result_modified;
    if (block_out) memcpy(block_out, E.bdata, 1024);
    E.has_result = false;
    return true;
}

void ed_autosave(void) {
    if (E.mode == M_TEXT && E.modified) {
        char p[PATH_MAX + 2];
        snprintf(p, sizeof p, "%s~", E.path);
        char saved[PATH_MAX];
        snprintf(saved, sizeof saved, "%s", E.path);
        snprintf(E.path, sizeof E.path, "%s", p);
        save_file(E.path);
        snprintf(E.path, sizeof E.path, "%s", saved);
    }
}

// ---------------------------------------------------------------- prompts
static void start_prompt(int kind, const char *label, const char *init) {
    E.prompt = kind;
    snprintf(E.plabel, sizeof E.plabel, "%s", label);
    snprintf(E.pbuf, sizeof E.pbuf, "%s", init ? init : "");
    E.plen = (int)strlen(E.pbuf);
    E.dirty = true;
}

static void prompt_done(void) {
    int kind = E.prompt;
    E.prompt = P_NONE;
    E.pbuf[E.plen] = 0;
    switch (kind) {
        case P_FIND:
            snprintf(E.find, sizeof E.find, "%s", E.pbuf);
            if (!find_next(true, false)) message(zf_theme.warn, "Not found: %s", E.find);
            break;
        case P_REPL1:
            snprintf(E.find, sizeof E.find, "%s", E.pbuf);
            if (E.find[0]) start_prompt(P_REPL2, "Replace with: ", E.repl);
            break;
        case P_REPL2: {
            snprintf(E.repl, sizeof E.repl, "%s", E.pbuf);
            int n = replace_all();
            message(n ? zf_theme.ok : zf_theme.warn, "%d replaced", n);
            break;
        }
        case P_GOTO: {
            int l = atoi(E.pbuf);
            if (l <= 0) l = E.n;
            E.cy = l - 1;
            E.cx = 0;
            fix_cursor();
            E.top = E.cy - body_rows() / 2;
            if (E.top < 0) E.top = 0;
            break;
        }
        case P_SAVEAS:
            if (E.pbuf[0]) {
                char p[PATH_MAX];
                if (E.pbuf[0] != '/' && strchr(E.path, '/')) {
                    snprintf(p, sizeof p, "%s", E.path);
                    char *sl = strrchr(p, '/');
                    snprintf(sl + 1, sizeof p - (size_t)(sl + 1 - p), "%s", E.pbuf);
                } else {
                    snprintf(p, sizeof p, "%s", E.pbuf);
                }
                snprintf(E.path, sizeof E.path, "%s", p);
                save_file(E.path);
            }
            break;
        case P_GOTO_BLOCK: {
            long b = atol(E.pbuf);
            if (b > 0) {
                E.goto_blk = b;
                close_with(ED_GOTO_BLOCK);
            }
            break;
        }
        default: break;
    }
}

static void prompt_key(const ZfKey *k) {
    int c = k->code;
    if (E.prompt == P_QUIT) {
        if (c == 'y' || c == 'Y') {
            if (save_file(E.path)) close_with(ED_DONE);
        } else if (c == 'n' || c == 'N') {
            close_with(ED_DONE);
        } else {
            E.prompt = P_NONE;
        }
        E.dirty = true;
        return;
    }
    if (c == 27 || c == 17) {
        E.prompt = P_NONE;
    } else if (c == 13) {
        prompt_done();
    } else if (c == 8) {
        while (E.plen > 0 && ((unsigned char)E.pbuf[E.plen - 1] & 0xC0) == 0x80) E.plen--;
        if (E.plen > 0) E.plen--;
    } else if (c == 21) {
        E.plen = 0;
    } else if (c >= 32 && c < 256 && E.plen < (int)sizeof E.pbuf - 1) {
        E.pbuf[E.plen++] = (char)c;
    }
    E.pbuf[E.plen] = 0;
    E.dirty = true;
}

// ---------------------------------------------------------------- text-mode keys
static void move_vert(int dy) {
    int want = E.want;
    E.cy += dy;
    if (E.cy < 0) E.cy = 0;
    if (E.cy >= E.n) E.cy = E.n - 1;
    E.cx = bidx(&E.L[E.cy], want);
}

static void word_left(void) {
    Line *l = &E.L[E.cy];
    if (E.cx == 0 && E.cy > 0) {
        E.cy--;
        E.cx = E.L[E.cy].len;
        return;
    }
    while (E.cx > 0 && isspace((unsigned char)l->s[E.cx - 1])) E.cx--;
    while (E.cx > 0 && !isspace((unsigned char)l->s[E.cx - 1])) E.cx--;
}

static void word_right(void) {
    Line *l = &E.L[E.cy];
    if (E.cx >= l->len && E.cy < E.n - 1) {
        E.cy++;
        E.cx = 0;
        return;
    }
    while (E.cx < l->len && !isspace((unsigned char)l->s[E.cx])) E.cx++;
    while (E.cx < l->len && isspace((unsigned char)l->s[E.cx])) E.cx++;
}

static const char editor_help[] =
    "EDITOR KEYS\n"
    "\n"
    "Arrows: fn+F up, fn+X down, fn+Z left, fn+C right. Home fn+K, End fn+N, PgUp fn+L, PgDn fn+M. Ctrl+arrows "
    "move by word, Ctrl+Up and Ctrl+Down go to the top and bottom.\n"
    "\n"
    "Ctrl+S save     Ctrl+O save as\n"
    "Ctrl+R run: save, leave and INCLUDE the file (also F5). Errors bring you back to the line.\n"
    "Esc or Ctrl+Q   leave (asks to save)\n"
    "\n"
    "Ctrl+B mark (select with the arrows), Ctrl+A select all. Shift+arrows also select.\n"
    "Ctrl+X cut, Ctrl+C copy (the line if nothing is marked), Ctrl+V paste.\n"
    "Ctrl+K cut line, Ctrl+D duplicate line.\n"
    "Ctrl+Z undo, Ctrl+Y redo.\n"
    "\n"
    "Ctrl+F find, Ctrl+N next, Ctrl+P previous, Ctrl+E replace all, Ctrl+G go to line.\n"
    "Ctrl+L line numbers, F2 text size, Insert (fn+B) overwrite mode, Tab two spaces.\n"
    "\n"
    "Symbols: tap sym then a key (sym twice locks). Common Forth symbols: sym+S :  sym+A ;  sym+2 @  sym+1 !  "
    "sym+B .  sym+G \"  sym+9 (  sym+0 )  sym+T +  sym+R -  sym+8 *  sym+N /  sym+Y =  sym+H <  sym+J >  "
    "sym+D '  sym+U [  sym+I ]  sym+K \\\n";

static void text_key(const ZfKey *k) {
    int c = k->code;
    bool shift = (c & ZK_SHIFT) != 0;
    int base = c & ~(ZK_SHIFT);
    bool moved = false, keep_want = false;
    // Shift+movement starts or extends a selection.
    bool is_move = (base & ZK_SPECIAL) && ((base & ~(ZK_CTRL | ZK_ALT)) >= ZK_UP && (base & ~(ZK_CTRL | ZK_ALT)) <= ZK_NEXT);
    if (is_move && shift && !E.mark) {
        E.mark = true;
        E.my = E.cy;
        E.mx = E.cx;
    }
    switch (base) {
        case ZK_UP: move_vert(-1); moved = keep_want = true; break;
        case ZK_DOWN: move_vert(1); moved = keep_want = true; break;
        case ZK_LEFT:
            if (E.cx > 0) E.cx = prev_b(&E.L[E.cy], E.cx);
            else if (E.cy > 0) E.cx = E.L[--E.cy].len;
            moved = true;
            break;
        case ZK_RIGHT:
            if (E.cx < E.L[E.cy].len) E.cx = next_b(&E.L[E.cy], E.cx);
            else if (E.cy < E.n - 1) E.cy++, E.cx = 0;
            moved = true;
            break;
        case ZK_LEFT | ZK_CTRL:
        case ZK_LEFT | ZK_ALT: word_left(); moved = true; break;
        case ZK_RIGHT | ZK_CTRL:
        case ZK_RIGHT | ZK_ALT: word_right(); moved = true; break;
        case ZK_UP | ZK_CTRL:
        case ZK_HOME | ZK_CTRL: E.cy = 0; E.cx = 0; moved = true; break;
        case ZK_DOWN | ZK_CTRL:
        case ZK_END | ZK_CTRL: E.cy = E.n - 1; E.cx = E.L[E.cy].len; moved = true; break;
        case ZK_HOME: {
            // Toggle between the first non-blank and column 0.
            int fnb = 0;
            while (fnb < E.L[E.cy].len && E.L[E.cy].s[fnb] == ' ') fnb++;
            E.cx = E.cx == fnb ? 0 : fnb;
            moved = true;
            break;
        }
        case ZK_END: E.cx = E.L[E.cy].len; moved = true; break;
        case ZK_PRIOR: move_vert(-body_rows()); E.top -= body_rows(); if (E.top < 0) E.top = 0; moved = keep_want = true; break;
        case ZK_NEXT: move_vert(body_rows()); E.top += body_rows(); moved = keep_want = true; break;
        case ZK_INSERT: E.overwrite = !E.overwrite; break;
        case ZK_F2: ed_set_font(E.font == 2 ? 0 : E.font + 1); break;
        case ZK_F5: goto run;
        case 27:
            if (E.mark) {
                E.mark = false;
                break;
            }
            /* fall through */
        case 17:  // ^Q
            if (E.modified)
                start_prompt(P_QUIT, "Save changes? (y/n/Esc) ", "");
            else
                close_with(ED_DONE);
            return;
        case 19: save_file(E.path); break;  // ^S
        case 15: start_prompt(P_SAVEAS, "Save as: ", ""); break;  // ^O
        case 18:  // ^R
        run:
            if (!E.modified || save_file(E.path)) close_with(ED_RUN);
            return;
        case 6: start_prompt(P_FIND, "Find: ", E.find); break;  // ^F
        case 14:  // ^N
            if (!find_next(true, true)) message(zf_theme.warn, "Not found: %s", E.find);
            break;
        case 16:  // ^P
            if (!find_next(false, false)) message(zf_theme.warn, "Not found: %s", E.find);
            break;
        case 5: start_prompt(P_REPL1, "Replace: ", E.find); break;  // ^E
        case 7: start_prompt(P_GOTO, "Go to line: ", ""); break;   // ^G
        case 26: undo(); break;                                      // ^Z
        case 25: redo(); break;                                      // ^Y
        case 12: E.numbers = !E.numbers; break;                      // ^L
        case 2:                                                      // ^B
            E.mark = !E.mark;
            E.my = E.cy;
            E.mx = E.cx;
            message(zf_theme.accent, E.mark ? "Mark set: move to select, ^X cut ^C copy" : "Mark cleared");
            break;
        case 1:  // ^A
            E.mark = true;
            E.my = 0;
            E.mx = 0;
            E.cy = E.n - 1;
            E.cx = E.L[E.cy].len;
            break;
        case 3:    // ^C
        case 24: { // ^X
            size_t n;
            char *s;
            if (E.mark) {
                int y1, x1, y2, x2;
                sel_bounds(&y1, &x1, &y2, &x2);
                s = get_range(y1, x1, y2, x2, &n);
                if (base == 24) {
                    snapshot(K_OTHER);
                    delete_range(y1, x1, y2, x2);
                }
                E.mark = false;
            } else {
                // The whole line.
                n = (size_t)E.L[E.cy].len + 1;
                s = malloc(n + 1);
                memcpy(s, E.L[E.cy].s, n - 1);
                s[n - 1] = '\n';
                s[n] = 0;
                if (base == 24) {
                    snapshot(K_OTHER);
                    delete_line(E.cy);
                    E.modified = true;
                    fix_cursor();
                }
            }
            set_clip(s, n);
            message(zf_theme.ok, base == 3 ? "Copied" : "Cut");
            break;
        }
        case 11: {  // ^K cut line
            snapshot(K_OTHER);
            size_t n = (size_t)E.L[E.cy].len + 1;
            char *s = malloc(n + 1);
            memcpy(s, E.L[E.cy].s, n - 1);
            s[n - 1] = '\n';
            s[n] = 0;
            set_clip(s, n);
            delete_line(E.cy);
            E.modified = true;
            fix_cursor();
            break;
        }
        case 22:  // ^V
            if (clip_len) {
                snapshot(K_OTHER);
                delete_selection();
                // Pasting whole lines puts them above the cursor line.
                if (clip[clip_len - 1] == '\n' && !memchr(clip, '\n', clip_len - 1) && E.cx > 0) {
                    int y = E.cy;
                    E.cx = 0;
                    insert_text(clip, clip_len);
                    E.cy = y + 1;
                    E.cx = 0;
                } else {
                    insert_text(clip, clip_len);
                }
            }
            break;
        case 4: {  // ^D duplicate line
            snapshot(K_OTHER);
            insert_line(E.cy + 1, E.L[E.cy].s, E.L[E.cy].len);
            E.cy++;
            E.modified = true;
            break;
        }
        case 13: {
            snapshot(K_OTHER);
            delete_selection();
            int ind = 0;
            while (ind < E.cx && E.L[E.cy].s[ind] == ' ') ind++;
            insert_text("\n", 1);
            for (int i = 0; i < ind; i++) insert_text(" ", 1);
            break;
        }
        case 8:
            if (delete_selection()) break;
            snapshot(K_DEL);
            if (E.cx > 0) {
                int p = prev_b(&E.L[E.cy], E.cx);
                delete_range(E.cy, p, E.cy, E.cx);
            } else if (E.cy > 0) {
                int y = E.cy - 1, x = E.L[y].len;
                delete_range(y, x, E.cy, 0);
            }
            break;
        case ZK_DELETE:
            if (delete_selection()) break;
            snapshot(K_DEL);
            if (E.cx < E.L[E.cy].len)
                delete_range(E.cy, E.cx, E.cy, next_b(&E.L[E.cy], E.cx));
            else if (E.cy < E.n - 1)
                delete_range(E.cy, E.cx, E.cy + 1, 0);
            break;
        case 9:
            snapshot(K_TYPE);
            delete_selection();
            insert_text(dcol(&E.L[E.cy], E.cx) % 2 ? " " : "  ", dcol(&E.L[E.cy], E.cx) % 2 ? 1 : 2);
            break;
        default:
            if (base >= 32 && base < 256 && base != 127) {
                snapshot(K_TYPE);
                bool had = delete_selection();
                char ch = (char)base;
                if (E.overwrite && !had && E.cx < E.L[E.cy].len)
                    delete_range(E.cy, E.cx, E.cy, next_b(&E.L[E.cy], E.cx));
                insert_text(&ch, 1);
            }
            break;
    }
    if (moved && !shift && is_move && E.mark && E.last_kind == -1) E.mark = false;
    fix_cursor();
    if (!keep_want) E.want = dcol(&E.L[E.cy], E.cx);
    if (moved) E.last_kind = K_OTHER;
    scroll_to_cursor();
    E.dirty = true;
}

// ---------------------------------------------------------------- block-mode keys
static void block_key(const ZfKey *k) {
    int c = k->code & ~ZK_SHIFT;
    char *row = &E.bdata[E.cy * 64];
    switch (c) {
        case ZK_UP: if (E.cy > 0) E.cy--; break;
        case ZK_DOWN: if (E.cy < 15) E.cy++; break;
        case ZK_LEFT:
            if (E.cx > 0) E.cx--;
            else if (E.cy > 0) E.cy--, E.cx = 63;
            break;
        case ZK_RIGHT:
            if (E.cx < 63) E.cx++;
            else if (E.cy < 15) E.cy++, E.cx = 0;
            break;
        case ZK_HOME: E.cx = 0; break;
        case ZK_END: {
            int n = 64;
            while (n > 0 && row[n - 1] == ' ') n--;
            E.cx = n > 63 ? 63 : n;
            break;
        }
        case ZK_PRIOR: close_with(ED_PREV_BLOCK); return;
        case ZK_NEXT: close_with(ED_NEXT_BLOCK); return;
        case ZK_INSERT: E.bins = !E.bins; break;
        case ZK_F2: break;
        case 27:
        case 17: close_with(ED_DONE); return;
        case 19:  // ^S
            E.has_result = true;
            E.result = ED_SAVE;
            E.result_modified = E.modified;
            E.modified = false;
            message(zf_theme.ok, "Block %ld saved", (long)E.blk);
            break;
        case 18:  // ^R
        case ZK_F5: close_with(ED_LOAD_BLOCK); return;
        case 7: start_prompt(P_GOTO_BLOCK, "Go to block: ", ""); break;
        case 11:  // ^K clear line
            memset(row, ' ', 64);
            E.modified = true;
            break;
        case 25:  // ^Y delete line
            memmove(row, row + 64, (size_t)(15 - E.cy) * 64);
            memset(&E.bdata[15 * 64], ' ', 64);
            E.modified = true;
            break;
        case 15:  // ^O open line
            memmove(row + 64, row, (size_t)(15 - E.cy) * 64);
            memset(row, ' ', 64);
            E.modified = true;
            break;
        case 13:
            if (E.bins && E.cy < 15) {
                // Split: the rest of the line moves down to a new line.
                memmove(&E.bdata[(E.cy + 2) * 64], &E.bdata[(E.cy + 1) * 64], (size_t)(14 - E.cy) * 64);
                char *next = &E.bdata[(E.cy + 1) * 64];
                memset(next, ' ', 64);
                memcpy(next, row + E.cx, (size_t)(64 - E.cx));
                memset(row + E.cx, ' ', (size_t)(64 - E.cx));
                E.modified = true;
            }
            if (E.cy < 15) E.cy++;
            E.cx = 0;
            break;
        case 8:
            if (E.cx > 0) {
                E.cx--;
                if (E.bins) {
                    memmove(row + E.cx, row + E.cx + 1, (size_t)(63 - E.cx));
                    row[63] = ' ';
                } else {
                    row[E.cx] = ' ';
                }
                E.modified = true;
            }
            break;
        case ZK_DELETE:
            memmove(row + E.cx, row + E.cx + 1, (size_t)(63 - E.cx));
            row[63] = ' ';
            E.modified = true;
            break;
        case 9: E.cx = (E.cx + 4) & ~3; if (E.cx > 63) E.cx = 63; break;
        default:
            if (c >= 32 && c < 127) {
                if (E.bins) memmove(row + E.cx + 1, row + E.cx, (size_t)(63 - E.cx));
                row[E.cx] = (char)c;
                if (E.cx < 63) E.cx++;
                E.modified = true;
            }
            break;
    }
    E.dirty = true;
}

// ---------------------------------------------------------------- viewer keys
static void viewer_key(const ZfKey *k) {
    int c = k->code & ~ZK_SHIFT;
    int page = erows() - 2;
    switch (c) {
        case ZK_UP: E.vtop--; break;
        case ZK_DOWN: case 13: E.vtop++; break;
        case ZK_PRIOR: E.vtop -= page; break;
        case ZK_NEXT: case ' ': E.vtop += page; break;
        case ZK_HOME: E.vtop = 0; break;
        case ZK_END: E.vtop = E.vn; break;
        case ZK_F2: ed_set_font(E.font == 2 ? 0 : E.font + 1); break;
        case 27: case 'q': case 'Q': case ZK_HELP: case 17:
            if (E.overlay)
                E.overlay = false;
            else
                E.mode = M_NONE;
            E.dirty = true;
            return;
        default: break;
    }
    if (E.vtop > E.vn - page) E.vtop = E.vn - page;
    if (E.vtop < 0) E.vtop = 0;
    E.dirty = true;
}

void ed_key(const ZfKey *k) {
    if (E.prompt) {
        prompt_key(k);
        return;
    }
    if (E.overlay) {
        viewer_key(k);
        return;
    }
    if ((k->code == ZK_HELP || k->code == ZK_F1) && (E.mode == M_TEXT || E.mode == M_BLOCK)) {
        E.overlay = true;
        set_viewer_text("Editor keys", editor_help);
        E.dirty = true;
        return;
    }
    switch (E.mode) {
        case M_TEXT: text_key(k); break;
        case M_BLOCK: block_key(k); break;
        case M_VIEW: viewer_key(k); break;
        default: break;
    }
}

const char *zf_editor_help(void) { return editor_help; }

// ---------------------------------------------------------------- syntax colouring
static bool word_eq(const char *s, int n, const char *w) {
    return (int)strlen(w) == n && strncasecmp(s, w, (size_t)n) == 0;
}

static bool in_list(const char *s, int n, const char *const *list) {
    for (int i = 0; list[i]; i++)
        if (word_eq(s, n, list[i])) return true;
    return false;
}

static const char *const control_words[] = {
    "IF", "ELSE", "THEN", "BEGIN", "WHILE", "REPEAT", "UNTIL", "AGAIN", "DO", "?DO", "LOOP", "+LOOP",
    "LEAVE", "UNLOOP", "EXIT", "RECURSE", "CASE", "OF", "ENDOF", "ENDCASE", "AHEAD", "?EXIT", "I", "J",
    "[IF]", "[ELSE]", "[THEN]", "CATCH", "THROW", "ABORT", "EXECUTE", ";]", "[:", "DOES>", "{:", ":}", NULL};
static const char *const defining_words[] = {
    "CREATE", "VARIABLE", "CONSTANT", "VALUE", "2CONSTANT", "2VARIABLE", "2VALUE", "FVARIABLE", "FCONSTANT",
    "FVALUE", "DEFER", "BUFFER:", "MARKER", "VOCABULARY", "TASK", "USER", "BEGIN-STRUCTURE", "FIELD:",
    "CFIELD:", "FFIELD:", "+FIELD", "SYNONYM", "ALIAS", "TO", "IS", "+TO", NULL};

static bool looks_number(const char *s, int n) {
    int i = 0;
    if (n >= 3 && s[0] == '\'' && s[n - 1] == '\'') return true;
    if (s[i] == '-' || s[i] == '+') i++;
    int base = 10;
    if (i < n && (s[i] == '$' || s[i] == '#' || s[i] == '%' || s[i] == '&')) {
        base = s[i] == '$' ? 16 : s[i] == '%' ? 2 : 10;
        i++;
    }
    if (i < n && s[i] == '-') i++;
    if (i >= n) return false;
    bool digit = false;
    for (; i < n; i++) {
        char c = s[i];
        if (isdigit((unsigned char)c) || (base == 16 && isxdigit((unsigned char)c))) {
            digit = true;
        } else if (c == '.' || c == 'e' || c == 'E' || c == '+' || c == '-') {
            if (base != 10 && c != '.') return false;
        } else {
            return false;
        }
    }
    return digit;
}

// Colours one line; returns whether a ( comment is still open at the end.
static bool colour_line(const char *s, int len, bool in_paren, uint32_t *col) {
    const Theme *t = &zf_theme;
    int i = 0;
    int next_is_name = 0;  // 1 name, 2 char literal
    for (int k = 0; k < len; k++) col[k] = t->fg;
    while (i < len) {
        if (in_paren) {
            while (i < len && s[i] != ')') col[i++] = t->comment;
            if (i < len) {
                col[i++] = t->comment;
                in_paren = false;
            }
            continue;
        }
        while (i < len && s[i] == ' ') i++;
        if (i >= len) break;
        int j = i;
        while (j < len && s[j] != ' ' && s[j] != '\t') j++;
        int n = j - i;
        const char *w = s + i;
        uint32_t c = t->fg;
        if (next_is_name) {
            c = next_is_name == 2 ? t->string : t->name;
            next_is_name = 0;
        } else if (word_eq(w, n, "\\")) {
            for (int k = i; k < len; k++) col[k] = t->comment;
            return false;
        } else if (word_eq(w, n, "(") || word_eq(w, n, ".(")) {
            bool dot = n == 2;
            int k = j;
            while (k < len && s[k] != ')') k++;
            for (int m = i; m < (k < len ? k + 1 : len); m++) col[m] = dot ? t->string : t->comment;
            if (k >= len && !dot) return true;
            i = k < len ? k + 1 : len;
            continue;
        } else if (word_eq(w, n, ".\"") || word_eq(w, n, "S\"") || word_eq(w, n, "C\"") ||
                   word_eq(w, n, "ABORT\"") || word_eq(w, n, "S\\\"") || word_eq(w, n, ",\"")) {
            bool esc = word_eq(w, n, "S\\\"");
            for (int m = i; m < j; m++) col[m] = t->control;
            int k = j + 1;
            while (k < len && s[k] != '"') {
                if (esc && s[k] == '\\' && k + 1 < len) k++;
                k++;
            }
            for (int m = j; m < (k < len ? k + 1 : len); m++) col[m] = t->string;
            i = k < len ? k + 1 : len;
            continue;
        } else if (word_eq(w, n, ":") || word_eq(w, n, ":NONAME") || word_eq(w, n, ";")) {
            c = t->defining;
            if (n == 1 && w[0] == ':') next_is_name = 1;
        } else if (in_list(w, n, control_words)) {
            c = t->control;
        } else if (in_list(w, n, defining_words)) {
            c = t->defining;
            next_is_name = 1;
        } else if (word_eq(w, n, "[CHAR]") || word_eq(w, n, "CHAR")) {
            c = t->control;
            next_is_name = 2;
        } else if (word_eq(w, n, "[']") || word_eq(w, n, "'") || word_eq(w, n, "POSTPONE")) {
            c = t->control;
            next_is_name = 1;
        } else if (looks_number(w, n)) {
            c = t->number;
        }
        for (int m = i; m < j; m++) col[m] = c;
        i = j;
    }
    return in_paren;
}

// ---------------------------------------------------------------- rendering
static void draw_bar(uint16_t *fb, int y, const Font *f, const char *left, const char *right, uint32_t bg,
                     uint32_t fg) {
    scr_fill(fb, 0, y, SCREEN_W, f->h, bg);
    scr_text(fb, f->w / 2, y, f, left, (int)strlen(left), fg, -1, SCREEN_W);
    if (right && *right) {
        int rl = scr_utf8_len(right, (int)strlen(right));
        scr_text(fb, SCREEN_W - rl * f->w - f->w / 2, y, f, right, (int)strlen(right), fg, -1, SCREEN_W);
    }
}

static void draw_bottom(uint16_t *fb, const Font *f, int y, const char *hint) {
    const Theme *t = &zf_theme;
    scr_fill(fb, 0, y, SCREEN_W, SCREEN_H - y, t->status_bg);
    if (E.prompt) {
        char buf[400];
        int n = snprintf(buf, sizeof buf, "%s%s", E.plabel, E.prompt == P_QUIT ? "" : E.pbuf);
        int x = scr_text(fb, f->w / 2, y, f, buf, n, t->title_fg, -1, SCREEN_W);
        if (E.prompt != P_QUIT && (E.now / 500) % 2 == 0) scr_fill(fb, x, y, f->w, f->h, t->cursor);
        return;
    }
    if (E.msg[0] && E.now < E.msg_until) {
        scr_text(fb, f->w / 2, y, f, E.msg, (int)strlen(E.msg), E.msg_col, -1, SCREEN_W);
        return;
    }
    scr_text(fb, f->w / 2, y, f, hint, (int)strlen(hint), t->status_fg, -1, SCREEN_W);
}

static void render_text(uint16_t *fb) {
    const Theme *t = &zf_theme;
    const Font *f = efont();
    int rows = erows(), br = body_rows(), g = gutter(), tc = text_cols();
    scr_fill(fb, 0, 0, SCREEN_W, SCREEN_H, t->bg);
    // Title.
    const char *base = strrchr(E.path, '/');
    base = base ? base + 1 : E.path;
    char left[200], right[64];
    snprintf(left, sizeof left, "%s%s", base, E.modified ? " *" : "");
    snprintf(right, sizeof right, "%s%s%d:%d", E.overwrite ? "OVR " : "", E.mark ? "MARK " : "", E.cy + 1,
             dcol(&E.L[E.cy], E.cx) + 1);
    draw_bar(fb, 0, f, left, right, t->title_bg, t->title_fg);
    // Comment state at the first visible line.
    bool in_paren = false;
    static uint32_t colbuf[4096];
    for (int y = 0; y < E.top && y < E.n; y++) {
        Line *l = &E.L[y];
        if (l->len <= 4096) in_paren = colour_line(l->s, l->len, in_paren, colbuf);
    }
    int sy1 = 0, sx1 = 0, sy2 = -1, sx2 = 0;
    if (E.mark) sel_bounds(&sy1, &sx1, &sy2, &sx2);
    bool blink = (E.now / 500) % 2 == 0;
    for (int r = 0; r < br; r++) {
        int ly = E.top + r;
        int y = (r + 1) * f->h;
        if (g) scr_fill(fb, 0, y, g * f->w, f->h, t->gutter_bg);
        if (ly >= E.n) continue;
        Line *l = &E.L[ly];
        if (g) {
            char num[16];
            int nl = snprintf(num, sizeof num, "%*d", g - 1, ly + 1);
            scr_text(fb, 0, y, f, num, nl, ly == E.cy ? t->accent : t->gutter, -1, g * f->w);
        }
        int len = l->len > 4096 ? 4096 : l->len;
        in_paren = colour_line(l->s, len, in_paren, colbuf);
        // Walk code points from the scroll column.
        int ccol = 0, b = 0;
        Utf8 u = {0};
        while (b < len) {
            int start = b;
            uint32_t cps[2];
            int got = 0;
            while (b < len && !got) got = utf8_feed(&u, (uint8_t)l->s[b++], cps);
            if (!got) break;
            int sc = ccol - E.left;
            ccol++;
            if (sc < 0) continue;
            if (sc >= tc) break;
            int x = (g + sc) * f->w;
            bool sel = E.mark && ((ly > sy1 || (ly == sy1 && start >= sx1)) && (ly < sy2 || (ly == sy2 && start < sx2)));
            int64_t bg = sel ? (int64_t)t->sel_bg : -1;
            if (bg >= 0) scr_fill(fb, x, y, f->w, f->h, (uint32_t)bg);
            scr_glyph(fb, x, y, f, cps[0] < 32 ? ' ' : cps[0], rgb565(colbuf[start]), -1, 0);
        }
        if (E.mark && ly >= sy1 && ly < sy2) {
            int endc = dcol(l, l->len) - E.left;
            if (endc >= 0 && endc < tc) scr_fill(fb, (g + endc) * f->w, y, f->w / 2, f->h, t->sel_bg);
        }
        if (ly == E.cy && blink && !E.prompt) {
            int cc = dcol(l, E.cx) - E.left;
            if (cc >= 0 && cc < tc) {
                int x = (g + cc) * f->w;
                if (E.overwrite) {
                    scr_fill(fb, x, y, f->w, f->h, t->cursor);
                    uint32_t cp = E.cx < l->len ? (uint8_t)l->s[E.cx] : ' ';
                    if (cp >= 0x80) cp = '?';
                    scr_glyph(fb, x, y, f, cp, rgb565(t->bg), -1, 0);
                } else {
                    scr_fill(fb, x, y, f->w > 5 ? 2 : 1, f->h, t->cursor);
                }
            }
        }
    }
    draw_bottom(fb, f, (rows - 1) * f->h, "^S save ^R run ^F find  fn+H keys  Esc");
}

static void render_block(uint16_t *fb) {
    const Theme *t = &zf_theme;
    const Font *f = &zf_fonts[0];
    scr_fill(fb, 0, 0, SCREEN_W, SCREEN_H, t->bg);
    const char *base = strrchr(E.bfile, '/');
    base = base ? base + 1 : E.bfile;
    char left[160], right[48];
    snprintf(left, sizeof left, "Block %ld  %s%s", (long)E.blk, base, E.modified ? " *" : "");
    snprintf(right, sizeof right, "%s %d:%d", E.bins ? "INS" : "OVR", E.cy, E.cx);
    draw_bar(fb, 0, f, left, right, t->title_bg, t->title_fg);
    int y0 = 10;
    bool blink = (E.now / 500) % 2 == 0;
    for (int r = 0; r < 16; r++) {
        int y = y0 + r * 8;
        if (r % 2) scr_fill(fb, 0, y, SCREEN_W, 8, 0x0E151D);
        static uint32_t col[64];
        colour_line(&E.bdata[r * 64], 64, false, col);
        for (int c = 0; c < 64; c++) {
            unsigned char ch = (unsigned char)E.bdata[r * 64 + c];
            scr_glyph(fb, c * 5, y, f, ch < 32 ? ' ' : ch, rgb565(col[c]), -1, 0);
        }
        if (r == E.cy && blink && !E.prompt) {
            int x = E.cx * 5;
            scr_fill(fb, x, y, 5, 8, t->cursor);
            unsigned char ch = (unsigned char)E.bdata[r * 64 + E.cx];
            scr_glyph(fb, x, y, f, ch < 32 ? ' ' : ch, rgb565(t->bg), -1, 0);
        }
    }
    scr_fill(fb, 0, y0 + 128, SCREEN_W, 1, t->gutter);
    scr_fill(fb, 0, y0 + 130, SCREEN_W, SCREEN_H - y0 - 130, t->status_bg);
    const char *h1 = "^S save  ^R load  PgUp/PgDn block  ^G go to  Esc leave";
    const char *h2 = "^K clear  ^Y delete line  ^O open line  Ins (fn+B) insert";
    scr_text(fb, 3, y0 + 140, f, h2, (int)strlen(h2), t->status_fg, -1, SCREEN_W);
    draw_bottom(fb, f, y0 + 131, h1);
}

static void render_viewer(uint16_t *fb) {
    const Theme *t = &zf_theme;
    const Font *f = efont();
    int rows = erows(), page = rows - 2;
    scr_fill(fb, 0, 0, SCREEN_W, SCREEN_H, t->bg);
    char right[32];
    int pct = E.vn <= page ? 100 : (int)((long)(E.vtop + page) * 100 / E.vn);
    if (pct > 100) pct = 100;
    snprintf(right, sizeof right, "%d%%", pct);
    draw_bar(fb, 0, f, E.vtitle, right, t->title_bg, t->title_fg);
    for (int r = 0; r < page; r++) {
        int i = E.vtop + r;
        if (i >= E.vn) break;
        const char *s = E.vl[i];
        bool head = s[0] && isupper((unsigned char)s[0]) && isupper((unsigned char)s[1 < (int)strlen(s) ? 1 : 0]) &&
                    strlen(s) < 40 && !strchr(s, '(') && !strchr(s, '.');
        scr_text(fb, f->w / 2, (r + 1) * f->h, f, s, (int)strlen(s), head ? t->accent : t->fg, -1, SCREEN_W);
    }
    draw_bottom(fb, f, (rows - 1) * f->h, "fn+F/fn+X scroll  fn+L/fn+M page  Esc close");
}

void ed_render(uint16_t *fb, uint64_t now) {
    E.now = now;
    E.dirty = false;
    if (E.overlay) {
        render_viewer(fb);
        return;
    }
    switch (E.mode) {
        case M_TEXT: render_text(fb); break;
        case M_BLOCK: render_block(fb); break;
        case M_VIEW: render_viewer(fb); break;
        default: break;
    }
}
