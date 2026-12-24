// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <stdint.h>

#define TRACKBALL_SCROLL_MAX 20
// Pointer speed is stored in half pixels per trackball count: 1 = 0.5x ...
// 15 = 7.5x, bounded by the 4-bit EEPROM field. The trackball ignores the
// PS/2 resolution command and always reports 4 counts/mm.
#define TRACKBALL_SPEED_MAX 15
#define TRACKBALL_SPEED_DIVISOR 2

enum trackball_button {
    TRACKBALL_LEFT  = 1,
    TRACKBALL_RIGHT = 2,
    TRACKBALL_BOTH  = TRACKBALL_LEFT | TRACKBALL_RIGHT,
};

typedef struct {
    uint8_t  speed, scroll_h, scroll_v;
    uint8_t  invert_h, invert_v;
    uint8_t  scroll_button;
    uint16_t left, right, both;
} trackball_config_t;

extern trackball_config_t trackball;
