// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "ui.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "canvas.h"
#include "display.h"
#include "editor.h"
#include "input.h"
#include "screen.h"
#include "stb_image_write.h"
#include "term.h"

int zf_audio_volume_step(int delta);
void zf_blocks_shutdown(void);

static UiOptions opts;
static volatile int quit_flag;
static volatile int exit_code;
static int font_idx = 1;
static bool status_bar = true;
static uint16_t frame[SCREEN_W * SCREEN_H];
static int wake_pipe[2] = {-1, -1};
static volatile bool forth_ready;

// ---------------------------------------------------------------- time
static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static void wake_ui(void) {
    if (wake_pipe[1] >= 0) {
        char c = 1;
        ssize_t r = write(wake_pipe[1], &c, 1);
        (void)r;
    }
}

// ---------------------------------------------------------------- key queue (UI -> Forth)
#define KQ 256
static pthread_mutex_t kq_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t kq_cond = PTHREAD_COND_INITIALIZER;
static ZfKey kq[KQ];
static int kq_head, kq_tail;
static volatile uint64_t last_wait;

static void kq_push(const ZfKey *k) {
    pthread_mutex_lock(&kq_lock);
    int n = (kq_head + 1) % KQ;
    if (n != kq_tail) {
        kq[kq_head] = *k;
        kq_head = n;
    }
    pthread_cond_broadcast(&kq_cond);
    pthread_mutex_unlock(&kq_lock);
}

static void timed_wait_ms(int ms) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += ms / 1000;
    ts.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec++;
        ts.tv_nsec -= 1000000000L;
    }
    pthread_cond_timedwait(&kq_cond, &kq_lock, &ts);
}

static bool kq_pop(ZfKey *k, int timeout_ms) {
    pthread_mutex_lock(&kq_lock);
    last_wait = now_ms();
    if (kq_head == kq_tail && timeout_ms != 0) {
        if (timeout_ms < 0) {
            while (kq_head == kq_tail && !vm.irq && !quit_flag) timed_wait_ms(100);
        } else {
            timed_wait_ms(timeout_ms);
        }
    }
    bool ok = kq_head != kq_tail;
    if (ok) {
        *k = kq[kq_tail];
        kq_tail = (kq_tail + 1) % KQ;
    }
    pthread_mutex_unlock(&kq_lock);
    return ok;
}

void ui_wait_event(int ms) {
    pthread_mutex_lock(&kq_lock);
    last_wait = now_ms();
    if (kq_head == kq_tail && !vm.irq) timed_wait_ms(ms);
    last_wait = now_ms();
    pthread_mutex_unlock(&kq_lock);
}

bool ui_key_down(int ev) { return input_key_down(ev); }

// ---------------------------------------------------------------- status from Forth
static volatile long st_depth, st_fdepth, st_base = 10, st_state;

void ui_status(void) {
    st_depth = (long)DDEPTH();
    st_fdepth = (long)FDEPTH();
    st_base = (long)vm.task->user[U_BASE];
    st_state = (long)vm.state;
}

bool ui_forth_ready(void) { return forth_ready; }
void ui_forth_started(void) { forth_ready = true; }

// ---------------------------------------------------------------- geometry
static int text_area_h(void) { return status_bar ? SCREEN_H - 9 : SCREEN_H; }

static void apply_geometry(void) {
    const Font *f = &zf_fonts[font_idx];
    term_resize(SCREEN_W / f->w, text_area_h() / f->h);
}

// ---------------------------------------------------------------- toasts
static char toast[96];
static uint64_t toast_until;

