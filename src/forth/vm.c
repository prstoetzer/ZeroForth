// SPDX-License-Identifier: MIT
//
// ZeroForth engine: dictionary management, the indirect-threaded inner
// interpreter (GCC computed goto), signal-to-THROW conversion and the small
// C bootstrap compiler that turns kernel.fs into the running system.
#define _GNU_SOURCE
#include "vm.h"
#include "zf.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

VM vm;

static pthread_t vm_thread;
static bool vm_thread_set;
static uint64_t t0_us;

// Guard regions of the main task's stacks, for classifying faults.
typedef struct {
    char *lo_guard, *hi_guard;
    size_t guard;
} StackRegion;
static StackRegion reg_ds, reg_rs, reg_fs;

// ---------------------------------------------------------------- primitives
//
// Engine primitives: X(label, forth-name, flags).
#define PRIMS(X)                                \
    X(P_EXIT, "(EXIT)", HF_COMPONLY)            \
    X(P_LIT, "(LIT)", HF_COMPONLY)              \
    X(P_2LIT, "(2LIT)", HF_COMPONLY)            \
    X(P_FLIT, "(FLIT)", HF_COMPONLY)            \
    X(P_SLIT, "(S\")", HF_COMPONLY)             \
    X(P_CLIT, "(C\")", HF_COMPONLY)             \
    X(P_BRANCH, "(BRANCH)", HF_COMPONLY)        \
    X(P_QBRANCH, "(?BRANCH)", HF_COMPONLY)      \
    X(P_DO, "(DO)", HF_COMPONLY)                \
    X(P_QDO, "(?DO)", HF_COMPONLY)              \
    X(P_LOOP, "(LOOP)", HF_COMPONLY)            \
    X(P_PLOOP, "(+LOOP)", HF_COMPONLY)          \
    X(P_UNLOOP, "UNLOOP", HF_COMPONLY)          \
    X(P_LEAVE, "LEAVE", HF_COMPONLY)            \
    X(P_I, "I", HF_COMPONLY)                    \
    X(P_J, "J", HF_COMPONLY)                    \
    X(P_K, "K", HF_COMPONLY)                    \
    X(P_EXECUTE, "EXECUTE", 0)                  \
    X(P_DOES, "(DOES>)", HF_COMPONLY)           \
    X(P_HALT, "(HALT)", HF_COMPONLY)            \
    X(P_PAUSE, "PAUSE", 0)                      \
    X(P_TASKEXIT, "(TASK-EXIT)", HF_COMPONLY)   \
    X(P_LOCALS, "(LOCALS)", HF_COMPONLY)        \
    X(P_LFETCH, "(L@)", HF_COMPONLY)            \
    X(P_LSTORE, "(L!)", HF_COMPONLY)            \
    X(P_LPSTORE, "(L+!)", HF_COMPONLY)          \
    X(P_UNLOCALS, "(UNLOCALS)", HF_COMPONLY)    \
    X(P_DUP, "DUP", 0)                          \
    X(P_DROP, "DROP", 0)                        \
    X(P_SWAP, "SWAP", 0)                        \
    X(P_OVER, "OVER", 0)                        \
    X(P_ROT, "ROT", 0)                          \
    X(P_MROT, "-ROT", 0)                        \
    X(P_NIP, "NIP", 0)                          \
    X(P_TUCK, "TUCK", 0)                        \
    X(P_PICK, "PICK", 0)                        \
    X(P_ROLL, "ROLL", 0)                        \
    X(P_QDUP, "?DUP", 0)                        \
    X(P_2DUP, "2DUP", 0)                        \
    X(P_2DROP, "2DROP", 0)                      \
    X(P_2SWAP, "2SWAP", 0)                      \
    X(P_2OVER, "2OVER", 0)                      \
    X(P_TOR, ">R", HF_COMPONLY)                 \
    X(P_FROMR, "R>", HF_COMPONLY)               \
    X(P_RFETCH, "R@", HF_COMPONLY)              \
    X(P_2TOR, "2>R", HF_COMPONLY)               \
    X(P_2FROMR, "2R>", HF_COMPONLY)             \
    X(P_2RFETCH, "2R@", HF_COMPONLY)            \
    X(P_RDROP, "RDROP", HF_COMPONLY)            \
    X(P_DEPTH, "DEPTH", 0)                      \
    X(P_SPFETCH, "SP@", 0)                      \
    X(P_SPSTORE, "SP!", 0)                      \
    X(P_RPFETCH, "RP@", 0)                      \
    X(P_RPSTORE, "RP!", 0)                      \
    X(P_FPFETCH, "FP@", 0)                      \
    X(P_FPSTORE, "FP!", 0)                      \
    X(P_LPFETCH, "LP@", 0)                      \
    X(P_LPSTORE2, "LP!", 0)                     \
    X(P_PLUS, "+", 0)                           \
    X(P_MINUS, "-", 0)                          \
    X(P_STAR, "*", 0)                           \
    X(P_SLASH, "/", 0)                          \
    X(P_MOD, "MOD", 0)                          \
    X(P_SLASHMOD, "/MOD", 0)                    \
    X(P_STARSLASH, "*/", 0)                     \
    X(P_STARSLASHMOD, "*/MOD", 0)               \
    X(P_UMSTAR, "UM*", 0)                       \
    X(P_MSTAR, "M*", 0)                         \
    X(P_UMSLASHMOD, "UM/MOD", 0)                \
    X(P_SMSLASHREM, "SM/REM", 0)                \
    X(P_FMSLASHMOD, "FM/MOD", 0)                \
    X(P_UDSLASHMOD, "UD/MOD", 0)                \
    X(P_NEGATE, "NEGATE", 0)                    \
    X(P_ABS, "ABS", 0)                          \
    X(P_MIN, "MIN", 0)                          \
    X(P_MAX, "MAX", 0)                          \
    X(P_UMIN, "UMIN", 0)                        \
    X(P_UMAX, "UMAX", 0)                        \
    X(P_1PLUS, "1+", 0)                         \
    X(P_1MINUS, "1-", 0)                        \
    X(P_2STAR, "2*", 0)                         \
    X(P_2SLASH, "2/", 0)                        \
    X(P_CELLPLUS, "CELL+", 0)                   \
    X(P_CELLMINUS, "CELL-", 0)                  \
    X(P_CELLS, "CELLS", 0)                      \
    X(P_CHARPLUS, "CHAR+", 0)                   \
    X(P_LSHIFT, "LSHIFT", 0)                    \
    X(P_RSHIFT, "RSHIFT", 0)                    \
    X(P_ARSHIFT, "ARSHIFT", 0)                  \
    X(P_AND, "AND", 0)                          \
    X(P_OR, "OR", 0)                            \
    X(P_XOR, "XOR", 0)                          \
    X(P_INVERT, "INVERT", 0)                    \
    X(P_EQ, "=", 0)                             \
    X(P_NE, "<>", 0)                            \
    X(P_LT, "<", 0)                             \
    X(P_GT, ">", 0)                             \
    X(P_LE, "<=", 0)                            \
    X(P_GE, ">=", 0)                            \
    X(P_ULT, "U<", 0)                           \
    X(P_UGT, "U>", 0)                           \
    X(P_ZEQ, "0=", 0)                           \
    X(P_ZNE, "0<>", 0)                          \
    X(P_ZLT, "0<", 0)                           \
    X(P_ZGT, "0>", 0)                           \
    X(P_WITHIN, "WITHIN", 0)                    \
    X(P_DPLUS, "D+", 0)                         \
    X(P_DMINUS, "D-", 0)                        \
    X(P_DNEGATE, "DNEGATE", 0)                  \
    X(P_DABS, "DABS", 0)                        \
    X(P_D2STAR, "D2*", 0)                       \
    X(P_D2SLASH, "D2/", 0)                      \
    X(P_DLT, "D<", 0)                           \
    X(P_DULT, "DU<", 0)                         \
    X(P_DEQ, "D=", 0)                           \
    X(P_DZEQ, "D0=", 0)                         \
    X(P_DZLT, "D0<", 0)                         \
    X(P_STOD, "S>D", 0)                         \
    X(P_MPLUS, "M+", 0)                         \
    X(P_FETCH, "@", 0)                          \
    X(P_STORE, "!", 0)                          \
    X(P_CFETCH, "C@", 0)                        \
    X(P_CSTORE, "C!", 0)                        \
    X(P_PLUSSTORE, "+!", 0)                     \
    X(P_2FETCH, "2@", 0)                        \
    X(P_2STORE, "2!", 0)                        \
    X(P_WFETCH, "W@", 0)                        \
    X(P_WSTORE, "W!", 0)                        \
    X(P_LFETCH32, "L@", 0)                      \
    X(P_LSTORE32, "L!", 0)                      \
    X(P_SWFETCH, "SW@", 0)                      \
    X(P_SLFETCH, "SL@", 0)                      \
    X(P_COUNT, "COUNT", 0)                      \
    X(P_FILL, "FILL", 0)                        \
    X(P_MOVE, "MOVE", 0)                        \
    X(P_CMOVE, "CMOVE", 0)                      \
    X(P_CMOVEUP, "CMOVE>", 0)                   \
    X(P_ALIGNED, "ALIGNED", 0)                  \
    X(P_FFETCH, "F@", 0)                        \
    X(P_FSTORE, "F!", 0)                        \
    X(P_SFFETCH, "SF@", 0)                      \
    X(P_SFSTORE, "SF!", 0)                      \
    X(P_FPLUS, "F+", 0)                         \
    X(P_FMINUS, "F-", 0)                        \
    X(P_FSTAR, "F*", 0)                         \
    X(P_FSLASH, "F/", 0)                        \
    X(P_FNEGATE, "FNEGATE", 0)                  \
    X(P_FABS, "FABS", 0)                        \
    X(P_FDUP, "FDUP", 0)                        \
    X(P_FDROP, "FDROP", 0)                      \
    X(P_FSWAP, "FSWAP", 0)                      \
    X(P_FOVER, "FOVER", 0)                      \
    X(P_FROT, "FROT", 0)                        \
    X(P_FNIP, "FNIP", 0)                        \
    X(P_FTUCK, "FTUCK", 0)                      \
    X(P_FZEQ, "F0=", 0)                         \
    X(P_FZLT, "F0<", 0)                         \
    X(P_FLT, "F<", 0)                           \
    X(P_FMIN, "FMIN", 0)                        \
    X(P_FMAX, "FMAX", 0)                        \
    X(P_STOF, "S>F", 0)                         \
    X(P_FTOS, "F>S", 0)                         \
    X(P_DTOF, "D>F", 0)                         \
    X(P_FTOD, "F>D", 0)                         \
    X(P_FDEPTH, "FDEPTH", 0)                    \
    X(P_FSQRT, "FSQRT", 0)

