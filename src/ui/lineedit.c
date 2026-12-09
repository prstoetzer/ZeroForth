// SPDX-License-Identifier: MIT
//
// ACCEPT line editor: cursor movement, history, kill/yank, Tab completion of
// dictionary words, horizontal scrolling for long lines.
#define _GNU_SOURCE
#include "lineedit.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#define LE_MAX 1023
#define HIST_MAX 500

static struct {
    const LineTerm *t;
    char *out;
    cell max;
    char buf[LE_MAX + 1];
    int len, cur, start_col, scroll;
    bool active, done, eof, dirty;
    int hist_pos;
    char saved[LE_MAX + 1];
    int saved_len;
    char kill[LE_MAX + 1];
    int kill_len;
    // Tab completion
    char **cands;
    int ncands, comp_idx, comp_from, comp_inserted;
    bool comp_cycle;
} le;

static char *hist[HIST_MAX];
static int nhist;
static int last_start_col;

int le_start_col(void) { return last_start_col; }
bool le_active(void) { return le.active; }

static void hist_add(const char *s, int n) {
    if (n <= 0) return;
    if (nhist > 0 && (int)strlen(hist[nhist - 1]) == n && memcmp(hist[nhist - 1], s, (size_t)n) == 0) return;
    if (nhist == HIST_MAX) {
        free(hist[0]);
        memmove(hist, hist + 1, (HIST_MAX - 1) * sizeof hist[0]);
        nhist--;
    }
    hist[nhist++] = vm_cstr(s, n);
}

void le_history_load(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[LE_MAX + 2];
    while (fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        hist_add(line, (int)n);
    }
    fclose(f);
}

void le_history_save(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) return;
    for (int i = 0; i < nhist; i++) fprintf(f, "%s\n", hist[i]);
    fclose(f);
}

static int width(void) {
    int w = le.t->cols() - le.start_col - 1;
    return w < 1 ? 1 : w;
}

static void redraw(void) {
    const LineTerm *t = le.t;
    int w = width();
    if (le.cur < le.scroll) le.scroll = le.cur;
    if (le.cur > le.scroll + w - 1) le.scroll = le.cur - w + 1;
    if (le.scroll < 0) le.scroll = 0;
    int shown = le.len - le.scroll;
    if (shown > w) shown = w;
    if (shown < 0) shown = 0;
    t->move_col(le.start_col);
    if (shown) t->write(le.buf + le.scroll, (size_t)shown);
    t->clear_eol();
    t->move_col(le.start_col + le.cur - le.scroll);
    if (t->flush) t->flush();
    le.dirty = false;
}

static void comp_reset(void) {
    for (int i = 0; i < le.ncands; i++) free(le.cands[i]);
    free(le.cands);
    le.cands = NULL;
    le.ncands = 0;
    le.comp_cycle = false;
}

static void insert_text(const char *s, int n) {
    if (le.len + n > LE_MAX || le.len + n > le.max) n = (int)((le.max < LE_MAX ? le.max : LE_MAX) - le.len);
    if (n <= 0) return;
    memmove(le.buf + le.cur + n, le.buf + le.cur, (size_t)(le.len - le.cur));
    memcpy(le.buf + le.cur, s, (size_t)n);
    le.len += n;
    le.cur += n;
    le.dirty = true;
}

static void delete_range(int from, int to) {
    if (from < 0) from = 0;
    if (to > le.len) to = le.len;
    if (to <= from) return;
    memmove(le.buf + from, le.buf + to, (size_t)(le.len - to));
    le.len -= to - from;
    if (le.cur > to)
        le.cur -= to - from;
    else if (le.cur > from)
        le.cur = from;
    le.dirty = true;
}

static void set_line(const char *s, int n) {
    if (n > LE_MAX) n = LE_MAX;
    memcpy(le.buf, s, (size_t)n);
    le.len = n;
    le.cur = n;
    le.scroll = 0;
    le.dirty = true;
}

