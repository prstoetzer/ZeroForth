// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "display.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#if defined(__linux__)
#include <linux/fb.h>
#endif

#ifdef ZF_SDL
#include <SDL2/SDL.h>
#endif

#include "ui.h"

static int backend = -1;
static uint16_t last[SCREEN_W * SCREEN_H];
static bool have_last;

// framebuffer
static int fb_fd = -1;
static uint8_t *fb_mem;
static size_t fb_len;
static int fb_xres, fb_yres, fb_bpp, fb_stride, fb_scale = 1, fb_x0, fb_y0;
static int fb_roff = 16, fb_goff = 8, fb_boff = 0;

#ifdef ZF_SDL
static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
#endif

static bool find_lcd_fb(char *out, size_t outsz) {
    DIR *d = opendir("/sys/class/graphics");
    if (!d) return false;
    struct dirent *e;
    bool found = false;
    while ((e = readdir(d)) && !found) {
        if (strncmp(e->d_name, "fb", 2) != 0) continue;
        char p[300], name[128] = "";
        snprintf(p, sizeof p, "/sys/class/graphics/%s/name", e->d_name);
        FILE *f = fopen(p, "r");
        if (!f) continue;
        if (fgets(name, sizeof name, f)) {
            if (strstr(name, "mipi") || strstr(name, "st7789") || strstr(name, "panel") || strstr(name, "dbi")) {
                snprintf(out, outsz, "/dev/%s", e->d_name);
                found = true;
            }
        }
        fclose(f);
    }
    closedir(d);
    return found;
}

static bool fb_open(const char *dev, char *err, size_t errsz) {
#if defined(__linux__)
    char path[300];
    if (dev && *dev)
        snprintf(path, sizeof path, "%s", dev);
    else if (!find_lcd_fb(path, sizeof path))
        snprintf(path, sizeof path, "/dev/fb0");
    fb_fd = open(path, O_RDWR | O_CLOEXEC);
    if (fb_fd < 0) {
        snprintf(err, errsz, "cannot open %s: %s%s", path, strerror(errno),
                 errno == EACCES ? " (add your user to the video group)" : "");
        return false;
    }
    struct fb_var_screeninfo v;
    struct fb_fix_screeninfo f;
    if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &v) != 0 || ioctl(fb_fd, FBIOGET_FSCREENINFO, &f) != 0) {
        snprintf(err, errsz, "%s is not a framebuffer", path);
        close(fb_fd);
        fb_fd = -1;
        return false;
    }
    fb_xres = (int)v.xres;
    fb_yres = (int)v.yres;
    fb_bpp = (int)v.bits_per_pixel;
    fb_stride = (int)f.line_length;
    fb_roff = (int)v.red.offset;
    fb_goff = (int)v.green.offset;
    fb_boff = (int)v.blue.offset;
    if (fb_bpp != 16 && fb_bpp != 32 && fb_bpp != 24) {
        snprintf(err, errsz, "%s: unsupported %d bits per pixel", path, fb_bpp);
        close(fb_fd);
        fb_fd = -1;
        return false;
    }
    fb_len = (size_t)f.smem_len ? (size_t)f.smem_len : (size_t)fb_stride * (size_t)fb_yres;
    fb_mem = mmap(NULL, fb_len, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
    if (fb_mem == MAP_FAILED) {
        snprintf(err, errsz, "cannot map %s: %s", path, strerror(errno));
        close(fb_fd);
        fb_fd = -1;
        fb_mem = NULL;
        return false;
    }
    // Larger screens (HDMI) get an integer-scaled, centred picture.
    fb_scale = 1;
    while ((fb_scale + 1) * SCREEN_W <= fb_xres && (fb_scale + 1) * SCREEN_H <= fb_yres) fb_scale++;
    fb_x0 = (fb_xres - SCREEN_W * fb_scale) / 2;
    fb_y0 = (fb_yres - SCREEN_H * fb_scale) / 2;
    if (fb_x0 < 0) fb_x0 = 0;
    if (fb_y0 < 0) fb_y0 = 0;
    // Clear everything once (letterbox areas).
    memset(fb_mem, 0, fb_len);
    fprintf(stderr, "zeroforth: display %s %dx%d %d bpp, scale %d\n", path, fb_xres, fb_yres, fb_bpp, fb_scale);
    return true;
#else
    (void)dev;
    snprintf(err, errsz, "no framebuffer support on this platform");
    return false;
#endif
}