#define X_ENUM(l, n, f) l,
enum { PRIMS(X_ENUM) P_COUNT_ };
#undef X_ENUM

#define X_NAME(l, n, f) n,
static const char *const prim_names[] = {PRIMS(X_NAME)};
#undef X_NAME
#define X_FLAGS(l, n, f) f,
static const int prim_flags[] = {PRIMS(X_FLAGS)};
#undef X_FLAGS

static cell prim_xt[P_COUNT_];

// ---------------------------------------------------------------- time
static uint64_t now_us_raw(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}
uint64_t vm_us(void) { return now_us_raw() - t0_us; }
uint64_t vm_ms(void) { return vm_us() / 1000u; }

// ---------------------------------------------------------------- misc helpers
void vm_fatal(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fputs("zeroforth: fatal: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    exit(2);
}

char *vm_cstr(const char *s, cell n) {
    if (n < 0) n = 0;
    char *p = malloc((size_t)n + 1);
    if (!p) return NULL;
    memcpy(p, s, (size_t)n);
    p[n] = 0;
    return p;
}

int vm_strnicmp(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        int ca = toupper((unsigned char)a[i]), cb = toupper((unsigned char)b[i]);
        if (ca != cb) return ca - cb;
    }
    return 0;
}

// ---------------------------------------------------------------- memory
static void *map_guarded(size_t bytes, size_t guard, char **lo_guard, char **hi_guard) {
    size_t total = bytes + 2 * guard;
    char *p = mmap(NULL, total, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return NULL;
    mprotect(p, guard, PROT_NONE);
    mprotect(p + guard + bytes, guard, PROT_NONE);
    if (lo_guard) *lo_guard = p;
    if (hi_guard) *hi_guard = p + guard + bytes;
    return p + guard;
}

// Stacks start a few cells above the low guard so that a cached TOS push on
// an empty stack and small underflows stay readable; the interpreter's depth
// check reports those, the guard page catches the rest.
#define STACK_SLACK 8

static void task_stacks(Task *t, size_t dcells, size_t rcells, size_t fcells, bool main_task) {
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    size_t dbytes = ALIGN_UP((dcells + STACK_SLACK) * sizeof(cell), page);
    size_t rbytes = ALIGN_UP((rcells + STACK_SLACK) * sizeof(cell), page);
    size_t fbytes = ALIGN_UP((fcells + STACK_SLACK) * sizeof(double), page);
    char *lo, *hi;
    cell *d = map_guarded(dbytes, page, &lo, &hi);
    if (!d) vm_fatal("cannot map data stack");
    if (main_task) reg_ds = (StackRegion){lo, hi, page};
    cell *r = map_guarded(rbytes, page, &lo, &hi);
    if (!r) vm_fatal("cannot map return stack");
    if (main_task) reg_rs = (StackRegion){lo, hi, page};
    double *f = map_guarded(fbytes, page, &lo, &hi);
    if (!f) vm_fatal("cannot map float stack");
    if (main_task) reg_fs = (StackRegion){lo, hi, page};
    t->s0 = d + STACK_SLACK;
    t->s_end = (cell *)((char *)d + dbytes);
    t->r0 = r + STACK_SLACK;
    t->r_end = (cell *)((char *)r + rbytes);
    t->f0 = f + STACK_SLACK;
    t->f_end = (double *)((char *)f + fbytes);
    t->sp = t->s0 - 1;
    t->rp = t->r0 - 1;
    t->fp = t->f0 - 1;
    t->lp = NULL;
}

Task *vm_task_new(const char *name, size_t dcells, size_t rcells, size_t fcells) {
    Task *t = calloc(1, sizeof *t);
    if (!t) return NULL;
    task_stacks(t, dcells, rcells, fcells, false);
    t->user = calloc(1, U_CELLS * sizeof(cell) + U_HOLDSIZE + U_PADSIZE);
    if (!t->user) {
        free(t);
        return NULL;
    }
    t->user[U_BASE] = 10;
    t->user[U_TASK] = (cell)t;
    snprintf(t->name, sizeof t->name, "%s", name ? name : "task");
    t->state = TASK_SLEEP;
    return t;
}

static void unmap_stack(void *base_plus_slack, size_t elem, void *end) {
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    char *base = (char *)base_plus_slack - STACK_SLACK * elem;
    size_t bytes = (size_t)((char *)end - base);
    munmap(base - page, bytes + 2 * page);
}

void vm_task_free(Task *t) {
    if (!t || t == vm.main_task) return;
    unmap_stack(t->s0, sizeof(cell), t->s_end);
    unmap_stack(t->r0, sizeof(cell), t->r_end);
    unmap_stack(t->f0, sizeof(double), t->f_end);
    free(t->user);
    free(t);
}

// ---------------------------------------------------------------- dictionary
cell vm_here(void) { return (cell)vm.dp; }

static void dict_need(size_t n) {
    if (vm.dp + n > vm.dict_end) {
        if (vm.booting) vm_fatal("dictionary full during boot");
        vm.throw_code = -8;
    }
}

void vm_align(void) {
    while ((ucell)vm.dp & (CELL - 1)) *vm.dp++ = 0;
}

void vm_comma(cell x) {
    dict_need(CELL);
    if (vm.throw_code) return;
    vm_align();
    memcpy(vm.dp, &x, CELL);
    vm.dp += CELL;
}

void vm_ccomma(int c) {
    dict_need(1);
    if (vm.throw_code) return;
    *vm.dp++ = (char)c;
}

void vm_allot(cell n) {
    if (n > 0) {
        dict_need((size_t)n);
        if (vm.throw_code) return;
    } else if (vm.dp + n < vm.dict) {
        vm.throw_code = -9;
        return;
    }
    vm.dp += n;
}

uint32_t vm_name_hash(const char *s, size_t n) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) {
        h ^= (uint32_t)toupper((unsigned char)s[i]);
        h *= 16777619u;
    }
    return h;
}

static inline bool name_eq(cell xt, const char *s, size_t n) {
    return (size_t)H_NAMELEN(xt) == n && vm_strnicmp(H_NAME(xt), s, n) == 0;
}

// Says so when a new word hides one of the same name in the current word
// list, unless the old one came from the file being loaded: loading a file
// again (Ctrl+R in the editor) redefines its words and is not worth a word.
static void warn_redefinition(const char *name, size_t len) {
    cell old = vm_find_in(name, len, vm.current);
    if (!old) return;
    int file = H_FILE(old);
    if (file && file == vm.src.file) return;
    if (vm.src.file > 0) {
        zf_fresh_line();
        zf_printf("%s:%ld: ", zf_short_path(vm_file_name(vm.src.file)), (long)vm.src.line);
    }
    zf_printf(vm.src.file > 0 ? "redefined %.*s" : "redefined %.*s ", (int)len, name);
    if (vm.src.file > 0) zf_cr();
}

