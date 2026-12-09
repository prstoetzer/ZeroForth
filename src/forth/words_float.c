// SPDX-License-Identifier: MIT
//
// Floating-point word set (IEEE 754 double precision, separate stack).
#define _GNU_SOURCE
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "zf.h"

#define F1(name, expr)          \
    static void name(void) {    \
        FNEED(1);               \
        double x = FS(0);       \
        FS(0) = (expr);         \
    }

F1(w_floor, floor(x))
F1(w_fround, nearbyint(x))
F1(w_ftrunc, trunc(x))
F1(w_fexp, exp(x))
F1(w_fexpm1, expm1(x))
F1(w_fln, log(x))
F1(w_flnp1, log1p(x))
F1(w_flog, log10(x))
F1(w_falog, pow(10.0, x))
F1(w_fsin, sin(x))
F1(w_fcos, cos(x))
F1(w_ftan, tan(x))
F1(w_fasin, asin(x))
F1(w_facos, acos(x))
F1(w_fatan, atan(x))
F1(w_fsinh, sinh(x))
F1(w_fcosh, cosh(x))
F1(w_ftanh, tanh(x))
F1(w_fasinh, asinh(x))
F1(w_facosh, acosh(x))
F1(w_fatanh, atanh(x))
F1(w_fcbrt, cbrt(x))

static void w_fpow(void) {
    FNEED(2);
    FS(1) = pow(FS(1), FS(0));
    vm.fp--;
}
static void w_fatan2(void) {
    FNEED(2);
    FS(1) = atan2(FS(1), FS(0));
    vm.fp--;
}
static void w_fmod(void) {
    FNEED(2);
    FS(1) = fmod(FS(1), FS(0));
    vm.fp--;
}
static void w_fhypot(void) {
    FNEED(2);
    FS(1) = hypot(FS(1), FS(0));
    vm.fp--;
}
static void w_fsincos(void) {
    FNEED(1);
    double x = FS(0);
    FS(0) = sin(x);
    FPUSH(cos(x));
}
static void w_fpick(void) {
    NEED(1);
    cell u = DPOP();
    if (FDEPTH() <= u) THROW(-45);
    double v = FS(u);
    FPUSH(v);
}

#define FCMP2(name, expr)                \
    static void name(void) {             \
        FNEED(2);                        \
        double b = FPOP(), a = FPOP();   \
        DPUSH((expr) ? -1 : 0);          \
    }
#define FCMP1(name, expr)                \
    static void name(void) {             \
        FNEED(1);                        \
        double a = FPOP();               \
        DPUSH((expr) ? -1 : 0);          \
    }
FCMP2(w_feq, a == b)
FCMP2(w_fne, a != b)
FCMP2(w_fgt, a > b)
FCMP2(w_fle, a <= b)
FCMP2(w_fge, a >= b)
FCMP1(w_fzgt, a > 0.0)
FCMP1(w_fzne, a != 0.0)
FCMP1(w_fzle, a <= 0.0)
FCMP1(w_fzge, a >= 0.0)
FCMP1(w_fnan, a != a)
FCMP1(w_finf, isinf(a))

static void w_fapprox(void) {
    FNEED(3);
    double r3 = FPOP(), r2 = FPOP(), r1 = FPOP();
    bool f;
    if (r3 > 0)
        f = fabs(r1 - r2) < r3;
    else if (r3 == 0)
        f = memcmp(&r1, &r2, sizeof r1) == 0;
    else
        f = fabs(r1 - r2) < fabs(r3) * (fabs(r1) + fabs(r2));
    DPUSH(f ? -1 : 0);
}

static void w_floats(void) {
    NEED(1);
    DS(0) *= (cell)sizeof(double);
}
static void w_float_plus(void) {
    NEED(1);
    DS(0) += (cell)sizeof(double);
}
static void w_sfloats(void) {
    NEED(1);
    DS(0) *= 4;
}
static void w_sfloat_plus(void) {
    NEED(1);
    DS(0) += 4;
}
static void w_faligned(void) {
    NEED(1);
    DS(0) = ALIGN_UP(DS(0), 8);
}
static void w_sfaligned(void) {
    NEED(1);
    DS(0) = ALIGN_UP(DS(0), 4);
}
static void w_falign(void) {
    while ((ucell)vm.dp & 7) vm_ccomma(0);
}
static void w_sfalign(void) {
    while ((ucell)vm.dp & 3) vm_ccomma(0);
}

static void w_fconstant(void) {
    FNEED(1);
    double f = FPOP();
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    if (!n) THROW(-16);
    cell xt = vm_create_word(s, (size_t)n, CK_DOFCONST);
    if (!xt) return;
    cell c;
    memcpy(&c, &f, sizeof c);
    vm_comma(c);
}