static int cand_cmp(const void *a, const void *b) {
    return strcasecmp(*(char *const *)a, *(char *const *)b);
}

static void collect(const char *pre, int n) {
    comp_reset();
    int cap = 64;
    le.cands = malloc((size_t)cap * sizeof *le.cands);
    for (int o = 0; o < vm.norder; o++) {
        cell wid = vm.order[o];
        bool dup_wid = false;
        for (int p = 0; p < o; p++)
            if (vm.order[p] == wid) dup_wid = true;
        if (dup_wid) continue;
        for (cell nt = *(cell *)wid; nt; nt = H_LINK(nt)) {
            int l = H_NAMELEN(nt);
            if (l < n || (H_FLAGS(nt) & HF_HIDDEN)) continue;
            const char *nm = H_NAME(nt);
            if (vm_strnicmp(nm, pre, (size_t)n) != 0) continue;
            bool skip = false;
            for (int k = 0; k < le.ncands && !skip; k++)
                if ((int)strlen(le.cands[k]) == l && vm_strnicmp(le.cands[k], nm, (size_t)l) == 0) skip = true;
            if (skip) continue;
            if (le.ncands == cap) {
                cap *= 2;
                char **nc = realloc(le.cands, (size_t)cap * sizeof *nc);
                if (!nc) return;
                le.cands = nc;
            }
            le.cands[le.ncands++] = vm_cstr(nm, l);
        }
    }
    qsort(le.cands, (size_t)le.ncands, sizeof *le.cands, cand_cmp);
}

static void apply_case(char *s, const char *typed, int n) {
    bool lower = false, upper = false;
    for (int i = 0; i < n; i++) {
        if (islower((unsigned char)typed[i])) lower = true;
        if (isupper((unsigned char)typed[i])) upper = true;
    }
    if (lower && !upper)
        for (char *p = s; *p; p++) *p = (char)tolower((unsigned char)*p);
}

static void complete(void) {
    const LineTerm *t = le.t;
    if (le.comp_cycle && le.ncands > 1) {
        // Replace the previous candidate with the next one.
        delete_range(le.comp_from, le.comp_from + le.comp_inserted);
        le.cur = le.comp_from;
        le.comp_idx = (le.comp_idx + 1) % le.ncands;
        char tmp[300];
        snprintf(tmp, sizeof tmp, "%s", le.cands[le.comp_idx]);
        apply_case(tmp, le.saved, le.saved_len);
        insert_text(tmp, (int)strlen(tmp));
        le.comp_inserted = (int)strlen(tmp);
        return;
    }
    int from = le.cur;
    while (from > 0 && !isspace((unsigned char)le.buf[from - 1])) from--;
    int n = le.cur - from;
    char pre[300];
    if (n >= (int)sizeof pre) return;
    memcpy(pre, le.buf + from, (size_t)n);
    pre[n] = 0;
    collect(pre, n);
    if (le.ncands == 0) return;
    if (le.ncands == 1) {
        char tmp[300];
        snprintf(tmp, sizeof tmp, "%s", le.cands[0]);
        apply_case(tmp, pre, n);
        delete_range(from, le.cur);
        le.cur = from;
        insert_text(tmp, (int)strlen(tmp));
        if (le.cur == le.len) insert_text(" ", 1);
        comp_reset();
        return;
    }
    // Longest common prefix.
    int lcp = (int)strlen(le.cands[0]);
    for (int i = 1; i < le.ncands; i++) {
        int k = 0;
        while (k < lcp && le.cands[i][k] &&
               toupper((unsigned char)le.cands[i][k]) == toupper((unsigned char)le.cands[0][k]))
            k++;
        lcp = k;
    }
    if (lcp > n) {
        char tmp[300];
        snprintf(tmp, sizeof tmp, "%.*s", lcp, le.cands[0]);
        apply_case(tmp, pre, n);
        delete_range(from, le.cur);
        le.cur = from;
        insert_text(tmp, (int)strlen(tmp));
        comp_reset();
        return;
    }
    // List the candidates, then cycle through them on further Tabs.
    int cols = t->cols();
    t->move_col(le.start_col + le.len - le.scroll < cols ? le.start_col + le.len - le.scroll : cols - 1);
    t->newline();
    int x = 0, shown = 0;
    if (t->set_color) t->set_color(0x87afd7);
    for (int i = 0; i < le.ncands && shown < 120; i++, shown++) {
        int l = (int)strlen(le.cands[i]);
        if (x > 0 && x + l + 1 >= cols) {
            t->newline();
            x = 0;
        }
        t->write(le.cands[i], (size_t)l);
        t->write(" ", 1);
        x += l + 1;
    }
    if (le.ncands > shown) {
        char more[32];
        snprintf(more, sizeof more, "(+%d)", le.ncands - shown);
        t->write(more, strlen(more));
    }
    if (t->set_color) t->set_color(-2);
    t->newline();
    le.start_col = 0;
    last_start_col = 0;
    le.scroll = 0;
    le.dirty = true;
    le.comp_cycle = true;
    le.comp_idx = -1;
    le.comp_from = from;
    // Remember the typed prefix for case handling, then remove it so the
    // first cycle step inserts the first candidate.
    memcpy(le.saved, pre, (size_t)n);
    le.saved_len = n;
    delete_range(from, le.cur);
    le.cur = from;
    le.comp_inserted = 0;
    complete();
}

