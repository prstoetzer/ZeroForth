// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "input.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#if defined(__linux__)
#include <linux/input.h>
#include <sys/ioctl.h>
#endif

#define MAXDEV 16
#define QSIZE 256

typedef struct {
    int fd;
    char path[64];
    bool internal;
    bool kernel_repeat;
} Dev;

static Dev devs[MAXDEV];
static int ndevs;
static bool device_mode;
static const char *only_dev;
static uint64_t last_scan;

static ZfKey queue[QSIZE];
static int qhead, qtail;

static bool shift_, ctrl_, alt_, caps_, fn_, sym_;
static int nshift, nctrl, nalt;
static uint8_t down[0x300 / 8];

static int rep_code;
static bool rep_internal;
static uint64_t rep_next;
static bool rep_active;

static bool esc_down, esc_long_sent;
static uint64_t esc_t0;

// The CardputerZero "sym" layer: the driver reports placeholder key codes that
// stand for symbols (same table as M5Stack's launcher and DigiZero).
static const struct {
    uint16_t code;
    char ch;
} sym_map[] = {
    {26, '!'}, {27, '@'}, {39, '#'}, {40, '$'}, {41, '%'}, {43, '^'}, {51, '&'}, {52, '*'},
    {53, '('}, {94, ')'}, {55, '~'}, {69, '`'}, {70, '_'}, {71, '-'}, {72, '+'}, {73, '='},
    {74, '['}, {75, ']'}, {76, '{'}, {77, '}'}, {79, ';'}, {80, ':'}, {81, '\''}, {82, '"'},
    {83, '<'}, {85, '>'}, {86, '\\'}, {89, '|'}, {90, ','}, {91, '.'}, {92, '/'}, {93, '?'},
};
static char sym_override[0x200];

static void load_sym_keymap(void) {
    FILE *f = fopen("/usr/share/keymaps/tca8418_keypad_m5stack_keymap.map", "r");
    if (!f) return;
    static const struct {
        const char *n;
        char c;
    } names[] = {
        {"exclam", '!'},      {"at", '@'},         {"numbersign", '#'}, {"dollar", '$'},     {"percent", '%'},
        {"asciicircum", '^'}, {"ampersand", '&'},  {"asterisk", '*'},   {"parenleft", '('},  {"parenright", ')'},
        {"asciitilde", '~'},  {"grave", '`'},      {"underscore", '_'}, {"minus", '-'},      {"plus", '+'},
        {"equal", '='},       {"bracketleft", '['}, {"bracketright", ']'}, {"braceleft", '{'}, {"braceright", '}'},
        {"semicolon", ';'},   {"colon", ':'},      {"apostrophe", '\''}, {"quotedbl", '"'},  {"less", '<'},
        {"greater", '>'},     {"backslash", '\\'}, {"bar", '|'},        {"comma", ','},      {"period", '.'},
        {"slash", '/'},       {"question", '?'},
    };
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char *h = strchr(line, '#');
        if (h) *h = 0;
        unsigned code;
        char sym[64];
        if (sscanf(line, " keycode %u = %63s", &code, sym) == 2 && code < sizeof sym_override)
            for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
                if (!strcmp(names[i].n, sym)) sym_override[code] = names[i].c;
    }
    fclose(f);
}

static char sym_char(int code) {
    if (code >= 0 && code < (int)sizeof sym_override && sym_override[code]) return sym_override[code];
    for (size_t i = 0; i < sizeof sym_map / sizeof sym_map[0]; i++)
        if (sym_map[i].code == code) return sym_map[i].ch;
    return 0;
}