cell vm_header(const char *name, size_t len, int flags) {
    if (len > ZF_NAME_MAX) {
        vm.throw_code = -19;
        return 0;
    }
    vm_align();
    dict_need(len + 8 * CELL);
    if (vm.throw_code) return 0;
    if (len && vm.warnings && !vm.booting) warn_redefinition(name, len);
    char *nm = vm.dp;
    memcpy(nm, name, len);
    size_t padded = ALIGN_UP(len, (size_t)CELL);
    memset(nm + len, 0, padded - len);
    cell *h = (cell *)(nm + padded);
    cell xt = (cell)(h + 5);
    cell wid = len ? vm.current : 0;
    h[0] = wid;
    h[1] = 0;
    h[2] = wid ? *(cell *)wid : 0;
    ucell info = (ucell)(flags & 0xff) | ((ucell)len << 8);
    if (vm.src.file > 0 && vm.src.file < 0xffff) {
        info |= (ucell)vm.src.file << 16;
        info |= (ucell)(uint32_t)vm.src.line << 32;
    }
    h[3] = (cell)info;
    h[4] = 0;
    vm.dp = (char *)(h + 5);
    if (wid) {
        *(cell *)wid = xt;
        uint32_t b = vm_name_hash(name, len) & (HASH_SIZE - 1);
        h[1] = vm.hashtab[b];
        vm.hashtab[b] = xt;
    }
    vm.latest = xt;
    return xt;
}

void vm_reveal(void) {
    if (vm.last_colon) H_INFO(vm.last_colon) &= ~(cell)HF_HIDDEN;
}

cell vm_create_word(const char *name, size_t len, int kind) {
    cell xt = vm_header(name, len, 0);
    if (!xt) return 0;
    vm_comma((cell)vm.code_addr[kind]);
    vm_comma(0);
    return xt;
}

cell vm_define_cfunc(const char *name, prim_fn fn, int flags) {
    cell xt = vm_header(name, strlen(name), flags | HF_CFUNC);
    vm_comma((cell)vm.code_addr[CK_DOCFUNC]);
    vm_comma((cell)fn);
    H_END(xt) = vm_here();
    return xt;
}

cell vm_define_constant(const char *name, cell value) {
    cell xt = vm_create_word(name, strlen(name), CK_DOCONST);
    vm_comma(value);
    H_END(xt) = vm_here();
    return xt;
}

void vm_register(const CWord *words, size_t n) {
    for (size_t i = 0; i < n; i++) vm_define_cfunc(words[i].name, words[i].fn, words[i].flags);
}

// Word lists: [0] latest xt, [1] name xt, [2] next word list in the chain.
cell vm_wordlist_new(const char *name) {
    UNUSED_ARG(name);
    vm_align();
    cell wid = vm_here();
    vm_comma(0);
    vm_comma(0);
    vm_comma(vm.wordlists);
    vm.wordlists = wid;
    return wid;
}

cell vm_find_in(const char *s, size_t n, cell wid) {
    if (!wid || n == 0 || n > ZF_NAME_MAX) return 0;
    uint32_t b = vm_name_hash(s, n) & (HASH_SIZE - 1);
    for (cell xt = vm.hashtab[b]; xt; xt = H_HASH(xt)) {
        if (H_WID(xt) == wid && !(H_FLAGS(xt) & HF_HIDDEN) && name_eq(xt, s, n)) return xt;
    }
    return 0;
}

cell vm_find(const char *s, size_t n) {
    for (int i = 0; i < vm.norder; i++) {
        cell xt = vm_find_in(s, n, vm.order[i]);
        if (xt) return xt;
    }
    return 0;
}

int vm_find_local(const char *s, size_t n) {
    if (!vm.locals_active) return -1;
    for (int i = vm.nlocals - 1; i >= 0; i--)
        if ((size_t)vm.locals[i].len == n && vm_strnicmp(vm.locals[i].name, s, n) == 0) return i;
    return -1;
}

// Rebuilds the hash chains from the word lists (after MARKER / FORGET).
void vm_rehash(void) {
    static cell tails[HASH_SIZE];
    memset(vm.hashtab, 0, sizeof vm.hashtab);
    memset(tails, 0, sizeof tails);
    for (cell wid = vm.wordlists; wid; wid = ((cell *)wid)[2]) {
        for (cell xt = *(cell *)wid; xt; xt = H_LINK(xt)) {
            uint32_t b = vm_name_hash(H_NAME(xt), (size_t)H_NAMELEN(xt)) & (HASH_SIZE - 1);
            H_HASH(xt) = 0;
            if (tails[b])
                H_HASH(tails[b]) = xt;
            else
                vm.hashtab[b] = xt;
            tails[b] = xt;
        }
    }
}

bool vm_is_xt(cell xt) {
    if (xt < (cell)vm.dict + 5 * CELL || xt >= (cell)vm.dp || (xt & (CELL - 1))) return false;
    void *code = (void *)XT_CODE(xt);
    for (int i = 0; i < CK_COUNT; i++)
        if (code == vm.code_addr[i]) return true;
    for (int i = 0; i < P_COUNT_; i++)
        if (code == vm.prim_labels[i]) return true;
    return false;
}

int vm_code_kind(cell xt) {
    void *code = (void *)XT_CODE(xt);
    for (int i = 0; i < CK_COUNT; i++)
        if (code == vm.code_addr[i]) return i;
    return -1;
}

const char *vm_prim_name(cell xt) {
    void *code = (void *)XT_CODE(xt);
    for (int i = 0; i < P_COUNT_; i++)
        if (code == vm.prim_labels[i]) return prim_names[i];
    return NULL;
}

// Finds the definition containing addr by walking every word list.
cell vm_xt_to_name(cell addr) {
    cell best = 0;
    for (cell wid = vm.wordlists; wid; wid = ((cell *)wid)[2])
        for (cell xt = *(cell *)wid; xt; xt = H_LINK(xt))
            if (xt <= addr && xt > best) best = xt;
    return best;
}

// ---------------------------------------------------------------- compiling
void vm_compile_xt(cell xt) { vm_comma(xt); }

void vm_compile_lit(cell x) {
    vm_comma(vm.xt_lit);
    vm_comma(x);
}

void vm_compile_flit(double f) {
    cell c;
    memcpy(&c, &f, sizeof c);
    vm_comma(vm.xt_flit);
    vm_comma(c);
}

void vm_compile_string(const char *s, size_t n) {
    vm_comma(vm.xt_slit);
    vm_comma((cell)n);
    dict_need(n + CELL);
    if (vm.throw_code) return;
    memcpy(vm.dp, s, n);
    vm.dp += n;
    vm_align();
}

// ---------------------------------------------------------------- source / parsing
void vm_source(char **addr, cell *len) {
    if (vm.src.blk) {
        extern char *zf_block_address(cell blk);
        char *b = zf_block_address(vm.src.blk);
        if (b) {
            *addr = b;
            *len = 1024;
            return;
        }
    }
    *addr = vm.src.addr;
    *len = vm.src.len;
}

static inline bool is_space(char c) { return (unsigned char)c <= ' '; }

void vm_parse(char delim, char **addr, cell *len) {
    char *s;
    cell n;
    vm_source(&s, &n);
    cell i = vm.src.in;
    if (i > n) i = n;
    cell start = i;
    if (delim == ' ') {
        while (i < n && !is_space(s[i])) i++;
    } else {
        while (i < n && s[i] != delim) i++;
    }
    *addr = s + start;
    *len = i - start;
    vm.src.in = i < n ? i + 1 : i;
}

void vm_parse_name(char **addr, cell *len) {
    char *s;
    cell n;
    vm_source(&s, &n);
    cell i = vm.src.in;
    if (i > n) i = n;
    while (i < n && is_space(s[i])) i++;
    cell start = i;
    while (i < n && !is_space(s[i])) i++;
    *addr = s + start;
    *len = i - start;
    vm.src.in = i < n ? i + 1 : i;
}

int vm_file_index(const char *path) {
    for (int i = 1; i < vm.nfiles; i++)
        if (strcmp(vm.files[i], path) == 0) return i;
    if (vm.nfiles >= 0xfffe) return 0;
    if (vm.nfiles >= vm.cap_files) {
        int nc = vm.cap_files ? vm.cap_files * 2 : 64;
        char **nf = realloc(vm.files, (size_t)nc * sizeof *nf);
        if (!nf) return 0;
        vm.files = nf;
        vm.cap_files = nc;
    }
    if (vm.nfiles == 0) vm.files[vm.nfiles++] = strdup("");
    vm.files[vm.nfiles] = strdup(path);
    return vm.nfiles++;
}

const char *vm_file_name(int idx) {
    if (idx <= 0 || idx >= vm.nfiles) return "";
    return vm.files[idx];
}

