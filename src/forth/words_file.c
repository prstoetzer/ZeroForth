// SPDX-License-Identifier: MIT
//
// File access word set plus pipes, directories and file-system helpers.
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "zf.h"

enum { FAM_RO = 1, FAM_WO = 2, FAM_RW = 3, FAM_BIN = 4 };

// Pipes need pclose(); remember which FILE*s came from popen().
#define MAX_PIPES 32
static FILE *pipes[MAX_PIPES];

static bool is_pipe(FILE *f) {
    for (int i = 0; i < MAX_PIPES; i++)
        if (pipes[i] == f) return true;
    return false;
}

static char *path_arg(cell a, cell u) {
    char *p = vm_cstr((const char *)a, u);
    if (!p) return NULL;
    if (p[0] == '~' && (p[1] == '/' || p[1] == 0)) {
        const char *h = getenv("HOME");
        if (h) {
            char *q = malloc(strlen(h) + strlen(p) + 1);
            if (q) {
                strcpy(q, h);
                strcat(q, p + 1);
                free(p);
                p = q;
            }
        }
    }
    return p;
}

static void set_detail(const char *name) { snprintf(zf_err_detail, sizeof zf_err_detail, "%s", name); }

static FILE *open_fam(const char *path, cell fam, bool create, int *err) {
    int f = (int)(fam & 3);
    int flags = f == FAM_RO ? O_RDONLY : f == FAM_WO ? O_WRONLY : O_RDWR;
    if (create) flags |= O_CREAT | O_TRUNC;
    int fd = open(path, flags | O_CLOEXEC, 0644);
    if (fd < 0) {
        *err = errno;
        return NULL;
    }
    const char *mode = f == FAM_RO ? "r" : f == FAM_WO ? "w" : "r+";
    FILE *fp = fdopen(fd, mode);
    if (!fp) {
        *err = errno;
        close(fd);
    }
    return fp;
}

static void w_ro(void) { DPUSH(FAM_RO); }
static void w_wo(void) { DPUSH(FAM_WO); }
static void w_rw(void) { DPUSH(FAM_RW); }
static void w_bin(void) {
    NEED(1);
    DS(0) |= FAM_BIN;
}

static void open_common(bool create) {
    NEED(3);
    cell fam = DPOP();
    cell u = DPOP();
    cell a = DPOP();
    char *p = path_arg(a, u);
    if (!p) {
        DPUSH(0);
        DPUSH(-59);
        return;
    }
    int err = 0;
    FILE *f = open_fam(p, fam, create, &err);
    if (!f) set_detail(p);
    free(p);
    DPUSH(f);
    DPUSH(f ? 0 : IOR(err));
}

static void w_open_file(void) { open_common(false); }
static void w_create_file(void) { open_common(true); }

static void w_close_file(void) {
    NEED(1);
    FILE *f = (FILE *)DPOP();
    if (!f) {
        DPUSH(IOR(EBADF));
        return;
    }
    if (is_pipe(f)) {
        for (int i = 0; i < MAX_PIPES; i++)
            if (pipes[i] == f) pipes[i] = NULL;
        pclose(f);
        DPUSH(0);
        return;
    }
    DPUSH(fclose(f) == 0 ? 0 : IOR(errno));
}

static void w_read_file(void) {
    NEED(3);
    FILE *f = (FILE *)DPOP();
    cell u = DPOP();
    char *a = (char *)DPOP();
    if (u <= 0) {
        DPUSH(0);
        DPUSH(0);
        return;
    }
    size_t n = fread(a, 1, (size_t)u, f);
    DPUSH((cell)n);
    DPUSH(ferror(f) ? IOR(errno ? errno : EIO) : 0);
    clearerr(f);
}