static void show_toast(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void show_toast(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(toast, sizeof toast, fmt, ap);
    va_end(ap);
    toast_until = now_ms() + 1600;
}

// ---------------------------------------------------------------- LCD console (called by Forth)
static void c_type(const char *s, size_t n) { term_write(s, n); }
static void c_cr(void) { term_newline(); }
static void c_page(void) { term_page(); }
static void c_at_xy(int x, int y) { term_at_xy(x, y); }
static void c_get_xy(int *x, int *y) { term_get_xy(x, y); }
static void c_size(int *c, int *r) {
    *c = zf_term.cols;
    *r = zf_term.rows;
}
static void c_color(int fg, int bg) { term_color(fg, bg); }
static void c_attr(int a) { term_attr(a); }
static void c_flush(void) {}
static bool c_key_ready(void) {
    pthread_mutex_lock(&kq_lock);
    bool r = kq_head != kq_tail;
    pthread_mutex_unlock(&kq_lock);
    return r;
}
static bool c_read_key(ZfKey *k, int timeout) { return kq_pop(k, timeout); }
static void c_cursor(bool on) { term_cursor(on); }
static void c_clear_eol(void) { term_clear_eol(); }

static void lt_write(const char *s, size_t n) { term_write(s, n); }
static void lt_move_col(int c) { term_set_col(c); }
static int lt_col(void) {
    int x, y;
    term_get_xy(&x, &y);
    return x;
}
static int lt_cols(void) { return zf_term.cols; }
static void lt_scroll(int pages) { term_scroll_view((long)pages * (zf_term.rows - 1)); }
static void lt_color(int fg) { term_color(fg, -1); }

static LineTerm lcd_lt = {
    .write = lt_write,
    .move_col = lt_move_col,
    .clear_eol = c_clear_eol,
    .col = lt_col,
    .cols = lt_cols,
    .newline = c_cr,
    .read_key = c_read_key,
    .flush = c_flush,
    .clear_screen = c_page,
    .scroll_view = lt_scroll,
    .set_color = lt_color,
    .batch = false,
    .read_line = NULL,
};

static cell c_accept(char *buf, cell max) { return le_accept_blocking(&lcd_lt, buf, max); }

static const ConsoleOps lcd_ops = {
    .type = c_type,
    .cr = c_cr,
    .page = c_page,
    .at_xy = c_at_xy,
    .get_xy = c_get_xy,
    .size = c_size,
    .color = c_color,
    .attr = c_attr,
    .flush = c_flush,
    .key_ready = c_key_ready,
    .read_key = c_read_key,
    .accept = c_accept,
    .cursor = c_cursor,
    .clear_eol = c_clear_eol,
};

const ConsoleOps *ui_console(void) { return &lcd_ops; }
const LineTerm *ui_lineterm(void) { return &lcd_lt; }

// ---------------------------------------------------------------- requests (Forth -> UI)
enum { RQ_NONE, RQ_EDIT, RQ_BLOCK, RQ_TEXT, RQ_SHOT };
static pthread_mutex_t rq_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t rq_cond = PTHREAD_COND_INITIALIZER;
static struct {
    int type;
    char path[PATH_MAX];
    int line, col;
    char msg[300];
    cell blk;
    char data[1024];
    char *block_out;
    char file[256];
    char title[64];
    char *text;
    // results
    int owner;
    bool done;
    int result;
    cell goto_blk;
    bool modified;
    bool shot_done, shot_ok;
} rq;

bool ui_edit_file_start(const char *path, int line, const char *message) {
    pthread_mutex_lock(&rq_lock);
    rq.type = RQ_EDIT;
    snprintf(rq.path, sizeof rq.path, "%s", path);
    rq.line = line;
    rq.col = (int)vm.last_error_col + 1;
    if (line <= 0) rq.col = 0;
    snprintf(rq.msg, sizeof rq.msg, "%s", message ? message : "");
    rq.done = false;
    pthread_mutex_unlock(&rq_lock);
    wake_ui();
    return true;
}

bool ui_edit_poll(int *result) {
    pthread_mutex_lock(&rq_lock);
    bool d = rq.done && rq.owner == RQ_EDIT;
    if (d) {
        *result = rq.result;
        rq.done = false;
        rq.owner = RQ_NONE;
    }
    pthread_mutex_unlock(&rq_lock);
    return d;
}

bool ui_block_edit_start(cell blk, char *data, const char *file, const char *message) {
    pthread_mutex_lock(&rq_lock);
    rq.type = RQ_BLOCK;
    rq.blk = blk;
    memcpy(rq.data, data, 1024);
    rq.block_out = data;
    snprintf(rq.file, sizeof rq.file, "%s", file ? file : "");
    snprintf(rq.msg, sizeof rq.msg, "%s", message ? message : "");
    rq.done = false;
    pthread_mutex_unlock(&rq_lock);
    wake_ui();
    return true;
}

bool ui_block_edit_poll(int *result, cell *goto_blk, bool *modified) {
    pthread_mutex_lock(&rq_lock);
    bool d = rq.done && rq.owner == RQ_BLOCK;
    if (d) {
        *result = rq.result;
        *goto_blk = rq.goto_blk;
        *modified = rq.modified;
        rq.done = false;
        if (rq.result != ED_SAVE) rq.owner = RQ_NONE;
    }
    pthread_mutex_unlock(&rq_lock);
    return d;
}

void ui_show_text(const char *title, const char *text) {
    pthread_mutex_lock(&rq_lock);
    free(rq.text);
    rq.text = strdup(text ? text : "");
    snprintf(rq.title, sizeof rq.title, "%s", title ? title : "");
    rq.type = RQ_TEXT;
    pthread_mutex_unlock(&rq_lock);
    wake_ui();
}

static void process_requests(void) {
    pthread_mutex_lock(&rq_lock);
    int t = rq.type;
    rq.type = RQ_NONE;
    if (t == RQ_EDIT) {
        ed_open_file(rq.path, rq.line, rq.col, rq.msg);
        rq.owner = RQ_EDIT;
    } else if (t == RQ_BLOCK) {
        ed_open_block(rq.blk, rq.data, rq.file, rq.msg);
        rq.owner = RQ_BLOCK;
    } else if (t == RQ_TEXT) {
        ed_open_viewer(rq.title, rq.text);
    }
    pthread_mutex_unlock(&rq_lock);
}

static void collect_editor_result(void) {
    int r;
    cell g;
    bool m;
    char data[1024];
    if (!ed_take_result(&r, &g, &m, data)) return;
    pthread_mutex_lock(&rq_lock);
    if (rq.owner == RQ_BLOCK && rq.block_out) memcpy(rq.block_out, data, 1024);
    rq.result = r;
    rq.goto_blk = g;
    rq.modified = m;
    rq.done = rq.owner != RQ_NONE;
    pthread_mutex_unlock(&rq_lock);
}

// ---------------------------------------------------------------- screenshots
static char shot_path[PATH_MAX];
static volatile int shot_pending;

static bool write_frame_png(const char *path, const uint16_t *fb) {
    unsigned char *rgb = malloc(SCREEN_W * SCREEN_H * 3);
    if (!rgb) return false;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        uint32_t c = rgb888(fb[i]);
        rgb[i * 3] = (unsigned char)(c >> 16);
        rgb[i * 3 + 1] = (unsigned char)(c >> 8);
        rgb[i * 3 + 2] = (unsigned char)c;
    }
    int ok = stbi_write_png(path, SCREEN_W, SCREEN_H, 3, rgb, SCREEN_W * 3);
    free(rgb);
    return ok != 0;
}

