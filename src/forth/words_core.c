// SPDX-License-Identifier: MIT
//
// Core compiler and interpreter words: defining words, POSTPONE and friends,
// the interpreter step, input sources, search order, locals, quotations,
// MARKER/FORGET, number conversion and error reporting.
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "zf.h"

static cell xt_store, xt_2store, xt_fstore, xt_fetch, xt_2fetch, xt_ffetch, xt_plusstore, xt_2plusstore,
    xt_fplusstore, xt_defer_unset;
static cell user_next = U_FIRSTFREE;

// Transient buffers for interpreted S" and friends.
static char sbuf[4][1024];
static int sbuf_i;

// Position of the word the interpreter is working on (error reports).
static cell err_word_off, err_word_len;
char zf_err_detail[512];
#define undef_name zf_err_detail
static struct {
    bool pending;
    cell code;
    char line[512];
    cell len;
    cell word_off, word_len;
    int file;
    cell lineno;
    cell id;
    char word[512];
} err;

static void locals_reset(void) {
    vm.nlocals = 0;
    vm.locals_active = false;
}

static void parse_name_or_throw(char **s, cell *n) {
    vm_parse_name(s, n);
    if (*n == 0) vm.throw_code = -16;
}

// ---------------------------------------------------------------- number conversion
static int digit_value(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    c = toupper(c);
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return 99;
}

// Strict float literal recogniser for the interpreter: base 10 only, needs an
// exponent marker or an embedded decimal point.
static bool float_literal(const char *s, size_t n, double *out) {
    char buf[128];
    if (n == 0 || n >= sizeof buf - 2) return false;
    size_t i = 0, o = 0;
    if (s[i] == '+' || s[i] == '-') buf[o++] = s[i++];
    size_t mant_digits = 0;
    bool dot = false, expo = false;
    while (i < n && isdigit((unsigned char)s[i])) buf[o++] = s[i++], mant_digits++;
    if (i < n && s[i] == '.') {
        dot = true;
        buf[o++] = s[i++];
        while (i < n && isdigit((unsigned char)s[i])) buf[o++] = s[i++], mant_digits++;
    }
    if (mant_digits == 0) return false;
    if (i < n && (s[i] == 'e' || s[i] == 'E')) {
        expo = true;
        buf[o++] = 'e';
        i++;
        if (i < n && (s[i] == '+' || s[i] == '-')) buf[o++] = s[i++];
        size_t ed = 0;
        while (i < n && isdigit((unsigned char)s[i])) buf[o++] = s[i++], ed++;
        if (ed == 0) buf[o++] = '0';
    }
    if (i != n) return false;
    if (!expo) {
        // "1." is a double-cell integer; "1.5" and ".5" are floats.
        if (!dot || s[n - 1] == '.') return false;
    }
    buf[o] = 0;
    *out = strtod(buf, NULL);
    return true;
}

int vm_number(const char *s, size_t n, cell base, cell *lo, cell *hi, double *f) {
    if (n == 0) return 0;
    if (n == 3 && s[0] == '\'' && s[2] == '\'') {
        *lo = (unsigned char)s[1];
        *hi = 0;
        return 1;
    }
    size_t i = 0;
    bool neg = false;
    cell b = base;
    if (s[i] == '-' && n > 1) {
        neg = true;
        i++;
    }
    if (i < n) {
        switch (s[i]) {
            case '#': b = 10; i++; break;
            case '$': b = 16; i++; break;
            case '%': b = 2; i++; break;
            case '&': b = 10; i++; break;
            case '0':
                if (n - i > 2 && (s[i + 1] == 'x' || s[i + 1] == 'X')) {
                    b = 16;
                    i += 2;
                }
                break;
            default: break;
        }
    }
    if (!neg && i < n && s[i] == '-' && i > 0) {
        neg = true;
        i++;
    }
    if (i >= n) goto try_float;
    {
        size_t end = n;
        bool dbl = false;
        if (s[n - 1] == '.' && n - 1 > i) {
            dbl = true;
            end = n - 1;
        }
        udcell acc = 0;
        for (size_t k = i; k < end; k++) {
            int d = digit_value((unsigned char)s[k]);
            if (d >= b) goto try_float;
            acc = acc * (udcell)b + (udcell)d;
        }
        if (neg) acc = 0 - acc;
        *lo = (cell)(ucell)acc;
        *hi = (cell)(ucell)(acc >> 64);
        return dbl ? 2 : 1;
    }
try_float:
    if (base == 10 && float_literal(s, n, f)) return 3;
    return 0;
}

// >FLOAT syntax: [sign] (digits [. digits0] | . digits) [exponent]
// exponent: (E|e|D|d) [sign] digits0  |  (+|-) digits0
bool vm_to_float(const char *s, size_t n, double *out) {
    size_t a = 0, z = n;
    bool blank = true;
    for (size_t i = 0; i < n; i++)
        if (s[i] != ' ') blank = false;
    if (blank) {
        *out = 0.0;
        return true;
    }
    char buf[256];
    if (z - a >= sizeof buf - 4) return false;
    size_t i = a, o = 0;
    if (s[i] == '+' || s[i] == '-') buf[o++] = s[i++];
    size_t md = 0;
    while (i < z && isdigit((unsigned char)s[i])) buf[o++] = s[i++], md++;
    if (i < z && s[i] == '.') {
        buf[o++] = s[i++];
        while (i < z && isdigit((unsigned char)s[i])) buf[o++] = s[i++], md++;
    }
    if (md == 0) return false;
    if (i < z) {
        char c = s[i];
        if (c == 'e' || c == 'E' || c == 'd' || c == 'D') {
            buf[o++] = 'e';
            i++;
            if (i < z && (s[i] == '+' || s[i] == '-')) buf[o++] = s[i++];
        } else if (c == '+' || c == '-') {
            buf[o++] = 'e';
            buf[o++] = s[i++];
        } else {
            return false;
        }
        size_t ed = 0;
        while (i < z && isdigit((unsigned char)s[i])) buf[o++] = s[i++], ed++;
        if (ed == 0) buf[o++] = '0';
        if (i != z) return false;
    }
    buf[o] = 0;
    *out = strtod(buf, NULL);
    return true;
}

// ---------------------------------------------------------------- dictionary words
static void w_here(void) { DPUSH(vm.dp); }
static void w_allot(void) {
    NEED(1);
    vm_allot(DPOP());
}
static void w_comma(void) {
    NEED(1);
    vm_comma(DPOP());
}
static void w_ccomma(void) {
    NEED(1);
    vm_ccomma((int)DPOP());
}
static void w_align(void) { vm_align(); }
static void w_unused(void) { DPUSH(vm.dict_end - vm.dp); }
static void w_state(void) { DPUSH(&vm.state); }
static void w_warnings(void) { DPUSH(&vm.warnings); }
static void w_lbracket(void) { vm.state = 0; }
static void w_rbracket(void) { vm.state = -1; }
static void w_immediate(void) {
    if (vm.latest) H_INFO(vm.latest) |= HF_IMMEDIATE;
}
static void w_componly(void) {
    if (vm.latest) H_INFO(vm.latest) |= HF_COMPONLY;
}
static void w_latest(void) { DPUSH(vm.latest); }
static void w_latestxt(void) { DPUSH(vm.latest); }
static void w_compile_comma(void) {
    NEED(1);
    vm_compile_xt(DPOP());
}

static void w_colon(void) {
    char *s;
    cell n;
    parse_name_or_throw(&s, &n);
    if (vm.throw_code) return;
    cell xt = vm_header(s, (size_t)n, HF_HIDDEN);
    if (!xt) return;
    vm_comma((cell)vm.code_addr[CK_DOCOL]);
    vm_comma(0);
    vm.last_colon = xt;
    vm.state = -1;
    locals_reset();
    vm.colon_sp = DDEPTH();
}

static void w_noname(void) {
    cell xt = vm_header("", 0, 0);
    if (!xt) return;
    vm_comma((cell)vm.code_addr[CK_DOCOL]);
    vm_comma(0);
    vm.last_colon = xt;
    vm.state = -1;
    locals_reset();
    DPUSH(xt);
    vm.colon_sp = DDEPTH();
}

static void w_semicolon(void) {
    if (!vm.state) THROW(-14);
    if (vm.locals_active) vm_compile_xt(vm.xt_unlocals);
    vm_compile_xt(vm.xt_exit);
    if (DDEPTH() != vm.colon_sp) {
        vm.state = 0;
        locals_reset();
        THROW(-22);
    }
    if (vm.last_colon) H_END(vm.last_colon) = vm_here();
    vm_reveal();
    vm.state = 0;
    locals_reset();
}

static void w_recurse(void) {
    if (!vm.last_colon) THROW(-27);
    vm_compile_xt(vm.last_colon);
}

static void w_recursive(void) { vm_reveal(); }

static void w_does(void) {
    if (vm.locals_active) vm_compile_xt(vm.xt_unlocals);
    vm_compile_xt(vm.xt_does);
    locals_reset();
}

static void w_exit(void) {
    if (vm.locals_active) vm_compile_xt(vm.xt_unlocals);
    vm_compile_xt(vm.xt_exit);
}

