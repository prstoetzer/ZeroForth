// SPDX-License-Identifier: MIT
//
// Terminal console: ZeroForth over SSH or in a desktop terminal.  Raw-mode
// input with escape-sequence decoding, ANSI output with true colour.
#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "lineedit.h"

static struct termios orig_tio;
static bool raw_on, in_tty, out_tty;
static int out_col, out_row;
static char obuf[8192];
static size_t olen;
static unsigned char ibuf[256];
static int ilen;
static int cur_fg = -2, cur_bg = -2;

static void oflush(void) {
    size_t off = 0;
    while (off < olen) {
        ssize_t n = write(1, obuf + off, olen - off);
        if (n < 0) {
            if (errno == EINTR) continue;
            break;
        }
        off += (size_t)n;
    }
    olen = 0;
}

static void oput(const char *s, size_t n) {
    if (olen + n > sizeof obuf) oflush();
    if (n > sizeof obuf) {
        ssize_t r = write(1, s, n);
        (void)r;
        return;
    }
    memcpy(obuf + olen, s, n);
    olen += n;
}

static void oesc(const char *s) {
    if (out_tty) oput(s, strlen(s));
}

static void track(const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '\n') {
            out_col = 0;
            out_row++;
        } else if (c == '\r')
            out_col = 0;
        else if (c == 8) {
            if (out_col) out_col--;
        } else if (c == '\t')
            out_col = (out_col + 8) & ~7;
        else if (c == 27) {
            // Skip an escape sequence the program wrote itself.
            if (i + 1 < n && s[i + 1] == '[') {
                i += 2;
                while (i < n && !((unsigned char)s[i] >= 0x40 && (unsigned char)s[i] <= 0x7e)) i++;
            }
        } else if (c >= 32 && (c < 0x80 || c >= 0xc0))
            out_col++;
    }
}

static void t_type(const char *s, size_t n) {
    oput(s, n);
    track(s, n);
    if (olen > 4096) oflush();
}

static void t_cr(void) {
    oput("\n", 1);
    out_col = 0;
    out_row++;
    oflush();
}