static void w_read_line(void) {
    // ( c-addr u1 fileid -- u2 flag ior )
    NEED(3);
    FILE *f = (FILE *)DPOP();
    cell u = DPOP();
    char *a = (char *)DPOP();
    cell n = 0;
    int c = EOF;
    bool got = false;
    if (u <= 0) {
        // A zero-length buffer reads nothing but still reports end of file.
        c = fgetc(f);
        if (c != EOF) ungetc(c, f);
        DPUSH(0);
        DPUSH(c != EOF ? -1 : 0);
        DPUSH(0);
        return;
    }
    while (n < u && (c = fgetc(f)) != EOF) {
        got = true;
        if (c == '\n') break;
        if (c == '\r') {
            int d = fgetc(f);
            if (d != '\n' && d != EOF) ungetc(d, f);
            c = '\n';
            break;
        }
        a[n++] = (char)c;
    }
    if (ferror(f)) {
        clearerr(f);
        DPUSH(n);
        DPUSH(0);
        DPUSH(IOR(EIO));
        return;
    }
    // Serial ports and sockets report end of file on a timeout; clear it so
    // the next read waits for more data instead of giving up at once.
    if (feof(f)) clearerr(f);
    DPUSH(n);
    DPUSH(got ? -1 : 0);
    DPUSH(0);
}

static void w_write_file(void) {
    NEED(3);
    FILE *f = (FILE *)DPOP();
    cell u = DPOP();
    char *a = (char *)DPOP();
    size_t n = u > 0 ? fwrite(a, 1, (size_t)u, f) : 0;
    DPUSH(n == (size_t)(u > 0 ? u : 0) ? 0 : IOR(errno ? errno : EIO));
}

static void w_write_line(void) {
    NEED(3);
    FILE *f = (FILE *)DPOP();
    cell u = DPOP();
    char *a = (char *)DPOP();
    size_t n = u > 0 ? fwrite(a, 1, (size_t)u, f) : 0;
    int ok = n == (size_t)(u > 0 ? u : 0) && fputc('\n', f) != EOF;
    DPUSH(ok ? 0 : IOR(errno ? errno : EIO));
}

static void w_emit_file(void) {
    NEED(2);
    FILE *f = (FILE *)DPOP();
    int c = (int)DPOP();
    DPUSH(fputc(c, f) == EOF ? IOR(errno ? errno : EIO) : 0);
}

static void w_key_file(void) {
    NEED(1);
    FILE *f = (FILE *)DS(0);
    int c = fgetc(f);
    DS(0) = c;
}

static void w_file_position(void) {
    NEED(1);
    FILE *f = (FILE *)DPOP();
    off_t p = ftello(f);
    DPUSH(p < 0 ? 0 : p);
    DPUSH(0);
    DPUSH(p < 0 ? IOR(errno) : 0);
}

static void w_reposition_file(void) {
    NEED(3);
    FILE *f = (FILE *)DPOP();
    cell hi = DPOP();
    cell lo = DPOP();
    (void)hi;
    DPUSH(fseeko(f, (off_t)lo, SEEK_SET) == 0 ? 0 : IOR(errno));
}

static void w_file_size(void) {
    NEED(1);
    FILE *f = (FILE *)DPOP();
    struct stat st;
    fflush(f);
    if (fstat(fileno(f), &st) != 0) {
        DPUSH(0);
        DPUSH(0);
        DPUSH(IOR(errno));
        return;
    }
    DPUSH(st.st_size);
    DPUSH(0);
    DPUSH(0);
}

static void w_resize_file(void) {
    NEED(3);
    FILE *f = (FILE *)DPOP();
    cell hi = DPOP();
    cell lo = DPOP();
    (void)hi;
    fflush(f);
    DPUSH(ftruncate(fileno(f), (off_t)lo) == 0 ? 0 : IOR(errno));
}

static void w_delete_file(void) {
    NEED(2);
    cell u = DPOP();
    cell a = DPOP();
    char *p = path_arg(a, u);
    int r = p ? unlink(p) : -1;
    free(p);
    DPUSH(r == 0 ? 0 : IOR(errno));
}

static void w_rename_file(void) {
    NEED(4);
    cell u2 = DPOP();
    cell a2 = DPOP();
    cell u1 = DPOP();
    cell a1 = DPOP();
    char *p1 = path_arg(a1, u1), *p2 = path_arg(a2, u2);
    int r = (p1 && p2) ? rename(p1, p2) : -1;
    free(p1);
    free(p2);
    DPUSH(r == 0 ? 0 : IOR(errno));
}

