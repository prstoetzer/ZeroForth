// SPDX-License-Identifier: MIT
//
// ZeroForth virtual machine: shared types, dictionary layout and the API used
// by the word-set modules.
//
// Memory model
//   * 64-bit cells; addresses are real machine addresses.
//   * The dictionary is one contiguous mmap()ed region.  Every word has a
//     fixed five-cell header in front of its execution token (xt):
//
//         name bytes (padded to a cell)
//         xt-40  wid       word list the word belongs to (0 = nameless)
//         xt-32  hashlink  previous word in the same hash bucket
//         xt-24  link      previous word in the same word list
//         xt-16  info      flags | name length << 8 | file << 16 | line << 32
//         xt-8   end       first address after the definition (for SEE)
//         xt+0   code      address of the machine code that runs the word
//         xt+8   data      C function / DOES> thread / spare
//         xt+16  body      parameter field (>BODY)
//
//   * Indirect-threaded code: a thread is a sequence of xts.  The engine is
//     one function using GCC computed gotos.
//   * Data, return and floating-point stacks grow upwards and sit between
//     PROT_NONE guard pages, so overflows and gross underflows fault and are
//     turned into THROW codes by the signal handler.
#pragma once

#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>

typedef intptr_t cell;
typedef uintptr_t ucell;
typedef __int128 dcell;
typedef unsigned __int128 udcell;

#define CELL ((cell)sizeof(cell))
#define ALIGN_UP(x, a) (((x) + ((a)-1)) & ~((a)-1))
#define UNUSED_ARG(x) (void)(x)
#define LIKELY(x) __builtin_expect(!!(x), 1)
#define UNLIKELY(x) __builtin_expect(!!(x), 0)

#define ZF_VERSION_STR "1.0.1"
#define ZF_NAME_MAX 255

// ---------------------------------------------------------------- headers
enum {
    HF_IMMEDIATE = 0x01,
    HF_HIDDEN = 0x02,
    HF_COMPONLY = 0x04,
    HF_PRIM = 0x08,     // engine primitive
    HF_CFUNC = 0x10,    // C function word
    HF_DOCUMENTED = 0x20,
};

#define H_WID(xt) (((cell *)(xt))[-5])
#define H_HASH(xt) (((cell *)(xt))[-4])
#define H_LINK(xt) (((cell *)(xt))[-3])
#define H_INFO(xt) (((cell *)(xt))[-2])
#define H_END(xt) (((cell *)(xt))[-1])
#define XT_CODE(xt) (((cell *)(xt))[0])
#define XT_DATA(xt) (((cell *)(xt))[1])
#define XT_BODY(xt) ((cell *)(xt) + 2)
#define H_FLAGS(xt) ((int)(H_INFO(xt) & 0xff))
#define H_NAMELEN(xt) ((int)((H_INFO(xt) >> 8) & 0xff))
#define H_FILE(xt) ((int)((H_INFO(xt) >> 16) & 0xffff))
#define H_LINE(xt) ((int)((ucell)H_INFO(xt) >> 32))
#define H_NAME(xt) ((char *)(xt)-5 * CELL - ALIGN_UP((cell)H_NAMELEN(xt), CELL))

// Code-field kinds (the addresses live in vm.code_addr[]).
enum {
    CK_DOCOL,
    CK_DOCREATE,
    CK_DODOES,
    CK_DOCONST,
    CK_DOVALUE,
    CK_DO2CONST,
    CK_DO2VALUE,
    CK_DOFCONST,
    CK_DOFVALUE,
    CK_DODEFER,
    CK_DOCFUNC,
    CK_DOUSER,
    CK_DOFIELD,
    CK_COUNT
};

// ---------------------------------------------------------------- tasks
enum {
    U_BASE,
    U_HANDLER,
    U_HLD,
    U_OUTFILE,
    U_TASK,
    U_ERRLINE,
    U_PREC,      // spare
    U_FIRSTFREE, // first offset available to USER
    U_CELLS = 256,
    U_HOLDSIZE = 512,  // bytes of pictured-output buffer (below PAD)
    U_PADSIZE = 1024,  // bytes of PAD
};

typedef enum { TASK_RUN, TASK_SLEEP, TASK_DEAD } TaskState;