// ---------------------------------------------------------------- errors
static const char *const std_errors[] = {
    "",
    "aborted",                                      // -1
    "aborted",                                      // -2
    "stack overflow",                               // -3
    "stack underflow",                              // -4
    "return stack overflow",                        // -5
    "return stack underflow",                       // -6
    "do-loops nested too deeply",                   // -7
    "dictionary overflow",                          // -8
    "invalid memory address",                       // -9
    "division by zero",                             // -10
    "result out of range",                          // -11
    "argument type mismatch",                       // -12
    "undefined word",                               // -13
    "interpreting a compile-only word",             // -14
    "invalid FORGET",                               // -15
    "attempt to use zero-length string as a name",  // -16
    "pictured numeric output string overflow",      // -17
    "parsed string overflow",                       // -18
    "definition name too long",                     // -19
    "write to a read-only location",                // -20
    "unsupported operation",                        // -21
    "control structure mismatch",                   // -22
    "address alignment exception",                  // -23
    "invalid numeric argument",                     // -24
    "return stack imbalance",                       // -25
    "loop parameters unavailable",                  // -26
    "invalid recursion",                            // -27
    "user interrupt",                               // -28
    "compiler nesting",                             // -29
    "obsolescent feature",                          // -30
    ">BODY used on non-CREATEd definition",         // -31
    "invalid name argument",                        // -32
    "block read exception",                         // -33
    "block write exception",                        // -34
    "invalid block number",                         // -35
    "invalid file position",                        // -36
    "file I/O exception",                           // -37
    "non-existent file",                            // -38
    "unexpected end of file",                       // -39
    "invalid BASE for floating point conversion",   // -40
    "loss of precision",                            // -41
    "floating-point divide by zero",                // -42
    "floating-point result out of range",           // -43
    "floating-point stack overflow",                // -44
    "floating-point stack underflow",               // -45
    "floating-point invalid argument",              // -46
    "compilation word list deleted",                // -47
    "invalid POSTPONE",                             // -48
    "search-order overflow",                        // -49
    "search-order underflow",                       // -50
    "compilation word list changed",                // -51
    "control-flow stack overflow",                  // -52
    "exception stack overflow",                     // -53
    "floating-point underflow",                     // -54
    "floating-point unidentified fault",            // -55
    "QUIT",                                         // -56
    "exception in sending or receiving a character",// -57
    "[IF], [ELSE], or [THEN] exception",            // -58
    "ALLOCATE failed",                              // -59
    "FREE failed",                                  // -60
    "RESIZE failed",                                // -61
    "CLOSE-FILE failed",                            // -62
    "CREATE-FILE failed",                           // -63
    "DELETE-FILE failed",                           // -64
    "FILE-POSITION failed",                         // -65
    "FILE-SIZE failed",                             // -66
    "FILE-STATUS failed",                           // -67
    "FLUSH-FILE failed",                            // -68
    "OPEN-FILE failed",                             // -69
    "READ-FILE failed",                             // -70
    "READ-LINE failed",                             // -71
    "RENAME-FILE failed",                           // -72
    "REPOSITION-FILE failed",                       // -73
    "RESIZE-FILE failed",                           // -74
    "WRITE-FILE failed",                            // -75
    "WRITE-LINE failed",                            // -76
    "malformed xchar",                              // -77
    "SUBSTITUTE failed",                            // -78
    "REPLACES failed",                              // -79
};

const char *vm_error_text(cell code, char *buf, size_t bufsz) {
    if (code < 0 && code > -(cell)(sizeof std_errors / sizeof std_errors[0])) return std_errors[-code];
    // ZeroForth's own codes come first: they lie inside the errno range below.
    switch (code) {
        case -2048: return "no such device or hardware not available";
        case -2049: return "I2C transfer failed";
        case -2050: return "no audio device";
        case -2051: return "image could not be loaded";
        case -2052: return "invalid task";
        case -2053: return "word has no source location";
        case -2054: return "the file ended inside a definition (a missing ;?)";
        default: break;
    }
    if (code <= -512 && code > -512 - 4096) {
        snprintf(buf, bufsz, "%s", strerror((int)(-512 - code)));
        return buf;
    }
    snprintf(buf, bufsz, "error %ld", (long)code);
    return buf;
}

// ---------------------------------------------------------------- signals
static void on_fault(int sig, siginfo_t *si, void *uctx) {
    UNUSED_ARG(uctx);
    if (!vm.in_engine || !vm_thread_set || !pthread_equal(pthread_self(), vm_thread) || !vm.jmp) {
        signal(sig, SIG_DFL);
        raise(sig);
        return;
    }
    char *a = si ? (char *)si->si_addr : NULL;
    cell code = -9;
    if (sig == SIGFPE) code = -10;
    if (sig == SIGBUS) code = -23;
    if (a) {
        if (a >= reg_ds.lo_guard && a < reg_ds.lo_guard + reg_ds.guard) code = -4;
        else if (a >= reg_ds.hi_guard && a < reg_ds.hi_guard + reg_ds.guard) code = -3;
        else if (a >= reg_rs.lo_guard && a < reg_rs.lo_guard + reg_rs.guard) code = -6;
        else if (a >= reg_rs.hi_guard && a < reg_rs.hi_guard + reg_rs.guard) code = -5;
        else if (a >= reg_fs.lo_guard && a < reg_fs.lo_guard + reg_fs.guard) code = -45;
        else if (a >= reg_fs.hi_guard && a < reg_fs.hi_guard + reg_fs.guard) code = -44;
    }
    vm.signal_code = code;
    siglongjmp(*vm.jmp, 1);
}

static void install_fault_handlers(void) {
    static char altstack[65536];
    stack_t ss = {.ss_sp = altstack, .ss_size = sizeof altstack, .ss_flags = 0};
    sigaltstack(&ss, NULL);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_fault;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
}

// ---------------------------------------------------------------- the engine
#define DGET(lo, hi) ((dcell)(((udcell)(ucell)(hi) << 64) | (udcell)(ucell)(lo)))