static void w_file_status(void) {
    NEED(2);
    cell u = DPOP();
    cell a = DPOP();
    char *p = path_arg(a, u);
    struct stat st;
    int r = p ? stat(p, &st) : -1;
    free(p);
    DPUSH(r == 0 ? (cell)st.st_mode : 0);
    DPUSH(r == 0 ? 0 : IOR(errno));
}

static void w_flush_file(void) {
    NEED(1);
    FILE *f = (FILE *)DPOP();
    DPUSH(fflush(f) == 0 ? 0 : IOR(errno));
}

static void w_stdin(void) { DPUSH(stdin); }
static void w_stdout(void) { DPUSH(stdout); }
static void w_stderr(void) { DPUSH(stderr); }

static void w_file_exists(void) {
    NEED(2);
    cell u = DPOP();
    cell a = DPOP();
    char *p = path_arg(a, u);
    DPUSH(p && access(p, F_OK) == 0 ? -1 : 0);
    free(p);
}

static void w_slurp_file(void) {
    // ( c-addr u -- c-addr2 u2 ) ALLOCATEd contents; THROWs on error.
    NEED(2);
    cell u = DPOP();
    cell a = DPOP();
    char *p = path_arg(a, u);
    if (!p) THROW(-59);
    FILE *f = fopen(p, "rb");
    if (!f) {
        set_detail(p);
        free(p);
        THROW(-38);
    }
    free(p);
    size_t cap = 4096, n = 0;
    char *buf = malloc(cap);
    for (;;) {
        if (n == cap) {
            cap *= 2;
            char *nb = realloc(buf, cap);
            if (!nb) {
                free(buf);
                fclose(f);
                THROW(-59);
            }
            buf = nb;
        }
        size_t k = fread(buf + n, 1, cap - n, f);
        if (!k) break;
        n += k;
    }
    fclose(f);
    DPUSH(buf);
    DPUSH(n);
}

// Readiness for sockets, pipes and serial ports.
static void w_file_ready(void) {
    NEED(1);
    FILE *f = (FILE *)DS(0);
    struct pollfd p = {fileno(f), POLLIN, 0};
    DS(0) = poll(&p, 1, 0) > 0 ? -1 : 0;
}

static void w_read_available(void) {
    // ( c-addr u fileid -- u2 ior ) never blocks
    NEED(3);
    FILE *f = (FILE *)DPOP();
    cell u = DPOP();
    char *a = (char *)DPOP();
    int fd = fileno(f);
    struct pollfd p = {fd, POLLIN, 0};
    if (u <= 0 || poll(&p, 1, 0) <= 0) {
        DPUSH(0);
        DPUSH(0);
        return;
    }
    ssize_t n = read(fd, a, (size_t)u);
    DPUSH(n > 0 ? n : 0);
    DPUSH(n < 0 && errno != EAGAIN ? IOR(errno) : 0);
}

// ---------------------------------------------------------------- pipes
static void w_open_pipe(void) {
    NEED(3);
    cell fam = DPOP();
    cell u = DPOP();
    cell a = DPOP();
    char *cmd = vm_cstr((const char *)a, u);
    FILE *f = cmd ? popen(cmd, (fam & 3) == FAM_RO ? "r" : "w") : NULL;
    int e = errno;
    free(cmd);
    if (f)
        for (int i = 0; i < MAX_PIPES; i++)
            if (!pipes[i]) {
                pipes[i] = f;
                break;
            }
    DPUSH(f);
    DPUSH(f ? 0 : IOR(e));
}

static void w_close_pipe(void) {
    NEED(1);
    FILE *f = (FILE *)DPOP();
    for (int i = 0; i < MAX_PIPES; i++)
        if (pipes[i] == f) pipes[i] = NULL;
    int r = pclose(f);
    DPUSH(r);
    DPUSH(r < 0 ? IOR(errno) : 0);
}

// ---------------------------------------------------------------- directories
static void w_open_dir(void) {
    NEED(2);
    cell u = DPOP();
    cell a = DPOP();
    char *p = path_arg(a, u);
    DIR *d = p ? opendir(u ? p : ".") : NULL;
    free(p);
    DPUSH(d);
    DPUSH(d ? 0 : IOR(errno));
}