static void history_move(int dir) {
    if (nhist == 0) return;
    if (le.hist_pos < 0) {
        if (dir > 0) return;
        memcpy(le.saved, le.buf, (size_t)le.len);
        le.saved_len = le.len;
        le.hist_pos = nhist;
    }
    int np = le.hist_pos + dir;
    if (np < 0) return;
    if (np >= nhist) {
        le.hist_pos = -1;
        set_line(le.saved, le.saved_len);
        return;
    }
    le.hist_pos = np;
    set_line(hist[np], (int)strlen(hist[np]));
}

void le_start(const LineTerm *t, char *buf, cell max) {
    memset(le.buf, 0, sizeof le.buf);
    le.t = t;
    le.out = buf;
    le.max = max > LE_MAX ? LE_MAX : max;
    le.len = le.cur = le.scroll = 0;
    le.active = true;
    le.done = le.eof = false;
    le.hist_pos = -1;
    comp_reset();
    if (t->batch) return;
    le.start_col = t->col();
    if (t->cols() - le.start_col < 12) {
        t->newline();
        le.start_col = 0;
    }
    last_start_col = le.start_col;
    redraw();
}

static void finish(void) {
    const LineTerm *t = le.t;
    // Show as much of the line as fits, from the start, then a space.
    int w = width();
    le.scroll = le.len > w ? le.len - w : 0;
    if (le.len <= w) le.scroll = 0;
    le.cur = le.len;
    redraw();
    if (le.start_col + le.len - le.scroll + 1 < t->cols()) t->write(" ", 1);
    if (t->flush) t->flush();
    hist_add(le.buf, le.len);
    le.done = true;
}

