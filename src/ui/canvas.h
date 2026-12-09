// SPDX-License-Identifier: MIT
//
// The graphics canvas: 320x170 pixels, 0x00RRGGBB.  Forth draws into `back`;
// the UI shows `back` directly (auto mode) or `front`, which SHOW updates.
#pragma once

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>

#define CANVAS_W 320
#define CANVAS_H 170

typedef struct Canvas {
    uint32_t back[CANVAS_W * CANVAS_H];
    uint32_t front[CANVAS_W * CANVAS_H];
    pthread_mutex_t lock;
    volatile int dirty;
    volatile int manual;
    volatile unsigned version;
} Canvas;

extern Canvas zf_canvas;

enum { DISPLAY_TEXT, DISPLAY_SPLIT, DISPLAY_GRAPHICS };
extern volatile int zf_display_mode;
extern volatile int zf_split_rows;

void canvas_init(void);
void canvas_touch(void);
bool canvas_save_png(const char *path);
