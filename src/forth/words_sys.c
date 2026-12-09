// SPDX-License-Identifier: MIT
//
// Strings, memory allocation, time, random numbers, the shell, tasks and the
// top-level prompt.
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "zf.h"

// ---------------------------------------------------------------- strings
static void w_compare(void) {
    NEED(4);
    cell u2 = DPOP();
    unsigned char *a2 = (unsigned char *)DPOP();
    cell u1 = DPOP();
    unsigned char *a1 = (unsigned char *)DPOP();
    cell n = u1 < u2 ? u1 : u2;
    for (cell i = 0; i < n; i++) {
        if (a1[i] != a2[i]) {
            DPUSH(a1[i] < a2[i] ? -1 : 1);
            return;
        }
    }
    DPUSH(u1 == u2 ? 0 : (u1 < u2 ? -1 : 1));
}

static void w_search(void) {
    // ( c-addr1 u1 c-addr2 u2 -- c-addr3 u3 flag )
    NEED(4);
    cell u2 = DPOP();
    char *a2 = (char *)DPOP();
    cell u1 = DS(0);
    char *a1 = (char *)DS(1);
    if (u2 == 0) {
        DPUSH(-1);
        return;
    }
    if (u2 <= u1) {
        char *p = memmem(a1, (size_t)u1, a2, (size_t)u2);
        if (p) {
            DS(1) = (cell)p;
            DS(0) = u1 - (p - a1);
            DPUSH(-1);
            return;
        }
    }
    DPUSH(0);
}

static void w_minus_trailing(void) {
    NEED(2);
    cell u = DS(0);
    char *a = (char *)DS(1);
    while (u > 0 && a[u - 1] == ' ') u--;
    DS(0) = u;
}

static void w_str_eq(void) {
    NEED(4);
    cell u2 = DPOP();
    char *a2 = (char *)DPOP();
    cell u1 = DPOP();
    char *a1 = (char *)DPOP();
    DPUSH(u1 == u2 && memcmp(a1, a2, (size_t)u1) == 0 ? -1 : 0);
}

static void w_str_prefix(void) {
    // ( c-addr1 u1 c-addr2 u2 -- flag ) is c-addr2 u2 a prefix of c-addr1 u1?
    NEED(4);
    cell u2 = DPOP();
    char *a2 = (char *)DPOP();
    cell u1 = DPOP();
    char *a1 = (char *)DPOP();
    DPUSH(u2 <= u1 && memcmp(a1, a2, (size_t)u2) == 0 ? -1 : 0);
}

static void w_upper(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    for (cell i = 0; i < u; i++) a[i] = (char)toupper((unsigned char)a[i]);
}
static void w_lower(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    for (cell i = 0; i < u; i++) a[i] = (char)tolower((unsigned char)a[i]);
}
static void w_toupper(void) {
    NEED(1);
    DS(0) = toupper((int)(DS(0) & 0xff));
}
static void w_tolower(void) {
    NEED(1);
    DS(0) = tolower((int)(DS(0) & 0xff));
}

// SUBSTITUTE / REPLACES / UNESCAPE (Forth 2012 String extension).
typedef struct Subst {
    char *name;
    cell nlen;
    char *text;
    cell tlen;
    struct Subst *next;
} Subst;
static Subst *substs;

static Subst *find_subst(const char *n, cell len) {
    for (Subst *s = substs; s; s = s->next)
        if (s->nlen == len && vm_strnicmp(s->name, n, (size_t)len) == 0) return s;
    return NULL;
}

static void w_replaces(void) {
    // ( c-addr1 u1 c-addr2 u2 -- ) text c-addr1 u1 replaces %name%
    NEED(4);
    cell u2 = DPOP();
    char *a2 = (char *)DPOP();
    cell u1 = DPOP();
    char *a1 = (char *)DPOP();
    Subst *s = find_subst(a2, u2);
    if (!s) {
        s = calloc(1, sizeof *s);
        if (!s) THROW(-79);
        s->name = vm_cstr(a2, u2);
        s->nlen = u2;
        s->next = substs;
        substs = s;
    }
    free(s->text);
    s->text = vm_cstr(a1, u1);
    s->tlen = u1;
}