static void define_named(int kind) {
    char *s;
    cell n;
    parse_name_or_throw(&s, &n);
    if (vm.throw_code) return;
    vm_create_word(s, (size_t)n, kind);
}

static void w_create(void) { define_named(CK_DOCREATE); }

static void w_constant(void) {
    NEED(1);
    cell v = DPOP();
    define_named(CK_DOCONST);
    if (vm.throw_code) return;
    vm_comma(v);
}

static void w_value(void) {
    NEED(1);
    cell v = DPOP();
    define_named(CK_DOVALUE);
    if (vm.throw_code) return;
    vm_comma(v);
}

static void w_2constant(void) {
    NEED(2);
    cell x2 = DPOP(), x1 = DPOP();
    define_named(CK_DO2CONST);
    if (vm.throw_code) return;
    vm_comma(x2);
    vm_comma(x1);
}

static void w_2value(void) {
    NEED(2);
    cell x2 = DPOP(), x1 = DPOP();
    define_named(CK_DO2VALUE);
    if (vm.throw_code) return;
    vm_comma(x2);
    vm_comma(x1);
}

static void w_defer_unset(void) { THROW(-21); }

static void w_defer(void) {
    define_named(CK_DODEFER);
    if (vm.throw_code) return;
    vm_comma(xt_defer_unset);
}

static void w_user(void) {
    if (user_next >= U_CELLS) THROW(-8);
    define_named(CK_DOUSER);
    if (vm.throw_code) return;
    vm_comma(user_next * CELL);
    user_next++;
}

static void w_plusfield(void) {
    // ( n1 n2 "name" -- n3 )
    NEED(2);
    cell size = DPOP(), off = DPOP();
    define_named(CK_DOFIELD);
    if (vm.throw_code) return;
    vm_comma(off);
    DPUSH(off + size);
}

static void w_to_body(void) {
    NEED(1);
    DS(0) = (cell)XT_BODY(DS(0));
}

static cell find_or_throw(void) {
    char *s;
    cell n;
    parse_name_or_throw(&s, &n);
    if (vm.throw_code) return 0;
    cell xt = vm_find(s, (size_t)n);
    if (!xt) {
        snprintf(undef_name, sizeof undef_name, "%.*s", (int)n, s);
        vm.throw_code = -13;
        return 0;
    }
    return xt;
}

static void w_tick(void) {
    cell xt = find_or_throw();
    if (xt) DPUSH(xt);
}

static void w_bracket_tick(void) {
    cell xt = find_or_throw();
    if (xt) vm_compile_lit(xt);
}

static void w_postpone(void) {
    cell xt = find_or_throw();
    if (!xt) return;
    if (H_FLAGS(xt) & HF_IMMEDIATE) {
        vm_compile_xt(xt);
    } else {
        vm_compile_lit(xt);
        vm_compile_xt(vm.xt_compile_comma);
    }
}

static void w_bracket_compile(void) {
    cell xt = find_or_throw();
    if (xt) vm_compile_xt(xt);
}

static void w_literal(void) {
    NEED(1);
    vm_compile_lit(DPOP());
}

static void w_2literal(void) {
    NEED(2);
    cell x2 = DPOP(), x1 = DPOP();
    vm_comma(vm.xt_2lit);
    vm_comma(x1);
    vm_comma(x2);
}

static void w_sliteral(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    vm_compile_string(a, (size_t)u);
}

static void w_char(void) {
    char *s;
    cell n;
    parse_name_or_throw(&s, &n);
    if (vm.throw_code) return;
    DPUSH((unsigned char)s[0]);
}

static void w_bracket_char(void) {
    char *s;
    cell n;
    parse_name_or_throw(&s, &n);
    if (vm.throw_code) return;
    vm_compile_lit((unsigned char)s[0]);
}

// ---------------------------------------------------------------- finding
static void w_find(void) {
    NEED(1);
    unsigned char *cs = (unsigned char *)DS(0);
    cell xt = vm_find((char *)cs + 1, cs[0]);
    if (!xt) {
        DPUSH(0);
        return;
    }
    DS(0) = xt;
    DPUSH(H_FLAGS(xt) & HF_IMMEDIATE ? 1 : -1);
}

static void w_search_wordlist(void) {
    NEED(3);
    cell wid = DPOP();
    cell u = DPOP();
    char *a = (char *)DPOP();
    cell xt = vm_find_in(a, (size_t)u, wid);
    if (!xt) {
        DPUSH(0);
        return;
    }
    DPUSH(xt);
    DPUSH(H_FLAGS(xt) & HF_IMMEDIATE ? 1 : -1);
}

static void w_find_name(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DS(0);
    DS(0) = vm_find(a, (size_t)u);
}

static void w_find_name_in(void) {
    NEED(3);
    cell wid = DPOP();
    cell u = DPOP();
    char *a = (char *)DS(0);
    DS(0) = vm_find_in(a, (size_t)u, wid);
}

static void w_name_to_string(void) {
    NEED(1);
    cell nt = DS(0);
    DS(0) = (cell)H_NAME(nt);
    DPUSH(H_NAMELEN(nt));
}

static void w_name_to_interpret(void) { NEED(1); }

static void w_name_to_compile(void) {
    NEED(1);
    cell nt = DS(0);
    DPUSH(H_FLAGS(nt) & HF_IMMEDIATE ? vm.xt_execute : vm.xt_compile_comma);
}

static void w_name_next(void) {
    NEED(1);
    cell nt = DS(0);
    do {
        nt = H_LINK(nt);
    } while (nt && (H_FLAGS(nt) & HF_HIDDEN));
    DS(0) = nt;
}

static void w_wid_first(void) {
    NEED(1);
    cell nt = *(cell *)DS(0);
    while (nt && (H_FLAGS(nt) & HF_HIDDEN)) nt = H_LINK(nt);
    DS(0) = nt;
}

static void w_to_name(void) {
    NEED(1);
    cell xt = DS(0);
    DS(0) = (vm_is_xt(xt) && H_NAMELEN(xt) > 0) ? xt : 0;
}

static void w_is_immediate(void) {
    NEED(1);
    DS(0) = (H_FLAGS(DS(0)) & HF_IMMEDIATE) ? -1 : 0;
}

// ---------------------------------------------------------------- search order
static void w_wordlist(void) { DPUSH(vm_wordlist_new(NULL)); }
static void w_forth_wordlist(void) { DPUSH(vm.forth_wid); }

static void w_get_order(void) {
    for (int i = vm.norder - 1; i >= 0; i--) DPUSH(vm.order[i]);
    DPUSH(vm.norder);
}

static void w_set_order(void) {
    NEED(1);
    cell n = DPOP();
    if (n == -1) {
        vm.order[0] = vm.forth_wid;
        vm.norder = 1;
        return;
    }
    if (n < 0 || n > MAX_ORDER) THROW(-49);
    NEED(n);
    for (cell i = 0; i < n; i++) vm.order[i] = DPOP();
    vm.norder = (int)n;
}

static void w_get_current(void) { DPUSH(vm.current); }
static void w_set_current(void) {
    NEED(1);
    vm.current = DPOP();
}
static void w_definitions(void) {
    if (vm.norder > 0) vm.current = vm.order[0];
}
static void w_also(void) {
    if (vm.norder >= MAX_ORDER) THROW(-49);
    if (vm.norder == 0) THROW(-50);
    memmove(&vm.order[1], &vm.order[0], (size_t)vm.norder * sizeof(cell));
    vm.norder++;
}
static void w_only(void) {
    vm.order[0] = vm.forth_wid;
    vm.norder = 1;
}
static void w_previous(void) {
    if (vm.norder <= 0) THROW(-50);
    memmove(&vm.order[0], &vm.order[1], (size_t)(vm.norder - 1) * sizeof(cell));
    vm.norder--;
}
static void w_forth(void) {
    if (vm.norder == 0) vm.norder = 1;
    vm.order[0] = vm.forth_wid;
}

static void print_wid(cell wid) {
    if (wid == vm.forth_wid)
        zf_puts("FORTH");
    else if (wid == vm.env_wid)
        zf_puts("ENVIRONMENT");
    else if (wid == vm.hidden_wid)
        zf_puts("INTERNALS");
    else if (((cell *)wid)[1]) {
        cell nt = ((cell *)wid)[1];
        zf_type(H_NAME(nt), (size_t)H_NAMELEN(nt));
    } else
        zf_printf("%#lx", (unsigned long)wid);
}

static void w_order(void) {
    for (int i = 0; i < vm.norder; i++) {
        print_wid(vm.order[i]);
        zf_emit(' ');
    }
    zf_puts(" [current: ");
    print_wid(vm.current);
    zf_puts("]");
}

static void w_vocabulary_rt(void) {
    cell wid = XT_BODY(vm.cur_xt)[0];
    if (vm.norder == 0) vm.norder = 1;
    vm.order[0] = wid;
}