void vm_engine(void) {
#define X_ADDR(l, n, f) &&l,
    static void *const labels[] = {PRIMS(X_ADDR)};
#undef X_ADDR
    if (!vm.prim_labels) {
        vm.prim_labels = labels;
        vm.code_addr[CK_DOCOL] = &&docol;
        vm.code_addr[CK_DOCREATE] = &&docreate;
        vm.code_addr[CK_DODOES] = &&dodoes;
        vm.code_addr[CK_DOCONST] = &&doconst;
        vm.code_addr[CK_DO2CONST] = &&do2const;
        vm.code_addr[CK_DO2VALUE] = &&do2value;
        vm.code_addr[CK_DOFCONST] = &&dofconst;
        vm.code_addr[CK_DOFVALUE] = &&dofvalue;
        vm.code_addr[CK_DODEFER] = &&dodefer;
        vm.code_addr[CK_DOCFUNC] = &&docfunc;
        vm.code_addr[CK_DOUSER] = &&douser;
        vm.code_addr[CK_DOFIELD] = &&dofield;
        vm.code_addr[CK_DOVALUE] = &&dovalue;
        return;
    }

    register cell *ip;
    register cell *sp;
    register cell *rp;
    register cell *w;
    register cell tos;
    double *fp;
    cell *lp;
    cell t;
    sigjmp_buf jb;
    sigjmp_buf *prev_jmp = vm.jmp;
    int prev_in = vm.in_engine;

#define LOAD()                    \
    do {                          \
        ip = vm.ip;               \
        sp = vm.sp;               \
        tos = *sp--;              \
        rp = vm.rp;               \
        fp = vm.fp;               \
        lp = vm.lp;               \
    } while (0)
#define SAVE()                    \
    do {                          \
        *++sp = tos;              \
        vm.ip = ip;               \
        vm.sp = sp;               \
        vm.rp = rp;               \
        vm.fp = fp;               \
        vm.lp = lp;               \
    } while (0)
#define NEXT                      \
    do {                          \
        w = (cell *)*ip++;        \
        goto *(void *)*w;         \
    } while (0)
#define PUSH(x)                   \
    do {                          \
        *++sp = tos;              \
        tos = (cell)(x);          \
    } while (0)
#define POP() (tos = *sp--)
#define FLAG(c) ((c) ? (cell)-1 : (cell)0)
#define CHECK_IRQ()                                   \
    do {                                              \
        if (UNLIKELY(vm.irq)) {                       \
            vm.irq = 0;                               \
            PUSH(-28);                                \
            goto do_throw;                            \
        }                                             \
    } while (0)

    LOAD();
    vm.jmp = &jb;
    vm.in_engine = 1;
    if (sigsetjmp(jb, 1)) {
        // A fault turned into an exception: reset to sane registers and THROW.
        Task *tk = vm.task;
        sp = tk->s0 + 2;
        rp = tk->r0 + 2;
        fp = tk->f0 - 1;
        lp = NULL;
        ip = NULL;
        tos = vm.signal_code;
        goto do_throw;
    }
    NEXT;

    // ---- code fields
docol:
    *++rp = (cell)ip;
    ip = w + 2;
    NEXT;
docreate:
    PUSH(w + 2);
    NEXT;
dodoes:
    PUSH(w + 2);
    *++rp = (cell)ip;
    ip = (cell *)w[1];
    NEXT;
    // Constants and values run the same code, but TO and SEE tell them apart
    // by their code addresses, so each value kind starts with a NOP that
    // keeps the compiler from merging it with its constant twin.
doconst:
    PUSH(w[2]);
    NEXT;
dovalue:
    __asm__ volatile("nop");
    PUSH(w[2]);
    NEXT;
do2const:
    *++sp = tos;
    *++sp = w[3];
    tos = w[2];
    NEXT;
do2value:
    __asm__ volatile("nop");
    *++sp = tos;
    *++sp = w[3];
    tos = w[2];
    NEXT;
dofconst: {
    double f;
    memcpy(&f, &w[2], sizeof f);
    *++fp = f;
    NEXT;
}
dofvalue: {
    __asm__ volatile("nop");
    double f;
    memcpy(&f, &w[2], sizeof f);
    *++fp = f;
    NEXT;
}
dodefer:
    w = (cell *)w[2];
    goto *(void *)*w;
douser:
    PUSH((char *)vm.task->user + w[2]);
    NEXT;
dofield:
    tos += w[2];
    NEXT;
docfunc:
    vm.cur_xt = (cell)w;
    SAVE();
    ((prim_fn)w[1])();
    LOAD();
    if (UNLIKELY(vm.throw_code)) {
        PUSH(vm.throw_code);
        vm.throw_code = 0;
        goto do_throw;
    }
    NEXT;

do_throw:
    // Code in TOS.  Before THROW exists (boot), this is fatal.
    if (!vm.xt_throw) {
        char buf[128];
        vm_fatal("exception %ld (%s) while booting at %s:%ld", (long)tos, vm_error_text(tos, buf, sizeof buf),
                 vm_file_name(vm.src.file), (long)vm.src.line);
    }
    w = (cell *)vm.xt_throw;
    goto *(void *)*w;

    // ---- control
P_EXIT:
    ip = (cell *)*rp--;
    NEXT;
P_LIT:
    PUSH(*ip++);
    NEXT;
P_2LIT:
    *++sp = tos;
    *++sp = ip[0];
    tos = ip[1];
    ip += 2;
    NEXT;
P_FLIT: {
    double f;
    memcpy(&f, ip, sizeof f);
    ip++;
    *++fp = f;
    NEXT;
}
P_SLIT:
    t = *ip++;
    PUSH(ip);
    PUSH(t);
    ip = (cell *)((char *)ip + ALIGN_UP(t, CELL));
    NEXT;
P_CLIT:
    PUSH(ip);
    t = *(unsigned char *)ip + 1;
    ip = (cell *)((char *)ip + ALIGN_UP(t, CELL));
    NEXT;
P_BRANCH:
    if ((cell *)*ip <= ip) CHECK_IRQ();
    ip = (cell *)*ip;
    NEXT;
P_QBRANCH:
    t = tos;
    POP();
    if (!t) {
        if ((cell *)*ip <= ip) CHECK_IRQ();
        ip = (cell *)*ip;
    } else {
        ip++;
    }
    NEXT;
P_DO:
    // ( limit index -- ) R: ( -- leave limit index )
    rp[1] = *ip++;
    rp[2] = *sp;
    rp[3] = tos;
    rp += 3;
    tos = sp[-1];
    sp -= 2;
    NEXT;
P_QDO:
    if (*sp == tos) {
        tos = sp[-1];
        sp -= 2;
        ip = (cell *)*ip;
        NEXT;
    }
    goto P_DO;
P_LOOP: {
    ucell u = (ucell)rp[0] - (ucell)rp[-1];
    ucell nu = u + 1;
    if (nu == 0) {
        rp -= 3;
        ip++;
    } else {
        rp[0]++;
        CHECK_IRQ();
        ip = (cell *)*ip;
    }
    NEXT;
}
P_PLOOP: {
    cell n = tos;
    POP();
    ucell u = (ucell)rp[0] - (ucell)rp[-1];
    ucell nu = u + (ucell)n;
    bool done = n >= 0 ? (nu < u) : (nu > u);
    if (done) {
        rp -= 3;
        ip++;
    } else {
        rp[0] += n;
        CHECK_IRQ();
        ip = (cell *)*ip;
    }
    NEXT;
}
P_UNLOOP:
    rp -= 3;
    NEXT;
P_LEAVE:
    ip = (cell *)rp[-2];
    rp -= 3;
    NEXT;
P_I:
    PUSH(rp[0]);
    NEXT;
P_J:
    PUSH(rp[-3]);
    NEXT;
P_K:
    PUSH(rp[-6]);
    NEXT;
P_EXECUTE:
    w = (cell *)tos;
    POP();
    goto *(void *)*w;
P_DOES:
    XT_CODE(vm.latest) = (cell)&&dodoes;
    XT_DATA(vm.latest) = (cell)ip;
    ip = (cell *)*rp--;
    NEXT;
P_HALT:
    SAVE();
    vm.jmp = prev_jmp;
    vm.in_engine = prev_in;
    return;
P_PAUSE:
    if (vm.ntasks > 1) {
        Task *cur = vm.task, *n = cur->next;
        uint64_t now = 0;
        while (n != cur) {
            if (n->state == TASK_RUN) break;
            if (n->state == TASK_SLEEP && n->wake_ms) {
                if (!now) now = vm_ms();
                if ((cell)now >= n->wake_ms) {
                    n->state = TASK_RUN;
                    n->wake_ms = 0;
                    break;
                }
            }
            n = n->next;
        }
        if (n != cur && n->state == TASK_RUN) {
            *++sp = tos;
            cur->sp = sp;
            cur->rp = rp;
            cur->fp = fp;
            cur->lp = lp;
            cur->ip = ip;
            vm.task = n;
            sp = n->sp;
            tos = *sp--;
            rp = n->rp;
            fp = n->fp;
            lp = n->lp;
            ip = n->ip;
        }
    }
    NEXT;
P_TASKEXIT: {
    // A background task's top-level word returned: mark it dead and switch.
    Task *cur = vm.task;
    cur->state = TASK_DEAD;
    Task *n = cur->next;
    while (n != cur && n->state != TASK_RUN) n = n->next;
    if (n == cur) n = vm.main_task;
    // Unlink cur from the ring.
    Task *p = cur;
    while (p->next != cur) p = p->next;
    p->next = cur->next;
    vm.ntasks--;
    vm.task = n;
    sp = n->sp;
    tos = *sp--;
    rp = n->rp;
    fp = n->fp;
    lp = n->lp;
    ip = n->ip;
    NEXT;
}

    // ---- locals: frame = [old lp] [values...]; lp points at the first value
P_LOCALS: {
    cell ninit = ip[0], nun = ip[1];
    ip += 2;
    *++rp = (cell)lp;
    lp = rp + 1;
    // The first declared local takes the deepest of the initialised items.
    for (cell i = ninit - 1; i >= 0; i--) {
        lp[i] = tos;
        POP();
    }
    for (cell i = 0; i < nun; i++) lp[ninit + i] = 0;
    rp += ninit + nun;
    NEXT;
}
P_LFETCH:
    PUSH(lp[*ip++]);
    NEXT;
P_LSTORE:
    lp[*ip++] = tos;
    POP();
    NEXT;
P_LPSTORE:
    lp[*ip++] += tos;
    POP();
    NEXT;
P_UNLOCALS:
    rp = lp - 1;
    lp = (cell *)*rp--;
    NEXT;

    // ---- stack
P_DUP:
    *++sp = tos;
    NEXT;
P_DROP:
    POP();
    NEXT;
P_SWAP:
    t = tos;
    tos = *sp;
    *sp = t;
    NEXT;
P_OVER:
    *++sp = tos;
    tos = sp[-1];
    NEXT;
P_ROT:
    t = sp[-1];
    sp[-1] = sp[0];
    sp[0] = tos;
    tos = t;
    NEXT;
P_MROT:
    t = tos;
    tos = sp[0];
    sp[0] = sp[-1];
    sp[-1] = t;
    NEXT;
P_NIP:
    sp--;
    NEXT;
P_TUCK:
    t = sp[0];
    sp[0] = tos;
    *++sp = t;
    NEXT;
P_PICK:
    tos = sp[-tos];
    NEXT;
P_ROLL: {
    cell n = tos;
    POP();
    if (n > 0) {
        cell xu = sp[-(n - 1)];
        memmove(&sp[-(n - 1)], &sp[-(n - 2)], (size_t)(n - 1) * sizeof(cell));
        sp[0] = tos;
        tos = xu;
    }
    NEXT;
}
P_QDUP:
    if (tos) *++sp = tos;
    NEXT;
P_2DUP:
    sp[1] = tos;
    sp[2] = sp[0];
    sp += 2;
    NEXT;
P_2DROP:
    tos = sp[-1];
    sp -= 2;
    NEXT;
P_2SWAP:
    t = sp[-2];
    sp[-2] = sp[0];
    sp[0] = t;
    t = sp[-1];
    sp[-1] = tos;
    tos = t;
    NEXT;
P_2OVER:
    sp[1] = tos;
    sp[2] = sp[-2];
    sp += 2;
    tos = sp[-3];
    NEXT;
P_TOR:
    *++rp = tos;
    POP();
    NEXT;
P_FROMR:
    PUSH(*rp--);
    NEXT;
P_RFETCH:
    PUSH(*rp);
    NEXT;
P_2TOR:
    rp[1] = *sp;
    rp[2] = tos;
    rp += 2;
    tos = sp[-1];
    sp -= 2;
    NEXT;
P_2FROMR:
    sp[1] = tos;
    sp[2] = rp[-1];
    sp += 2;
    tos = rp[0];
    rp -= 2;
    NEXT;
P_2RFETCH:
    sp[1] = tos;
    sp[2] = rp[-1];
    sp += 2;
    tos = rp[0];
    NEXT;
P_RDROP:
    rp--;
    NEXT;
P_DEPTH:
    t = (cell)(sp - vm.task->s0) + 2;
    PUSH(t);
    NEXT;
P_SPFETCH:
    *++sp = tos;
    tos = (cell)sp;
    NEXT;
P_SPSTORE:
    sp = (cell *)tos;
    tos = *sp--;
    NEXT;
P_RPFETCH:
    PUSH(rp);
    NEXT;
P_RPSTORE:
    rp = (cell *)tos;
    POP();
    NEXT;
P_FPFETCH:
    PUSH(fp);
    NEXT;
P_FPSTORE:
    fp = (double *)tos;
    POP();
    NEXT;
P_LPFETCH:
    PUSH(lp);
    NEXT;
P_LPSTORE2:
    lp = (cell *)tos;
    POP();
    NEXT;

    // ---- arithmetic
P_PLUS:
    tos = (cell)((ucell)*sp-- + (ucell)tos);
    NEXT;
P_MINUS:
    tos = (cell)((ucell)*sp-- - (ucell)tos);
    NEXT;
P_STAR:
    tos = (cell)((ucell)*sp-- * (ucell)tos);
    NEXT;
P_SLASH:
    if (UNLIKELY(tos == 0)) {
        tos = -10;
        sp--;
        goto do_throw;
    }
    if (UNLIKELY(tos == -1))
        tos = (cell)(0 - (ucell)*sp--);
    else
        tos = *sp-- / tos;
    NEXT;
P_MOD:
    if (UNLIKELY(tos == 0)) {
        tos = -10;
        sp--;
        goto do_throw;
    }
    if (UNLIKELY(tos == -1)) {
        sp--;
        tos = 0;
    } else
        tos = *sp-- % tos;
    NEXT;
P_SLASHMOD: {
    if (UNLIKELY(tos == 0)) {
        tos = -10;
        sp--;
        goto do_throw;
    }
    cell n = *sp;
    if (UNLIKELY(tos == -1)) {
        *sp = 0;
        tos = (cell)(0 - (ucell)n);
    } else {
        *sp = n % tos;
        tos = n / tos;
    }
    NEXT;
}
P_STARSLASH: {
    if (UNLIKELY(tos == 0)) {
        tos = -10;
        sp -= 2;
        goto do_throw;
    }
    dcell p = (dcell)sp[-1] * sp[0];
    tos = (cell)(p / tos);
    sp -= 2;
    NEXT;
}
P_STARSLASHMOD: {
    if (UNLIKELY(tos == 0)) {
        tos = -10;
        sp -= 2;
        goto do_throw;
    }
    dcell p = (dcell)sp[-1] * sp[0];
    sp--;
    *sp = (cell)(p % tos);
    tos = (cell)(p / tos);
    NEXT;
}
P_UMSTAR: {
    udcell p = (udcell)(ucell)*sp * (ucell)tos;
    *sp = (cell)(ucell)p;
    tos = (cell)(ucell)(p >> 64);
    NEXT;
}
P_MSTAR: {
    dcell p = (dcell)*sp * tos;
    *sp = (cell)(ucell)(udcell)p;
    tos = (cell)(p >> 64);
    NEXT;
}
P_UMSLASHMOD: {
    ucell d = (ucell)tos;
    if (UNLIKELY(d == 0)) {
        tos = -10;
        sp -= 2;
        goto do_throw;
    }
    udcell n = ((udcell)(ucell)sp[0] << 64) | (ucell)sp[-1];
    udcell q = n / d;
    if (UNLIKELY(q >> 64)) {
        tos = -11;
        sp -= 2;
        goto do_throw;
    }
    sp--;
    *sp = (cell)(ucell)(n % d);
    tos = (cell)(ucell)q;
    NEXT;
}
P_SMSLASHREM: {
    cell d = tos;
    if (UNLIKELY(d == 0)) {
        tos = -10;
        sp -= 2;
        goto do_throw;
    }
    dcell n = DGET(sp[-1], sp[0]);
    dcell q = n / d, r = n % d;
    if (UNLIKELY(q > INTPTR_MAX || q < INTPTR_MIN)) {
        tos = -11;
        sp -= 2;
        goto do_throw;
    }
    sp--;
    *sp = (cell)r;
    tos = (cell)q;
    NEXT;
}
P_FMSLASHMOD: {
    cell d = tos;
    if (UNLIKELY(d == 0)) {
        tos = -10;
        sp -= 2;
        goto do_throw;
    }
    dcell n = DGET(sp[-1], sp[0]);
    dcell q = n / d, r = n % d;
    if (r != 0 && ((r < 0) != (d < 0))) {
        q -= 1;
        r += d;
    }
    if (UNLIKELY(q > INTPTR_MAX || q < INTPTR_MIN)) {
        tos = -11;
        sp -= 2;
        goto do_throw;
    }
    sp--;
    *sp = (cell)r;
    tos = (cell)q;
    NEXT;
}
P_UDSLASHMOD: {
    // ( ud u -- urem udquot )
    ucell d = (ucell)tos;
    if (UNLIKELY(d == 0)) {
        tos = -10;
        sp -= 2;
        goto do_throw;
    }
    udcell n = ((udcell)(ucell)sp[0] << 64) | (ucell)sp[-1];
    udcell q = n / d;
    sp[-1] = (cell)(ucell)(n % d);
    sp[0] = (cell)(ucell)q;
    tos = (cell)(ucell)(q >> 64);
    NEXT;
}
P_NEGATE:
    tos = (cell)(0 - (ucell)tos);
    NEXT;
P_ABS:
    if (tos < 0) tos = (cell)(0 - (ucell)tos);
    NEXT;
P_MIN:
    t = *sp--;
    if (t < tos) tos = t;
    NEXT;
P_MAX:
    t = *sp--;
    if (t > tos) tos = t;
    NEXT;
P_UMIN:
    t = *sp--;
    if ((ucell)t < (ucell)tos) tos = t;
    NEXT;
P_UMAX:
    t = *sp--;
    if ((ucell)t > (ucell)tos) tos = t;
    NEXT;
P_1PLUS:
    tos = (cell)((ucell)tos + 1);
    NEXT;
P_1MINUS:
    tos = (cell)((ucell)tos - 1);
    NEXT;
P_2STAR:
    tos = (cell)((ucell)tos << 1);
    NEXT;
P_2SLASH:
    tos >>= 1;
    NEXT;
P_CELLPLUS:
    tos += CELL;
    NEXT;
P_CELLMINUS:
    tos -= CELL;
    NEXT;
P_CELLS:
    tos = (cell)((ucell)tos * CELL);
    NEXT;
P_CHARPLUS:
    tos += 1;
    NEXT;
P_LSHIFT:
    t = *sp--;
    tos = (ucell)tos >= 64 ? 0 : (cell)((ucell)t << tos);
    NEXT;
P_RSHIFT:
    t = *sp--;
    tos = (ucell)tos >= 64 ? 0 : (cell)((ucell)t >> tos);
    NEXT;
P_ARSHIFT:
    t = *sp--;
    tos = (ucell)tos >= 64 ? (t < 0 ? -1 : 0) : (t >> tos);
    NEXT;
P_AND:
    tos &= *sp--;
    NEXT;
P_OR:
    tos |= *sp--;
    NEXT;
P_XOR:
    tos ^= *sp--;
    NEXT;
P_INVERT:
    tos = ~tos;
    NEXT;
P_EQ:
    tos = FLAG(*sp-- == tos);
    NEXT;
P_NE:
    tos = FLAG(*sp-- != tos);
    NEXT;
P_LT:
    tos = FLAG(*sp-- < tos);
    NEXT;
P_GT:
    tos = FLAG(*sp-- > tos);
    NEXT;
P_LE:
    tos = FLAG(*sp-- <= tos);
    NEXT;
P_GE:
    tos = FLAG(*sp-- >= tos);
    NEXT;
P_ULT:
    tos = FLAG((ucell)*sp-- < (ucell)tos);
    NEXT;
P_UGT:
    tos = FLAG((ucell)*sp-- > (ucell)tos);
    NEXT;
P_ZEQ:
    tos = FLAG(tos == 0);
    NEXT;
P_ZNE:
    tos = FLAG(tos != 0);
    NEXT;
P_ZLT:
    tos = FLAG(tos < 0);
    NEXT;
P_ZGT:
    tos = FLAG(tos > 0);
    NEXT;
P_WITHIN: {
    ucell lo = (ucell)sp[0], x = (ucell)sp[-1];
    tos = FLAG((x - lo) < ((ucell)tos - lo));
    sp -= 2;
    NEXT;
}
P_DPLUS: {
    dcell a = DGET(sp[-2], sp[-1]), b = DGET(sp[0], tos);
    udcell r = (udcell)a + (udcell)b;
    sp -= 2;
    *sp = (cell)(ucell)r;
    tos = (cell)(ucell)(r >> 64);
    NEXT;
}
P_DMINUS: {
    dcell a = DGET(sp[-2], sp[-1]), b = DGET(sp[0], tos);
    udcell r = (udcell)a - (udcell)b;
    sp -= 2;
    *sp = (cell)(ucell)r;
    tos = (cell)(ucell)(r >> 64);
    NEXT;
}
P_DNEGATE: {
    udcell r = 0 - (udcell)DGET(*sp, tos);
    *sp = (cell)(ucell)r;
    tos = (cell)(ucell)(r >> 64);
    NEXT;
}
P_DABS: {
    dcell d = DGET(*sp, tos);
    if (d < 0) {
        udcell r = 0 - (udcell)d;
        *sp = (cell)(ucell)r;
        tos = (cell)(ucell)(r >> 64);
    }
    NEXT;
}
P_D2STAR: {
    udcell r = (udcell)DGET(*sp, tos) << 1;
    *sp = (cell)(ucell)r;
    tos = (cell)(ucell)(r >> 64);
    NEXT;
}
P_D2SLASH: {
    dcell r = DGET(*sp, tos) >> 1;
    *sp = (cell)(ucell)(udcell)r;
    tos = (cell)(r >> 64);
    NEXT;
}
P_DLT: {
    dcell a = DGET(sp[-2], sp[-1]), b = DGET(sp[0], tos);
    sp -= 3;
    tos = FLAG(a < b);
    NEXT;
}
P_DULT: {
    udcell a = (udcell)DGET(sp[-2], sp[-1]), b = (udcell)DGET(sp[0], tos);
    sp -= 3;
    tos = FLAG(a < b);
    NEXT;
}
P_DEQ: {
    bool eq = sp[-2] == sp[0] && sp[-1] == tos;
    sp -= 3;
    tos = FLAG(eq);
    NEXT;
}
P_DZEQ:
    tos = FLAG(tos == 0 && *sp == 0);
    sp--;
    NEXT;
P_DZLT:
    tos = FLAG(tos < 0);
    sp--;
    NEXT;
P_STOD:
    *++sp = tos;
    tos = tos < 0 ? -1 : 0;
    NEXT;
P_MPLUS: {
    dcell d = DGET(sp[-1], sp[0]) + (dcell)tos;
    sp--;
    *sp = (cell)(ucell)(udcell)d;
    tos = (cell)(d >> 64);
    NEXT;
}

    // ---- memory
P_FETCH:
    tos = *(cell *)tos;
    NEXT;
P_STORE:
    *(cell *)tos = *sp;
    tos = sp[-1];
    sp -= 2;
    NEXT;
P_CFETCH:
    tos = *(unsigned char *)tos;
    NEXT;
P_CSTORE:
    *(char *)tos = (char)*sp;
    tos = sp[-1];
    sp -= 2;
    NEXT;
P_PLUSSTORE:
    *(cell *)tos += *sp;
    tos = sp[-1];
    sp -= 2;
    NEXT;
P_2FETCH:
    *++sp = ((cell *)tos)[1];
    tos = ((cell *)tos)[0];
    NEXT;
P_2STORE:
    ((cell *)tos)[0] = sp[0];
    ((cell *)tos)[1] = sp[-1];
    tos = sp[-2];
    sp -= 3;
    NEXT;
P_WFETCH: {
    uint16_t v;
    memcpy(&v, (void *)tos, 2);
    tos = v;
    NEXT;
}
P_WSTORE: {
    uint16_t v = (uint16_t)*sp;
    memcpy((void *)tos, &v, 2);
    tos = sp[-1];
    sp -= 2;
    NEXT;
}
P_LFETCH32: {
    uint32_t v;
    memcpy(&v, (void *)tos, 4);
    tos = v;
    NEXT;
}
P_LSTORE32: {
    uint32_t v = (uint32_t)*sp;
    memcpy((void *)tos, &v, 4);
    tos = sp[-1];
    sp -= 2;
    NEXT;
}
P_SWFETCH: {
    int16_t v;
    memcpy(&v, (void *)tos, 2);
    tos = v;
    NEXT;
}
P_SLFETCH: {
    int32_t v;
    memcpy(&v, (void *)tos, 4);
    tos = v;
    NEXT;
}
P_COUNT:
    *++sp = tos + 1;
    tos = *(unsigned char *)tos;
    NEXT;
P_FILL:
    if (sp[0] > 0) memset((void *)sp[-1], (int)tos, (size_t)sp[0]);
    tos = sp[-2];
    sp -= 3;
    NEXT;
P_MOVE:
    if (tos > 0) memmove((void *)sp[0], (void *)sp[-1], (size_t)tos);
    tos = sp[-2];
    sp -= 3;
    NEXT;
P_CMOVE: {
    char *src = (char *)sp[-1], *dst = (char *)sp[0];
    for (cell i = 0; i < tos; i++) dst[i] = src[i];
    tos = sp[-2];
    sp -= 3;
    NEXT;
}
P_CMOVEUP: {
    char *src = (char *)sp[-1], *dst = (char *)sp[0];
    for (cell i = tos - 1; i >= 0; i--) dst[i] = src[i];
    tos = sp[-2];
    sp -= 3;
    NEXT;
}
P_ALIGNED:
    tos = ALIGN_UP(tos, CELL);
    NEXT;

    // ---- floating point
P_FFETCH:
    memcpy(++fp, (void *)tos, sizeof(double));
    POP();
    NEXT;
P_FSTORE:
    memcpy((void *)tos, fp--, sizeof(double));
    POP();
    NEXT;
P_SFFETCH: {
    float f;
    memcpy(&f, (void *)tos, sizeof f);
    *++fp = f;
    POP();
    NEXT;
}
P_SFSTORE: {
    float f = (float)*fp--;
    memcpy((void *)tos, &f, sizeof f);
    POP();
    NEXT;
}
P_FPLUS:
    fp[-1] += fp[0];
    fp--;
    NEXT;
P_FMINUS:
    fp[-1] -= fp[0];
    fp--;
    NEXT;
P_FSTAR:
    fp[-1] *= fp[0];
    fp--;
    NEXT;
P_FSLASH:
    fp[-1] /= fp[0];
    fp--;
    NEXT;
P_FNEGATE:
    fp[0] = -fp[0];
    NEXT;
P_FABS:
    fp[0] = fabs(fp[0]);
    NEXT;
P_FDUP:
    fp[1] = fp[0];
    fp++;
    NEXT;
P_FDROP:
    fp--;
    NEXT;
P_FSWAP: {
    double f = fp[0];
    fp[0] = fp[-1];
    fp[-1] = f;
    NEXT;
}
P_FOVER:
    fp[1] = fp[-1];
    fp++;
    NEXT;
P_FROT: {
    double f = fp[-2];
    fp[-2] = fp[-1];
    fp[-1] = fp[0];
    fp[0] = f;
    NEXT;
}
P_FNIP:
    fp[-1] = fp[0];
    fp--;
    NEXT;
P_FTUCK: {
    double a = fp[-1], b = fp[0];
    fp[-1] = b;
    fp[0] = a;
    fp[1] = b;
    fp++;
    NEXT;
}
P_FZEQ:
    PUSH(FLAG(fp[0] == 0.0));
    fp--;
    NEXT;
P_FZLT:
    PUSH(FLAG(fp[0] < 0.0));
    fp--;
    NEXT;
P_FLT:
    PUSH(FLAG(fp[-1] < fp[0]));
    fp -= 2;
    NEXT;
P_FMIN:
    fp[-1] = fmin(fp[-1], fp[0]);
    fp--;
    NEXT;
P_FMAX:
    fp[-1] = fmax(fp[-1], fp[0]);
    fp--;
    NEXT;
P_STOF:
    *++fp = (double)tos;
    POP();
    NEXT;
P_FTOS: {
    double f = trunc(*fp--);
    cell v;
    if (f >= 9.2233720368547758e18)
        v = INTPTR_MAX;
    else if (f <= -9.2233720368547758e18)
        v = INTPTR_MIN;
    else if (f != f)
        v = 0;
    else
        v = (cell)f;
    PUSH(v);
    NEXT;
}
P_DTOF:
    *++fp = (double)DGET(*sp, tos);
    tos = sp[-1];
    sp -= 2;
    NEXT;
P_FTOD: {
    double f = trunc(*fp--);
    dcell d;
    if (f != f)
        d = 0;
    else if (f >= 1.7e38)
        d = (dcell)(((udcell)1 << 127) - 1);
    else if (f <= -1.7e38)
        d = -(dcell)(((udcell)1 << 127) - 1) - 1;
    else
        d = (dcell)f;
    *++sp = tos;
    *++sp = (cell)(ucell)(udcell)d;
    tos = (cell)(d >> 64);
    NEXT;
}
P_FDEPTH:
    PUSH((cell)(fp - vm.task->f0) + 1);
    NEXT;
P_FSQRT:
    fp[0] = sqrt(fp[0]);
    NEXT;

#undef LOAD
#undef SAVE
#undef NEXT
#undef PUSH
#undef POP
#undef FLAG
#undef CHECK_IRQ
}