static void fb_present(const uint16_t *frame) {
    if (!fb_mem) return;
    for (int y = 0; y < SCREEN_H; y++) {
        const uint16_t *src = frame + y * SCREEN_W;
        if (have_last && memcmp(src, last + y * SCREEN_W, SCREEN_W * 2) == 0) continue;
        for (int sy = 0; sy < fb_scale; sy++) {
            int dy = fb_y0 + y * fb_scale + sy;
            if (dy >= fb_yres) break;
            uint8_t *row = fb_mem + (size_t)dy * (size_t)fb_stride;
            if (fb_bpp == 16 && fb_scale == 1 && fb_x0 == 0) {
                memcpy(row, src, SCREEN_W * 2);
                continue;
            }
            for (int x = 0; x < SCREEN_W; x++) {
                uint16_t p = src[x];
                uint32_t r = (uint32_t)((p >> 11) & 31) * 255 / 31, g = (uint32_t)((p >> 5) & 63) * 255 / 63,
                         b = (uint32_t)(p & 31) * 255 / 31;
                for (int sx = 0; sx < fb_scale; sx++) {
                    int dx = fb_x0 + x * fb_scale + sx;
                    if (dx >= fb_xres) break;
                    if (fb_bpp == 16) {
                        ((uint16_t *)row)[dx] = p;
                    } else if (fb_bpp == 32) {
                        ((uint32_t *)row)[dx] = (r << fb_roff) | (g << fb_goff) | (b << fb_boff);
                    } else {
                        uint8_t *q = row + dx * 3;
                        q[fb_roff / 8] = (uint8_t)r;
                        q[fb_goff / 8] = (uint8_t)g;
                        q[fb_boff / 8] = (uint8_t)b;
                    }
                }
            }
        }
    }
}

bool display_open(int be, const char *dev, int zoom, char *err, size_t errsz) {
    backend = be;
    if (be == UI_FBDEV) return fb_open(dev, err, errsz);
    if (be == UI_SDL) {
#ifdef ZF_SDL
        if (SDL_Init(SDL_INIT_VIDEO) != 0) {
            snprintf(err, errsz, "SDL: %s", SDL_GetError());
            return false;
        }
        if (zoom < 1) zoom = 3;
        win = SDL_CreateWindow("ZeroForth", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, SCREEN_W * zoom,
                               SCREEN_H * zoom, SDL_WINDOW_RESIZABLE);
        if (!win) {
            snprintf(err, errsz, "SDL window: %s", SDL_GetError());
            return false;
        }
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!ren) ren = SDL_CreateRenderer(win, -1, 0);
        SDL_RenderSetLogicalSize(ren, SCREEN_W, SCREEN_H);
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
        SDL_StartTextInput();
        return true;
#else
        (void)zoom;
        snprintf(err, errsz, "this build has no SDL window (use --lcd or --headless)");
        return false;
#endif
    }
    return true;  // headless
}

void display_present(const uint16_t *frame) {
    if (backend == UI_FBDEV) fb_present(frame);
#ifdef ZF_SDL
    if (backend == UI_SDL && tex) {
        SDL_UpdateTexture(tex, NULL, frame, SCREEN_W * 2);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
    }
#endif
    memcpy(last, frame, sizeof last);
    have_last = true;
}

const uint16_t *display_last_frame(void) { return last; }

void display_close(void) {
    if (fb_mem) {
        memset(fb_mem, 0, fb_len);
        munmap(fb_mem, fb_len);
        fb_mem = NULL;
    }
    if (fb_fd >= 0) close(fb_fd);
    fb_fd = -1;
#ifdef ZF_SDL
    if (win) {
        SDL_DestroyWindow(win);
        win = NULL;
        SDL_Quit();
    }
#endif
}