static void w_fvalue(void) {
    FNEED(1);
    double f = FPOP();
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    if (!n) THROW(-16);
    cell xt = vm_create_word(s, (size_t)n, CK_DOFVALUE);
    if (!xt) return;
    cell c;
    memcpy(&c, &f, sizeof c);
    vm_comma(c);
}

static void w_fliteral(void) {
    FNEED(1);
    vm_compile_flit(FPOP());
}

static void w_to_float(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    double f;
    if (vm_to_float(a, (size_t)u, &f)) {
        FPUSH(f);
        DPUSH(-1);
    } else {
        DPUSH(0);
    }
}

// Significand digits of |r| rounded to `digits`, and the decimal exponent
// with the point to the left of the first digit.
static int sig_digits(double r, int digits, char *out, int *exp10) {
    if (digits < 1) digits = 1;
    if (digits > 17) digits = 17;
    r = fabs(r);
    if (r == 0.0) {
        memset(out, '0', (size_t)digits);
        out[digits] = 0;
        *exp10 = 1;
        return digits;
    }
    char buf[64];
    snprintf(buf, sizeof buf, "%.*e", digits - 1, r);
    int o = 0;
    char *p = buf;
    while (*p && *p != 'e') {
        if (*p >= '0' && *p <= '9') out[o++] = *p;
        p++;
    }
    out[o] = 0;
    *exp10 = (*p == 'e' ? atoi(p + 1) : 0) + 1;
    return o;
}

static void w_represent(void) {
    // ( c-addr u -- n flag1 flag2 ) ( F: r -- )
    NEED(2);
    FNEED(1);
    cell u = DPOP();
    char *a = (char *)DPOP();
    double r = FPOP();
    if (!isfinite(r)) {
        const char *t = isnan(r) ? "NAN" : "INF";
        for (cell i = 0; i < u; i++) a[i] = i < 3 ? t[i] : ' ';
        DPUSH(0);
        DPUSH(signbit(r) ? -1 : 0);
        DPUSH(0);
        return;
    }
    char dig[32];
    int e;
    cell n = u > 17 ? 17 : u;
    sig_digits(r, (int)(n ? n : 1), dig, &e);
    for (cell i = 0; i < u; i++) a[i] = i < n ? dig[i] : '0';
    DPUSH(r == 0.0 ? 0 : e);
    DPUSH(signbit(r) ? -1 : 0);
    DPUSH(-1);
}

static void type_s(const char *s) { zf_type(s, strlen(s)); }

static void fdot(double r) {
    char out[400];
    if (!isfinite(r)) {
        snprintf(out, sizeof out, "%s ", isnan(r) ? "NaN" : (r < 0 ? "-Inf" : "Inf"));
        type_s(out);
        return;
    }
    char dig[32];
    int e;
    int nd = sig_digits(r, (int)vm.precision, dig, &e);
    // Trim trailing zeros of the significand.
    while (nd > 1 && dig[nd - 1] == '0') nd--;
    int o = 0;
    if (signbit(r) && r != 0.0) out[o++] = '-';
    if (r == 0.0) {
        type_s(signbit(r) ? "-0. " : "0. ");
        return;
    }
    if (e > 300 || e < -300) {
        snprintf(out, sizeof out, "%.*g ", (int)vm.precision, r);
        type_s(out);
        return;
    }
    if (e <= 0) {
        out[o++] = '0';
        out[o++] = '.';
        for (int i = 0; i < -e; i++) out[o++] = '0';
        for (int i = 0; i < nd; i++) out[o++] = dig[i];
    } else {
        for (int i = 0; i < e; i++) out[o++] = i < nd ? dig[i] : '0';
        out[o++] = '.';
        for (int i = e; i < nd; i++) out[o++] = dig[i];
    }
    out[o++] = ' ';
    out[o] = 0;
    type_s(out);
}

static void w_fdot(void) {
    FNEED(1);
    fdot(FPOP());
}

static void fsci(double r, bool eng) {
    char out[96];
    if (!isfinite(r)) {
        fdot(r);
        return;
    }
    char dig[32];
    int e;
    int nd = sig_digits(r, (int)vm.precision, dig, &e);
    while (nd > 1 && dig[nd - 1] == '0') nd--;
    int o = 0;
    if (signbit(r) && r != 0.0) out[o++] = '-';
    int exp = r == 0.0 ? 0 : e - 1;  // exponent with one digit before the point
    int lead = 1;
    if (eng) {
        int m = ((exp % 3) + 3) % 3;
        exp -= m;
        lead = 1 + m;
    }
    for (int i = 0; i < lead; i++) out[o++] = i < nd ? dig[i] : '0';
    out[o++] = '.';
    for (int i = lead; i < nd; i++) out[o++] = dig[i];
    o += snprintf(out + o, sizeof out - (size_t)o, "E%d ", exp);
    out[o] = 0;
    type_s(out);
}