// ---------------------------------------------------------------- running Forth from C
void vm_execute(cell xt) {
    cell thread[2] = {xt, vm.xt_halt};
    cell *saved_ip = vm.ip;
    vm.ip = thread;
    vm_engine();
    vm.ip = saved_ip;
}

// ---------------------------------------------------------------- bootstrap compiler
extern const char zf_kernel_start[];
extern const char zf_kernel_end[];

static void boot_word(const char *s, size_t n) {
    cell xt = vm_find(s, n);
    if (xt) {
        bool imm = H_FLAGS(xt) & HF_IMMEDIATE;
        if (vm.state && !imm)
            vm_compile_xt(xt);
        else
            vm_execute(xt);
    } else {
        cell lo = 0, hi = 0;
        double f = 0;
        int kind = vm_number(s, n, 10, &lo, &hi, &f);
        if (kind == 1) {
            if (vm.state)
                vm_compile_lit(lo);
            else
                DPUSH(lo);
        } else if (kind == 2) {
            if (vm.state) {
                vm_compile_lit(lo);
                vm_compile_lit(hi);
            } else {
                DPUSH(lo);
                DPUSH(hi);
            }
        } else {
            vm_fatal("kernel.fs:%ld: undefined word '%.*s'", (long)vm.src.line, (int)n, s);
        }
    }
    if (vm.throw_code) {
        char buf[128];
        vm_fatal("kernel.fs:%ld: exception %ld (%s) at '%.*s'", (long)vm.src.line, (long)vm.throw_code,
                 vm_error_text(vm.throw_code, buf, sizeof buf), (int)n, s);
    }
}