static void w_substitute(void) {
    // ( c-addr1 u1 c-addr2 u2 -- c-addr2 u3 n )
    NEED(4);
    cell u2 = DPOP();
    char *a2 = (char *)DPOP();
    cell u1 = DPOP();
    char *a1 = (char *)DPOP();
    char *out = malloc((size_t)u2 + 1);
    if (!out) THROW(-78);
    cell o = 0, n = 0;
    bool overflow = false;
    for (cell i = 0; i < u1; i++) {
        char c = a1[i];
        if (c == '%') {
            if (i + 1 < u1 && a1[i + 1] == '%') {
                if (o < u2) out[o++] = '%';
                else overflow = true;
                i++;
                continue;
            }
            cell j = i + 1;
            while (j < u1 && a1[j] != '%') j++;
            if (j < u1) {
                Subst *s = find_subst(a1 + i + 1, j - i - 1);
                if (s) {
                    for (cell k = 0; k < s->tlen; k++) {
                        if (o < u2) out[o++] = s->text[k];
                        else overflow = true;
                    }
                    n++;
                    i = j;
                    continue;
                }
            }
        }
        if (o < u2) out[o++] = c;
        else overflow = true;
    }
    memcpy(a2, out, (size_t)o);
    free(out);
    DPUSH(a2);
    DPUSH(o);
    DPUSH(overflow ? -78 : n);
}

static void w_unescape(void) {
    // ( c-addr1 u1 c-addr2 -- c-addr2 u2 ) doubles each %
    NEED(3);
    char *a2 = (char *)DPOP();
    cell u1 = DPOP();
    char *a1 = (char *)DPOP();
    char *tmp = malloc((size_t)u1 * 2 + 1);
    if (!tmp) THROW(-59);
    cell o = 0;
    for (cell i = 0; i < u1; i++) {
        tmp[o++] = a1[i];
        if (a1[i] == '%') tmp[o++] = '%';
    }
    memcpy(a2, tmp, (size_t)o);
    free(tmp);
    DPUSH(a2);
    DPUSH(o);
}

// ---------------------------------------------------------------- memory
static void w_allocate(void) {
    NEED(1);
    cell u = DS(0);
    void *p = malloc(u ? (size_t)u : 1);
    DS(0) = (cell)p;
    DPUSH(p ? 0 : -59);
}
static void w_free(void) {
    NEED(1);
    free((void *)DS(0));
    DS(0) = 0;
}
static void w_resize(void) {
    NEED(2);
    cell u = DS(0);
    void *p = realloc((void *)DS(1), u ? (size_t)u : 1);
    if (p) {
        DS(1) = (cell)p;
        DS(0) = 0;
    } else {
        DS(0) = -61;
    }
}

// ( d1 n1 +n2 -- d2 ) with a triple-cell intermediate product.
static void w_mstarslash(void) {
    NEED(4);
    cell n2 = DPOP(), n1 = DPOP();
    cell hi = DPOP(), lo = DPOP();
    if (n2 == 0) THROW(-10);
    bool neg = (hi < 0) != (n1 < 0);
    udcell d = ((udcell)(ucell)hi << 64) | (ucell)lo;
    if (hi < 0) d = 0 - d;
    ucell m = n1 < 0 ? (ucell)0 - (ucell)n1 : (ucell)n1;
    // d * m as a 192-bit number: (p2:p1:p0)
    udcell lo_prod = (udcell)(ucell)d * m;
    udcell hi_prod = (udcell)(ucell)(d >> 64) * m;
    ucell p0 = (ucell)lo_prod;
    udcell mid = (lo_prod >> 64) + (udcell)(ucell)hi_prod;
    ucell p1 = (ucell)mid;
    ucell p2 = (ucell)((mid >> 64) + (hi_prod >> 64));
    // Divide (p2:p1:p0) by n2.
    ucell dv = (ucell)n2;
    udcell r = 0;
    ucell q2 = 0, q1, q0;
    r = p2;
    q2 = (ucell)(r / dv);
    r %= dv;
    udcell t = (r << 64) | p1;
    q1 = (ucell)(t / dv);
    r = t % dv;
    t = (r << 64) | p0;
    q0 = (ucell)(t / dv);
    (void)q2;
    udcell q = ((udcell)q1 << 64) | q0;
    if (neg) q = 0 - q;
    DPUSH((cell)(ucell)q);
    DPUSH((cell)(ucell)(q >> 64));
}

