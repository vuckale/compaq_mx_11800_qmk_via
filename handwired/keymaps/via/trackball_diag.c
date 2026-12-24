// SPDX-License-Identifier: GPL-2.0-or-later

// Once a second, while the ball moves, print what the trackball reports to the
// QMK console, to see what the sensor really delivers.

#include <stdlib.h>
#include "quantum.h"
#include "print.h"
#include "ps2.h"
#include "ps2_mouse.h"
#include "trackball_diag.h"

static struct {
    uint16_t polls, errors, overflows, moves, odd;
    uint16_t max_x, max_y;
    int32_t  sum_x, sum_y;
} diag;
static uint32_t diag_timer;

static void print_report(void) {
    // Status request: byte 1 bit 4 is 2:1 scaling, byte 2 the resolution
    // code (0..3 = 1, 2, 4, 8 counts/mm), byte 3 the sample rate.
    uint8_t info[3] = {0};
    bool    ok      = ps2_host_send(PS2_MOUSE_STATUS_REQUEST) == PS2_ACK;
    for (uint8_t i = 0; ok && i < 3; i++) {
        info[i] = ps2_host_recv_response();
        ok      = !ps2_error;
    }
    if (ok) {
        uprintf("tb res=%u/mm scale=%s rate=%u | ", 1u << info[1], (info[0] & 0x10) ? "2:1" : "1:1", info[2]);
    } else {
        uprintf("tb status request failed | ");
    }
    uprintf("polls=%u err=%u ovf=%u moves=%u odd=%u max=%u,%u sum=%ld,%ld\n", diag.polls, diag.errors, diag.overflows, diag.moves, diag.odd, diag.max_x, diag.max_y, (long)diag.sum_x, (long)diag.sum_y);
}

void trackball_diag_poll(void) {
    if (timer_elapsed32(diag_timer) >= 1000) {
        diag_timer = timer_read32();
        if (diag.moves || diag.errors) print_report();
        diag = (typeof(diag)){0};
    }
    diag.polls++;
}

void trackball_diag_error(void) {
    diag.errors++;
}

void trackball_diag_packet(uint8_t status, int16_t x, int16_t y) {
    if (status & ((1 << PS2_MOUSE_X_OVFLW) | (1 << PS2_MOUSE_Y_OVFLW))) diag.overflows++;
    if (!x && !y) return;
    diag.moves++;
    // A chip that fakes a resolution by doubling counts never reports odd deltas.
    if ((x & 1) || (y & 1)) diag.odd++;
    if (abs(x) > diag.max_x) diag.max_x = abs(x);
    if (abs(y) > diag.max_y) diag.max_y = abs(y);
    diag.sum_x += x;
    diag.sum_y += y;
}
