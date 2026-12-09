// SPDX-License-Identifier: MIT
//
// Keyboard input: the CardputerZero's TCA8418 keyboard and USB keyboards via
// evdev (hot-plugged), SDL on the desktop, scripted keys in headless mode.
// Raw Linux key codes are turned into ZfKey events.
#pragma once

#include <poll.h>
#include <stdbool.h>
#include <stdint.h>

#include "../forth/zf.h"

void input_open_devices(const char *only);
int input_pollfds(struct pollfd *out, int max);
void input_poll(uint64_t now_ms);           // reads devices, runs repeat timers
void input_feed(int code, bool down, bool repeat, bool internal, uint64_t now_ms);
bool input_next(ZfKey *k);                  // next translated event
bool input_key_down(int evcode);
bool input_any_down(void);

typedef struct InputMods {
    bool shift, ctrl, alt, caps, fn, sym;
} InputMods;
InputMods input_mods(void);