static void t_size(int *cols, int *rows) {
    struct winsize ws;
    if (out_tty && ioctl(1, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        *cols = ws.ws_col;
        *rows = ws.ws_row;
    } else {
        *cols = 80;
        *rows = 24;
    }
}

static void t_page(void) {
    oesc("\x1b[2J\x1b[H");
    out_col = out_row = 0;
    oflush();
}

static void t_at_xy(int x, int y) {
    char b[32];
    snprintf(b, sizeof b, "\x1b[%d;%dH", y + 1, x + 1);
    oesc(b);
    out_col = x;
    out_row = y;
}

static void t_get_xy(int *x, int *y) {
    *x = out_col;
    *y = out_row;
}

static void set_rgb(bool fg, int c) {
    char b[40];
    if (c == -2)
        snprintf(b, sizeof b, "\x1b[%dm", fg ? 39 : 49);
    else
        snprintf(b, sizeof b, "\x1b[%d;2;%d;%d;%dm", fg ? 38 : 48, (c >> 16) & 255, (c >> 8) & 255, c & 255);
    oesc(b);
}

static void t_color(int fg, int bg) {
    if (fg != -1) {
        cur_fg = fg;
        set_rgb(true, fg);
    }
    if (bg != -1) {
        cur_bg = bg;
        set_rgb(false, bg);
    }
}

static void t_attr(int a) {
    if (a < 0) {
        oesc("\x1b[0m");
        cur_fg = cur_bg = -2;
        return;
    }
    oesc("\x1b[22;24;27m");
    if (a & 1) oesc("\x1b[1m");
    if (a & 2) oesc("\x1b[4m");
    if (a & 4) oesc("\x1b[7m");
}

static void t_flush(void) { oflush(); }

static void t_cursor(bool v) {
    oesc(v ? "\x1b[?25h" : "\x1b[?25l");
    oflush();
}

static void t_clear_eol(void) { oesc("\x1b[K"); }

// ---------------------------------------------------------------- input
static bool fill(int timeout_ms) {
    if (ilen >= (int)sizeof ibuf) return true;
    struct pollfd p = {0, POLLIN, 0};
    int r = poll(&p, 1, timeout_ms);
    if (r <= 0) return false;
    ssize_t n = read(0, ibuf + ilen, sizeof ibuf - (size_t)ilen);
    if (n <= 0) return false;
    ilen += (int)n;
    return true;
}

static void consume(int n) {
    memmove(ibuf, ibuf + n, (size_t)(ilen - n));
    ilen -= n;
}

static int mods_from_param(int m) {
    int r = 0;
    if (m >= 2) {
        m -= 1;
        if (m & 1) r |= ZK_SHIFT;
        if (m & 2) r |= ZK_ALT;
        if (m & 4) r |= ZK_CTRL;
    }
    return r;
}

static bool t_read_key(ZfKey *k, int timeout_ms) {
    if (!in_tty) {
        // Input from a file or pipe: one character at a time. At the end of
        // the input every key read gives Esc, so "press a key" loops end.
        oflush();
        memset(k, 0, sizeof *k);
        int c = getchar();
        if (c == EOF) c = 27;
        if (c == '\n') c = 13;
        k->code = c;
        k->ch = (uint8_t)c;
        return true;
    }
    oflush();
    if (ilen == 0 && !fill(timeout_ms)) return false;
    memset(k, 0, sizeof *k);
    unsigned char c = ibuf[0];
    if (c == 27) {
        if (ilen == 1) fill(30);
        if (ilen == 1) {
            consume(1);
            k->code = 27;
            k->ch = 27;
            return true;
        }
        if (ibuf[1] == '[' || ibuf[1] == 'O') {
            int i = 2;
            for (;;) {
                while (i < ilen && !(ibuf[i] >= 0x40 && ibuf[i] <= 0x7e)) i++;
                if (i < ilen) break;
                if (!fill(30)) break;
            }
            if (i >= ilen) {
                consume(ilen);
                return false;
            }
            char fin = (char)ibuf[i];
            int p1 = 0, p2 = 0, np = 0;
            {
                int v = 0;
                bool any = false;
                for (int j = 2; j < i; j++) {
                    if (ibuf[j] >= '0' && ibuf[j] <= '9') {
                        v = v * 10 + ibuf[j] - '0';
                        any = true;
                    } else if (ibuf[j] == ';') {
                        if (np == 0) p1 = v;
                        np++;
                        v = 0;
                        any = false;
                    }
                }
                if (any || np) {
                    if (np == 0)
                        p1 = v;
                    else
                        p2 = v;
                }
            }
            consume(i + 1);
            int code = 0;
            switch (fin) {
                case 'A': code = ZK_UP; break;
                case 'B': code = ZK_DOWN; break;
                case 'C': code = ZK_RIGHT; break;
                case 'D': code = ZK_LEFT; break;
                case 'H': code = ZK_HOME; break;
                case 'F': code = ZK_END; break;
                case 'P': code = ZK_F1; break;
                case 'Q': code = ZK_F2; break;
                case 'R': code = ZK_F3; break;
                case 'S': code = ZK_F4; break;
                case 'Z': code = 9 | ZK_SHIFT; break;
                case '~':
                    switch (p1) {
                        case 1: case 7: code = ZK_HOME; break;
                        case 2: code = ZK_INSERT; break;
                        case 3: code = ZK_DELETE; break;
                        case 4: case 8: code = ZK_END; break;
                        case 5: code = ZK_PRIOR; break;
                        case 6: code = ZK_NEXT; break;
                        case 11: code = ZK_F1; break;
                        case 12: code = ZK_F2; break;
                        case 13: code = ZK_F3; break;
                        case 14: code = ZK_F4; break;
                        case 15: code = ZK_F5; break;
                        case 17: code = ZK_F6; break;
                        case 18: code = ZK_F7; break;
                        case 19: code = ZK_F8; break;
                        case 20: code = ZK_F9; break;
                        case 21: code = ZK_F10; break;
                        case 23: code = ZK_F11; break;
                        case 24: code = ZK_F12; break;
                        default: return false;
                    }
                    break;
                default: return false;
            }
            if (fin != '~' && p1 == 1 && p2) code |= mods_from_param(p2);
            if (fin == '~' && p2) code |= mods_from_param(p2);
            k->code = code;
            return true;
        }
        // Alt + key
        k->code = ibuf[1] | ZK_ALT;
        k->mods = 4;
        consume(2);
        return true;
    }
    consume(1);
    if (c == 127 || c == 8) {
        k->code = 8;
        k->ch = 8;
        return true;
    }
    if (c == 10 || c == 13) {
        k->code = 13;
        k->ch = 13;
        return true;
    }
    k->code = c;
    k->ch = c;
    if (c < 32) k->mods = 2;
    return true;
}

static bool t_key_ready(void) {
    if (ilen) return true;
    if (!in_tty) return true;  // a file or pipe: KEY will not wait for a person
    return fill(0);
}

static bool batch_read_line(char *buf, size_t max, size_t *len) {
    oflush();
    size_t n = 0;
    int c;
    bool any = false;
    while ((c = getchar()) != EOF) {
        any = true;
        if (c == '\n') break;
        if (n < max) buf[n++] = (char)c;
    }
    if (!any) return false;
    if (n && buf[n - 1] == '\r') n--;
    *len = n;
    return true;
}

// ---------------------------------------------------------------- line editor glue
static void lt_write(const char *s, size_t n) { t_type(s, n); }
static void lt_move_col(int c) {
    oput("\r", 1);
    if (c > 0) {
        char b[16];
        snprintf(b, sizeof b, "\x1b[%dC", c);
        oesc(b);
    }
    out_col = c;
}
static int lt_col(void) { return out_col; }
static int lt_cols(void) {
    int c, r;
    t_size(&c, &r);
    return c;
}
static void lt_newline(void) { t_cr(); }
static void lt_clear_screen(void) { t_page(); }
static void lt_set_color(int fg) { t_color(fg, -1); }

static LineTerm tty_lt = {
    .write = lt_write,
    .move_col = lt_move_col,
    .clear_eol = t_clear_eol,
    .col = lt_col,
    .cols = lt_cols,
    .newline = lt_newline,
    .read_key = t_read_key,
    .flush = t_flush,
    .clear_screen = lt_clear_screen,
    .scroll_view = NULL,
    .set_color = lt_set_color,
    .batch = false,
    .read_line = batch_read_line,
};

static cell t_accept(char *buf, cell max) { return le_accept_blocking(&tty_lt, buf, max); }

const LineTerm *zf_tty_lineterm(void) { return &tty_lt; }

static const ConsoleOps tty_ops = {
    .type = t_type,
    .cr = t_cr,
    .page = t_page,
    .at_xy = t_at_xy,
    .get_xy = t_get_xy,
    .size = t_size,
    .color = t_color,
    .attr = t_attr,
    .flush = t_flush,
    .key_ready = t_key_ready,
    .read_key = t_read_key,
    .accept = t_accept,
    .cursor = t_cursor,
    .clear_eol = t_clear_eol,
};

static void restore_tty(void) {
    oflush();
    if (raw_on) {
        tcsetattr(0, TCSAFLUSH, &orig_tio);
        raw_on = false;
    }
    if (out_tty) {
        ssize_t r = write(1, "\x1b[0m\x1b[?25h", 10);
        (void)r;
    }
}

static void on_sigint(int s) {
    (void)s;
    vm.irq = 1;
}

static void on_sigterm(int s) {
    restore_tty();
    signal(s, SIG_DFL);
    raise(s);
}

const ConsoleOps *zf_tty_init(bool *interactive) {
    in_tty = isatty(0);
    out_tty = isatty(1);
    tty_lt.batch = !in_tty;
    if (in_tty && tcgetattr(0, &orig_tio) == 0) {
        struct termios t = orig_tio;
        t.c_lflag &= ~(tcflag_t)(ICANON | ECHO | IEXTEN);
        t.c_lflag |= ISIG;
        t.c_iflag &= ~(tcflag_t)(IXON | ICRNL | INLCR);
        t.c_cc[VMIN] = 1;
        t.c_cc[VTIME] = 0;
        if (tcsetattr(0, TCSANOW, &t) == 0) raw_on = true;
    }
    atexit(restore_tty);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_sigint;
    sigaction(SIGINT, &sa, NULL);
    sa.sa_handler = on_sigterm;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    *interactive = in_tty;
    return &tty_ops;
}

void zf_tty_wait(int ms) {
    if (ilen || !in_tty) return;
    oflush();
    struct pollfd p = {0, POLLIN, 0};
    poll(&p, 1, ms);
}

void zf_tty_shutdown(void) { restore_tty(); }