static char us_char(int code, bool shift) {
    static const char base[128] = {
        [2] = '1', [3] = '2', [4] = '3', [5] = '4', [6] = '5', [7] = '6', [8] = '7', [9] = '8', [10] = '9',
        [11] = '0', [12] = '-', [13] = '=', [16] = 'q', [17] = 'w', [18] = 'e', [19] = 'r', [20] = 't',
        [21] = 'y', [22] = 'u', [23] = 'i', [24] = 'o', [25] = 'p', [26] = '[', [27] = ']', [30] = 'a',
        [31] = 's', [32] = 'd', [33] = 'f', [34] = 'g', [35] = 'h', [36] = 'j', [37] = 'k', [38] = 'l',
        [39] = ';', [40] = '\'', [41] = '`', [43] = '\\', [44] = 'z', [45] = 'x', [46] = 'c', [47] = 'v',
        [48] = 'b', [49] = 'n', [50] = 'm', [51] = ',', [52] = '.', [53] = '/', [55] = '*', [57] = ' ',
        [71] = '7', [72] = '8', [73] = '9', [74] = '-', [75] = '4', [76] = '5', [77] = '6', [78] = '+',
        [79] = '1', [80] = '2', [81] = '3', [82] = '0', [83] = '.', [86] = '\\', [98] = '/',
    };
    static const char shifted[128] = {
        [2] = '!', [3] = '@', [4] = '#', [5] = '$', [6] = '%', [7] = '^', [8] = '&', [9] = '*', [10] = '(',
        [11] = ')', [12] = '_', [13] = '+', [26] = '{', [27] = '}', [39] = ':', [40] = '"', [41] = '~',
        [43] = '|', [51] = '<', [52] = '>', [53] = '?', [86] = '|',
    };
    if (code < 0 || code >= 128) return 0;
    char c = base[code];
    if (!c) return 0;
    if (c >= 'a' && c <= 'z') return shift ? (char)(c - 32) : c;
    if (shift && shifted[code]) return shifted[code];
    return c;
}

static int special(int code) {
    switch (code) {
        case 103: return ZK_UP;
        case 108: return ZK_DOWN;
        case 105: return ZK_LEFT;
        case 106: return ZK_RIGHT;
        case 102: return ZK_HOME;
        case 107: return ZK_END;
        case 104: return ZK_PRIOR;
        case 109: return ZK_NEXT;
        case 110: return ZK_INSERT;
        case 111: return ZK_DELETE;
        case 59: return ZK_F1;
        case 60: return ZK_F2;
        case 61: return ZK_F3;
        case 62: return ZK_F4;
        case 63: return ZK_F5;
        case 64: return ZK_F6;
        case 65: return ZK_F7;
        case 66: return ZK_F8;
        case 67: return ZK_F9;
        case 68: return ZK_F10;
        case 87: return ZK_F11;
        case 88: return ZK_F12;
        case 138: return ZK_HELP;
        case 99: return ZK_PRINT;
        case 113: return ZK_MUTE;
        case 114: return ZK_VOLDOWN;
        case 115: return ZK_VOLUP;
        case 224: return ZK_BRIGHTDOWN;
        case 225: return ZK_BRIGHTUP;
        case 164: return ZK_PLAYPAUSE;
        case 165: return ZK_PREVSONG;
        case 163: return ZK_NEXTSONG;
        default: return 0;
    }
}

static void push(const ZfKey *k) {
    int n = (qhead + 1) % QSIZE;
    if (n == qtail) return;
    queue[qhead] = *k;
    qhead = n;
}

bool input_next(ZfKey *k) {
    if (qtail == qhead) return false;
    *k = queue[qtail];
    qtail = (qtail + 1) % QSIZE;
    return true;
}

static void set_down(int code, bool d) {
    if (code < 0 || code >= 0x300) return;
    if (d)
        down[code / 8] |= (uint8_t)(1u << (code % 8));
    else
        down[code / 8] &= (uint8_t)~(1u << (code % 8));
}

bool input_key_down(int code) {
    if (code < 0 || code >= 0x300) return false;
    return down[code / 8] & (1u << (code % 8));
}

bool input_any_down(void) {
    for (size_t i = 0; i < sizeof down; i++)
        if (down[i]) return true;
    return false;
}