#ifdef ZF_SDL
static int sdl_to_evdev(SDL_Scancode s) {
    switch (s) {
        case SDL_SCANCODE_ESCAPE: return 1;
        case SDL_SCANCODE_1: return 2;
        case SDL_SCANCODE_2: return 3;
        case SDL_SCANCODE_3: return 4;
        case SDL_SCANCODE_4: return 5;
        case SDL_SCANCODE_5: return 6;
        case SDL_SCANCODE_6: return 7;
        case SDL_SCANCODE_7: return 8;
        case SDL_SCANCODE_8: return 9;
        case SDL_SCANCODE_9: return 10;
        case SDL_SCANCODE_0: return 11;
        case SDL_SCANCODE_MINUS: return 12;
        case SDL_SCANCODE_EQUALS: return 13;
        case SDL_SCANCODE_BACKSPACE: return 14;
        case SDL_SCANCODE_TAB: return 15;
        case SDL_SCANCODE_Q: return 16;
        case SDL_SCANCODE_W: return 17;
        case SDL_SCANCODE_E: return 18;
        case SDL_SCANCODE_R: return 19;
        case SDL_SCANCODE_T: return 20;
        case SDL_SCANCODE_Y: return 21;
        case SDL_SCANCODE_U: return 22;
        case SDL_SCANCODE_I: return 23;
        case SDL_SCANCODE_O: return 24;
        case SDL_SCANCODE_P: return 25;
        case SDL_SCANCODE_LEFTBRACKET: return 26;
        case SDL_SCANCODE_RIGHTBRACKET: return 27;
        case SDL_SCANCODE_RETURN: return 28;
        case SDL_SCANCODE_LCTRL: return 29;
        case SDL_SCANCODE_A: return 30;
        case SDL_SCANCODE_S: return 31;
        case SDL_SCANCODE_D: return 32;
        case SDL_SCANCODE_F: return 33;
        case SDL_SCANCODE_G: return 34;
        case SDL_SCANCODE_H: return 35;
        case SDL_SCANCODE_J: return 36;
        case SDL_SCANCODE_K: return 37;
        case SDL_SCANCODE_L: return 38;
        case SDL_SCANCODE_SEMICOLON: return 39;
        case SDL_SCANCODE_APOSTROPHE: return 40;
        case SDL_SCANCODE_GRAVE: return 41;
        case SDL_SCANCODE_LSHIFT: return 42;
        case SDL_SCANCODE_BACKSLASH: return 43;
        case SDL_SCANCODE_Z: return 44;
        case SDL_SCANCODE_X: return 45;
        case SDL_SCANCODE_C: return 46;
        case SDL_SCANCODE_V: return 47;
        case SDL_SCANCODE_B: return 48;
        case SDL_SCANCODE_N: return 49;
        case SDL_SCANCODE_M: return 50;
        case SDL_SCANCODE_COMMA: return 51;
        case SDL_SCANCODE_PERIOD: return 52;
        case SDL_SCANCODE_SLASH: return 53;
        case SDL_SCANCODE_RSHIFT: return 54;
        case SDL_SCANCODE_LALT: return 56;
        case SDL_SCANCODE_SPACE: return 57;
        case SDL_SCANCODE_CAPSLOCK: return 58;
        case SDL_SCANCODE_F1: return 59;
        case SDL_SCANCODE_F2: return 60;
        case SDL_SCANCODE_F3: return 61;
        case SDL_SCANCODE_F4: return 62;
        case SDL_SCANCODE_F5: return 63;
        case SDL_SCANCODE_F6: return 64;
        case SDL_SCANCODE_F7: return 65;
        case SDL_SCANCODE_F8: return 66;
        case SDL_SCANCODE_F9: return 67;
        case SDL_SCANCODE_F10: return 68;
        case SDL_SCANCODE_F11: return 87;
        case SDL_SCANCODE_F12: return 88;
        case SDL_SCANCODE_RCTRL: return 97;
        case SDL_SCANCODE_RALT: return 100;
        case SDL_SCANCODE_HOME: return 102;
        case SDL_SCANCODE_UP: return 103;
        case SDL_SCANCODE_PAGEUP: return 104;
        case SDL_SCANCODE_LEFT: return 105;
        case SDL_SCANCODE_RIGHT: return 106;
        case SDL_SCANCODE_END: return 107;
        case SDL_SCANCODE_DOWN: return 108;
        case SDL_SCANCODE_PAGEDOWN: return 109;
        case SDL_SCANCODE_INSERT: return 110;
        case SDL_SCANCODE_DELETE: return 111;
        case SDL_SCANCODE_PRINTSCREEN: return 99;
        default: return 0;
    }
}
#endif

bool display_sdl_pump(void (*key)(int evcode, bool down, bool repeat, void *ud), void *ud) {
#ifdef ZF_SDL
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) return false;
        if (ev.type == SDL_KEYDOWN || ev.type == SDL_KEYUP) {
            int code = sdl_to_evdev(ev.key.keysym.scancode);
            if (code) key(code, ev.type == SDL_KEYDOWN, ev.key.repeat != 0, ud);
        }
    }
#else
    (void)key;
    (void)ud;
#endif
    return true;
}

// ---------------------------------------------------------------- backlight
static bool backlight_dir(char *out, size_t outsz) {
    DIR *d = opendir("/sys/class/backlight");
    if (!d) return false;
    struct dirent *e;
    bool ok = false;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        snprintf(out, outsz, "/sys/class/backlight/%s", e->d_name);
        ok = true;
        break;
    }
    closedir(d);
    return ok;
}

static int read_int_file(const char *p, int def) {
    FILE *f = fopen(p, "r");
    if (!f) return def;
    int v = def;
    if (fscanf(f, "%d", &v) != 1) v = def;
    fclose(f);
    return v;
}

int display_backlight_get(void) {
    char dir[300], p[400];
    if (!backlight_dir(dir, sizeof dir)) return -1;
    snprintf(p, sizeof p, "%s/max_brightness", dir);
    int mx = read_int_file(p, 100);
    snprintf(p, sizeof p, "%s/brightness", dir);
    int cur = read_int_file(p, mx);
    return mx > 0 ? cur * 100 / mx : -1;
}

bool display_backlight_set(int percent) {
    char dir[300], p[400];
    if (!backlight_dir(dir, sizeof dir)) return false;
    if (percent < 1) percent = 1;
    if (percent > 100) percent = 100;
    snprintf(p, sizeof p, "%s/max_brightness", dir);
    int mx = read_int_file(p, 100);
    snprintf(p, sizeof p, "%s/brightness", dir);
    FILE *f = fopen(p, "w");
    if (!f) return false;
    int v = mx * percent / 100;
    if (v < 1) v = 1;
    bool ok = fprintf(f, "%d\n", v) > 0;
    ok = fclose(f) == 0 && ok;
    return ok;
}

bool display_backlight(int delta, int *now) {
    int cur = display_backlight_get();
    if (cur < 0) return false;
    int n = cur + delta;
    if (n < 5) n = 5;
    if (n > 100) n = 100;
    bool ok = display_backlight_set(n);
    if (now) *now = ok ? n : cur;
    return ok;
}