static void w_vocabulary(void) {
    char *s;
    cell n;
    parse_name_or_throw(&s, &n);
    if (vm.throw_code) return;
    cell wid = vm_wordlist_new(NULL);
    cell xt = vm_header(s, (size_t)n, 0);
    if (!xt) return;
    vm_comma((cell)vm.code_addr[CK_DOCFUNC]);
    vm_comma((cell)w_vocabulary_rt);
    vm_comma(wid);
    ((cell *)wid)[1] = xt;
}

// ---------------------------------------------------------------- MARKER / FORGET
extern void zf_tasks_forget(cell below);

static void w_marker_rt(void) {
    cell *b = XT_BODY(vm.cur_xt);
    cell dp = b[0];
    vm.wordlists = b[1];
    vm.current = b[2];
    vm.norder = (int)b[3];
    for (int i = 0; i < MAX_ORDER; i++) vm.order[i] = b[4 + i];
    user_next = b[4 + MAX_ORDER];
    cell nwl = b[5 + MAX_ORDER];
    cell *pairs = &b[6 + MAX_ORDER];
    for (cell i = 0; i < nwl; i++) *(cell *)pairs[2 * i] = pairs[2 * i + 1];
    zf_tasks_forget(dp);
    vm.dp = (char *)dp;
    vm.latest = 0;
    vm.last_colon = 0;
    vm_rehash();
}

static void w_marker(void) {
    char *s;
    cell n;
    parse_name_or_throw(&s, &n);
    if (vm.throw_code) return;
    vm_align();
    cell dp = vm_here();
    cell xt = vm_header(s, (size_t)n, 0);
    if (!xt) return;
    vm_comma((cell)vm.code_addr[CK_DOCFUNC]);
    vm_comma((cell)w_marker_rt);
    vm_comma(dp);
    // The marker itself is in the current word list; restore the list as it
    // was before the marker was defined.
    vm_comma(vm.wordlists);
    vm_comma(vm.current);
    vm_comma(vm.norder);
    for (int i = 0; i < MAX_ORDER; i++) vm_comma(vm.order[i]);
    vm_comma(user_next);
    cell nwl = 0;
    for (cell wid = vm.wordlists; wid; wid = ((cell *)wid)[2]) nwl++;
    vm_comma(nwl);
    for (cell wid = vm.wordlists; wid; wid = ((cell *)wid)[2]) {
        vm_comma(wid);
        cell latest = *(cell *)wid;
        if (latest == xt) latest = H_LINK(xt);
        vm_comma(latest);
    }
    H_END(xt) = vm_here();
}

static void w_forget(void) {
    cell xt = find_or_throw();
    if (!xt) return;
    if (xt < vm.fence) THROW(-15);
    cell dp = (cell)H_NAME(xt);
    for (cell *pw = &vm.wordlists; *pw;) {
        cell wid = *pw;
        if (wid >= dp) {
            *pw = ((cell *)wid)[2];
            continue;
        }
        cell l = *(cell *)wid;
        while (l && l >= dp) l = H_LINK(l);
        *(cell *)wid = l;
        pw = &((cell *)wid)[2];
    }
    int j = 0;
    for (int i = 0; i < vm.norder; i++)
        if (vm.order[i] < dp) vm.order[j++] = vm.order[i];
    vm.norder = j ? j : 1;
    if (!j) vm.order[0] = vm.forth_wid;
    if (vm.current >= dp) vm.current = vm.forth_wid;
    zf_tasks_forget(dp);
    vm.dp = (char *)dp;
    vm.latest = 0;
    vm.last_colon = 0;
    vm_rehash();
}

// ---------------------------------------------------------------- parsing
static void w_parse(void) {
    NEED(1);
    char d = (char)DPOP();
    char *s;
    cell n;
    vm_parse(d, &s, &n);
    DPUSH(s);
    DPUSH(n);
}

static void w_parse_name(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    DPUSH(s);
    DPUSH(n);
}

static void w_word(void) {
    NEED(1);
    char d = (char)DPOP();
    char *src;
    cell len;
    vm_source(&src, &len);
    cell i = vm.src.in;
    if (i > len) i = len;
    if (d == ' ') {
        while (i < len && (unsigned char)src[i] <= ' ') i++;
    } else {
        while (i < len && src[i] == d) i++;
    }
    cell start = i;
    if (d == ' ') {
        while (i < len && (unsigned char)src[i] > ' ') i++;
    } else {
        while (i < len && src[i] != d) i++;
    }
    cell n = i - start;
    vm.src.in = i < len ? i + 1 : i;
    if (n > 255) THROW(-18);
    unsigned char *wb = (unsigned char *)vm.word_buf;
    wb[0] = (unsigned char)n;
    memcpy(wb + 1, src + start, (size_t)n);
    wb[n + 1] = ' ';
    DPUSH(wb);
}

static bool refill(void);

static void w_paren(void) {
    for (;;) {
        char *src;
        cell len;
        vm_source(&src, &len);
        cell i = vm.src.in;
        while (i < len && src[i] != ')') i++;
        if (i < len) {
            vm.src.in = i + 1;
            return;
        }
        vm.src.in = len;
        // Multi-line comments only continue in files.
        if (vm.src.id == 0 || vm.src.id == -1 || vm.src.blk) return;
        if (!refill()) return;
    }
}

static void w_backslash(void) {
    if (vm.src.blk) {
        vm.src.in = (vm.src.in + 63) / 64 * 64;
        return;
    }
    char *src;
    cell len;
    vm_source(&src, &len);
    vm.src.in = len;
}

static void w_dot_paren(void) {
    char *s;
    cell n;
    vm_parse(')', &s, &n);
    zf_type(s, (size_t)n);
}

static void w_source(void) {
    char *s;
    cell n;
    vm_source(&s, &n);
    DPUSH(s);
    DPUSH(n);
}
static void w_to_in(void) { DPUSH(&vm.src.in); }
static void w_source_id(void) { DPUSH(vm.src.blk ? 0 : vm.src.id); }
static void w_blk(void) { DPUSH(&vm.src.blk); }

// ---------------------------------------------------------------- strings
static char *transient(const char *s, size_t n) {
    char *b = sbuf[sbuf_i++ & 3];
    if (n > sizeof sbuf[0]) n = sizeof sbuf[0];
    memcpy(b, s, n);
    return b;
}

static void w_squote(void) {
    char *s;
    cell n;
    vm_parse('"', &s, &n);
    if (vm.state) {
        vm_compile_string(s, (size_t)n);
    } else {
        if (n > (cell)sizeof sbuf[0]) THROW(-18);
        DPUSH(transient(s, (size_t)n));
        DPUSH(n);
    }
}

// Parses an S\" string into out; returns its length.
static cell parse_escaped(char *out, cell max) {
    char *src;
    cell len;
    vm_source(&src, &len);
    cell i = vm.src.in, o = 0;
    while (i < len && src[i] != '"') {
        char c = src[i++];
        if (c == '\\' && i < len) {
            char e = src[i++];
            switch (e) {
                case 'a': c = 7; break;
                case 'b': c = 8; break;
                case 'e': c = 27; break;
                case 'f': c = 12; break;
                case 'l': c = 10; break;
                case 'n': c = 10; break;
                case 'q': c = '"'; break;
                case 'r': c = 13; break;
                case 't': c = 9; break;
                case 'v': c = 11; break;
                case 'z': c = 0; break;
                case '"': c = '"'; break;
                case '\\': c = '\\'; break;
                case 'm':
                    if (o < max) out[o++] = 13;
                    c = 10;
                    break;
                case 'x': {
                    int v = 0;
                    for (int k = 0; k < 2 && i < len; k++) {
                        int d = digit_value((unsigned char)src[i]);
                        if (d >= 16) break;
                        v = v * 16 + d;
                        i++;
                    }
                    c = (char)v;
                    break;
                }
                default: c = e; break;
            }
        }
        if (o < max) out[o++] = c;
    }
    vm.src.in = i < len ? i + 1 : i;
    return o;
}

static void w_ssquote(void) {
    char tmp[1024];
    cell n = parse_escaped(tmp, sizeof tmp);
    if (vm.state) {
        vm_compile_string(tmp, (size_t)n);
    } else {
        DPUSH(transient(tmp, (size_t)n));
        DPUSH(n);
    }
}

static void w_cquote(void) {
    char *s;
    cell n;
    vm_parse('"', &s, &n);
    if (n > 255) THROW(-18);
    if (vm.state) {
        vm_comma(vm.xt_clit);
        vm_ccomma((int)n);
        for (cell i = 0; i < n; i++) vm_ccomma(s[i]);
        vm_align();
    } else {
        char *b = sbuf[sbuf_i++ & 3];
        b[0] = (char)n;
        memcpy(b + 1, s, (size_t)n);
        DPUSH(b);
    }
}

static void w_dotquote(void) {
    char *s;
    cell n;
    vm_parse('"', &s, &n);
    if (vm.state) {
        vm_compile_string(s, (size_t)n);
        vm_compile_xt(vm.xt_type);
    } else {
        zf_type(s, (size_t)n);
    }
}

static void w_abort_quote_rt(void) {
    NEED(3);
    cell u = DPOP();
    char *a = (char *)DPOP();
    cell f = DPOP();
    if (f) {
        vm.abort_msg = a;
        vm.abort_len = u;
        THROW(-2);
    }
}

