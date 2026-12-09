// SPDX-License-Identifier: MIT
//
// Block word set: 1024-byte blocks in a block file (default ~/forth/blocks.fb),
// eight LRU buffers.
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "zf.h"

#define NBUF 8
#define BSIZE 1024

typedef struct {
    cell blk;
    bool updated;
    uint64_t used;
    char data[BSIZE];
} BlockBuf;

static BlockBuf bufs[NBUF];
static int last_buf = -1;
static uint64_t tick;
static FILE *bfile;
static char bpath[PATH_MAX];
static cell scr;

static bool ensure_file(void) {
    if (bfile) return true;
    if (!bpath[0]) snprintf(bpath, sizeof bpath, "%s/blocks.fb", zf_home_dir());
    bfile = fopen(bpath, "r+b");
    if (!bfile) bfile = fopen(bpath, "w+b");
    return bfile != NULL;
}

static bool write_buf(BlockBuf *b) {
    if (!ensure_file()) return false;
    if (fseeko(bfile, (off_t)(b->blk - 1) * BSIZE, SEEK_SET) != 0) return false;
    if (fwrite(b->data, 1, BSIZE, bfile) != BSIZE) return false;
    fflush(bfile);
    b->updated = false;
    return true;
}

static BlockBuf *get_block(cell blk, bool read, cell *err) {
    *err = 0;
    if (blk <= 0) {
        *err = -35;
        return NULL;
    }
    for (int i = 0; i < NBUF; i++)
        if (bufs[i].blk == blk) {
            bufs[i].used = ++tick;
            last_buf = i;
            return &bufs[i];
        }
    int v = 0;
    for (int i = 1; i < NBUF; i++)
        if (bufs[i].used < bufs[v].used) v = i;
    BlockBuf *b = &bufs[v];
    if (b->blk && b->updated && !write_buf(b)) {
        *err = -34;
        return NULL;
    }
    b->blk = blk;
    b->updated = false;
    b->used = ++tick;
    memset(b->data, ' ', BSIZE);
    if (read) {
        if (!ensure_file()) {
            b->blk = 0;
            *err = -33;
            return NULL;
        }
        if (fseeko(bfile, (off_t)(blk - 1) * BSIZE, SEEK_SET) == 0) {
            size_t n = fread(b->data, 1, BSIZE, bfile);
            if (n < BSIZE) memset(b->data + n, ' ', BSIZE - n);
            clearerr(bfile);
        }
    }
    last_buf = v;
    return b;
}

char *zf_block_address(cell blk) {
    cell err;
    BlockBuf *b = get_block(blk, true, &err);
    return b ? b->data : NULL;
}

static void w_block(void) {
    NEED(1);
    cell err;
    BlockBuf *b = get_block(DS(0), true, &err);
    if (!b) THROW(err);
    DS(0) = (cell)b->data;
}

static void w_buffer(void) {
    NEED(1);
    cell err;
    BlockBuf *b = get_block(DS(0), false, &err);
    if (!b) THROW(err);
    DS(0) = (cell)b->data;
}

static void w_update(void) {
    if (last_buf >= 0 && bufs[last_buf].blk) bufs[last_buf].updated = true;
}

static void w_save_buffers(void) {
    for (int i = 0; i < NBUF; i++)
        if (bufs[i].blk && bufs[i].updated && !write_buf(&bufs[i])) THROW(-34);
}

static void w_empty_buffers(void) {
    for (int i = 0; i < NBUF; i++) {
        bufs[i].blk = 0;
        bufs[i].updated = false;
    }
    last_buf = -1;
}

static void w_flush(void) {
    w_save_buffers();
    if (vm.throw_code) return;
    w_empty_buffers();
}

static void w_scr(void) { DPUSH(&scr); }