// ---------------------------------------------------------------- time
static void sleep_ms_interruptible(cell ms) {
    while (ms > 0) {
        if (vm.irq) {
            vm.irq = 0;
            vm.throw_code = -28;
            return;
        }
        cell k = ms > 20 ? 20 : ms;
        struct timespec ts = {k / 1000, (k % 1000) * 1000000L};
        nanosleep(&ts, NULL);
        ms -= k;
    }
}

static void w_ms(void) {
    NEED(1);
    sleep_ms_interruptible(DPOP());
}
static void w_nap(void) {
    NEED(1);
    cell ms = DPOP();
    if (ms > 0) {
        struct timespec ts = {ms / 1000, (ms % 1000) * 1000000L};
        nanosleep(&ts, NULL);
    }
    if (vm.irq) {
        vm.irq = 0;
        THROW(-28);
    }
}
static void w_ticks(void) { DPUSH((cell)vm_ms()); }
static void w_utime(void) {
    uint64_t us = vm_us();
    DPUSH((cell)us);
    DPUSH(0);
}
static void w_time_and_date(void) {
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    DPUSH(tm.tm_sec);
    DPUSH(tm.tm_min);
    DPUSH(tm.tm_hour);
    DPUSH(tm.tm_mday);
    DPUSH(tm.tm_mon + 1);
    DPUSH(tm.tm_year + 1900);
}
static void w_now(void) { DPUSH((cell)time(NULL)); }
static void w_dot_time(void) {
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    zf_printf("%02d:%02d:%02d ", tm.tm_hour, tm.tm_min, tm.tm_sec);
}
static void w_dot_date(void) {
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    zf_printf("%04d-%02d-%02d ", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
}

// ---------------------------------------------------------------- random numbers (xoshiro256**)
static uint64_t rs[4] = {0x9E3779B97F4A7C15ull, 0xBF58476D1CE4E5B9ull, 0x94D049BB133111EBull, 0x2545F4914F6CDD1Dull};
static inline uint64_t rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
static uint64_t rnd64(void) {
    uint64_t r = rotl(rs[1] * 5, 7) * 9, t = rs[1] << 17;
    rs[2] ^= rs[0];
    rs[3] ^= rs[1];
    rs[1] ^= rs[2];
    rs[0] ^= rs[3];
    rs[2] ^= t;
    rs[3] = rotl(rs[3], 45);
    return r;
}
static void seed(uint64_t s) {
    for (int i = 0; i < 4; i++) {
        s += 0x9E3779B97F4A7C15ull;
        uint64_t z = s;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        rs[i] = z ^ (z >> 31);
    }
}
static void w_random(void) {
    NEED(1);
    cell n = DS(0);
    DS(0) = n > 0 ? (cell)(rnd64() % (uint64_t)n) : 0;
}
static void w_rnd64(void) { DPUSH((cell)rnd64()); }
static void w_seed(void) {
    NEED(1);
    seed((uint64_t)DPOP());
}
static void w_frandom(void) { FPUSH((double)(rnd64() >> 11) * (1.0 / 9007199254740992.0)); }

// ---------------------------------------------------------------- environment and arguments
static int g_argc;
static char **g_argv;
void zf_set_args(int argc, char **argv) {
    g_argc = argc;
    g_argv = argv;
}
static void w_getenv(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    char *k = vm_cstr(a, u);
    const char *v = k ? getenv(k) : NULL;
    free(k);
    DPUSH(v ? v : "");
    DPUSH(v ? strlen(v) : 0);
}
static void w_nargs(void) { DPUSH(g_argc); }
static void w_arg(void) {
    NEED(1);
    cell i = DS(0);
    if (i < 0 || i >= g_argc) {
        DS(0) = 0;
        DPUSH(0);
        return;
    }
    DS(0) = (cell)g_argv[i];
    DPUSH(strlen(g_argv[i]));
}

// ---------------------------------------------------------------- the shell
static cell last_status;

// Runs a shell command, copying its output to the console.
static void run_shell(const char *cmd) {
    int fds[2];
    if (pipe(fds) != 0) THROW(IOR(errno));
    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        THROW(IOR(errno));
    }
    if (pid == 0) {
        int nul = open("/dev/null", O_RDONLY);
        if (nul >= 0) dup2(nul, 0);
        dup2(fds[1], 1);
        dup2(fds[1], 2);
        close(fds[0]);
        close(fds[1]);
        setenv("TERM", "dumb", 1);
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    char buf[512];
    bool interrupted = false;
    for (;;) {
        struct pollfd p = {fds[0], POLLIN, 0};
        int r = poll(&p, 1, 50);
        if (vm.irq) {
            vm.irq = 0;
            interrupted = true;
            kill(pid, SIGTERM);
            break;
        }
        if (r <= 0) continue;
        ssize_t n = read(fds[0], buf, sizeof buf);
        if (n <= 0) break;
        // Turn LF into CR for the console.
        ssize_t s = 0;
        for (ssize_t i = 0; i < n; i++) {
            if (buf[i] == '\n') {
                if (i > s) zf_type(buf + s, (size_t)(i - s));
                zf_cr();
                s = i + 1;
            }
        }
        if (n > s) zf_type(buf + s, (size_t)(n - s));
        if (zf_con && zf_con->flush) zf_con->flush();
    }
    close(fds[0]);
    int st = 0;
    waitpid(pid, &st, 0);
    last_status = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
    if (interrupted) THROW(-28);
}

static void w_system(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    char *cmd = vm_cstr(a, u);
    if (!cmd) THROW(-59);
    run_shell(cmd);
    free(cmd);
}

static void w_sh(void) {
    char *s;
    cell n;
    vm_parse('\n', &s, &n);
    // Rest of the line.
    char *src;
    cell len;
    vm_source(&src, &len);
    (void)src;
    char *cmd = vm_cstr(s, n);
    vm.src.in = len;
    run_shell(cmd);
    free(cmd);
}

static void w_status_code(void) { DPUSH(last_status); }

// ---------------------------------------------------------------- top level
static void w_bye(void) { zf_bye(0); }
static void w_bye_code(void) {
    NEED(1);
    zf_bye((int)DPOP());
}

static void w_prompt(void) {
    zf_at_prompt();
    vm.last_error = 0;
    if (!vm.interactive) return;
    bool color = zf_con && zf_con->color;
    if (color) zf_con->color(vm.state ? 0x9e9e9e : 0x5fd75f, -1);
    zf_puts(vm.state ? " compiled" : " ok");
    if (color) zf_con->color(-2, -1);
    zf_cr();
    zf_status_update();
}

static void w_end_of_input(void) {
    if (zf_con && zf_con->flush) zf_con->flush();
    zf_bye(0);
}

static void w_banner(void) {
    if (!vm.interactive) return;
    bool color = zf_con && zf_con->color;
    int cols = 80, rows = 24;
    if (zf_con && zf_con->size) zf_con->size(&cols, &rows);
    if (color) zf_con->color(0xffaf00, -1);
    zf_puts("ZeroForth " ZF_VERSION_STR);
    if (color) zf_con->color(-2, -1);
    zf_puts(cols >= 50 ? "  Forth-2012 for CardputerZero" : "  Forth-2012");
    zf_cr();
    zf_printf("%ld KB free.  HELP for help", (long)((vm.dict_end - vm.dp) / 1024));
    if (zf_is_lcd()) zf_puts(", fn+H keys");
    zf_puts(".");
    zf_cr();
}

static void w_tib(void) { DPUSH(vm.tib); }
static void w_interactive(void) { DPUSH(vm.interactive ? -1 : 0); }

// ---------------------------------------------------------------- tasks
extern cell zf_prim_xt_taskexit(void);
static cell task_exit_thread[1];

static void w_tasks_q(void) { DPUSH(vm.ntasks > 1 ? -1 : 0); }

// (BUSY?) ( -- flag ): true if another task can run now. A task that waits
// (MS, KEY, ACCEPT ...) naps only when nobody else has work to do, so a
// background task that calls PAUSE runs at full speed.
static void w_busy_q(void) {
    if (vm.irq && vm.task == vm.main_task) {  // Ctrl+C is for the prompt's task
        vm.irq = 0;
        THROW(-28);
    }
    bool busy = false;
    if (vm.ntasks > 1) {
        uint64_t now = 0;
        for (Task *n = vm.task->next; n != vm.task; n = n->next) {
            if (n->state == TASK_RUN) {
                busy = true;
                break;
            }
            if (n->state == TASK_SLEEP && n->wake_ms) {
                if (!now) now = vm_ms();
                if ((cell)now >= n->wake_ms) {
                    busy = true;
                    break;
                }
            }
        }
    }
    DPUSH(busy ? -1 : 0);
}

static void w_sleep_task(void) {
    NEED(1);
    cell ms = DPOP();
    vm.task->state = TASK_SLEEP;
    vm.task->wake_ms = (cell)vm_ms() + (ms > 0 ? ms : 1);
}

static void w_stop_self(void) {
    if (vm.task == vm.main_task) THROW(-2052);
    vm.task->state = TASK_SLEEP;
    vm.task->wake_ms = 0;
}

static bool task_linked(Task *t) {
    Task *p = vm.main_task;
    do {
        if (p == t) return true;
        p = p->next;
    } while (p != vm.main_task);
    return false;
}

static void unlink_task(Task *t) {
    if (!task_linked(t) || t == vm.main_task) return;
    Task *p = t;
    while (p->next != t) p = p->next;
    p->next = t->next;
    t->next = NULL;
    vm.ntasks--;
}

static Task *task_arg(cell x) {
    Task *t = (Task *)x;
    if (!t) return NULL;
    // Tasks are created by TASK and carry a back pointer in their user area.
    if (t->user == NULL || t->user[U_TASK] != (cell)t) return NULL;
    return t;
}

static void w_activate(void) {
    // ( ip task -- ) the rest of the calling definition runs in task
    NEED(2);
    Task *t = task_arg(DPOP());
    cell ip = DPOP();
    if (!t || t == vm.task || t == vm.main_task) THROW(-2052);
    if (!task_exit_thread[0]) task_exit_thread[0] = zf_prim_xt_taskexit();
    t->sp = t->s0 - 1;  // empty (flushed representation)
    t->fp = t->f0 - 1;
    t->lp = NULL;
    t->rp = t->r0;
    t->r0[0] = (cell)task_exit_thread;
    t->ip = (cell *)ip;
    t->user[U_HANDLER] = 0;
    t->user[U_OUTFILE] = 0;
    t->user[U_BASE] = 10;
    t->state = TASK_RUN;
    t->wake_ms = 0;
    if (!task_linked(t)) {
        t->next = vm.main_task->next;
        vm.main_task->next = t;
        vm.ntasks++;
    }
}

static void w_task_rt(void) { DPUSH(XT_BODY(vm.cur_xt)[0]); }

static void w_task(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    if (n == 0) THROW(-16);
    char name[32];
    snprintf(name, sizeof name, "%.*s", (int)n, s);
    Task *t = vm_task_new(name, 4096, 4096, 256);
    if (!t) THROW(-59);
    cell xt = vm_header(s, (size_t)n, 0);
    if (!xt) {
        vm_task_free(t);
        return;
    }
    vm_comma((cell)vm.code_addr[CK_DOCFUNC]);
    vm_comma((cell)w_task_rt);
    vm_comma((cell)t);
    t->xt = xt;
}

static void w_wake(void) {
    NEED(1);
    Task *t = task_arg(DPOP());
    if (!t) THROW(-2052);
    if (t->state != TASK_DEAD && task_linked(t)) {
        t->state = TASK_RUN;
        t->wake_ms = 0;
    }
}

static void w_sleep(void) {
    NEED(1);
    Task *t = task_arg(DPOP());
    if (!t || t == vm.main_task) THROW(-2052);
    if (t->state != TASK_DEAD) {
        t->state = TASK_SLEEP;
        t->wake_ms = 0;
    }
}

static void w_kill(void) {
    NEED(1);
    Task *t = task_arg(DPOP());
    if (!t || t == vm.main_task) THROW(-2052);
    if (t == vm.task) THROW(-2052);
    unlink_task(t);
    t->state = TASK_DEAD;
}

static void w_dot_tasks(void) {
    Task *p = vm.main_task;
    zf_fresh_line();
    do {
        const char *st = p->state == TASK_RUN ? "running" : p->state == TASK_SLEEP ? "sleeping" : "dead";
        zf_printf("%-12s %s%s", p->name, st, p == vm.task ? " (current)" : "");
        zf_cr();
        p = p->next;
    } while (p && p != vm.main_task);
}

static void w_task_name(void) {
    NEED(1);
    Task *t = task_arg(DS(0));
    if (!t) THROW(-2052);
    DS(0) = (cell)t->name;
    DPUSH(strlen(t->name));
}

static void w_this_task(void) { DPUSH(vm.task); }

static void w_task_state(void) {
    NEED(1);
    Task *t = task_arg(DS(0));
    if (!t) THROW(-2052);
    DS(0) = t->state;
}

void zf_tasks_forget(cell below) {
    Task *p = vm.main_task->next;
    while (p && p != vm.main_task) {
        Task *n = p->next;
        if (p->xt >= below) unlink_task(p);
        p = n;
    }
}

static const CWord sys_words[] = {
    {"COMPARE", w_compare, 0},
    {"SEARCH", w_search, 0},
    {"-TRAILING", w_minus_trailing, 0},
    {"STR=", w_str_eq, 0},
    {"STRING-PREFIX?", w_str_prefix, 0},
    {"UPPER", w_upper, 0},
    {"LOWER", w_lower, 0},
    {"TOUPPER", w_toupper, 0},
    {"TOLOWER", w_tolower, 0},
    {"REPLACES", w_replaces, 0},
    {"SUBSTITUTE", w_substitute, 0},
    {"UNESCAPE", w_unescape, 0},
    {"ALLOCATE", w_allocate, 0},
    {"FREE", w_free, 0},
    {"RESIZE", w_resize, 0},
    {"(M*/)", w_mstarslash, 0},
    {"(MS)", w_ms, 0},
    {"(NAP)", w_nap, 0},
    {"TICKS", w_ticks, 0},
    {"UTIME", w_utime, 0},
    {"TIME&DATE", w_time_and_date, 0},
    {"NOW", w_now, 0},
    {".TIME", w_dot_time, 0},
    {".DATE", w_dot_date, 0},
    {"RANDOM", w_random, 0},
    {"RND", w_random, 0},
    {"RANDOM64", w_rnd64, 0},
    {"SEED", w_seed, 0},
    {"FRANDOM", w_frandom, 0},
    {"GETENV", w_getenv, 0},
    {"#ARGS", w_nargs, 0},
    {"ARG", w_arg, 0},
    {"SYSTEM", w_system, 0},
    {"SH", w_sh, 0},
    {"$?", w_status_code, 0},
    {"BYE", w_bye, 0},
    {"(BYE)", w_bye_code, 0},
    {"(PROMPT)", w_prompt, 0},
    {"(END-OF-INPUT)", w_end_of_input, 0},
    {"(BANNER)", w_banner, 0},
    {"(TIB)", w_tib, 0},
    {"INTERACTIVE?", w_interactive, 0},
    {"(TASKS?)", w_tasks_q, 0},
    {"(BUSY?)", w_busy_q, 0},
    {"(SLEEP-TASK)", w_sleep_task, 0},
    {"(STOP-SELF)", w_stop_self, 0},
    {"(ACTIVATE)", w_activate, 0},
    {"TASK", w_task, 0},
    {"WAKE", w_wake, 0},
    {"SLEEP", w_sleep, 0},
    {"KILL", w_kill, 0},
    {".TASKS", w_dot_tasks, 0},
    {"TASK-NAME", w_task_name, 0},
    {"THIS-TASK", w_this_task, 0},
    {"TASK-STATE", w_task_state, 0},
};

void words_sys_init(void) {
    VM_REGISTER(sys_words);
    seed((uint64_t)time(NULL) ^ ((uint64_t)getpid() << 32));
}