static void w_abort_quote(void) {
    char *s;
    cell n;
    vm_parse('"', &s, &n);
    vm_compile_string(s, (size_t)n);
    vm_compile_xt(vm.xt_abort_quote_rt);
}

// ---------------------------------------------------------------- input sources
static void w_push_source(void) {
    if (vm.src_depth >= MAX_SOURCE_DEPTH) THROW(-29);
    vm.src_stack[vm.src_depth++] = vm.src;
}

static void pop_source(void) {
    if (vm.src.id > 0 && !vm.src.blk) {
        fclose((FILE *)vm.src.id);
    }
    free(vm.src.buf);
    vm.src.buf = NULL;
    if (vm.src_depth > 0)
        vm.src = vm.src_stack[--vm.src_depth];
    else {
        memset(&vm.src, 0, sizeof vm.src);
        vm.src.addr = vm.tib;
    }
}

static void w_pop_source(void) { pop_source(); }
static void w_source_depth(void) { DPUSH(vm.src_depth); }
static void temp_unwound(void);

static void w_source_restore(void) {  // part of THROW
    NEED(1);
    cell d = DPOP();
    while (vm.src_depth > d) pop_source();
    temp_unwound();
}

static void w_eval_source(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    int file = vm.src.file;
    cell line = vm.src.line;
    memset(&vm.src, 0, sizeof vm.src);
    vm.src.addr = a;
    vm.src.len = u;
    vm.src.id = -1;
    vm.src.file = file;
    vm.src.line = line;
}

static void w_file_source(void) {
    // ( fileid c-addr u -- )
    NEED(3);
    cell u = DPOP();
    char *a = (char *)DPOP();
    cell fid = DPOP();
    memset(&vm.src, 0, sizeof vm.src);
    vm.src.id = fid;
    vm.src.bufsize = 256;
    vm.src.buf = malloc(256);
    vm.src.addr = vm.src.buf;
    if (u > 0) {
        char *name = vm_cstr(a, u);
        vm.src.file = vm_file_index(name);
        free(name);
    }
}

static void w_block_source(void) {
    NEED(1);
    cell b = DPOP();
    if (b <= 0) THROW(-35);
    memset(&vm.src, 0, sizeof vm.src);
    vm.src.blk = b;
}

static bool refill(void) {
    if (vm.src.blk) {
        vm.src.blk++;
        vm.src.in = 0;
        return true;
    }
    if (vm.src.id == -1) return false;
    if (vm.src.id == 0) {
        zf_status_update();
        cell n = zf_con->accept(vm.tib, (cell)sizeof vm.tib - 1);
        if (n < 0) return false;
        vm.tib_len = n;
        vm.src.addr = vm.tib;
        vm.src.len = n;
        vm.src.in = 0;
        vm.src.line++;
        return true;
    }
    FILE *f = (FILE *)vm.src.id;
    long pos = ftell(f);
    cell n = 0;
    int c;
    bool any = false;
    while ((c = fgetc(f)) != EOF) {
        any = true;
        if (c == '\n') break;
        if (n + 1 >= vm.src.bufsize) {
            cell ns = vm.src.bufsize * 2;
            char *nb = realloc(vm.src.buf, (size_t)ns);
            if (!nb) break;
            vm.src.buf = nb;
            vm.src.bufsize = ns;
        }
        vm.src.buf[n++] = (char)c;
    }
    if (!any) return false;
    if (n > 0 && vm.src.buf[n - 1] == '\r') n--;
    vm.src.addr = vm.src.buf;
    vm.src.len = n;
    vm.src.in = 0;
    vm.src.line++;
    vm.src.pos = pos;
    return true;
}

static void w_refill(void) { DPUSH(refill() ? -1 : 0); }

// Like REFILL, but returns 1 for the terminal so that Forth can run the
// line editor with PAUSE between key presses.
static void w_paren_refill(void) {
    if (vm.src.id == 0 && !vm.src.blk) {
        DPUSH(1);
        return;
    }
    DPUSH(refill() ? -1 : 0);
}

static void w_tib_set(void) {
    NEED(1);
    cell n = DPOP();
    vm.tib_len = n;
    vm.src.addr = vm.tib;
    vm.src.len = n;
    vm.src.in = 0;
    vm.src.line++;
}

static void w_save_input(void) {
    DPUSH(vm.src.pos);
    DPUSH(vm.src.line);
    DPUSH(vm.src.in);
    DPUSH(vm.src.blk);
    DPUSH(vm.src.id);
    DPUSH(5);
}

static void w_restore_input(void) {
    NEED(1);
    cell n = DPOP();
    if (n != 5) {
        DDROP(n);
        DPUSH(-1);
        return;
    }
    NEED(5);
    cell id = DPOP(), blk = DPOP(), in = DPOP(), line = DPOP(), pos = DPOP();
    if (id != vm.src.id || (blk != 0) != (vm.src.blk != 0)) {
        DPUSH(-1);
        return;
    }
    if (blk) vm.src.blk = blk;
    if (id > 0 && !blk && pos != vm.src.pos) {
        FILE *f = (FILE *)id;
        if (fseek(f, pos, SEEK_SET) != 0) {
            DPUSH(-1);
            return;
        }
        vm.src.line = line - 1;
        if (!refill()) {
            DPUSH(-1);
            return;
        }
    }
    vm.src.in = in;
    DPUSH(0);
}

// ---------------------------------------------------------------- control structures at the prompt
// IF, DO, ?DO, BEGIN and CASE outside a definition start a temporary,
// nameless definition in a scratch area at the top of the dictionary. When
// the structure is complete it runs at once. HERE is left alone, so
//   CREATE TABLE 10 0 DO I , LOOP
// fills TABLE as it would in any Forth that allows this.
static struct {
    bool active;                      // a temporary definition is being compiled
    cell xt, colon_sp, latest, last_colon;
    char *user_dp, *user_end;         // the real dictionary, while away
    cell *start_rp;                   // the return stack when it started
} tmp;

static bool slot_in_use(int i) {
    // A slot is busy while a definition in it is running: its return
    // address is then on the return stack.
    char *lo = vm.temp_area + (size_t)i * TEMP_SLOT_SIZE, *hi = lo + TEMP_SLOT_SIZE;
    for (cell *p = vm.task->r0; p <= vm.rp; p++)
        if ((char *)*p >= lo && (char *)*p < hi) return true;
    return false;
}

static void temp_leave(void) {
    vm.dp = tmp.user_dp;
    vm.dict_end = tmp.user_end;
    vm.latest = tmp.latest;
    vm.last_colon = tmp.last_colon;
    tmp.active = false;
}

static void temp_reset(void) {
    if (tmp.active) temp_leave();
}

// THROW back to a CATCH from before the temporary definition began: give
// up the definition, as an error at the prompt would.
static void temp_unwound(void) {
    if (tmp.active && vm.rp < tmp.start_rp) {
        temp_leave();
        vm.state = 0;
        locals_reset();
    }
}

static bool is_opener(cell xt) {
    static const char *const names[] = {"IF", "DO", "?DO", "BEGIN", "CASE"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        size_t n = strlen(names[i]);
        if ((size_t)H_NAMELEN(xt) == n && vm_strnicmp(H_NAME(xt), names[i], n) == 0) return true;
    }
    return false;
}

static bool temp_start(void) {
    if (!vm.temp_area || vm.task != vm.main_task) return false;
    int slot = 0;
    while (slot < TEMP_SLOTS && slot_in_use(slot)) slot++;
    if (slot == TEMP_SLOTS) return false;
    tmp.user_dp = vm.dp;
    tmp.user_end = vm.dict_end;
    tmp.start_rp = vm.rp;
    tmp.latest = vm.latest;
    tmp.last_colon = vm.last_colon;
    vm.dp = vm.temp_area + (size_t)slot * TEMP_SLOT_SIZE;
    vm.dict_end = vm.dp + TEMP_SLOT_SIZE;
    tmp.active = true;
    cell xt = vm_header("", 0, 0);
    if (!xt) {
        temp_leave();
        return false;
    }
    vm_comma((cell)vm.code_addr[CK_DOCOL]);
    vm_comma(0);
    tmp.xt = xt;
    vm.last_colon = xt;
    vm.state = -1;
    locals_reset();
    tmp.colon_sp = DDEPTH();
    return true;
}