InputMods input_mods(void) { return (InputMods){shift_, ctrl_, alt_, caps_, fn_, sym_}; }

static bool repeatable(int code) {
    return code == 103 || code == 108 || code == 105 || code == 106 || code == 14 || code == 111 || code == 104 ||
           code == 109 || code == 57;
}

static void emit_key(int code, bool repeat, bool internal) {
    ZfKey k;
    memset(&k, 0, sizeof k);
    k.evcode = (uint16_t)code;
    k.mods = (uint8_t)((shift_ ? 1 : 0) | (ctrl_ ? 2 : 0) | (alt_ ? 4 : 0));
    int modbits = (shift_ ? ZK_SHIFT : 0) | (ctrl_ ? ZK_CTRL : 0) | (alt_ ? ZK_ALT : 0);
    int sp = special(code);
    if (sp) {
        k.code = sp | modbits;
        push(&k);
        return;
    }
    char c = 0;
    switch (code) {
        case 1: c = 27; break;
        case 14: c = 8; break;
        case 15: c = 9; break;
        case 28: case 96: c = 13; break;
        default: break;
    }
    if (!c && internal) c = sym_char(code);
    if (!c) {
        char b = us_char(code, false);
        if (b >= 'a' && b <= 'z')
            c = (shift_ != caps_) ? (char)(b - 32) : b;  // caps lock only affects letters
        else
            c = us_char(code, shift_);
    }
    if (!c) return;
    if (ctrl_) {
        char l = (char)(c | 0x20);
        if (l >= 'a' && l <= 'z') {
            k.code = l - 'a' + 1;
            k.ch = (uint8_t)k.code;
            push(&k);
            return;
        }
    }
    k.ch = (uint8_t)c;
    k.code = alt_ ? ((unsigned char)c | ZK_ALT) : (unsigned char)c;
    (void)repeat;
    push(&k);
}

void input_feed(int code, bool pressed, bool repeat, bool internal, uint64_t now) {
    if (!repeat) set_down(code, pressed);
    switch (code) {
        case 42:
        case 54:
            if (!repeat) {
                nshift += pressed ? 1 : -1;
                if (nshift < 0) nshift = 0;
                shift_ = nshift > 0;
            }
            return;
        case 29:
        case 97:
            if (!repeat) {
                nctrl += pressed ? 1 : -1;
                if (nctrl < 0) nctrl = 0;
                ctrl_ = nctrl > 0;
            }
            return;
        case 56:
        case 100:
            if (!repeat) {
                nalt += pressed ? 1 : -1;
                if (nalt < 0) nalt = 0;
                alt_ = nalt > 0;
            }
            return;
        case 58:
            if (pressed && !repeat) caps_ = !caps_;
            return;
        case 0x17f:  // Sym
            sym_ = pressed;
            return;
        case 0x185:  // Fn
        case 0x1d0:
            fn_ = pressed;
            return;
        default: break;
    }
    if (code == 1) {
        if (pressed && !repeat) {
            esc_down = true;
            esc_long_sent = false;
            esc_t0 = now;
        } else if (!pressed) {
            esc_down = false;
        }
        if (repeat) return;
    }
    if (!pressed) {
        if (code == rep_code) rep_active = false;
        return;
    }
    emit_key(code, repeat, internal);
    if (!repeat && repeatable(code) && internal) {
        rep_code = code;
        rep_internal = internal;
        rep_next = now + 450;
        rep_active = true;
    }
}

#if defined(__linux__)
static bool has_bit(const unsigned long *bits, int b) {
    return (bits[b / (8 * sizeof(unsigned long))] >> (b % (8 * sizeof(unsigned long)))) & 1UL;
}
#endif