static void w_read_dir(void) {
    // ( c-addr u1 wdirid -- u2 flag ior )
    NEED(3);
    DIR *d = (DIR *)DPOP();
    cell u = DPOP();
    char *a = (char *)DPOP();
    struct dirent *e;
    do {
        errno = 0;
        e = readdir(d);
    } while (e && (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")));
    if (!e) {
        DPUSH(0);
        DPUSH(0);
        DPUSH(errno ? IOR(errno) : 0);
        return;
    }
    size_t n = strlen(e->d_name);
    if ((cell)n > u) n = (size_t)u;
    memcpy(a, e->d_name, n);
    DPUSH(n);
    DPUSH(-1);
    DPUSH(0);
}

static void w_close_dir(void) {
    NEED(1);
    DIR *d = (DIR *)DPOP();
    DPUSH(closedir(d) == 0 ? 0 : IOR(errno));
}

static int name_cmp(const void *a, const void *b) { return strcasecmp(*(char *const *)a, *(char *const *)b); }

static void w_ls(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    char *path = n ? path_arg((cell)s, n) : strdup(".");
    DIR *d = path ? opendir(path) : NULL;
    if (!d) {
        if (path) set_detail(path);
        free(path);
        THROW(IOR(errno));
    }
    char **names = NULL;
    size_t cnt = 0, cap = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        if (cnt == cap) {
            cap = cap ? cap * 2 : 64;
            char **nn = realloc(names, cap * sizeof *nn);
            if (!nn) break;
            names = nn;
        }
        char full[PATH_MAX];
        snprintf(full, sizeof full, "%s/%s", path, e->d_name);
        struct stat st;
        bool dir = stat(full, &st) == 0 && S_ISDIR(st.st_mode);
        size_t l = strlen(e->d_name);
        char *nm = malloc(l + 2);
        if (!nm) break;
        memcpy(nm, e->d_name, l);
        nm[l] = dir ? '/' : 0;
        nm[l + 1] = 0;
        names[cnt++] = nm;
    }
    closedir(d);
    free(path);
    qsort(names, cnt, sizeof *names, name_cmp);
    zf_fresh_line();
    int cols = 80, rows = 24;
    if (zf_con && zf_con->size) zf_con->size(&cols, &rows);
    int x = 0;
    bool color = zf_con && zf_con->color && !vm.task->user[U_OUTFILE];
    for (size_t i = 0; i < cnt; i++) {
        int l = (int)strlen(names[i]);
        if (x > 0 && x + l + 2 > cols) {
            zf_cr();
            x = 0;
        }
        bool dir = l && names[i][l - 1] == '/';
        if (color) zf_con->color(dir ? 0x5fafff : -2, -1);
        zf_type(names[i], (size_t)l);
        if (color) zf_con->color(-2, -1);
        zf_type("  ", 2);
        x += l + 2;
        free(names[i]);
    }
    free(names);
    if (x) zf_cr();
}

static void w_cd(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    char *p = n ? path_arg((cell)s, n) : strdup(zf_home_dir());
    if (!p) THROW(-59);
    int r = chdir(p);
    if (r != 0) set_detail(p);
    free(p);
    if (r != 0) THROW(IOR(errno));
}

static void w_pwd(void) {
    char buf[PATH_MAX];
    if (getcwd(buf, sizeof buf)) zf_puts(buf);
}

static void w_mkdir(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    if (!n) THROW(-16);
    char *p = path_arg((cell)s, n);
    int r = p ? mkdir(p, 0755) : -1;
    free(p);
    if (r != 0) THROW(IOR(errno));
}

static void w_cat(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    if (!n) THROW(-16);
    char name[PATH_MAX];
    char *p = path_arg((cell)s, n);
    if (!p) THROW(-59);
    snprintf(name, sizeof name, "%s", p);
    free(p);
    FILE *f = fopen(name, "r");
    if (!f && zf_resolve_file(s, (size_t)n, name, sizeof name)) f = fopen(name, "r");
    if (!f) {
        set_detail(name);
        THROW(-38);
    }
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        size_t l = strlen(line);
        bool nl = l && line[l - 1] == '\n';
        if (nl) line[--l] = 0;
        if (l && line[l - 1] == '\r') line[--l] = 0;
        zf_type(line, l);
        if (nl) zf_cr();
        if (vm.irq) {
            vm.irq = 0;
            fclose(f);
            THROW(-28);
        }
    }
    fclose(f);
}

