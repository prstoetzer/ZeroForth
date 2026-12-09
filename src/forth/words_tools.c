// SPDX-License-Identifier: MIT
//
// Programming tools: .S DUMP SEE WORDS HELP APROPOS N>R NR>.
#define _GNU_SOURCE
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "zf.h"

static int con_cols(void) {
    int c = 80, r = 24;
    if (zf_con && zf_con->size) zf_con->size(&c, &r);
    if (vm.task->user[U_OUTFILE]) c = 100;
    return c < 20 ? 20 : c;
}

static int cur_col(void) {
    int x = 0, y = 0;
    if (vm.task->user[U_OUTFILE]) return 0;
    if (zf_con && zf_con->get_xy) zf_con->get_xy(&x, &y);
    return x;
}

// Prints a token, wrapping first if it would run past the right edge.
static void wrap_type(const char *s, size_t n, int indent) {
    int cols = con_cols();
    int x = cur_col();
    if (x > indent && x + (int)n + 1 > cols) {
        zf_cr();
        zf_spaces(indent);
    }
    zf_type(s, n);
    zf_emit(' ');
}

static void wrap_puts(const char *s, int indent) { wrap_type(s, strlen(s), indent); }

static void print_num(cell n) {
    char b[80];
    zf_format(b, sizeof b, n, (int)vm.task->user[U_BASE], false);
    zf_puts(b);
}

// ---------------------------------------------------------------- .S DUMP
static void w_dot_s(void) {
    cell d = DDEPTH();
    zf_printf("<%ld> ", (long)d);
    cell from = d > 64 ? d - 64 : 0;
    if (from) zf_puts("... ");
    for (cell i = from; i < d; i++) {
        char b[80];
        zf_format(b, sizeof b, vm.task->s0[i], (int)vm.task->user[U_BASE], false);
        wrap_puts(b, 0);
    }
}

static void w_dump(void) {
    NEED(2);
    cell u = DPOP();
    unsigned char *a = (unsigned char *)DPOP();
    int per = con_cols() >= 74 ? 16 : 8;
    zf_fresh_line();
    for (cell off = 0; off < u; off += per) {
        zf_printf("%012lX ", (unsigned long)(a + off));
        for (int i = 0; i < per; i++) {
            if (off + i < u)
                zf_printf("%02X ", a[off + i]);
            else
                zf_puts("   ");
        }
        for (int i = 0; i < per && off + i < u; i++) {
            unsigned char c = a[off + i];
            zf_emit(c >= 32 && c < 127 ? c : '.');
        }
        zf_cr();
        if (vm.irq) {
            vm.irq = 0;
            THROW(-28);
        }
    }
}

static void w_n_to_r(void) {
    NEED(1);
    cell n = DPOP();
    NEED(n);
    for (cell i = n - 1; i >= 0; i--) *++vm.rp = DS(i);
    *++vm.rp = n;
    DDROP(n);
}

static void w_n_r_from(void) {
    cell n = *vm.rp--;
    for (cell i = n - 1; i >= 0; i--) DPUSH(vm.rp[-i]);
    vm.rp -= n;
    DPUSH(n);
}

// ---------------------------------------------------------------- WORDS
static bool name_contains(cell nt, const char *pat, size_t plen) {
    size_t n = (size_t)H_NAMELEN(nt);
    if (plen == 0) return true;
    const char *s = H_NAME(nt);
    for (size_t i = 0; i + plen <= n; i++)
        if (vm_strnicmp(s + i, pat, plen) == 0) return true;
    return false;
}

static void words_matching(const char *pat, size_t plen) {
    cell wid = vm.norder ? vm.order[0] : vm.forth_wid;
    long count = 0;
    zf_fresh_line();
    for (cell nt = *(cell *)wid; nt; nt = H_LINK(nt)) {
        if (H_FLAGS(nt) & HF_HIDDEN) continue;
        if (!name_contains(nt, pat, plen)) continue;
        wrap_type(H_NAME(nt), (size_t)H_NAMELEN(nt), 0);
        count++;
        if (vm.irq) {
            vm.irq = 0;
            THROW(-28);
        }
    }
    zf_cr();
    zf_printf(count == 1 ? "%ld word" : "%ld words", count);
}

static void w_words(void) { words_matching("", 0); }

static void w_words_like(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    words_matching(s, (size_t)n);
}