typedef struct Task {
    // Saved registers (flushed representation: sp/rp/fp point to the top item).
    cell *sp, *rp, *lp, *ip;
    double *fp;
    // Stack limits.
    cell *s0, *r0;
    double *f0;
    cell *s_end, *r_end;
    double *f_end;
    cell *user;         // user area (U_CELLS cells, then hold buffer and PAD)
    struct Task *next;  // round-robin ring
    TaskState state;
    cell wake_ms;       // for SLEEPing tasks (0 = sleep until WAKE)
    cell xt;            // the task's dictionary word (for .TASKS) or 0
    char name[32];
    void *mem;          // allocation to free on exit
    size_t mem_size;
} Task;

// ---------------------------------------------------------------- input sources
typedef struct SourceFrame {
    char *addr;      // current line / string
    cell len;
    cell in;         // >IN
    cell id;         // SOURCE-ID: 0 terminal, -1 string, else fileid (FILE*)
    cell blk;        // BLK
    cell line;       // line number within a file (1-based)
    int file;        // index in vm.files (0 = none)
    char *buf;       // line buffer owned by this frame (files)
    cell bufsize;
    long pos;        // file position of the current line (SAVE-INPUT)
} SourceFrame;

#define TEMP_SLOTS 4               // nesting of temporary definitions
#define TEMP_SLOT_SIZE (16 * 1024)   // bytes for each
#define MAX_SOURCE_DEPTH 64
#define MAX_ORDER 16
#define MAX_LOCALS 32
#define HASH_SIZE 4096

typedef void (*prim_fn)(void);

typedef struct CWord {
    const char *name;
    prim_fn fn;
    int flags;
} CWord;

// ---------------------------------------------------------------- the VM
typedef struct VM {
    // Dictionary.
    char *dict, *dict_end, *dp;
    size_t dict_size;
    char *temp_area;  // scratch space for control structures typed outside definitions

    // Current task's registers while C code runs (flushed: sp -> top item).
    cell *sp, *rp, *lp, *ip;
    double *fp;
    Task *task;   // running task
    Task *main_task;
    int ntasks;

    // Engine bookkeeping.
    void *code_addr[CK_COUNT];
    void *const *prim_labels;
    sigjmp_buf *jmp;
    volatile sig_atomic_t irq;      // user interrupt pending
    volatile sig_atomic_t in_engine;
    cell throw_code;                // set by C words to request THROW
    cell signal_code;
    cell cur_xt;                    // xt of the C word being executed
    cell fence;                     // FORGET cannot go below this

    // Interpreter state.
    cell state;                     // STATE
    cell latest;                    // most recent definition (xt)
    cell last_colon;                // xt of the definition being compiled
    cell colon_sp;                  // data-stack depth at ':' (control check)
    SourceFrame src;
    SourceFrame src_stack[MAX_SOURCE_DEPTH];
    int src_depth;
    char tib[1024];
    cell tib_len;

    // Search order.
    cell order[MAX_ORDER];
    int norder;
    cell current;                   // compilation word list
    cell forth_wid, env_wid, root_wid, hidden_wid;
    cell wordlists;                 // chain of all word lists (newest first)
    cell hashtab[HASH_SIZE];

    // Locals of the definition being compiled.
    struct {
        char name[32];
        int len;
    } locals[MAX_LOCALS];
    int nlocals;
    bool locals_active;
    cell local_xts[MAX_LOCALS];     // accessor words (immediate)

    // Source files seen (for LOCATE / error messages).
    char **files;
    int nfiles, cap_files;

    // Well-known xts.
    cell xt_halt, xt_lit, xt_2lit, xt_flit, xt_slit, xt_clit, xt_branch, xt_qbranch;
    cell xt_do, xt_qdo, xt_loop, xt_ploop, xt_exit, xt_does, xt_locals, xt_lfetch, xt_lstore;
    cell xt_lplusstore, xt_unlocals, xt_throw, xt_interpret, xt_compile_comma, xt_execute;
    cell xt_type, xt_dot_quote_rt, xt_abort_quote_rt, xt_leave, xt_unloop, xt_pause;
    cell xt_semicolon_code, xt_marker_rt, xt_to_rt;

    // Misc.
    char *abort_msg;      // message for THROW -2 (ABORT")
    cell abort_len;
    cell precision;       // PRECISION for F.
    bool booting;
    cell warnings;        // WARNINGS: tell about redefinitions (true by default)
    bool interactive;     // console is a person (not a pipe)
    uint64_t start_ms;
    char word_buf[ZF_NAME_MAX + 2 + 64];
    cell last_error;      // last THROW code reported (for the editor)
    char last_error_file[512];
    cell last_error_line;
    cell last_error_col;
} VM;