// ---------------------------------------------------------------- INCLUDED support
static bool *included_flags;
static int included_cap;

static void mark_included(int idx) {
    if (idx <= 0) return;
    if (idx >= included_cap) {
        int nc = idx * 2 + 16;
        bool *nf = realloc(included_flags, (size_t)nc * sizeof *nf);
        if (!nf) return;
        memset(nf + included_cap, 0, (size_t)(nc - included_cap) * sizeof *nf);
        included_flags = nf;
        included_cap = nc;
    }
    included_flags[idx] = true;
}

static bool exists_file(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

static bool try_candidate(const char *dir, const char *name, char *out, size_t outsz) {
    char buf[PATH_MAX];
    if (dir)
        snprintf(buf, sizeof buf, "%s/%s", dir, name);
    else
        snprintf(buf, sizeof buf, "%s", name);
    if (exists_file(buf)) {
        if (!realpath(buf, out)) snprintf(out, outsz, "%s", buf);
        return true;
    }
    const char *slash = strrchr(name, '/');
    const char *base = slash ? slash + 1 : name;
    if (!strchr(base, '.')) {
        static const char *const ext[] = {".fs", ".fth", ".4th", ".f"};
        for (size_t i = 0; i < sizeof ext / sizeof ext[0]; i++) {
            char b2[PATH_MAX + 8];
            snprintf(b2, sizeof b2, "%s%s", buf, ext[i]);
            if (exists_file(b2)) {
                if (!realpath(b2, out)) snprintf(out, outsz, "%s", b2);
                return true;
            }
        }
    }
    return false;
}

bool zf_resolve_file(const char *s, size_t n, char *out, size_t outsz) {
    char *name = path_arg((cell)s, (cell)n);
    if (!name || !*name) {
        free(name);
        return false;
    }
    bool ok = false;
    if (name[0] == '/') {
        ok = try_candidate(NULL, name, out, outsz);
        goto done;
    }
    if (try_candidate(NULL, name, out, outsz)) {
        ok = true;
        goto done;
    }
    // Relative to the file being included.
    for (int d = vm.src_depth; d >= 0 && !ok; d--) {
        SourceFrame *fr = d == vm.src_depth ? &vm.src : &vm.src_stack[d];
        if (fr->id > 0 && fr->file > 0) {
            char dir[PATH_MAX];
            snprintf(dir, sizeof dir, "%s", vm_file_name(fr->file));
            char *sl = strrchr(dir, '/');
            if (sl) {
                *sl = 0;
                ok = try_candidate(dir, name, out, outsz);
            }
            break;
        }
    }
    if (ok) goto done;
    {
        const char *env = getenv("ZEROFORTH_PATH");
        if (env) {
            char *copy = strdup(env);
            for (char *tok = strtok(copy, ":"); tok && !ok; tok = strtok(NULL, ":"))
                ok = try_candidate(tok, name, out, outsz);
            free(copy);
            if (ok) goto done;
        }
        char d1[PATH_MAX];
        const char *home = zf_home_dir();
        const char *dirs[6];
        int nd = 0;
        dirs[nd++] = home;
        snprintf(d1, sizeof d1, "%s/lib", home);
        dirs[nd++] = d1;
        char d2[PATH_MAX];
        snprintf(d2, sizeof d2, "%s/examples", home);
        dirs[nd++] = d2;
        char d3[PATH_MAX], d4[PATH_MAX];
        snprintf(d3, sizeof d3, "%s/lib", zf_data_dir());
        snprintf(d4, sizeof d4, "%s/examples", zf_data_dir());
        dirs[nd++] = d3;
        dirs[nd++] = d4;
        dirs[nd++] = zf_data_dir();  // so "examples/snake.fs" works anywhere
        for (int i = 0; i < nd && !ok; i++) ok = try_candidate(dirs[i], name, out, outsz);
    }
done:
    free(name);
    return ok;
}

static void w_open_include(void) {
    // ( c-addr u -- fileid c-addr' u' )
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    static char resolved[PATH_MAX];
    if (!zf_resolve_file(a, (size_t)u, resolved, sizeof resolved)) {
        snprintf(zf_err_detail, sizeof zf_err_detail, "%.*s", (int)u, a);
        THROW(-38);
    }
    FILE *f = fopen(resolved, "r");
    if (!f) {
        set_detail(resolved);
        THROW(IOR(errno));
    }
    mark_included(vm_file_index(resolved));
    DPUSH(f);
    DPUSH(resolved);
    DPUSH(strlen(resolved));
}

static void w_included_q(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    char resolved[PATH_MAX];
    if (!zf_resolve_file(a, (size_t)u, resolved, sizeof resolved)) {
        DPUSH(0);
        return;
    }
    int idx = 0;
    for (int i = 1; i < vm.nfiles; i++)
        if (strcmp(vm.files[i], resolved) == 0) idx = i;
    DPUSH(idx > 0 && idx < included_cap && included_flags[idx] ? -1 : 0);
}

// A path made shorter for the small screen: relative to the current
// directory, or ~ for the home directory.
const char *zf_short_path(const char *p) {
    static char out[PATH_MAX];
    char cwd[PATH_MAX];
    if (getcwd(cwd, sizeof cwd)) {
        size_t n = strlen(cwd);
        if (!strncmp(p, cwd, n) && p[n] == '/') return p + n + 1;
    }
    const char *h = getenv("HOME");
    if (h && *h) {
        size_t n = strlen(h);
        if (!strncmp(p, h, n) && p[n] == '/') {
            snprintf(out, sizeof out, "~%s", p + n);
            return out;
        }
    }
    return p;
}

static void w_fresh_line(void) { zf_fresh_line(); }

static void w_sourcefilename(void) {
    const char *n = vm_file_name(vm.src.file);
    DPUSH(n);
    DPUSH(strlen(n));
}

static void w_sourceline(void) { DPUSH(vm.src.line); }

static const CWord file_words[] = {
    {"R/O", w_ro, 0},
    {"W/O", w_wo, 0},
    {"R/W", w_rw, 0},
    {"BIN", w_bin, 0},
    {"OPEN-FILE", w_open_file, 0},
    {"CREATE-FILE", w_create_file, 0},
    {"CLOSE-FILE", w_close_file, 0},
    {"READ-FILE", w_read_file, 0},
    {"READ-LINE", w_read_line, 0},
    {"WRITE-FILE", w_write_file, 0},
    {"WRITE-LINE", w_write_line, 0},
    {"EMIT-FILE", w_emit_file, 0},
    {"KEY-FILE", w_key_file, 0},
    {"FILE-POSITION", w_file_position, 0},
    {"REPOSITION-FILE", w_reposition_file, 0},
    {"FILE-SIZE", w_file_size, 0},
    {"RESIZE-FILE", w_resize_file, 0},
    {"DELETE-FILE", w_delete_file, 0},
    {"RENAME-FILE", w_rename_file, 0},
    {"FILE-STATUS", w_file_status, 0},
    {"FLUSH-FILE", w_flush_file, 0},
    {"STDIN", w_stdin, 0},
    {"STDOUT", w_stdout, 0},
    {"STDERR", w_stderr, 0},
    {"FILE-EXISTS?", w_file_exists, 0},
    {"SLURP-FILE", w_slurp_file, 0},
    {"FILE-READY?", w_file_ready, 0},
    {"READ-AVAILABLE", w_read_available, 0},
    {"OPEN-PIPE", w_open_pipe, 0},
    {"CLOSE-PIPE", w_close_pipe, 0},
    {"OPEN-DIR", w_open_dir, 0},
    {"READ-DIR", w_read_dir, 0},
    {"CLOSE-DIR", w_close_dir, 0},
    {"LS", w_ls, 0},
    {"DIR", w_ls, 0},
    {"CD", w_cd, 0},
    {"PWD", w_pwd, 0},
    {"MKDIR", w_mkdir, 0},
    {"CAT", w_cat, 0},
    {"(OPEN-INCLUDE)", w_open_include, 0},
    {"(INCLUDED?)", w_included_q, 0},
    {"SOURCEFILENAME", w_sourcefilename, 0},
    {"FRESH-LINE", w_fresh_line, 0},
    {"SOURCELINE#", w_sourceline, 0},
};

void words_file_init(void) { VM_REGISTER(file_words); }