// ---------------------------------------------------------------- SEE
typedef struct {
    cell *pos;
    cell *target;
    bool cond;
    int kind;  // 0 if, 1 else, 2 ahead, 3 while, 4 until, 5 again, 6 repeat, 7 quotation
} Br;

static void print_xt_name(cell xt, int indent) {
    if (vm_is_xt(xt) && H_NAMELEN(xt) > 0) {
        char buf[ZF_NAME_MAX + 1];
        snprintf(buf, sizeof buf, "%.*s", H_NAMELEN(xt), H_NAME(xt));
        wrap_puts(buf, indent);
    } else if (vm_is_xt(xt)) {
        char buf[40];
        snprintf(buf, sizeof buf, "<noname %lX>", (unsigned long)xt);
        wrap_puts(buf, indent);
    } else {
        char buf[40];
        snprintf(buf, sizeof buf, "<%lX>", (unsigned long)xt);
        wrap_puts(buf, indent);
    }
}

static void newline_indent(int indent) {
    zf_cr();
    zf_spaces(indent);
}

static void decompile(cell *start, cell *end, int base_indent);

static bool is_quotation(cell *p, cell *target, cell *qxt_out) {
    // [: emits (BRANCH) orig, a five-cell header, then the body; ;] emits LIT xt.
    cell *xtp = p + 2 + 5;
    if (xtp >= target) return false;
    cell xt = (cell)xtp;
    if (XT_CODE(xt) != (cell)vm.code_addr[CK_DOCOL]) return false;
    if (target[0] != vm.xt_lit || target[1] != xt) return false;
    *qxt_out = xt;
    return true;
}