// ---------------------------------------------------------------- interpreter
static void w_interpret_step(void) {
    if (tmp.active && vm.state) {
        if (DDEPTH() < tmp.colon_sp) THROW(-22);
        if (DDEPTH() == tmp.colon_sp) {
            // The structure is complete: finish the definition and run it.
            if (vm.locals_active) vm_compile_xt(vm.xt_unlocals);
            vm_compile_xt(vm.xt_exit);
            if (vm.throw_code) return;
            H_END(tmp.xt) = vm_here();
            cell xt = tmp.xt;
            temp_leave();
            vm.state = 0;
            locals_reset();
            DPUSH(xt);
            return;
        }
    }
    for (;;) {
        char *s;
        cell n;
        vm_parse_name(&s, &n);
        if (n == 0) {
            DPUSH(0);
            return;
        }
        char *base;
        cell blen;
        vm_source(&base, &blen);
        err_word_off = s - base;
        err_word_len = n;
        if (vm.state) {
            int li = vm_find_local(s, (size_t)n);
            if (li >= 0) {
                vm_comma(vm.xt_lfetch);
                vm_comma(li);
                if (vm.throw_code) return;
                continue;
            }
        }
        cell xt = vm_find(s, (size_t)n);
        if (xt) {
            int fl = H_FLAGS(xt);
            if (vm.state && !(fl & HF_IMMEDIATE)) {
                vm_compile_xt(xt);
                if (vm.throw_code) return;
                continue;
            }
            if (!vm.state && (fl & HF_COMPONLY)) {
                if (!(is_opener(xt) && temp_start())) THROW(-14);
            }
            DPUSH(xt);
            return;
        }
        cell lo = 0, hi = 0;
        double f = 0;
        int k = vm_number(s, (size_t)n, vm.task->user[U_BASE], &lo, &hi, &f);
        switch (k) {
            case 1:
                if (vm.state)
                    vm_compile_lit(lo);
                else
                    DPUSH(lo);
                break;
            case 2:
                if (vm.state) {
                    vm_comma(vm.xt_2lit);
                    vm_comma(lo);
                    vm_comma(hi);
                } else {
                    DPUSH(lo);
                    DPUSH(hi);
                }
                break;
            case 3:
                if (vm.state)
                    vm_compile_flit(f);
                else {
                    if (vm.fp + 1 >= vm.task->f_end) THROW(-44);
                    FPUSH(f);
                }
                break;
            default:
                snprintf(undef_name, sizeof undef_name, "%.*s", (int)n, s);
                THROW(-13);
        }
        if (vm.throw_code) return;
    }
}

static void w_qstack(void) {
    if (DDEPTH() < 0) {
        vm.sp = vm.task->s0 - 1;
        THROW(-4);
    }
    if (FDEPTH() < 0) {
        vm.fp = vm.task->f0 - 1;
        THROW(-45);
    }
    if (vm.sp >= vm.task->s_end - 4) THROW(-3);
}

static void w_set_interpret(void) {
    NEED(1);
    vm.xt_interpret = DPOP();
}

static void w_set_throw(void) {
    NEED(1);
    vm.xt_throw = DPOP();
}

static void w_booting(void) { DPUSH(vm.booting ? -1 : 0); }
static void w_boot_done(void) {
    vm.booting = false;
    vm.fence = vm_here();
}

static void w_boot_fatal(void) {
    cell code = DS(0);
    char buf[128];
    vm_fatal("kernel.fs:%ld: exception %ld (%s) near '%s'", (long)vm.src.line, (long)code,
             vm_error_text(code, buf, sizeof buf), undef_name);
}

static void w_quit_reset(void) {
    vm.rp = vm.task->r0 - 1;
    vm.lp = NULL;
    vm.task->user[U_HANDLER] = 0;
    while (vm.src_depth > 0) pop_source();
    vm.src.addr = vm.tib;
    vm.src.len = 0;
    vm.src.in = 0;
    vm.src.id = 0;
    vm.src.blk = 0;
    vm.state = 0;
    locals_reset();
}

static int qdepth;  // open quotations (see below)
static void temp_reset(void);

static void w_abort_reset(void) {
    qdepth = 0;
    temp_reset();
    vm.sp = vm.task->s0 - 1;
    vm.fp = vm.task->f0 - 1;
    vm.state = 0;
    vm.task->user[U_OUTFILE] = 0;
    locals_reset();
    while (vm.src_depth > 0) pop_source();
    vm.src.addr = vm.tib;
    vm.src.len = 0;
    vm.src.in = 0;
    vm.src.id = 0;
    vm.src.blk = 0;
    if (zf_con && zf_con->cursor) zf_con->cursor(true);
}

static void w_is_main_task(void) { DPUSH(vm.task == vm.main_task ? -1 : 0); }

// ---------------------------------------------------------------- errors
static void note_throw(cell code) {
    if (err.pending && err.code == code) return;
    err.pending = true;
    err.code = code;
    char *s;
    cell n;
    vm_source(&s, &n);
    if (n > (cell)sizeof err.line - 1) n = (cell)sizeof err.line - 1;
    if (s && n > 0)
        memcpy(err.line, s, (size_t)n);
    else
        n = 0;
    err.line[n] = 0;
    err.len = n;
    err.word_off = err_word_off;
    err.word_len = err_word_len;
    err.file = vm.src.file;
    err.lineno = vm.src.line;
    err.id = vm.src.blk ? -2 : vm.src.id;
    snprintf(err.word, sizeof err.word, "%s", undef_name);
    if (err.word_off > n) err.word_off = n;
    if (err.word_off + err.word_len > n) err.word_len = n - err.word_off;
    vm.last_error = code;
    if (err.id > 0 && err.file) {
        snprintf(vm.last_error_file, sizeof vm.last_error_file, "%s", vm_file_name(err.file));
        vm.last_error_line = err.lineno;
        vm.last_error_col = err.word_off;
    } else {
        vm.last_error_file[0] = 0;
        vm.last_error_line = 0;
    }
}

static void w_note_throw(void) {
    NEED(1);
    note_throw(DS(0));
}

void zf_clear_error(void) { err.pending = false; }
static void w_clear_error(void) { zf_clear_error(); }


void zf_report_error(cell code) {
    // Show the text console again (a graphics program may have hidden it).
    if (vm.task == vm.main_task) zf_at_prompt();
    cell saved_out = vm.task->user[U_OUTFILE];
    vm.task->user[U_OUTFILE] = 0;
    if (!err.pending) note_throw(code);
    char tbuf[160];
    const char *msg = vm_error_text(code, tbuf, sizeof tbuf);
    char full[600];
    if (code == -2 && vm.abort_msg)
        snprintf(full, sizeof full, "%.*s", (int)(vm.abort_len > 500 ? 500 : vm.abort_len), vm.abort_msg);
    else if (code == -13 && err.word[0])
        snprintf(full, sizeof full, "%s ? undefined word", err.word);
    else if ((code == -38 || code == -69 || code == -63) && err.word[0])
        snprintf(full, sizeof full, "%s: %s", msg, err.word);
    else if (code == -1)
        full[0] = 0;
    else
        snprintf(full, sizeof full, "%s", msg);
    int cols = 80, rows = 24;
    if (zf_con && zf_con->size) zf_con->size(&cols, &rows);
    bool color = zf_con && zf_con->color;
    if (err.id == 0 && vm.interactive) {
        // Caret under the offending word of the line just typed.
        int x = 0, y = 0;
        if (zf_con->get_xy) zf_con->get_xy(&x, &y);
        int start = zf_accept_column();
        if (x != 0) zf_cr();
        int col = start + (int)err.word_off;
        int need = col + (int)(err.word_len ? err.word_len : 1) + 2 + (int)strlen(full);
        if (color) zf_con->color(0xff6b6b, -1);
        if (code != -1 && err.word_len > 0 && col < cols && need <= cols) {
            zf_spaces(col);
            for (cell i = 0; i < err.word_len; i++) zf_emit('^');
            zf_emit(' ');
            zf_puts(full);
        } else if (full[0]) {
            zf_puts(full);
        }
        if (color) zf_con->color(-2, -1);
        zf_cr();
    } else {
        int x = 0, y = 0;
        if (zf_con && zf_con->get_xy) zf_con->get_xy(&x, &y);
        if (x != 0) zf_cr();
        if (color) zf_con->color(0xff6b6b, -1);
        if (err.id > 0 && err.file) {
            zf_printf("%s:%ld: ", zf_short_path(vm_file_name(err.file)), (long)err.lineno);
        }
        else if (err.id == -2)
            zf_printf("block: ");
        else if (err.id == -1)
            zf_printf("in EVALUATE: ");
        zf_puts(full[0] ? full : "aborted");
        if (color) zf_con->color(-2, -1);
        zf_cr();
        if (err.len > 0 && code != -1 && code != -2) {
            // Show the line, scrolled so that the word is visible.
            int width = cols - 1;
            cell from = 0;
            if (err.word_off + err.word_len > width) from = err.word_off + err.word_len - width + 4;
            cell shown = err.len - from;
            if (shown > width) shown = width;
            char tmp[600];
            for (cell i = 0; i < shown; i++) {
                char c = err.line[from + i];
                tmp[i] = (unsigned char)c < ' ' ? ' ' : c;
            }
            zf_type(tmp, (size_t)shown);
            zf_cr();
            if (err.word_len > 0) {
                if (color) zf_con->color(0xff6b6b, -1);
                zf_spaces(err.word_off - from);
                cell carets = err.word_len;
                if (err.word_off - from + carets > width) carets = width - (err.word_off - from);
                for (cell i = 0; i < carets; i++) zf_emit('^');
                if (color) zf_con->color(-2, -1);
                zf_cr();
            }
        }
    }
    vm.task->user[U_OUTFILE] = saved_out;
    err.pending = false;
}

static void w_report_error(void) {
    NEED(1);
    zf_report_error(DPOP());
}