static void w_list(void) {
    NEED(1);
    cell blk = DPOP();
    cell err;
    BlockBuf *b = get_block(blk, true, &err);
    if (!b) THROW(err);
    scr = blk;
    zf_fresh_line();
    zf_printf("Screen %ld", (long)blk);
    zf_cr();
    for (int l = 0; l < 16; l++) {
        const char *p = b->data + l * 64;
        int n = 64;
        while (n > 0 && (p[n - 1] == ' ' || p[n - 1] == 0)) n--;
        char line[80];
        int o = snprintf(line, sizeof line, "%2d ", l);
        for (int i = 0; i < n; i++) line[o++] = (unsigned char)p[i] < ' ' ? ' ' : p[i];
        zf_type(line, (size_t)o);
        zf_cr();
    }
}

static void w_index(void) {
    NEED(2);
    cell to = DPOP(), from = DPOP();
    zf_fresh_line();
    for (cell blk = from; blk <= to; blk++) {
        cell err;
        BlockBuf *b = get_block(blk, true, &err);
        if (!b) THROW(err);
        int n = 64;
        while (n > 0 && b->data[n - 1] == ' ') n--;
        zf_printf("%4ld ", (long)blk);
        zf_type(b->data, (size_t)n);
        zf_cr();
        if (vm.irq) {
            vm.irq = 0;
            THROW(-28);
        }
    }
}

static void use_file(const char *path) {
    w_save_buffers();
    w_empty_buffers();
    if (bfile) fclose(bfile);
    bfile = NULL;
    snprintf(bpath, sizeof bpath, "%s", path);
}

static void w_open_blocks(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    char *p = vm_cstr(a, u);
    if (!p) THROW(-59);
    use_file(p);
    free(p);
    if (!ensure_file()) THROW(IOR(errno));
}

static void w_use(void) {
    char *s;
    cell n;
    vm_parse_name(&s, &n);
    if (!n) THROW(-16);
    char *p = vm_cstr(s, n);
    use_file(p);
    free(p);
    if (!ensure_file()) THROW(IOR(errno));
}

static void w_block_file(void) {
    if (!bpath[0]) snprintf(bpath, sizeof bpath, "%s/blocks.fb", zf_home_dir());
    DPUSH(bpath);
    DPUSH(strlen(bpath));
}

static void w_nblocks(void) {
    if (!ensure_file()) THROW(IOR(errno));
    struct stat st;
    fflush(bfile);
    if (fstat(fileno(bfile), &st) != 0) THROW(IOR(errno));
    DPUSH((st.st_size + BSIZE - 1) / BSIZE);
}

static const CWord block_words[] = {
    {"BLOCK", w_block, 0},
    {"BUFFER", w_buffer, 0},
    {"UPDATE", w_update, 0},
    {"SAVE-BUFFERS", w_save_buffers, 0},
    {"EMPTY-BUFFERS", w_empty_buffers, 0},
    {"FLUSH", w_flush, 0},
    {"SCR", w_scr, 0},
    {"LIST", w_list, 0},
    {"INDEX", w_index, 0},
    {"OPEN-BLOCKS", w_open_blocks, 0},
    {"USE", w_use, 0},
    {"BLOCK-FILE", w_block_file, 0},
    {"#BLOCKS", w_nblocks, 0},
};

void words_block_init(void) { VM_REGISTER(block_words); }

void zf_block_file_name(char *out, size_t sz) {
    if (!bpath[0]) snprintf(bpath, sizeof bpath, "%s/blocks.fb", zf_home_dir());
    snprintf(out, sz, "%s", bpath);
}

// The block editor stored new contents: write them through at once.
void zf_block_mark_updated(cell blk) {
    for (int i = 0; i < NBUF; i++)
        if (bufs[i].blk == blk) {
            bufs[i].updated = true;
            write_buf(&bufs[i]);
        }
}

void zf_blocks_shutdown(void) {
    for (int i = 0; i < NBUF; i++)
        if (bufs[i].blk && bufs[i].updated) write_buf(&bufs[i]);
    if (bfile) fclose(bfile);
    bfile = NULL;
}