static void decompile(cell *start, cell *end, int base_indent) {
    Br brs[512];
    int nbr = 0;
    // Pass 1: collect branches.
    for (cell *ip = start; ip < end;) {
        cell x = *ip++;
        if (x == vm.xt_lit || x == vm.xt_flit || x == vm.xt_lfetch || x == vm.xt_lstore || x == vm.xt_lplusstore) {
            ip++;
        } else if (x == vm.xt_2lit || x == vm.xt_locals) {
            ip += 2;
        } else if (x == vm.xt_slit) {
            cell n = *ip++;
            ip = (cell *)((char *)ip + ALIGN_UP(n, CELL));
        } else if (x == vm.xt_clit) {
            cell n = *(unsigned char *)ip + 1;
            ip = (cell *)((char *)ip + ALIGN_UP(n, CELL));
        } else if (x == vm.xt_do || x == vm.xt_qdo || x == vm.xt_loop || x == vm.xt_ploop) {
            ip++;
        } else if (x == vm.xt_branch || x == vm.xt_qbranch) {
            if (nbr < 512) {
                brs[nbr].pos = ip - 1;
                brs[nbr].target = (cell *)*ip;
                brs[nbr].cond = x == vm.xt_qbranch;
                brs[nbr].kind = -1;
                nbr++;
            }
            cell q;
            if (x == vm.xt_branch && (cell *)*ip > ip && is_quotation(ip - 1, (cell *)*ip, &q)) {
                brs[nbr - 1].kind = 7;
                ip = (cell *)*ip + 2;
                continue;
            }
            ip++;
        } else if (x == vm.xt_does) {
            // the DOES> part is decompiled inline
        }
    }
    // Classify.
    for (int i = 0; i < nbr; i++) {
        Br *b = &brs[i];
        if (b->kind == 7) continue;
        if (b->target <= b->pos) {
            if (b->kind != 6) b->kind = b->cond ? 4 : 5;  // 6: a WHILE before it made it REPEAT
            continue;
        }
        if (b->cond) {
            b->kind = 0;
            // WHILE: the instruction before the target is a backward branch.
            for (int j = 0; j < nbr; j++)
                if (!brs[j].cond && brs[j].pos == b->target - 2 && brs[j].target <= brs[j].pos) {
                    b->kind = 3;
                    brs[j].kind = 6;
                }
        } else {
            b->kind = 2;
            for (int j = 0; j < nbr; j++)
                if (brs[j].cond && brs[j].target == b->pos + 2 && brs[j].target > brs[j].pos) b->kind = 1;
        }
    }
    // Pass 2: print.
    int indent = base_indent;
    for (cell *ip = start; ip < end;) {
        // THEN / BEGIN labels at this position.
        for (int i = 0; i < nbr; i++) {
            Br *b = &brs[i];
            if (b->target != ip) continue;
            if (b->kind == 0 || b->kind == 2 || b->kind == 1) {
                // IF whose ELSE immediately precedes this point is closed by ELSE.
                bool closed_by_else = false;
                if (b->kind == 0)
                    for (int j = 0; j < nbr; j++)
                        if (brs[j].kind == 1 && brs[j].pos + 2 == ip) closed_by_else = true;
                if (!closed_by_else) {
                    indent -= 2;
                    if (indent < base_indent) indent = base_indent;
                    newline_indent(indent);
                    wrap_puts("THEN", indent);
                }
            }
        }
        bool begin_here = false;
        for (int i = 0; i < nbr; i++)
            if ((brs[i].kind == 4 || brs[i].kind == 5 || brs[i].kind == 6) && brs[i].target == ip) begin_here = true;
        if (begin_here) {
            newline_indent(indent);
            wrap_puts("BEGIN", indent);
            indent += 2;
        }
        cell x = *ip++;
        if (x == vm.xt_lit) {
            cell v = *ip++;
            if (vm_is_xt(v) && H_NAMELEN(v) > 0 && v > 4096) {
                char buf[ZF_NAME_MAX + 8];
                snprintf(buf, sizeof buf, "['] %.*s", H_NAMELEN(v), H_NAME(v));
                wrap_puts(buf, indent);
            } else {
                char b[80];
                zf_format(b, sizeof b, v, (int)vm.task->user[U_BASE], false);
                wrap_puts(b, indent);
            }
        } else if (x == vm.xt_2lit) {
            char b[80];
            zf_format(b, sizeof b, ip[0], (int)vm.task->user[U_BASE], false);
            wrap_puts(b, indent);
            zf_format(b, sizeof b, ip[1], (int)vm.task->user[U_BASE], false);
            wrap_puts(b, indent);
            ip += 2;
        } else if (x == vm.xt_flit) {
            double f;
            memcpy(&f, ip++, sizeof f);
            char b[64];
            snprintf(b, sizeof b, "%.17gE0", f);
            if (strchr(b, 'e')) snprintf(b, sizeof b, "%.17g", f);
            for (char *c = b; *c; c++) *c = (char)toupper((unsigned char)*c);
            wrap_puts(b, indent);
        } else if (x == vm.xt_slit) {
            cell n = *ip++;
            char *s = (char *)ip;
            ip = (cell *)((char *)ip + ALIGN_UP(n, CELL));
            const char *pre = "S\"";
            if (ip < end && *ip == vm.xt_type) {
                pre = ".\"";
                ip++;
            } else if (ip < end && *ip == vm.xt_abort_quote_rt) {
                pre = "ABORT\"";
                ip++;
            }
            char buf[300];
            snprintf(buf, sizeof buf, "%s %.*s\"", pre, (int)(n > 250 ? 250 : n), s);
            wrap_puts(buf, indent);
        } else if (x == vm.xt_clit) {
            unsigned char *s = (unsigned char *)ip;
            cell n = s[0] + 1;
            ip = (cell *)((char *)ip + ALIGN_UP(n, CELL));
            char buf[300];
            snprintf(buf, sizeof buf, "C\" %.*s\"", s[0], s + 1);
            wrap_puts(buf, indent);
        } else if (x == vm.xt_branch || x == vm.xt_qbranch) {
            Br *b = NULL;
            for (int i = 0; i < nbr; i++)
                if (brs[i].pos == ip - 1) b = &brs[i];
            cell *t = (cell *)*ip++;
            int kind = b ? b->kind : (x == vm.xt_branch ? 2 : 0);
            switch (kind) {
                case 0:
                    wrap_puts("IF", indent);
                    indent += 2;
                    newline_indent(indent);
                    break;
                case 1:
                    indent -= 2;
                    newline_indent(indent);
                    wrap_puts("ELSE", indent);
                    indent += 2;
                    newline_indent(indent);
                    break;
                case 2:
                    wrap_puts("AHEAD", indent);
                    indent += 2;
                    break;
                case 3:
                    newline_indent(indent - 2);
                    wrap_puts("WHILE", indent);
                    newline_indent(indent);
                    break;
                case 4:
                    indent -= 2;
                    newline_indent(indent);
                    wrap_puts("UNTIL", indent);
                    break;
                case 5:
                    indent -= 2;
                    newline_indent(indent);
                    wrap_puts("AGAIN", indent);
                    break;
                case 6:
                    indent -= 2;
                    newline_indent(indent);
                    wrap_puts("REPEAT", indent);
                    break;
                case 7: {
                    cell qxt = (cell)(ip - 1 + 1 + 5);
                    wrap_puts("[:", indent);
                    decompile(XT_BODY(qxt), t - 1, indent + 2);
                    wrap_puts(";]", indent);
                    ip = t + 2;
                    break;
                }
            }
            (void)t;
        } else if (x == vm.xt_do || x == vm.xt_qdo) {
            ip++;
            wrap_puts(x == vm.xt_do ? "DO" : "?DO", indent);
            indent += 2;
            newline_indent(indent);
        } else if (x == vm.xt_loop || x == vm.xt_ploop) {
            ip++;
            indent -= 2;
            newline_indent(indent);
            wrap_puts(x == vm.xt_loop ? "LOOP" : "+LOOP", indent);
        } else if (x == vm.xt_locals) {
            cell ni = ip[0], nu = ip[1];
            ip += 2;
            wrap_puts("{:", indent);
            for (cell i = 0; i < ni + nu; i++) {
                if (i == ni) wrap_puts("|", indent);
                char b[16];
                snprintf(b, sizeof b, "L%ld", (long)i);
                wrap_puts(b, indent);
            }
            wrap_puts(":}", indent);
        } else if (x == vm.xt_lfetch || x == vm.xt_lstore || x == vm.xt_lplusstore) {
            cell i = *ip++;
            char b[24];
            snprintf(b, sizeof b, "%sL%ld", x == vm.xt_lfetch ? "" : x == vm.xt_lstore ? "TO " : "+TO ", (long)i);
            wrap_puts(b, indent);
        } else if (x == vm.xt_unlocals) {
            // implicit
        } else if (x == vm.xt_does) {
            indent = base_indent;
            newline_indent(indent);
            wrap_puts("DOES>", indent);
        } else if (x == vm.xt_exit) {
            if (ip >= end) {
                wrap_puts(";", indent);
            } else {
                wrap_puts("EXIT", indent);
            }
        } else {
            print_xt_name(x, indent);
        }
        if (vm.irq) {
            vm.irq = 0;
            vm.throw_code = -28;
            return;
        }
    }
}