static void w_task_error(void) {
    NEED(1);
    cell code = DPOP();
    char buf[160];
    cell saved = vm.task->user[U_OUTFILE];
    vm.task->user[U_OUTFILE] = 0;
    zf_cr();
    zf_printf("task %s: %s", vm.task->name, vm_error_text(code, buf, sizeof buf));
    zf_cr();
    vm.task->user[U_OUTFILE] = saved;
    err.pending = false;
}

static void w_error_text(void) {
    // ( n -- c-addr u )
    NEED(1);
    static char buf[160];
    const char *m = vm_error_text(DS(0), buf, sizeof buf);
    DS(0) = (cell)m;
    DPUSH(strlen(m));
}

// ---------------------------------------------------------------- TO / IS / DEFER
static void store_into(cell xt, bool plus) {
    int k = vm_code_kind(xt);
    cell *body = XT_BODY(xt);
    if (vm.state) {
        vm_compile_lit((cell)body);
        switch (k) {
            case CK_DOVALUE: vm_compile_xt(plus ? xt_plusstore : xt_store); break;
            case CK_DO2VALUE: vm_compile_xt(plus ? xt_2plusstore : xt_2store); break;
            case CK_DOFVALUE: vm_compile_xt(plus ? xt_fplusstore : xt_fstore); break;
            case CK_DODEFER:
                if (plus) THROW(-32);
                vm_compile_xt(xt_store);
                break;
            default: THROW(-32);
        }
        return;
    }
    switch (k) {
        case CK_DOVALUE:
            NEED(1);
            if (plus)
                body[0] += DPOP();
            else
                body[0] = DPOP();
            break;
        case CK_DO2VALUE: {
            NEED(2);
            cell x2 = DPOP(), x1 = DPOP();
            if (plus) {
                dcell a = (dcell)(((udcell)(ucell)body[0] << 64) | (ucell)body[1]);
                dcell b = (dcell)(((udcell)(ucell)x2 << 64) | (ucell)x1);
                udcell r = (udcell)a + (udcell)b;
                body[0] = (cell)(ucell)(r >> 64);
                body[1] = (cell)(ucell)r;
            } else {
                body[0] = x2;
                body[1] = x1;
            }
            break;
        }
        case CK_DOFVALUE: {
            FNEED(1);
            double f;
            memcpy(&f, body, sizeof f);
            double v = FPOP();
            f = plus ? f + v : v;
            memcpy(body, &f, sizeof f);
            break;
        }
        case CK_DODEFER:
            if (plus) THROW(-32);
            NEED(1);
            body[0] = DPOP();
            break;
        default: THROW(-32);
    }
}

static void to_common(bool plus) {
    char *s;
    cell n;
    parse_name_or_throw(&s, &n);
    if (vm.throw_code) return;
    if (vm.state) {
        int li = vm_find_local(s, (size_t)n);
        if (li >= 0) {
            vm_comma(plus ? vm.xt_lplusstore : vm.xt_lstore);
            vm_comma(li);
            return;
        }
    }
    cell xt = vm_find(s, (size_t)n);
    if (!xt) {
        snprintf(undef_name, sizeof undef_name, "%.*s", (int)n, s);
        THROW(-13);
    }
    store_into(xt, plus);
}

static void w_to(void) { to_common(false); }
static void w_plus_to(void) { to_common(true); }

static void w_is(void) {
    cell xt = find_or_throw();
    if (!xt) return;
    if (vm_code_kind(xt) != CK_DODEFER) THROW(-32);
    store_into(xt, false);
}

static void w_action_of(void) {
    cell xt = find_or_throw();
    if (!xt) return;
    if (vm_code_kind(xt) != CK_DODEFER) THROW(-32);
    if (vm.state) {
        vm_compile_lit((cell)XT_BODY(xt));
        vm_compile_xt(xt_fetch);
    } else {
        DPUSH(XT_BODY(xt)[0]);
    }
}

static void w_defer_store(void) {
    NEED(2);
    cell xt1 = DPOP(), xt2 = DPOP();
    XT_BODY(xt1)[0] = xt2;
}
static void w_defer_fetch(void) {
    NEED(1);
    DS(0) = XT_BODY(DS(0))[0];
}

static void w_2plusstore(void) {
    NEED(3);
    cell *a = (cell *)DPOP();
    cell x2 = DPOP(), x1 = DPOP();
    dcell d = (dcell)(((udcell)(ucell)a[0] << 64) | (ucell)a[1]);
    dcell e = (dcell)(((udcell)(ucell)x2 << 64) | (ucell)x1);
    udcell r = (udcell)d + (udcell)e;
    a[0] = (cell)(ucell)(r >> 64);
    a[1] = (cell)(ucell)r;
}

static void w_fplusstore(void) {
    NEED(1);
    FNEED(1);
    double *a = (double *)DPOP();
    double f;
    memcpy(&f, a, sizeof f);
    f += FPOP();
    memcpy(a, &f, sizeof f);
}

static void w_synonym(void) {
    char *s;
    cell n;
    parse_name_or_throw(&s, &n);
    if (vm.throw_code) return;
    char newname[ZF_NAME_MAX + 1];
    snprintf(newname, sizeof newname, "%.*s", (int)n, s);
    cell old = find_or_throw();
    if (!old) return;
    cell xt = vm_header(newname, strlen(newname), H_FLAGS(old) & (HF_IMMEDIATE | HF_COMPONLY));
    if (!xt) return;
    vm_comma((cell)vm.code_addr[CK_DODEFER]);
    vm_comma(0);
    vm_comma(old);
}

static void w_alias(void) {
    NEED(1);
    cell old = DPOP();
    char *s;
    cell n;
    parse_name_or_throw(&s, &n);
    if (vm.throw_code) return;
    cell xt = vm_header(s, (size_t)n, H_FLAGS(old) & (HF_IMMEDIATE | HF_COMPONLY));
    if (!xt) return;
    vm_comma((cell)vm.code_addr[CK_DODEFER]);
    vm_comma(0);
    vm_comma(old);
}

// ---------------------------------------------------------------- locals
static int add_local(const char *s, size_t n) {
    if (vm.nlocals >= MAX_LOCALS) {
        vm.throw_code = -7;
        return -1;
    }
    if (n > 31) n = 31;
    memcpy(vm.locals[vm.nlocals].name, s, n);
    vm.locals[vm.nlocals].len = (int)n;
    return vm.nlocals++;
}

static void w_brace_colon(void) {
    if (vm.locals_active) THROW(-21);
    int ninit = 0, nun = 0, section = 0;  // 0 init, 1 uninit, 2 outputs
    for (;;) {
        char *s;
        cell n;
        vm_parse_name(&s, &n);
        if (n == 0) {
            if (!refill()) THROW(-39);
            continue;
        }
        if (n == 2 && memcmp(s, ":}", 2) == 0) break;
        if (n == 1 && s[0] == '|') {
            section = 1;
            continue;
        }
        if (n == 2 && memcmp(s, "--", 2) == 0) {
            section = 2;
            continue;
        }
        if (n == 1 && s[0] == '}') break;  // older {  } syntax
        if (section == 2) continue;
        if (add_local(s, (size_t)n) < 0) return;
        if (section == 0)
            ninit++;
        else
            nun++;
    }
    vm.locals_active = true;
    vm_comma(vm.xt_locals);
    vm_comma(ninit);
    vm_comma(nun);
}

static void w_locals_bar(void) {
    if (vm.locals_active) THROW(-21);
    char names[MAX_LOCALS][32];
    int lens[MAX_LOCALS], cnt = 0;
    for (;;) {
        char *s;
        cell n;
        vm_parse_name(&s, &n);
        if (n == 0) {
            if (!refill()) THROW(-39);
            continue;
        }
        if (n == 1 && s[0] == '|') break;
        if (cnt >= MAX_LOCALS) THROW(-7);
        if (n > 31) n = 31;
        memcpy(names[cnt], s, (size_t)n);
        lens[cnt++] = (int)n;
    }
    // The first name takes the top of the stack, so store them reversed.
    for (int i = cnt - 1; i >= 0; i--) add_local(names[i], (size_t)lens[i]);
    vm.locals_active = true;
    vm_comma(vm.xt_locals);
    vm_comma(cnt);
    vm_comma(0);
}

// Standard (LOCAL): names arrive one by one, the first taking the top of stack.
static char plocal_names[MAX_LOCALS][32];
static int plocal_lens[MAX_LOCALS], plocal_cnt;

static void w_paren_local(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    if (u == 0) {
        if (plocal_cnt == 0) return;
        if (vm.locals_active) THROW(-21);
        for (int i = plocal_cnt - 1; i >= 0; i--) add_local(plocal_names[i], (size_t)plocal_lens[i]);
        vm.locals_active = true;
        vm_comma(vm.xt_locals);
        vm_comma(plocal_cnt);
        vm_comma(0);
        plocal_cnt = 0;
        return;
    }
    if (plocal_cnt >= MAX_LOCALS) THROW(-7);
    if (u > 31) u = 31;
    memcpy(plocal_names[plocal_cnt], a, (size_t)u);
    plocal_lens[plocal_cnt++] = (int)u;
}