bool le_step(void) {
    const LineTerm *t = le.t;
    if (le.done) return true;
    if (t->batch) {
        size_t n = 0;
        if (!t->read_line(le.buf, LE_MAX, &n)) {
            le.eof = true;
            le.done = true;
            return true;
        }
        if ((cell)n > le.max) n = (size_t)le.max;
        le.len = (int)n;
        le.done = true;
        return true;
    }
    ZfKey k;
    while (t->read_key(&k, 0)) {
        int32_t c = k.code;
        bool tab = c == 9;
        if (!tab && le.comp_cycle) comp_reset();
        if (c == 13 || c == 10) {
            finish();
            return true;
        }
        if (c == 3) {
            le.len = le.cur = 0;
            t->write(" ^C", 3);
            le.done = true;
            return true;
        }
        switch (c & ~ZK_SHIFT) {
            case 8:
            case 127:
                if (le.cur > 0) delete_range(le.cur - 1, le.cur);
                break;
            case 4:
            case ZK_DELETE:
                if (le.cur < le.len) delete_range(le.cur, le.cur + 1);
                break;
            case 2:
            case ZK_LEFT:
                if (le.cur > 0) le.cur--, le.dirty = true;
                break;
            case 6:
            case ZK_RIGHT:
                if (le.cur < le.len) le.cur++, le.dirty = true;
                break;
            case ZK_LEFT | ZK_CTRL:
            case ZK_LEFT | ZK_ALT:
                while (le.cur > 0 && isspace((unsigned char)le.buf[le.cur - 1])) le.cur--;
                while (le.cur > 0 && !isspace((unsigned char)le.buf[le.cur - 1])) le.cur--;
                le.dirty = true;
                break;
            case ZK_RIGHT | ZK_CTRL:
            case ZK_RIGHT | ZK_ALT:
                while (le.cur < le.len && !isspace((unsigned char)le.buf[le.cur])) le.cur++;
                while (le.cur < le.len && isspace((unsigned char)le.buf[le.cur])) le.cur++;
                le.dirty = true;
                break;
            case 1:
            case ZK_HOME:
                le.cur = 0;
                le.dirty = true;
                break;
            case 5:
            case ZK_END:
                le.cur = le.len;
                le.dirty = true;
                break;
            case 16:
            case ZK_UP:
                history_move(-1);
                break;
            case 14:
            case ZK_DOWN:
                history_move(1);
                break;
            case 9:
                complete();
                break;
            case 11:
                le.kill_len = le.len - le.cur;
                memcpy(le.kill, le.buf + le.cur, (size_t)le.kill_len);
                delete_range(le.cur, le.len);
                break;
            case 21:
                le.kill_len = le.cur;
                memcpy(le.kill, le.buf, (size_t)le.kill_len);
                delete_range(0, le.cur);
                break;
            case 23: {
                int from = le.cur;
                while (from > 0 && isspace((unsigned char)le.buf[from - 1])) from--;
                while (from > 0 && !isspace((unsigned char)le.buf[from - 1])) from--;
                le.kill_len = le.cur - from;
                memcpy(le.kill, le.buf + from, (size_t)le.kill_len);
                delete_range(from, le.cur);
                break;
            }
            case 25:
                insert_text(le.kill, le.kill_len);
                break;
            case 12:
                if (t->clear_screen) t->clear_screen();
                le.start_col = 0;
                last_start_col = 0;
                le.dirty = true;
                break;
            case 27:
                le.len = le.cur = le.scroll = 0;
                le.dirty = true;
                break;
            case ZK_PRIOR:
                if (t->scroll_view) t->scroll_view(1);
                break;
            case ZK_NEXT:
                if (t->scroll_view) t->scroll_view(-1);
                break;
            default:
                if (c >= 32 && c < 256 && c != 127) {
                    char ch = (char)c;
                    insert_text(&ch, 1);
                }
                break;
        }
    }
    if (vm.irq) {
        vm.irq = 0;
        le.len = le.cur = 0;
        t->write(" ^C", 3);
        le.done = true;
        return true;
    }
    if (le.dirty) redraw();
    return false;
}

cell le_end(void) {
    le.active = false;
    comp_reset();
    if (le.eof) return -1;
    cell n = le.len < le.max ? le.len : le.max;
    memcpy(le.out, le.buf, (size_t)n);
    return n;
}

cell le_accept_blocking(const LineTerm *t, char *buf, cell max) {
    le_start(t, buf, max);
    while (!le_step()) zf_wait_event(100);
    return le_end();
}