static void see_xt(cell xt) {
    if (!vm_is_xt(xt)) {
        zf_printf("%lX is not an execution token", (unsigned long)xt);
        return;
    }
    char name[ZF_NAME_MAX + 1];
    snprintf(name, sizeof name, "%.*s", H_NAMELEN(xt), H_NAME(xt));
    if (!name[0]) snprintf(name, sizeof name, "<noname>");
    int kind = vm_code_kind(xt);
    cell *body = XT_BODY(xt);
    char b[80];
    switch (kind) {
        case CK_DOCOL: {
            zf_printf(": %s ", name);
            cell *end = H_END(xt) ? (cell *)H_END(xt) : body + 64;
            decompile(body, end, 2);
            break;
        }
        case CK_DOCONST:
            zf_format(b, sizeof b, body[0], (int)vm.task->user[U_BASE], false);
            zf_printf("%s CONSTANT %s", b, name);
            break;
        case CK_DOVALUE:
            zf_format(b, sizeof b, body[0], (int)vm.task->user[U_BASE], false);
            zf_printf("%s VALUE %s", b, name);
            break;
        case CK_DO2CONST:
        case CK_DO2VALUE:
            zf_printf("%ld %ld %s %s", (long)body[1], (long)body[0], kind == CK_DO2CONST ? "2CONSTANT" : "2VALUE",
                      name);
            break;
        case CK_DOFCONST:
        case CK_DOFVALUE: {
            double f;
            memcpy(&f, body, sizeof f);
            zf_printf("%.17gE0 %s %s", f, kind == CK_DOFCONST ? "FCONSTANT" : "FVALUE", name);
            break;
        }
        case CK_DOCREATE:
            zf_printf("CREATE %s  \\ body at %lX: ", name, (unsigned long)body);
            for (int i = 0; i < 4; i++) {
                print_num(body[i]);
                zf_emit(' ');
            }
            break;
        case CK_DODOES: {
            zf_printf("CREATE %s  \\ body at %lX", name, (unsigned long)body);
            zf_cr();
            cell *does = (cell *)XT_DATA(xt);
            cell def = vm_xt_to_name((cell)does);
            cell *end = def && H_END(def) ? (cell *)H_END(def) : does + 32;
            zf_puts("DOES> ");
            decompile(does, end, 2);
            break;
        }
        case CK_DODEFER: {
            cell target = body[0];
            zf_printf("DEFER %s  IS ", name);
            print_xt_name(target, 0);
            break;
        }
        case CK_DOCFUNC:
            zf_printf("%s is built in (C)", name);
            break;
        case CK_DOUSER:
            zf_printf("USER %s  \\ offset %ld", name, (long)body[0]);
            break;
        case CK_DOFIELD:
            zf_printf("%ld +FIELD %s", (long)body[0], name);
            break;
        default:
            zf_printf("%s is a primitive", name);
            break;
    }
    int fl = H_FLAGS(xt);
    if (fl & HF_IMMEDIATE) zf_puts(" IMMEDIATE");
    if (fl & HF_COMPONLY) zf_puts(" COMPILE-ONLY");
    int file = H_FILE(xt);
    if (file > 0 && strcmp(vm_file_name(file), "kernel.fs") != 0) {
        zf_cr();
        zf_printf("\\ %s:%d", zf_short_path(vm_file_name(file)), H_LINE(xt));
    }
}