// ---------------------------------------------------------------- quotations
typedef struct {
    cell last_colon, orig, colon_sp;
    int nlocals;
    bool locals_active;
    bool interp;  // started while interpreting: ;] leaves the xt on the stack
    struct {
        char name[32];
        int len;
    } locals[MAX_LOCALS];
} QFrame;
static QFrame qstack[8];
static int qdepth;

static void w_quot_start(void) {
    if (qdepth >= 8) THROW(-29);
    QFrame *q = &qstack[qdepth++];
    q->last_colon = vm.last_colon;
    q->colon_sp = vm.colon_sp;
    q->nlocals = vm.nlocals;
    q->locals_active = vm.locals_active;
    memcpy(q->locals, vm.locals, sizeof q->locals);
    q->interp = vm.state == 0;
    q->orig = 0;
    if (!q->interp) {
        // Inside a definition: jump over the quotation's code.
        vm_comma(vm.xt_branch);
        q->orig = vm_here();
        vm_comma(0);
    }
    cell xt = vm_header("", 0, 0);
    if (!xt) return;
    vm_comma((cell)vm.code_addr[CK_DOCOL]);
    vm_comma(0);
    vm.last_colon = xt;
    vm.state = -1;
    locals_reset();
    vm.colon_sp = DDEPTH();
}

static void w_quot_end(void) {
    if (qdepth <= 0) THROW(-22);
    if (vm.locals_active) vm_compile_xt(vm.xt_unlocals);
    vm_compile_xt(vm.xt_exit);
    cell xt = vm.last_colon;
    if (DDEPTH() != vm.colon_sp) THROW(-22);
    H_END(xt) = vm_here();
    QFrame *q = &qstack[--qdepth];
    if (q->orig) *(cell *)q->orig = vm_here();
    vm.last_colon = q->last_colon;
    vm.colon_sp = q->colon_sp;
    vm.nlocals = q->nlocals;
    vm.locals_active = q->locals_active;
    memcpy(vm.locals, q->locals, sizeof q->locals);
    if (q->interp) {
        vm.state = 0;
        DPUSH(xt);
    } else {
        vm_compile_lit(xt);
    }
}

// ---------------------------------------------------------------- conditional compilation
static void w_defined(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    DPUSH(n && vm_find(s, (size_t)n) ? -1 : 0);
}
static void w_undefined(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    DPUSH(n && vm_find(s, (size_t)n) ? 0 : -1);
}

static bool word_is(const char *s, cell n, const char *w) {
    return (size_t)n == strlen(w) && vm_strnicmp(s, w, (size_t)n) == 0;
}

// Skips words until the matching [ELSE] (if stop_at_else) or [THEN].
static void skip_conditional(bool stop_at_else) {
    int level = 1;
    for (;;) {
        char *s;
        cell n;
        vm_parse_name(&s, &n);
        if (n == 0) {
            if (!refill()) THROW(-58);
            continue;
        }
        if (word_is(s, n, "[IF]")) {
            level++;
        } else if (word_is(s, n, "[ELSE]")) {
            if (level == 1 && stop_at_else) return;
        } else if (word_is(s, n, "[THEN]")) {
            if (--level == 0) return;
        }
    }
}

static void w_bracket_if(void) {
    NEED(1);
    if (!DPOP()) skip_conditional(true);
}
static void w_bracket_else(void) { skip_conditional(false); }
static void w_bracket_then(void) {}

// ---------------------------------------------------------------- environment
static void w_environment_q(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    char q[64];
    if (u <= 0 || u >= (cell)sizeof q) {
        DPUSH(0);
        return;
    }
    for (cell i = 0; i < u; i++) q[i] = (char)toupper((unsigned char)a[i]);
    q[u] = 0;
    static const struct {
        const char *n;
        cell v;
    } single[] = {
        {"/COUNTED-STRING", 255},
        {"/HOLD", U_HOLDSIZE},
        {"/PAD", U_PADSIZE},
        {"ADDRESS-UNIT-BITS", 8},
        {"FLOORED", 0},
        {"MAX-CHAR", 255},
        {"MAX-N", INTPTR_MAX},
        {"MAX-U", -1},
        {"RETURN-STACK-CELLS", 65536},
        {"STACK-CELLS", 65536},
        {"FLOATING-STACK", 4096},
        {"#LOCALS", MAX_LOCALS},
        {"WORDLISTS", MAX_ORDER},
    };
    for (size_t i = 0; i < sizeof single / sizeof single[0]; i++) {
        if (strcmp(q, single[i].n) == 0) {
            DPUSH(single[i].v);
            DPUSH(-1);
            return;
        }
    }
    if (strcmp(q, "MAX-D") == 0) {
        DPUSH(-1);
        DPUSH(INTPTR_MAX);
        DPUSH(-1);
        return;
    }
    if (strcmp(q, "MAX-UD") == 0) {
        DPUSH(-1);
        DPUSH(-1);
        DPUSH(-1);
        return;
    }
    if (strcmp(q, "MAX-FLOAT") == 0) {
        FPUSH(DBL_MAX);
        DPUSH(-1);
        return;
    }
    static const char *const sets[] = {
        "CORE", "CORE-EXT", "DOUBLE", "DOUBLE-EXT", "EXCEPTION", "EXCEPTION-EXT", "FACILITY", "FACILITY-EXT",
        "FILE", "FILE-EXT", "FLOATING", "FLOATING-EXT", "LOCALS", "LOCALS-EXT", "MEMORY-ALLOC",
        "MEMORY-ALLOC-EXT", "SEARCH-ORDER", "SEARCH-ORDER-EXT", "STRING", "STRING-EXT", "TOOLS", "TOOLS-EXT",
        "BLOCK", "BLOCK-EXT", "ZEROFORTH",
    };
    for (size_t i = 0; i < sizeof sets / sizeof sets[0]; i++) {
        if (strcmp(q, sets[i]) == 0) {
            DPUSH(-1);
            DPUSH(-1);
            return;
        }
    }
    DPUSH(0);
}

// ---------------------------------------------------------------- >NUMBER and friends
static void w_to_number(void) {
    // ( ud1 c-addr1 u1 -- ud2 c-addr2 u2 )
    NEED(4);
    cell u = DS(0);
    unsigned char *a = (unsigned char *)DS(1);
    udcell acc = ((udcell)(ucell)DS(2) << 64) | (ucell)DS(3);
    cell base = vm.task->user[U_BASE];
    while (u > 0) {
        int d = digit_value(*a);
        if (d >= base) break;
        acc = acc * (udcell)base + (udcell)d;
        a++;
        u--;
    }
    DS(3) = (cell)(ucell)acc;
    DS(2) = (cell)(ucell)(acc >> 64);
    DS(1) = (cell)a;
    DS(0) = u;
}

static void w_number_q(void) {
    // ( c-addr u -- 0 | n 1 | d 2 ) ( F: -- | r )  kind 3 leaves a float
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    cell lo = 0, hi = 0;
    double f = 0;
    int k = vm_number(a, (size_t)u, vm.task->user[U_BASE], &lo, &hi, &f);
    if (k == 1) DPUSH(lo);
    if (k == 2) {
        DPUSH(lo);
        DPUSH(hi);
    }
    if (k == 3) FPUSH(f);
    DPUSH(k);
}

static void w_s_to_number(void) {
    // gforth: ( c-addr u -- d f )
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    cell lo = 0, hi = 0;
    double f;
    int k = vm_number(a, (size_t)u, vm.task->user[U_BASE], &lo, &hi, &f);
    if (k == 1) hi = lo < 0 ? -1 : 0;
    DPUSH(k == 1 || k == 2 ? lo : 0);
    DPUSH(k == 1 || k == 2 ? hi : 0);
    DPUSH(k == 1 || k == 2 ? -1 : 0);
}

// ---------------------------------------------------------------- startup arguments
static char **startup_items;
static int *startup_kinds;
static int startup_n, startup_i;

void zf_set_startup(char **items, int *kinds, int n) {
    startup_items = items;
    startup_kinds = kinds;
    startup_n = n;
    startup_i = 0;
}

static void w_next_arg(void) {
    if (startup_i >= startup_n) {
        DPUSH(0);
        return;
    }
    char *s = startup_items[startup_i];
    DPUSH(s);
    DPUSH(strlen(s));
    DPUSH(startup_kinds[startup_i]);
    startup_i++;
}

