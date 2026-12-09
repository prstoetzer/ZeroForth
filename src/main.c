// SPDX-License-Identifier: MIT
//
// ZeroForth entry point: command line, start-up files, console selection and
// the platform services the Forth words rely on.
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include "forth/zf.h"
#include "ui/lineedit.h"
#include "ui/ui.h"

#ifndef ZF_DATA_DIR
#define ZF_DATA_DIR "/usr/share/zeroforth"
#endif

const ConsoleOps *zf_tty_init(bool *interactive);
const LineTerm *zf_tty_lineterm(void);
void zf_tty_wait(int ms);
void zf_tty_shutdown(void);
void zf_set_startup(char **items, int *kinds, int n);
void zf_set_args(int argc, char **argv);
void zf_blocks_shutdown(void);
void zf_audio_shutdown(void);
void zf_hw_shutdown(void);

enum { MODE_TTY, MODE_LCD };
static int mode = MODE_TTY;
static const LineTerm *active_lt;
static char home_dir[PATH_MAX];
static char data_dir[PATH_MAX];
static char hist_path[PATH_MAX];
static size_t dict_mb = 32;

// ---------------------------------------------------------------- embedded text
extern const char zf_glossary_start[], zf_glossary_end[];
extern const char zf_help_start[], zf_help_end[];

const char *zf_glossary(size_t *len) {
    *len = (size_t)(zf_glossary_end - zf_glossary_start);
    while (*len && zf_glossary_start[*len - 1] == 0) (*len)--;
    return zf_glossary_start;
}

const char *zf_help_text(void) { return zf_help_start; }

// ---------------------------------------------------------------- paths
const char *zf_home_dir(void) { return home_dir; }
const char *zf_data_dir(void) { return data_dir; }

static void mkdir_p(const char *path) {
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    mkdir(tmp, 0755);
}

static bool file_exists(const char *p) {
    struct stat st;
    return stat(p, &st) == 0;
}

static void copy_file(const char *from, const char *to) {
    FILE *in = fopen(from, "rb");
    if (!in) return;
    FILE *out = fopen(to, "wb");
    if (!out) {
        fclose(in);
        return;
    }
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) fwrite(buf, 1, n, out);
    fclose(in);
    fclose(out);
}

// First run: give the user editable copies of the examples.
static void first_run_setup(void) {
    char marker[PATH_MAX], ex_dst[PATH_MAX], ex_src[PATH_MAX];
    snprintf(marker, sizeof marker, "%s/.zf_installed", home_dir);
    if (file_exists(marker)) return;
    snprintf(ex_src, sizeof ex_src, "%s/examples", data_dir);
    snprintf(ex_dst, sizeof ex_dst, "%s/examples", home_dir);
    mkdir_p(ex_dst);
    char lib_dst[PATH_MAX];
    snprintf(lib_dst, sizeof lib_dst, "%s/lib", home_dir);
    mkdir_p(lib_dst);  // for the user's own libraries (on the search path)
    char cmd[PATH_MAX * 3];
    snprintf(cmd, sizeof cmd, "cp -n '%s'/*.fs '%s'/ 2>/dev/null", ex_src, ex_dst);
    int r = system(cmd);
    (void)r;
    char startup[PATH_MAX], tmpl[PATH_MAX];
    snprintf(startup, sizeof startup, "%s/startup.fs", home_dir);
    snprintf(tmpl, sizeof tmpl, "%s/startup.fs", data_dir);
    if (!file_exists(startup) && file_exists(tmpl)) copy_file(tmpl, startup);
    FILE *m = fopen(marker, "w");
    if (m) {
        fputs(ZF_VERSION_STR "\n", m);
        fclose(m);
    }
}

// ---------------------------------------------------------------- platform services
void zf_accept_start(char *buf, cell max) { le_start(active_lt, buf, max); }
bool zf_accept_step(void) { return le_step(); }
cell zf_accept_end(void) { return le_end(); }
int zf_accept_column(void) { return le_start_col(); }

void zf_wait_event(int ms) {
    if (mode == MODE_LCD)
        ui_wait_event(ms);
    else
        zf_tty_wait(ms);
}

bool zf_key_down(int ev) { return mode == MODE_LCD ? ui_key_down(ev) : false; }
void zf_status_update(void) {
    if (mode == MODE_LCD) ui_status();
}
bool zf_is_lcd(void) { return mode == MODE_LCD; }