static bool ui_running;

bool zf_screenshot(const char *path) {
    if (!ui_running) return canvas_save_png(path);
    pthread_mutex_lock(&rq_lock);
    snprintf(shot_path, sizeof shot_path, "%s", path);
    rq.shot_done = false;
    shot_pending = 1;
    pthread_mutex_unlock(&rq_lock);
    wake_ui();
    pthread_mutex_lock(&rq_lock);
    uint64_t t0 = now_ms();
    while (!rq.shot_done && now_ms() - t0 < 2000) {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_nsec += 20000000L;
        if (ts.tv_nsec >= 1000000000L) {
            ts.tv_sec++;
            ts.tv_nsec -= 1000000000L;
        }
        pthread_cond_timedwait(&rq_cond, &rq_lock, &ts);
    }
    bool ok = rq.shot_done && rq.shot_ok;
    pthread_mutex_unlock(&rq_lock);
    return ok;
}

static void screenshot_hotkey(void) {
    char dir[PATH_MAX], path[PATH_MAX + 64];
    snprintf(dir, sizeof dir, "%s/screenshots", zf_home_dir());
    mkdir(dir, 0755);
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(path, sizeof path, "%s/zeroforth-%04d%02d%02d-%02d%02d%02d.png", dir, tm.tm_year + 1900, tm.tm_mon + 1,
             tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    if (write_frame_png(path, frame))
        show_toast("Saved %s", strrchr(path, '/') + 1);
    else
        show_toast("Screenshot failed");
}

// ---------------------------------------------------------------- battery
static int batt_pct = -1;
static bool batt_charging;
static uint64_t batt_next;

static void read_battery(uint64_t now) {
    if (now < batt_next) return;
    batt_next = now + 15000;
    DIR *d = opendir("/sys/class/power_supply");
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char p[300];
        snprintf(p, sizeof p, "/sys/class/power_supply/%s/capacity", e->d_name);
        FILE *f = fopen(p, "r");
        if (!f) continue;
        int v;
        if (fscanf(f, "%d", &v) == 1) batt_pct = v;
        fclose(f);
        snprintf(p, sizeof p, "/sys/class/power_supply/%s/status", e->d_name);
        f = fopen(p, "r");
        if (f) {
            char s[32] = "";
            if (fgets(s, sizeof s, f)) batt_charging = !strncmp(s, "Charging", 8) || !strncmp(s, "Full", 4);
            fclose(f);
        }
        break;
    }
    closedir(d);
}