static void w_see(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    if (n == 0) THROW(-16);
    cell xt = vm_find(s, (size_t)n);
    if (!xt) THROW(-13);
    zf_fresh_line();
    see_xt(xt);
}

static void w_xt_see(void) {
    NEED(1);
    zf_fresh_line();
    see_xt(DPOP());
}

// ---------------------------------------------------------------- HELP / APROPOS
// Glossary format: an entry starts with a line whose first character is not
// a space: "NAME ( stack ) word-set"; indented lines that follow describe it.
// Lines indented by four or more spaces are examples, shown as they are.
// Lines starting with %% are comments.
static bool entry_start(const char *p, const char *end) {
    if (p >= end || *p == ' ' || *p == '\n') return false;
    return !(p[0] == '%' && p + 1 < end && p[1] == '%');
}

static const char *entry_next(const char *p, const char *end) {
    while (p < end) {
        const char *nl = memchr(p, '\n', (size_t)(end - p));
        p = nl ? nl + 1 : end;
        if (entry_start(p, end)) return p;
    }
    return end;
}

static const char *glossary_first(const char *g, const char *end) {
    return entry_start(g, end) ? g : entry_next(g, end);
}

static size_t token_len(const char *p, const char *end) {
    size_t n = 0;
    while (p + n < end && p[n] != ' ' && p[n] != '\n') n++;
    return n;
}

static void print_entry(const char *p, const char *end) {
    const char *e = entry_next(p, end);
    int cols = con_cols();
    // First line: name and stack effect, highlighted.
    const char *nl = memchr(p, '\n', (size_t)(e - p));
    if (!nl) nl = e;
    bool color = zf_con && zf_con->color && !vm.task->user[U_OUTFILE];
    zf_fresh_line();
    if (color) zf_con->color(0xffd75f, -1);
    zf_type(p, (size_t)(nl - p));
    if (color) zf_con->color(-2, -1);
    zf_cr();
    // Description, re-wrapped to the console width; examples verbatim.
    const char *q = nl < e ? nl + 1 : e;
    int x = 0;
    bool blank = false;
    while (q < e) {
        const char *le = memchr(q, '\n', (size_t)(e - q));
        if (!le) le = e;
        size_t indent = 0;
        while (q + indent < le && q[indent] == ' ') indent++;
        if (q + indent == le) {
            blank = true;
        } else if (indent >= 4) {
            if (x) zf_cr();
            x = 0;
            if (color) zf_con->color(0x87d7ff, -1);
            zf_type(q + 2, (size_t)(le - q - 2));
            if (color) zf_con->color(-2, -1);
            zf_cr();
            blank = false;
        } else {
            if (blank && x) {
                zf_cr();
                x = 0;
            }
            blank = false;
            const char *w0 = q + indent;
            while (w0 < le) {
                while (w0 < le && *w0 == ' ') w0++;
                size_t w = 0;
                while (w0 + w < le && w0[w] != ' ') w++;
                if (!w) break;
                if (x > 0 && x + (int)w + 1 >= cols) {
                    zf_cr();
                    x = 0;
                }
                if (x > 0) {
                    zf_emit(' ');
                    x++;
                }
                zf_type(w0, w);
                x += (int)w;
                w0 += w;
            }
        }
        q = le < e ? le + 1 : e;
    }
    if (x) zf_cr();
}

