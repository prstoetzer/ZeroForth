// SPDX-License-Identifier: MIT
//
// Display back ends: Linux framebuffer (the CardputerZero LCD or HDMI, scaled),
// an SDL2 window for the desktop, or memory only (headless tests).
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SCREEN_W 320
#define SCREEN_H 170

bool display_open(int backend, const char *dev, int zoom, char *err, size_t errsz);
void display_present(const uint16_t *frame);   // SCREEN_W x SCREEN_H RGB565
void display_close(void);
const uint16_t *display_last_frame(void);
bool display_backlight(int delta_percent, int *now_percent);  // sysfs backlight
int display_backlight_get(void);
bool display_backlight_set(int percent);

// SDL event pump (desktop): returns false when the window was closed.
bool display_sdl_pump(void (*key)(int evcode, bool down, bool repeat, void *ud), void *ud);