// ---------------------------------------------------------------- composing
static bool forth_busy(uint64_t now) { return forth_ready && !le_active() && now - last_wait > 400; }

static void draw_status(uint64_t now) {
    const Theme *t = &zf_theme;
    const Font *f = &zf_fonts[0];
    scr_fill(frame, 0, 0, SCREEN_W, 8, t->status_bg);
    scr_fill(frame, 0, 8, SCREEN_W, 1, 0x24384C);
    char left[96];
    const char *b;
    char bb[16];
    switch (st_base) {
        case 10: b = "DEC"; break;
        case 16: b = "HEX"; break;
        case 2: b = "BIN"; break;
        case 8: b = "OCT"; break;
        default: snprintf(bb, sizeof bb, "B%ld", st_base); b = bb; break;
    }
    int x = 2;
    x = scr_text(frame, x, 0, f, "ZeroForth", 9, t->accent, -1, SCREEN_W) + 5;
    snprintf(left, sizeof left, "%s S:%ld", b, st_depth);
    x = scr_text(frame, x, 0, f, left, (int)strlen(left), t->status_fg, -1, SCREEN_W) + 5;
    if (st_fdepth > 0) {
        snprintf(left, sizeof left, "F:%ld", st_fdepth);
        x = scr_text(frame, x, 0, f, left, (int)strlen(left), t->status_fg, -1, SCREEN_W) + 5;
    }
    if (forth_busy(now)) {
        x = scr_text(frame, x, 0, f, "RUN", 3, 0x000000, t->ok, SCREEN_W) + 5;
    } else if (st_state) {
        x = scr_text(frame, x, 0, f, "COMPILE", 7, 0x000000, t->warn, SCREEN_W) + 5;
    }
    InputMods m = input_mods();
    const struct {
        bool on;
        const char *s;
    } mods[] = {{m.sym, "SYM"}, {m.fn, "FN"}, {m.shift, "SHIFT"}, {m.caps, "CAPS"}, {m.ctrl, "CTRL"}, {m.alt, "ALT"}};
    for (size_t i = 0; i < sizeof mods / sizeof mods[0]; i++)
        if (mods[i].on) x = scr_text(frame, x, 0, f, mods[i].s, (int)strlen(mods[i].s), 0x000000, t->title_fg, SCREEN_W) + 3;
    char right[48];
    time_t tt = time(NULL);
    struct tm tm;
    localtime_r(&tt, &tm);
    int rl;
    if (batt_pct >= 0)
        rl = snprintf(right, sizeof right, "%02d:%02d %d%%%s", tm.tm_hour, tm.tm_min, batt_pct, batt_charging ? "+" : "");
    else
        rl = snprintf(right, sizeof right, "%02d:%02d", tm.tm_hour, tm.tm_min);
    int rx = SCREEN_W - rl * f->w - 2;
    if (rx > x) scr_text(frame, rx, 0, f, right, rl, batt_pct >= 0 && batt_pct < 15 && !batt_charging ? t->error : t->status_fg, -1, SCREEN_W);
}

static void draw_canvas(void) {
    const uint32_t *src = zf_canvas.manual ? zf_canvas.front : zf_canvas.back;
    if (zf_canvas.manual) pthread_mutex_lock(&zf_canvas.lock);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) frame[i] = rgb565(src[i]);
    if (zf_canvas.manual) pthread_mutex_unlock(&zf_canvas.lock);
}

static void draw_toast(uint64_t now) {
    if (!toast[0] || now > toast_until) return;
    const Font *f = &zf_fonts[1];
    int len = scr_utf8_len(toast, (int)strlen(toast));
    int w = len * f->w + 12, h = f->h + 6;
    if (w > SCREEN_W - 8) w = SCREEN_W - 8;
    int x = (SCREEN_W - w) / 2, y = SCREEN_H - h - 6;
    scr_fill(frame, x, y, w, h, 0x26323F);
    scr_fill(frame, x, y, w, 1, zf_theme.accent);
    scr_text(frame, x + 6, y + 3, f, toast, (int)strlen(toast), 0xFFFFFF, -1, x + w - 4);
}