void zf_bye(int code) {
    if (zf_con && zf_con->flush) zf_con->flush();
    le_history_save(hist_path);
    zf_blocks_shutdown();
    zf_audio_shutdown();
    zf_hw_shutdown();
    if (mode == MODE_LCD) ui_exit(code);
    zf_tty_shutdown();
    exit(code);
}

// Editors: on the LCD the built-in editor, in a terminal $EDITOR.
static bool tty_edit_done = true;

bool zf_edit_file_start(const char *path, int line, const char *message) {
    if (mode == MODE_LCD) return ui_edit_file_start(path, line, message);
    const char *ed = getenv("VISUAL");
    if (!ed || !*ed) ed = getenv("EDITOR");
    if (!ed || !*ed) ed = access("/usr/bin/nano", X_OK) == 0 ? "nano" : "vi";
    if (message && *message) {
        fprintf(stdout, "%s\n", message);
        fflush(stdout);
    }
    zf_tty_shutdown();
    char cmd[PATH_MAX + 256];
    if (line > 0)
        snprintf(cmd, sizeof cmd, "%s +%d '%s'", ed, line, path);
    else
        snprintf(cmd, sizeof cmd, "%s '%s'", ed, path);
    int r = system(cmd);
    (void)r;
    bool inter;
    zf_tty_init(&inter);
    tty_edit_done = true;
    return true;
}

bool zf_edit_poll(int *result) {
    if (mode == MODE_LCD) return ui_edit_poll(result);
    *result = ED_DONE;
    return tty_edit_done;
}

bool zf_block_edit_start(cell blk, char *data, const char *file, const char *message) {
    if (mode == MODE_LCD) return ui_block_edit_start(blk, data, file, message);
    return false;
}

bool zf_block_edit_poll(int *result, cell *goto_blk, bool *modified) {
    if (mode == MODE_LCD) return ui_block_edit_poll(result, goto_blk, modified);
    *result = ED_DONE;
    *modified = false;
    return true;
}

void zf_show_text(const char *title, const char *text) {
    if (mode == MODE_LCD) {
        ui_show_text(title, text);
        return;
    }
    (void)title;
    zf_puts(text);
    zf_cr();
}

// ---------------------------------------------------------------- start-up
static char **items;
static int *kinds;
static int nitems;

static void add_item(const char *s, int kind) {
    items = realloc(items, (size_t)(nitems + 1) * sizeof *items);
    kinds = realloc(kinds, (size_t)(nitems + 1) * sizeof *kinds);
    items[nitems] = strdup(s);
    kinds[nitems] = kind;
    nitems++;
}

static void usage(void) {
    puts("Usage: zeroforth [options] [file.fs ...]\n"
         "\n"
         "  -e, --eval CODE   interpret CODE (files and code run in the order given)\n"
         "      --tty         use the terminal as the console (default with a terminal)\n"
         "      --lcd         use the CardputerZero screen and keyboard\n"
         "      --sdl         desktop window (desktop builds)\n"
         "      --headless    off-screen LCD front end for scripted tests\n"
         "      --script FILE key script for --headless\n"
         "      --shots DIR   where SHOT writes screenshots in --headless\n"
         "      --zoom N      SDL window scale (default 3)\n"
         "      --fb DEV      framebuffer device (default: the LCD)\n"
         "      --kbd DEV     keyboard event device (default: all keyboards)\n"
         "      --dict MB     dictionary size in megabytes (default 32)\n"
         "      --no-startup  do not load ~/forth/startup.fs\n"
         "  -v, --version     print the version\n"
         "  -h, --help        this help\n"
         "\n"
         "Files are included in order; BYE leaves.  ~/forth holds your programs,\n"
         "blocks.fb and the command history.");
}

static const ConsoleOps *g_lcd_con;
static int forth_argc;
static char **forth_argv;

bool zf_tty_interactive_flag;

static void run_forth(void) {
    vm_init(dict_mb << 20);
    vm.interactive = mode == MODE_LCD ? true : zf_tty_interactive_flag;
    zf_set_args(forth_argc, forth_argv);
    vm_load_kernel();
    zf_set_startup(items, kinds, nitems);
    cell cold = vm_find("COLD", 4);
    if (!cold) vm_fatal("COLD missing");
    vm_execute(cold);
    zf_bye(0);
}

static void *forth_thread(void *arg) {
    (void)arg;
    run_forth();
    return NULL;
}

static void save_history_atexit(void) { le_history_save(hist_path); }

static void on_sigint(int s) {
    (void)s;
    vm.irq = 1;
}