static void scan(uint64_t now) {
    last_scan = now;
#if defined(__linux__)
    char paths[64][64];
    int np = 0;
    if (only_dev) {
        snprintf(paths[np++], 64, "%s", only_dev);
    } else {
        DIR *d = opendir("/dev/input");
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) && np < 64)
                if (!strncmp(e->d_name, "event", 5)) snprintf(paths[np++], 64, "/dev/input/%.50s", e->d_name);
            closedir(d);
        }
    }
    for (int i = 0; i < np && ndevs < MAXDEV; i++) {
        bool open_already = false;
        for (int j = 0; j < ndevs; j++)
            if (!strcmp(devs[j].path, paths[i])) open_already = true;
        if (open_already) continue;
        int fd = open(paths[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        unsigned long keybits[(KEY_MAX + 1) / (8 * sizeof(unsigned long)) + 1];
        unsigned long evbits[(EV_MAX + 1) / (8 * sizeof(unsigned long)) + 1];
        memset(keybits, 0, sizeof keybits);
        memset(evbits, 0, sizeof evbits);
        ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keybits), keybits);
        ioctl(fd, EVIOCGBIT(0, sizeof evbits), evbits);
        char name[128] = "";
        ioctl(fd, EVIOCGNAME(sizeof name - 1), name);
        struct input_id id;
        memset(&id, 0, sizeof id);
        ioctl(fd, EVIOCGID, &id);
        bool internal = strstr(name, "tca8418") != NULL ||
                        (id.bustype == BUS_I2C && id.vendor == 1 && id.product == 1 && has_bit(keybits, KEY_Q));
        bool keyboard = (has_bit(keybits, KEY_A) && has_bit(keybits, KEY_ENTER)) || internal;
        if (!keyboard) {
            close(fd);
            continue;
        }
        Dev *dv = &devs[ndevs++];
        dv->fd = fd;
        snprintf(dv->path, sizeof dv->path, "%s", paths[i]);
        dv->internal = internal;
        dv->kernel_repeat = has_bit(evbits, EV_REP);
        fprintf(stderr, "zeroforth: keyboard %s (%s)%s\n", paths[i], name, internal ? " built-in" : "");
    }
#endif
}

void input_open_devices(const char *only) {
    load_sym_keymap();
    only_dev = only;
    device_mode = true;
    scan(0);
}

int input_pollfds(struct pollfd *out, int max) {
    int n = 0;
    for (int i = 0; i < ndevs && n < max; i++) {
        out[n].fd = devs[i].fd;
        out[n].events = POLLIN;
        out[n].revents = 0;
        n++;
    }
    return n;
}

void input_poll(uint64_t now) {
#if defined(__linux__)
    if (device_mode) {
        if (now - last_scan > 3000) scan(now);
        for (int i = 0; i < ndevs; i++) {
            struct input_event ev[32];
            for (;;) {
                ssize_t n = read(devs[i].fd, ev, sizeof ev);
                if (n < 0) {
                    if (errno == ENODEV || errno == EBADF) {
                        close(devs[i].fd);
                        devs[i].fd = -1;
                    }
                    break;
                }
                if (n == 0) break;
                size_t cnt = (size_t)n / sizeof ev[0];
                for (size_t j = 0; j < cnt; j++)
                    if (ev[j].type == EV_KEY)
                        input_feed(ev[j].code, ev[j].value != 0, ev[j].value == 2, devs[i].internal, now);
                if (cnt < 32) break;
            }
        }
        int j = 0;
        for (int i = 0; i < ndevs; i++)
            if (devs[i].fd >= 0) devs[j++] = devs[i];
        ndevs = j;
    }
#endif
    if (rep_active && (int64_t)(now - rep_next) >= 0) {
        if (input_key_down(rep_code)) {
            emit_key(rep_code, true, rep_internal);
            rep_next = now + 55;
        } else {
            rep_active = false;
        }
    }
    if (esc_down && !esc_long_sent && now - esc_t0 >= 1200) {
        esc_long_sent = true;
        ZfKey k;
        memset(&k, 0, sizeof k);
        k.code = ZK_ESC_LONG;
        push(&k);
    }
}