static bool cursor_shown(uint64_t now) {
    bool want = le_active() || zf_term.cursor_on;
    return want && (now / 530) % 2 == 0;
}

static void compose(uint64_t now) {
    if (ed_active()) {
        ed_render(frame, now);
        draw_toast(now);
        return;
    }
    const Font *f = &zf_fonts[font_idx];
    int mode = zf_display_mode;
    if (mode == DISPLAY_TEXT) {
        int y0 = 0;
        if (status_bar) {
            draw_status(now);
            y0 = 9;
        }
        scr_render_term(frame, y0, SCREEN_H - y0, f, 0, cursor_shown(now));
    } else {
        draw_canvas();
        if (mode == DISPLAY_SPLIT) {
            int h = zf_split_rows * f->h;
            if (h > SCREEN_H) h = SCREEN_H;
            scr_render_term(frame, SCREEN_H - h, h, f, zf_split_rows, cursor_shown(now));
        }
    }
    draw_toast(now);
}

// ---------------------------------------------------------------- hotkeys and key routing
static const char *mode_name(int m) { return m == DISPLAY_TEXT ? "Text" : m == DISPLAY_SPLIT ? "Split" : "Graphics"; }

void zf_ui_mode_changed(void) { wake_ui(); }

static void set_font(int idx) {
    font_idx = idx;
    apply_geometry();
    ed_set_font(idx);
    const Font *f = &zf_fonts[idx];
    show_toast("Font %dx%d: %dx%d text", f->w, f->h, zf_term.cols, zf_term.rows);
}

static void request_quit(int code) {
    exit_code = code;
    quit_flag = 1;
}

static void route_key(const ZfKey *k) {
    if (k->code == ZK_ESC_LONG) {
        show_toast("Leaving ZeroForth");
        request_quit(0);
        return;
    }
    if (ed_active()) {
        if (k->code == ZK_PRINT) {
            screenshot_hotkey();
            return;
        }
        ed_key(k);
        collect_editor_result();
        return;
    }
    bool at_prompt = le_active();
    switch (k->code) {
        case 3:  // Ctrl+C interrupts whatever runs
            vm.irq = 1;
            term_view_live();
            pthread_cond_broadcast(&kq_cond);
            if (at_prompt) kq_push(k);
            return;
        case ZK_PRINT: screenshot_hotkey(); return;
        case ZK_BRIGHTUP:
        case ZK_BRIGHTDOWN: {
            int now;
            if (display_backlight(k->code == ZK_BRIGHTUP ? 10 : -10, &now))
                show_toast("Brightness %d%%", now);
            else
                show_toast("Brightness: no permission");
            return;
        }
        case ZK_VOLUP: show_toast("Volume %d%%", zf_audio_volume_step(10)); return;
        case ZK_VOLDOWN: show_toast("Volume %d%%", zf_audio_volume_step(-10)); return;
        case ZK_MUTE: {
            int v = zf_audio_volume_step(-1000);
            show_toast(v ? "Volume %d%%" : "Muted", v);
            return;
        }
        case ZK_HELP: ed_open_viewer("ZeroForth help", zf_help_text()); return;
        default: break;
    }
    if (at_prompt) {
        switch (k->code) {
            case ZK_F2: set_font(font_idx == 2 ? 0 : font_idx + 1); return;
            case ZK_F3: {
                int m = (zf_display_mode + 1) % 3;
                zf_display_mode = m;
                show_toast("%s view", mode_name(m));
                return;
            }
            case ZK_F4:
                status_bar = !status_bar;
                apply_geometry();
                return;
            default: break;
        }
    }
    if (k->code == (ZK_PRIOR | ZK_SHIFT)) {
        term_scroll_view(zf_term.rows - 1);
        return;
    }
    if (k->code == (ZK_NEXT | ZK_SHIFT)) {
        term_scroll_view(-(zf_term.rows - 1));
        return;
    }
    if (k->code != ZK_PRIOR && k->code != ZK_NEXT) term_view_live();
    kq_push(k);
}

// ---------------------------------------------------------------- headless scripts
static FILE *script;
static uint64_t script_next;