int main(int argc, char **argv) {
    UiOptions uo = {.backend = UI_FBDEV, .zoom = 3};
    bool want_tty = false, want_lcd = false, no_startup = false;
    forth_argc = argc;
    forth_argv = argv;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if ((!strcmp(a, "-e") || !strcmp(a, "--eval")) && i + 1 < argc)
            add_item(argv[++i], 2);
        else if (!strcmp(a, "--tty"))
            want_tty = true;
        else if (!strcmp(a, "--lcd"))
            want_lcd = true, uo.backend = UI_FBDEV;
        else if (!strcmp(a, "--sdl"))
            want_lcd = true, uo.backend = UI_SDL;
        else if (!strcmp(a, "--headless"))
            want_lcd = true, uo.backend = UI_HEADLESS;
        else if (!strcmp(a, "--script") && i + 1 < argc)
            uo.script = argv[++i];
        else if (!strcmp(a, "--shots") && i + 1 < argc)
            uo.shot_dir = argv[++i];
        else if (!strcmp(a, "--zoom") && i + 1 < argc)
            uo.zoom = atoi(argv[++i]);
        else if (!strcmp(a, "--fb") && i + 1 < argc)
            uo.fbdev = argv[++i];
        else if (!strcmp(a, "--kbd") && i + 1 < argc)
            uo.kbd = argv[++i];
        else if (!strcmp(a, "--dict") && i + 1 < argc)
            dict_mb = (size_t)atoi(argv[++i]);
        else if (!strcmp(a, "--no-startup"))
            no_startup = true;
        else if (!strcmp(a, "-v") || !strcmp(a, "--version")) {
            puts("ZeroForth " ZF_VERSION_STR);
            return 0;
        } else if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
            usage();
            return 0;
        } else if (a[0] == '-' && a[1]) {
            fprintf(stderr, "zeroforth: unknown option %s (try --help)\n", a);
            return 2;
        } else
            add_item(a, 1);
    }
    if (dict_mb < 1) dict_mb = 1;
    if (dict_mb > 1024) dict_mb = 1024;

    const char *home = getenv("HOME");
    snprintf(home_dir, sizeof home_dir, "%s/forth", home && *home ? home : "/tmp");
    mkdir_p(home_dir);
    const char *dd = getenv("ZEROFORTH_DATA");
    snprintf(data_dir, sizeof data_dir, "%s", dd && *dd ? dd : ZF_DATA_DIR);
    snprintf(hist_path, sizeof hist_path, "%s/.history", home_dir);
    le_history_load(hist_path);
    atexit(save_history_atexit);

    // Console: a terminal unless the LCD was asked for (the launcher does).
    if (want_lcd && !want_tty) mode = MODE_LCD;
#ifdef ZF_DEVICE
    if (!want_tty && !want_lcd && !isatty(0) && !isatty(1) && access("/dev/fb0", W_OK) == 0) mode = MODE_LCD;
#endif

    // Start-up file first, then the command line in order.
    char startup[PATH_MAX];
    snprintf(startup, sizeof startup, "%s/startup.fs", home_dir);
    first_run_setup();
    if (!no_startup && file_exists(startup)) {
        items = realloc(items, (size_t)(nitems + 1) * sizeof *items);
        kinds = realloc(kinds, (size_t)(nitems + 1) * sizeof *kinds);
        memmove(items + 1, items, (size_t)nitems * sizeof *items);
        memmove(kinds + 1, kinds, (size_t)nitems * sizeof *kinds);
        items[0] = strdup(startup);
        kinds[0] = 1;
        nitems++;
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_sigint;
    sigaction(SIGINT, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);

    if (mode == MODE_LCD) {
        char err[256] = "";
        if (!ui_start(&uo, err, sizeof err)) {
            fprintf(stderr, "zeroforth: %s\n", err);
            return 1;
        }
        if (chdir(home_dir) != 0) {
            // stay where we are
        }
        g_lcd_con = ui_console();
        zf_con = g_lcd_con;
        active_lt = ui_lineterm();
        vm.interactive = true;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, 16u << 20);
        pthread_t th;
        if (pthread_create(&th, &attr, forth_thread, NULL) != 0) {
            fprintf(stderr, "zeroforth: cannot start the Forth thread\n");
            return 1;
        }
        ui_main_loop();
        le_history_save(hist_path);
        return 0;
    }

    bool interactive = false;
    zf_con = zf_tty_init(&interactive);
    active_lt = zf_tty_lineterm();
    zf_tty_interactive_flag = interactive;
    run_forth();
    return 0;
}