static const char *glossary_find(const char *s, size_t n, const char **endp) {
    size_t glen;
    const char *g = zf_glossary(&glen);
    if (!g) return NULL;
    const char *end = g + glen;
    *endp = end;
    for (const char *p = glossary_first(g, end); p < end; p = entry_next(p, end)) {
        size_t t = token_len(p, end);
        if (t == n && vm_strnicmp(p, s, n) == 0) return p;
    }
    return NULL;
}

// ( c-addr u -- flag ) does the glossary describe this word?
static void w_glossary_q(void) {
    NEED(2);
    cell u = DPOP();
    const char *a = (const char *)DPOP();
    const char *end;
    DPUSH(glossary_find(a, (size_t)u, &end) ? -1 : 0);
}

static bool help_on(const char *s, size_t n) {
    const char *end;
    const char *p = glossary_find(s, n, &end);
    if (!p) return false;
    print_entry(p, end);
    return true;
}

static void w_help(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    if (n == 0) {
        const char *t = zf_help_text();
        if (zf_is_lcd()) {
            zf_show_text("ZeroForth help", t);
        } else {
            for (const char *p = t; *p;) {
                const char *nl = strchr(p, '\n');
                size_t k = nl ? (size_t)(nl - p) : strlen(p);
                zf_type(p, k);
                zf_cr();
                p = nl ? nl + 1 : p + k;
            }
        }
        return;
    }
    if (help_on(s, (size_t)n)) return;
    cell xt = vm_find(s, (size_t)n);
    if (xt) {
        zf_printf("%.*s: no glossary entry. ", (int)n, s);
        int file = H_FILE(xt);
        if (file > 0 && strcmp(vm_file_name(file), "kernel.fs"))
            zf_printf("Defined in %s:%d. ", zf_short_path(vm_file_name(file)), H_LINE(xt));
        zf_puts("Try SEE ");
        zf_type(s, (size_t)n);
        zf_cr();
    } else {
        zf_printf("%.*s is not defined and has no glossary entry", (int)n, s);
        zf_cr();
    }
}

static void w_apropos(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    if (n == 0) THROW(-16);
    size_t glen;
    const char *g = zf_glossary(&glen);
    if (!g) return;
    const char *end = g + glen;
    const char *p = glossary_first(g, end);
    int found = 0;
    zf_fresh_line();
    int cols = con_cols();
    while (p < end) {
        const char *e = entry_next(p, end);
        bool hit = false;
        for (const char *q = p; q + n <= e; q++)
            if (vm_strnicmp(q, s, (size_t)n) == 0) {
                hit = true;
                break;
            }
        if (hit) {
            const char *nl = memchr(p, '\n', (size_t)(e - p));
            size_t len = nl ? (size_t)(nl - p) : (size_t)(e - p);
            if ((int)len > cols - 1) len = (size_t)cols - 1;
            zf_type(p, len);
            zf_cr();
            found++;
        }
        p = e;
        if (vm.irq) {
            vm.irq = 0;
            THROW(-28);
        }
    }
    zf_printf(found == 1 ? "%d entry" : "%d entries", found);
}

static const CWord tools_words[] = {
    {".S", w_dot_s, 0},
    {"DUMP", w_dump, 0},
    {"N>R", w_n_to_r, HF_COMPONLY},
    {"NR>", w_n_r_from, HF_COMPONLY},
    {"WORDS", w_words, 0},
    {"WORDS-LIKE", w_words_like, 0},
    {"SEE", w_see, 0},
    {"XT-SEE", w_xt_see, 0},
    {"HELP", w_help, 0},
    {"APROPOS", w_apropos, 0},
    {"(GLOSSARY?)", w_glossary_q, 0},
};

void words_tools_init(void) { VM_REGISTER(tools_words); }