void vm_load_kernel(void) {
    const char *p = zf_kernel_start, *end = zf_kernel_end;
    while (end > p && end[-1] == 0) end--;
    vm.src.file = vm_file_index("kernel.fs");
    vm.src.id = -1;
    cell line = 0;
    static char linebuf[4096];
    while (p < end) {
        const char *nl = memchr(p, '\n', (size_t)(end - p));
        size_t n = nl ? (size_t)(nl - p) : (size_t)(end - p);
        if (n >= sizeof linebuf) vm_fatal("kernel.fs: line too long");
        memcpy(linebuf, p, n);
        linebuf[n] = 0;
        line++;
        // Once the Forth interpreter exists, hand the rest of each line to it.
        vm.src.addr = linebuf;
        vm.src.len = (cell)n;
        vm.src.in = 0;
        vm.src.line = line;
        if (vm.xt_interpret) {
            vm_execute(vm.xt_interpret);
            if (vm.throw_code) vm_fatal("kernel.fs:%ld: exception %ld", (long)line, (long)vm.throw_code);
        } else {
            for (;;) {
                char *w;
                cell wl;
                vm_parse_name(&w, &wl);
                if (wl == 0) break;
                boot_word(w, (size_t)wl);
            }
        }
        p = nl ? nl + 1 : end;
    }
    vm.src.addr = vm.tib;
    vm.src.len = 0;
    vm.src.in = 0;
    vm.src.file = 0;
    vm.src.line = 0;
    vm.src.id = 0;
}