static void w_fsdot(void) {
    FNEED(1);
    fsci(FPOP(), false);
}
static void w_fedot(void) {
    FNEED(1);
    fsci(FPOP(), true);
}

static void w_fdot_s(void) {
    cell d = FDEPTH();
    zf_printf("<%ld> ", (long)d);
    for (cell i = 0; i < d; i++) fdot(vm.task->f0[i]);
}

static void w_precision(void) { DPUSH(vm.precision); }
static void w_set_precision(void) {
    NEED(1);
    cell p = DPOP();
    vm.precision = p < 1 ? 1 : p > 17 ? 17 : p;
}

static void w_dfstore(void) {
    NEED(1);
    FNEED(1);
    double f = FPOP();
    memcpy((void *)DPOP(), &f, sizeof f);
}
static void w_dffetch(void) {
    NEED(1);
    double f;
    memcpy(&f, (void *)DPOP(), sizeof f);
    FPUSH(f);
}

static void w_f_to_str(void) {
    // ( -- c-addr u ) ( F: r -- ) formats like F. into a transient buffer
    FNEED(1);
    static char buf[64];
    double r = FPOP();
    snprintf(buf, sizeof buf, "%.*g", (int)vm.precision, r);
    DPUSH(buf);
    DPUSH(strlen(buf));
}

static void w_fdot_r(void) {
    // ( n -- ) ( F: r -- ) fixed point with n decimals
    NEED(1);
    FNEED(1);
    cell n = DPOP();
    if (n < 0) n = 0;
    if (n > 30) n = 30;
    char buf[400];
    snprintf(buf, sizeof buf, "%.*f ", (int)n, FPOP());
    type_s(buf);
}

static const CWord float_words[] = {
    {"FLOOR", w_floor, 0},     {"FROUND", w_fround, 0},   {"FTRUNC", w_ftrunc, 0},   {"FEXP", w_fexp, 0},
    {"FEXPM1", w_fexpm1, 0},   {"FLN", w_fln, 0},         {"FLNP1", w_flnp1, 0},     {"FLOG", w_flog, 0},
    {"FALOG", w_falog, 0},     {"FSIN", w_fsin, 0},       {"FCOS", w_fcos, 0},       {"FTAN", w_ftan, 0},
    {"FASIN", w_fasin, 0},     {"FACOS", w_facos, 0},     {"FATAN", w_fatan, 0},     {"FSINH", w_fsinh, 0},
    {"FCOSH", w_fcosh, 0},     {"FTANH", w_ftanh, 0},     {"FASINH", w_fasinh, 0},   {"FACOSH", w_facosh, 0},
    {"FATANH", w_fatanh, 0},   {"FCBRT", w_fcbrt, 0},     {"F**", w_fpow, 0},        {"FATAN2", w_fatan2, 0},
    {"FMOD", w_fmod, 0},       {"FHYPOT", w_fhypot, 0},   {"FSINCOS", w_fsincos, 0}, {"FPICK", w_fpick, 0},
    {"F~", w_fapprox, 0},      {"F=", w_feq, 0},          {"F<>", w_fne, 0},         {"F>", w_fgt, 0},
    {"F<=", w_fle, 0},         {"F>=", w_fge, 0},         {"F0>", w_fzgt, 0},        {"F0<>", w_fzne, 0},
    {"F0<=", w_fzle, 0},       {"F0>=", w_fzge, 0},       {"FNAN?", w_fnan, 0},      {"FINF?", w_finf, 0},      {"FLOATS", w_floats, 0},   {"FLOAT+", w_float_plus, 0},
    {"SFLOATS", w_sfloats, 0}, {"SFLOAT+", w_sfloat_plus, 0}, {"DFLOATS", w_floats, 0},
    {"DFLOAT+", w_float_plus, 0}, {"FALIGNED", w_faligned, 0}, {"DFALIGNED", w_faligned, 0},
    {"SFALIGNED", w_sfaligned, 0}, {"FALIGN", w_falign, 0}, {"DFALIGN", w_falign, 0},
    {"SFALIGN", w_sfalign, 0}, {"FCONSTANT", w_fconstant, 0}, {"FVALUE", w_fvalue, 0},
    {"FLITERAL", w_fliteral, HF_IMMEDIATE | HF_COMPONLY}, {">FLOAT", w_to_float, 0},
    {"REPRESENT", w_represent, 0}, {"F.", w_fdot, 0},    {"FS.", w_fsdot, 0},       {"FE.", w_fedot, 0},
    {"F.S", w_fdot_s, 0},      {"PRECISION", w_precision, 0}, {"SET-PRECISION", w_set_precision, 0},
    {"DF!", w_dfstore, 0},     {"DF@", w_dffetch, 0},     {"F>STR", w_f_to_str, 0},  {"F.R", w_fdot_r, 0},
};

void words_float_init(void) { VM_REGISTER(float_words); }