static int key_by_name(const char *n, int *evcode) {
    static const struct {
        const char *n;
        int code, ev;
    } t[] = {
        {"enter", 13, 28},       {"esc", 27, 1},          {"tab", 9, 15},           {"bs", 8, 14},
        {"backspace", 8, 14},    {"up", ZK_UP, 103},      {"down", ZK_DOWN, 108},   {"left", ZK_LEFT, 105},
        {"right", ZK_RIGHT, 106}, {"home", ZK_HOME, 102}, {"end", ZK_END, 107},     {"pgup", ZK_PRIOR, 104},
        {"pgdn", ZK_NEXT, 109},  {"del", ZK_DELETE, 111}, {"ins", ZK_INSERT, 110}, {"f1", ZK_F1, 59},
        {"f2", ZK_F2, 60},       {"f3", ZK_F3, 61},       {"f4", ZK_F4, 62},        {"f5", ZK_F5, 63},
        {"help", ZK_HELP, 138},  {"print", ZK_PRINT, 99}, {"esclong", ZK_ESC_LONG, 0}, {"space", ' ', 57},
    };
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++)
        if (!strcasecmp(n, t[i].n)) {
            *evcode = t[i].ev;
            return t[i].code;
        }
    return 0;
}

static void run_script(uint64_t now) {
    if (!script || now < script_next) return;
    char line[1024];
    while (now >= script_next && fgets(line, sizeof line, script)) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (!n || line[0] == '#') continue;
        char *arg = strchr(line, ' ');
        if (arg) *arg++ = 0;
        if (!strcmp(line, "wait")) {
            script_next = now + (uint64_t)atoi(arg ? arg : "100");
            return;
        }
        if (!strcmp(line, "type") && arg) {
            for (char *p = arg; *p; p++) {
                ZfKey k = {.code = (unsigned char)*p, .ch = (uint8_t)*p};
                route_key(&k);
            }
            continue;
        }
        if (!strcmp(line, "line") && arg) {
            for (char *p = arg; *p; p++) {
                ZfKey k = {.code = (unsigned char)*p, .ch = (uint8_t)*p};
                route_key(&k);
            }
            ZfKey k = {.code = 13, .ch = 13};
            route_key(&k);
            script_next = now + 150;
            return;
        }
        if (!strcmp(line, "key") && arg) {
            int mods = 0;
            char *name = arg;
            for (;;) {
                if (!strncasecmp(name, "ctrl+", 5)) {
                    mods |= ZK_CTRL;
                    name += 5;
                } else if (!strncasecmp(name, "shift+", 6)) {
                    mods |= ZK_SHIFT;
                    name += 6;
                } else if (!strncasecmp(name, "alt+", 4)) {
                    mods |= ZK_ALT;
                    name += 4;
                } else
                    break;
            }
            int ev = 0;
            int code = key_by_name(name, &ev);
            if (!code && strlen(name) == 1) code = (unsigned char)name[0];
            ZfKey k = {0};
            if ((mods & ZK_CTRL) && code < 256 && isalpha(code)) {
                k.code = tolower(code) - 'a' + 1;
                k.mods = 2;
            } else {
                k.code = code | ((code & ZK_SPECIAL) ? mods : 0);
            }
            k.evcode = (uint16_t)ev;
            route_key(&k);
            continue;
        }
        if (!strcmp(line, "shot") && arg) {
            compose(now);
            char path[PATH_MAX + 300];
            if (opts.shot_dir && arg[0] != '/')
                snprintf(path, sizeof path, "%s/%s", opts.shot_dir, arg);
            else
                snprintf(path, sizeof path, "%s", arg);
            if (!write_frame_png(path, frame)) fprintf(stderr, "zeroforth: cannot write %s\n", path);
            continue;
        }
        if (!strcmp(line, "font") && arg) {
            set_font(atoi(arg));
            toast_until = 0;
            continue;
        }
        if (!strcmp(line, "quit")) {
            request_quit(0);
            return;
        }
    }
    if (feof(script)) {
        fclose(script);
        script = NULL;
    }
}

// ---------------------------------------------------------------- start / loop / exit
static void on_term_signal(int s) {
    (void)s;
    quit_flag = 2;
}

static void sdl_key(int code, bool down, bool repeat, void *ud) {
    (void)ud;
    input_feed(code, down, repeat, false, now_ms());
}