// ---------------------------------------------------------------- initialisation
static void define_primitives(void) {
    for (int i = 0; i < P_COUNT_; i++) {
        cell xt = vm_header(prim_names[i], strlen(prim_names[i]), prim_flags[i] | HF_PRIM);
        vm_comma((cell)vm.prim_labels[i]);
        vm_comma(0);
        H_END(xt) = vm_here();
        prim_xt[i] = xt;
    }
    vm.xt_halt = prim_xt[P_HALT];
    vm.xt_lit = prim_xt[P_LIT];
    vm.xt_2lit = prim_xt[P_2LIT];
    vm.xt_flit = prim_xt[P_FLIT];
    vm.xt_slit = prim_xt[P_SLIT];
    vm.xt_clit = prim_xt[P_CLIT];
    vm.xt_branch = prim_xt[P_BRANCH];
    vm.xt_qbranch = prim_xt[P_QBRANCH];
    vm.xt_do = prim_xt[P_DO];
    vm.xt_qdo = prim_xt[P_QDO];
    vm.xt_loop = prim_xt[P_LOOP];
    vm.xt_ploop = prim_xt[P_PLOOP];
    vm.xt_exit = prim_xt[P_EXIT];
    vm.xt_does = prim_xt[P_DOES];
    vm.xt_locals = prim_xt[P_LOCALS];
    vm.xt_lfetch = prim_xt[P_LFETCH];
    vm.xt_lstore = prim_xt[P_LSTORE];
    vm.xt_lplusstore = prim_xt[P_LPSTORE];
    vm.xt_unlocals = prim_xt[P_UNLOCALS];
    vm.xt_execute = prim_xt[P_EXECUTE];
    vm.xt_leave = prim_xt[P_LEAVE];
    vm.xt_unloop = prim_xt[P_UNLOOP];
    vm.xt_pause = prim_xt[P_PAUSE];
}

cell zf_prim_xt_taskexit(void) { return prim_xt[P_TASKEXIT]; }

void vm_init(size_t dict_bytes) {
    memset(&vm, 0, sizeof vm);
    t0_us = now_us_raw();
    vm_thread = pthread_self();
    vm_thread_set = true;
    vm.booting = true;
    vm.warnings = -1;
    vm.precision = 15;

    vm_engine();  // exports the code-field addresses
    // Words are told apart by their code addresses, so these must differ.
    for (int i = 0; i < CK_COUNT; i++)
        for (int j = i + 1; j < CK_COUNT; j++)
            if (vm.code_addr[i] == vm.code_addr[j])
                vm_fatal("code fields %d and %d share an address (compiler merged them)", i, j);

    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    vm.dict_size = ALIGN_UP(dict_bytes, page);
    char *lo, *hi;
    vm.dict = map_guarded(vm.dict_size, page, &lo, &hi);
    if (!vm.dict) vm_fatal("cannot map %zu bytes of dictionary", vm.dict_size);
    vm.dict_end = vm.dict + vm.dict_size - TEMP_SLOTS * TEMP_SLOT_SIZE;
    vm.temp_area = vm.dict_end;
    vm.dp = vm.dict;

    // Main task.
    Task *t = calloc(1, sizeof *t);
    task_stacks(t, 1u << 16, 1u << 16, 4096, true);
    t->user = calloc(1, U_CELLS * sizeof(cell) + U_HOLDSIZE + U_PADSIZE);
    t->user[U_BASE] = 10;
    t->user[U_TASK] = (cell)t;
    snprintf(t->name, sizeof t->name, "main");
    t->state = TASK_RUN;
    t->next = t;
    vm.main_task = vm.task = t;
    vm.ntasks = 1;
    vm.sp = t->sp;
    vm.rp = t->rp;
    vm.fp = t->fp;
    vm.lp = NULL;

    vm.src.addr = vm.tib;

    // Word lists: FORTH, ENVIRONMENT, and a hidden one for internals.
    vm.forth_wid = vm_wordlist_new("FORTH");
    vm.env_wid = vm_wordlist_new("ENVIRONMENT");
    vm.hidden_wid = vm_wordlist_new("INTERNALS");
    vm.current = vm.forth_wid;
    vm.order[0] = vm.forth_wid;
    vm.norder = 1;

    install_fault_handlers();
    define_primitives();

    words_core_init();
    words_io_init();
    words_file_init();
    words_float_init();
    words_block_init();
    words_sys_init();
    words_tools_init();
    words_gfx_init();
    words_sound_init();
    words_hw_init();
    words_net_init();
    words_ui_init();
}