// ---------------------------------------------------------------- registration
static const CWord core_words[] = {
    {"HERE", w_here, 0},
    {"ALLOT", w_allot, 0},
    {",", w_comma, 0},
    {"C,", w_ccomma, 0},
    {"ALIGN", w_align, 0},
    {"UNUSED", w_unused, 0},
    {"STATE", w_state, 0},
    {"WARNINGS", w_warnings, 0},
    {"[", w_lbracket, HF_IMMEDIATE},
    {"]", w_rbracket, 0},
    {"IMMEDIATE", w_immediate, 0},
    {"COMPILE-ONLY", w_componly, 0},
    {"LATEST", w_latest, 0},
    {"LATESTXT", w_latestxt, 0},
    {"COMPILE,", w_compile_comma, HF_COMPONLY},
    {":", w_colon, 0},
    {":NONAME", w_noname, 0},
    {";", w_semicolon, HF_IMMEDIATE | HF_COMPONLY},
    {"RECURSE", w_recurse, HF_IMMEDIATE | HF_COMPONLY},
    {"DOES>", w_does, HF_IMMEDIATE | HF_COMPONLY},
    {"RECURSIVE", w_recursive, HF_IMMEDIATE | HF_COMPONLY},
    {"EXIT", w_exit, HF_IMMEDIATE | HF_COMPONLY},
    {"CREATE", w_create, 0},
    {"CONSTANT", w_constant, 0},
    {"VALUE", w_value, 0},
    {"2CONSTANT", w_2constant, 0},
    {"2VALUE", w_2value, 0},
    {"DEFER", w_defer, 0},
    {"USER", w_user, 0},
    {"+FIELD", w_plusfield, 0},
    {">BODY", w_to_body, 0},
    {"'", w_tick, 0},
    {"[']", w_bracket_tick, HF_IMMEDIATE | HF_COMPONLY},
    {"POSTPONE", w_postpone, HF_IMMEDIATE | HF_COMPONLY},
    {"[COMPILE]", w_bracket_compile, HF_IMMEDIATE | HF_COMPONLY},
    {"LITERAL", w_literal, HF_IMMEDIATE | HF_COMPONLY},
    {"2LITERAL", w_2literal, HF_IMMEDIATE | HF_COMPONLY},
    {"SLITERAL", w_sliteral, HF_IMMEDIATE | HF_COMPONLY},
    {"CHAR", w_char, 0},
    {"[CHAR]", w_bracket_char, HF_IMMEDIATE | HF_COMPONLY},
    {"FIND", w_find, 0},
    {"SEARCH-WORDLIST", w_search_wordlist, 0},
    {"FIND-NAME", w_find_name, 0},
    {"FIND-NAME-IN", w_find_name_in, 0},
    {"NAME>STRING", w_name_to_string, 0},
    {"NAME>INTERPRET", w_name_to_interpret, 0},
    {"NAME>COMPILE", w_name_to_compile, 0},
    {"(NAME>NEXT)", w_name_next, 0},
    {"(WID>FIRST)", w_wid_first, 0},
    {">NAME", w_to_name, 0},
    {"IMMEDIATE?", w_is_immediate, 0},
    {"WORDLIST", w_wordlist, 0},
    {"FORTH-WORDLIST", w_forth_wordlist, 0},
    {"GET-ORDER", w_get_order, 0},
    {"SET-ORDER", w_set_order, 0},
    {"GET-CURRENT", w_get_current, 0},
    {"SET-CURRENT", w_set_current, 0},
    {"DEFINITIONS", w_definitions, 0},
    {"ALSO", w_also, 0},
    {"ONLY", w_only, 0},
    {"PREVIOUS", w_previous, 0},
    {"FORTH", w_forth, 0},
    {"ORDER", w_order, 0},
    {"VOCABULARY", w_vocabulary, 0},
    {"MARKER", w_marker, 0},
    {"FORGET", w_forget, 0},
    {"PARSE", w_parse, 0},
    {"PARSE-NAME", w_parse_name, 0},
    {"WORD", w_word, 0},
    {"(", w_paren, HF_IMMEDIATE},
    {"\\", w_backslash, HF_IMMEDIATE},
    {".(", w_dot_paren, HF_IMMEDIATE},
    {"SOURCE", w_source, 0},
    {">IN", w_to_in, 0},
    {"SOURCE-ID", w_source_id, 0},
    {"BLK", w_blk, 0},
    {"S\"", w_squote, HF_IMMEDIATE},
    {"S\\\"", w_ssquote, HF_IMMEDIATE},
    {"C\"", w_cquote, HF_IMMEDIATE},
    {".\"", w_dotquote, HF_IMMEDIATE},
    {"ABORT\"", w_abort_quote, HF_IMMEDIATE | HF_COMPONLY},
    {"(PUSH-SOURCE)", w_push_source, 0},
    {"(POP-SOURCE)", w_pop_source, 0},
    {"(SOURCE-DEPTH)", w_source_depth, 0},
    {"(SOURCE-RESTORE)", w_source_restore, 0},
    {"(EVAL-SOURCE)", w_eval_source, 0},
    {"(FILE-SOURCE)", w_file_source, 0},
    {"(BLOCK-SOURCE)", w_block_source, 0},
    {"REFILL", w_refill, 0},
    {"(REFILL)", w_paren_refill, 0},
    {"(TIB-SET)", w_tib_set, 0},
    {"SAVE-INPUT", w_save_input, 0},
    {"RESTORE-INPUT", w_restore_input, 0},
    {"(INTERPRET-STEP)", w_interpret_step, 0},
    {"?STACK", w_qstack, 0},
    {"(SET-INTERPRET)", w_set_interpret, 0},
    {"(SET-THROW)", w_set_throw, 0},
    {"(BOOTING?)", w_booting, 0},
    {"(BOOT-DONE)", w_boot_done, 0},
    {"(BOOT-FATAL)", w_boot_fatal, 0},
    {"(QUIT-RESET)", w_quit_reset, 0},
    {"(ABORT-RESET)", w_abort_reset, 0},
    {"(MAIN-TASK?)", w_is_main_task, 0},
    {"(NOTE-THROW)", w_note_throw, 0},
    {"(CLEAR-ERROR)", w_clear_error, 0},
    {"(REPORT-ERROR)", w_report_error, 0},
    {"(TASK-ERROR)", w_task_error, 0},
    {"ERROR>TEXT", w_error_text, 0},
    {"TO", w_to, HF_IMMEDIATE},
    {"+TO", w_plus_to, HF_IMMEDIATE},
    {"IS", w_is, HF_IMMEDIATE},
    {"ACTION-OF", w_action_of, HF_IMMEDIATE},
    {"DEFER!", w_defer_store, 0},
    {"DEFER@", w_defer_fetch, 0},
    {"(2+!)", w_2plusstore, 0},
    {"(F+!)", w_fplusstore, 0},
    {"SYNONYM", w_synonym, 0},
    {"ALIAS", w_alias, 0},
    {"{:", w_brace_colon, HF_IMMEDIATE | HF_COMPONLY},
    {"LOCALS|", w_locals_bar, HF_IMMEDIATE | HF_COMPONLY},
    {"(LOCAL)", w_paren_local, HF_COMPONLY},
    {"[:", w_quot_start, HF_IMMEDIATE},
    {";]", w_quot_end, HF_IMMEDIATE | HF_COMPONLY},
    {"[DEFINED]", w_defined, HF_IMMEDIATE},
    {"[UNDEFINED]", w_undefined, HF_IMMEDIATE},
    {"[IF]", w_bracket_if, HF_IMMEDIATE},
    {"[ELSE]", w_bracket_else, HF_IMMEDIATE},
    {"[THEN]", w_bracket_then, HF_IMMEDIATE},
    {"ENVIRONMENT?", w_environment_q, 0},
    {">NUMBER", w_to_number, 0},
    {"(NUMBER?)", w_number_q, 0},
    {"S>NUMBER?", w_s_to_number, 0},
    {"(NEXT-ARG)", w_next_arg, 0},
};

static cell must_find(const char *name) {
    cell xt = vm_find(name, strlen(name));
    if (!xt) vm_fatal("missing primitive %s", name);
    return xt;
}

void words_core_init(void) {
    VM_REGISTER(core_words);
    xt_defer_unset = vm_define_cfunc("(DEFER-UNSET)", w_defer_unset, 0);
    vm.xt_compile_comma = must_find("COMPILE,");
    vm.xt_abort_quote_rt = vm_define_cfunc("(ABORT\")", w_abort_quote_rt, HF_COMPONLY);
    xt_store = must_find("!");
    xt_2store = must_find("2!");
    xt_fstore = must_find("F!");
    xt_fetch = must_find("@");
    xt_2fetch = must_find("2@");
    xt_ffetch = must_find("F@");
    xt_plusstore = must_find("+!");
    xt_2plusstore = must_find("(2+!)");
    xt_fplusstore = must_find("(F+!)");
    // User variables.
    static const struct {
        const char *n;
        int off;
    } uv[] = {{"BASE", U_BASE}, {"HANDLER", U_HANDLER}, {"HLD", U_HLD}, {"OUTFILE", U_OUTFILE}};
    for (size_t i = 0; i < sizeof uv / sizeof uv[0]; i++) {
        cell xt = vm_create_word(uv[i].n, strlen(uv[i].n), CK_DOUSER);
        vm_comma(uv[i].off * CELL);
        H_END(xt) = vm_here();
    }
    vm_define_constant("(HOLD-OFFSET)", U_CELLS * CELL);
    vm_define_constant("(PAD-OFFSET)", U_CELLS * CELL + U_HOLDSIZE);
    vm_define_constant("CELL", CELL);
    vm_define_constant("BL", ' ');
    vm_define_constant("TRUE", -1);
    vm_define_constant("FALSE", 0);
}