bool ui_start(const UiOptions *o, char *err, size_t errsz) {
    opts = *o;
    if (!display_open(o->backend, o->fbdev, o->zoom, err, errsz)) return false;
    if (pipe(wake_pipe) == 0) {
        fcntl(wake_pipe[0], F_SETFL, O_NONBLOCK);
        fcntl(wake_pipe[1], F_SETFL, O_NONBLOCK);
    }
    const Font *f = &zf_fonts[font_idx];
    term_init(SCREEN_W / f->w, text_area_h() / f->h);
    if (o->backend == UI_FBDEV) input_open_devices(o->kbd);
    if (o->backend == UI_HEADLESS && o->script) {
        script = fopen(o->script, "r");
        if (!script) {
            snprintf(err, errsz, "cannot open script %s", o->script);
            return false;
        }
    }
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_term_signal;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    ui_running = true;
    return true;
}

void ui_exit(int code) {
    request_quit(code);
    wake_ui();
    for (;;) pause();
}

void ui_autosave(void) { ed_autosave(); }

void ui_main_loop(void) {
    uint64_t last_frame = 0;
    unsigned last_term = ~0u, last_canvas = ~0u;
    int last_mode = -1;
    uint64_t last_blink = 0, last_status = 0;
    bool last_ed = false;
    for (;;) {
        uint64_t now = now_ms();
        if (quit_flag) break;
        if (opts.backend == UI_SDL && !display_sdl_pump(sdl_key, NULL)) {
            request_quit(0);
            break;
        }
        input_poll(now);
        ZfKey k;
        while (input_next(&k)) route_key(&k);
        run_script(now);
        process_requests();
        if (ed_active()) collect_editor_result();
        read_battery(now);
        if (shot_pending) {
            compose(now);
            pthread_mutex_lock(&rq_lock);
            rq.shot_ok = write_frame_png(shot_path, frame);
            rq.shot_done = true;
            shot_pending = 0;
            pthread_cond_broadcast(&rq_cond);
            pthread_mutex_unlock(&rq_lock);
        }
        bool need = false;
        if (zf_term.version != last_term) need = true;
        if (zf_canvas.version != last_canvas && zf_display_mode != DISPLAY_TEXT) need = true;
        if (zf_display_mode != last_mode) need = true;
        if (ed_active() != last_ed || (ed_active() && ed_dirty())) need = true;
        if (now / 530 != last_blink) need = true;
        if (now - last_status > 1000) need = true;
        if (toast_until && now <= toast_until + 50) need = true;
        if (need && now - last_frame >= 16) {
            last_term = zf_term.version;
            last_canvas = zf_canvas.version;
            last_mode = zf_display_mode;
            last_ed = ed_active();
            last_blink = now / 530;
            last_status = now;
            compose(now);
            display_present(frame);
            last_frame = now;
            if (toast_until && now > toast_until) toast_until = 0;
        }
        // Sleep until input, a wake-up from Forth, or the next frame.
        struct pollfd pf[20];
        int n = input_pollfds(pf, 18);
        if (wake_pipe[0] >= 0) {
            pf[n].fd = wake_pipe[0];
            pf[n].events = POLLIN;
            pf[n].revents = 0;
            n++;
        }
        int timeout = opts.backend == UI_SDL ? 8 : 16;
        if (script && script_next > now) {
            int t = (int)(script_next - now);
            if (t < timeout) timeout = t;
        }
        poll(pf, (nfds_t)n, timeout);
        if (wake_pipe[0] >= 0) {
            char buf[64];
            while (read(wake_pipe[0], buf, sizeof buf) > 0) {
            }
        }
    }
    // Leaving: keep unsaved edits, save buffers, clear the LCD.
    ed_autosave();
    if (quit_flag == 2 || exit_code == 0) zf_blocks_shutdown();
    display_close();
    int code = exit_code;
    fflush(stdout);
    exit(code);
}

// ---------------------------------------------------------------- settings used by Forth words
void zf_ui_set_font(int idx) {
    if (!ui_running || idx < 0 || idx > 2) return;
    font_idx = idx;
    apply_geometry();
    ed_set_font(idx);
    wake_ui();
}

int zf_ui_font(void) { return font_idx; }

void zf_ui_status_bar(bool on) {
    if (!ui_running) return;
    status_bar = on;
    apply_geometry();
    wake_ui();
}

void zf_ui_toast(const char *msg) {
    if (!ui_running) return;
    show_toast("%s", msg);
    wake_ui();
}