extern VM vm;

// ---------------------------------------------------------------- stack helpers for C words
// While a C word runs, vm.sp points at the top item (no cached TOS).
#define DS(i) (vm.sp[-(i)])
#define DPUSH(x) (*++vm.sp = (cell)(x))
#define DPOP() (*vm.sp--)
#define DDROP(n) (vm.sp -= (n))
#define FS(i) (vm.fp[-(i)])
#define FPUSH(x) (*++vm.fp = (double)(x))
#define FPOP() (*vm.fp--)
#define DDEPTH() ((cell)(vm.sp - vm.task->s0) + 1)
#define FDEPTH() ((cell)(vm.fp - vm.task->f0) + 1)
#define THROW(n)               \
    do {                       \
        vm.throw_code = (n);   \
        return;                \
    } while (0)
#define NEED(n)                                 \
    do {                                        \
        if (UNLIKELY(DDEPTH() < (n))) THROW(-4); \
    } while (0)
#define FNEED(n)                                 \
    do {                                         \
        if (UNLIKELY(FDEPTH() < (n))) THROW(-45); \
    } while (0)
#define IOR(e) ((cell)(-512 - (e)))   // ior from errno

// ---------------------------------------------------------------- API
void vm_init(size_t dict_bytes);
void vm_load_kernel(void);
void vm_execute(cell xt);           // run xt to completion (nested engine)
void vm_engine(void);               // the inner interpreter

// Dictionary.
cell vm_here(void);
void vm_comma(cell x);
void vm_ccomma(int c);
void vm_allot(cell n);
void vm_align(void);
cell vm_header(const char *name, size_t len, int flags);   // returns xt, code/data unset
void vm_reveal(void);
cell vm_create_word(const char *name, size_t len, int kind);  // header + code field
cell vm_define_cfunc(const char *name, prim_fn fn, int flags);
cell vm_define_constant(const char *name, cell value);
void vm_register(const CWord *words, size_t n);
#define VM_REGISTER(tbl) vm_register((tbl), sizeof(tbl) / sizeof((tbl)[0]))

// Lookup.
uint32_t vm_name_hash(const char *s, size_t n);
cell vm_find_in(const char *s, size_t n, cell wid);
cell vm_find(const char *s, size_t n);          // search order, no locals
int vm_find_local(const char *s, size_t n);     // -1 when not a local
cell vm_wordlist_new(const char *name);
void vm_rehash(void);
cell vm_xt_to_name(cell addr);                  // best-effort: xt containing addr
bool vm_is_xt(cell xt);
int vm_code_kind(cell xt);                       // CK_* or -1 for primitives
const char *vm_prim_name(cell xt);

// Compilation helpers.
void vm_compile_xt(cell xt);
void vm_compile_lit(cell x);
void vm_compile_flit(double f);
void vm_compile_string(const char *s, size_t n);   // (S") inline

// Parsing.
void vm_parse(char delim, char **addr, cell *len);
void vm_parse_name(char **addr, cell *len);
void vm_source(char **addr, cell *len);

// Source files.
int vm_file_index(const char *path);
const char *vm_file_name(int idx);

// Errors.
const char *vm_error_text(cell code, char *buf, size_t bufsz);
void vm_fatal(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));

// Number conversion (C helpers shared by several modules).
// Returns 0 = not a number, 1 = single, 2 = double, 3 = float.
int vm_number(const char *s, size_t n, cell base, cell *lo, cell *hi, double *f);
bool vm_to_float(const char *s, size_t n, double *out);

// Tasks.
Task *vm_task_new(const char *name, size_t dcells, size_t rcells, size_t fcells);
void vm_task_free(Task *t);
uint64_t vm_ms(void);       // monotonic milliseconds since start
uint64_t vm_us(void);       // monotonic microseconds since start

// String helpers.
char *vm_cstr(const char *s, cell n);  // malloc'd NUL-terminated copy
int vm_strnicmp(const char *a, const char *b, size_t n);

// Module initialisers.
void words_core_init(void);
void words_io_init(void);
void words_file_init(void);
void words_float_init(void);
void words_block_init(void);
void words_sys_init(void);
void words_tools_init(void);
void words_gfx_init(void);
void words_sound_init(void);
void words_hw_init(void);
void words_net_init(void);
void words_ui_init(void);
