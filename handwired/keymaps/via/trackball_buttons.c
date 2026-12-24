// SPDX-License-Identifier: GPL-2.0-or-later

#include "quantum.h"
#include "mousekey.h"
#include "ps2.h"
#include "ps2_mouse.h"
#include "via_trackball.h"
#include "trackball_diag.h"

// Give the second switch a chance to close without sending a stray click.
// A drag commits immediately on movement. The scroll button waits for release.
#define CHORD_MS 55

static uint8_t            physical;
static uint8_t            mouse_buttons;
static uint32_t           first_press;
static bool               chord, scrolling;
static trackball_config_t gesture;

static void send_mouse(report_mouse_t report) {
    static uint8_t last_buttons;
    // Keep keyboard mouse buttons separate from the two physical switches.
    // Mouse Button 3 on the keyboard remains a hold-to-scroll key.
    report.buttons = mouse_buttons | (mousekey_get_report().buttons & ~MOUSE_BTN3);
    if (report.buttons != last_buttons || report.x || report.y || report.h || report.v) {
        last_buttons = report.buttons;
        host_mouse_send(&report);
    }
}

static void send_action(uint16_t code, bool down) {
    if (code == KC_NO) return;
    if (IS_MOUSEKEY_BUTTON(code)) {
        uint8_t mask = MOUSE_BTN_MASK(code - MS_BTN1);
        if (down) {
            mouse_buttons |= mask;
        } else {
            mouse_buttons &= ~mask;
        }
        send_mouse((report_mouse_t){0});
    } else if (down) {
        register_code16(code);
    } else {
        unregister_code16(code);
    }
}

static void update_buttons(uint8_t buttons, bool moving) {
    static uint8_t held;
    if (!physical && !buttons) return;
    if (!physical && buttons) {
        // Finish a press using the mappings it started with, even across a
        // live VIA remap or reset.
        gesture     = trackball;
        first_press = timer_read32();
    }
    bool can_chord = gesture.both != KC_NO && !held && !scrolling && timer_elapsed32(first_press) < CHORD_MS;
    if (!chord && buttons == TRACKBALL_BOTH && can_chord) {
        chord = true;
        held  = TRACKBALL_BOTH;
        send_action(gesture.both, true);
    }
    if (chord) {
        // Release the combined action once, then swallow both release edges.
        if (held && buttons != TRACKBALL_BOTH) {
            send_action(gesture.both, false);
            held = 0;
        }
        if (!buttons) chord = false;
    } else {
        for (uint8_t bit = TRACKBALL_LEFT; bit <= TRACKBALL_RIGHT; bit <<= 1) {
            uint16_t code             = bit == TRACKBALL_LEFT ? gesture.left : gesture.right;
            bool     scroll_button    = bit == gesture.scroll_button;
            bool     same_action_held = gesture.left == gesture.right && (held & ~bit);
            if ((physical & bit) && !(buttons & bit)) {
                if (scroll_button && scrolling) {
                    scrolling = false;
                } else if (!same_action_held) {
                    // A quick tap can end before the chord window closes.
                    if (!(held & bit)) send_action(code, true);
                    send_action(code, false);
                }
                held &= ~bit;
            } else if ((buttons & bit) && !(held & bit)) {
                if (scroll_button) {
                    if (moving) scrolling = true;
                } else if (moving || !can_chord) {
                    if (!same_action_held) send_action(code, true);
                    held |= bit;
                }
            }
        }
    }
    physical = buttons;
}

static int16_t wheel_steps(int16_t *remainder, int16_t delta, uint8_t speed, bool reverse) {
    // VIA runs from slow to fast. A smaller divisor produces more steps.
    uint8_t divisor = TRACKBALL_SCROLL_MAX + 1 - speed;
    *remainder += delta;
    int16_t steps = *remainder / divisor;
    *remainder %= divisor;
    return reverse ? -steps : steps;
}

// Carry the fractional part between polls so half-step speeds stay smooth.
static int16_t pointer_steps(int16_t *remainder, int16_t delta) {
    *remainder += delta * trackball.speed;
    int16_t steps = *remainder / TRACKBALL_SPEED_DIVISOR;
    *remainder %= TRACKBALL_SPEED_DIVISOR;
    return steps;
}

// Undo the nonlinear 2:1 scaling that config.h turns on for every keymap.
void ps2_mouse_init_user(void) {
    ps2_mouse_set_scaling_1_1();
}


// Read one remote-mode packet. A failed read loses whatever movement the
// trackball had counted.
static bool read_packet(uint8_t *status, int16_t *x, int16_t *y) {
    if (ps2_host_send(PS2_MOUSE_READ_DATA) != PS2_ACK) return false;
    *status = ps2_host_recv_response();
    if (ps2_error) return false;
    *x = ps2_host_recv_response();
    if (ps2_error) return false;
    *y = ps2_host_recv_response();
    return !ps2_error;
}

// Use the handwired board's remote-mode polling, including stationary clicks.
// QMK's movement hook alone misses packets with only a button change.
void __wrap_ps2_mouse_task(void) {
    static int16_t remainder_h, remainder_v, remainder_x, remainder_y;

    uint8_t status;
    int16_t x, y;

    trackball_diag_poll();
    if (!read_packet(&status, &x, &y)) {
        trackball_diag_error();
        return;
    }

    // PS/2 encodes the ninth bit of each signed delta in the status byte.
    if (status & (1 << PS2_MOUSE_X_SIGN)) x -= 256;
    if (status & (1 << PS2_MOUSE_Y_SIGN)) y -= 256;
    trackball_diag_packet(status, x, y);

    update_buttons(status & TRACKBALL_BOTH, x || y);
    report_mouse_t report = {0};
    if (scrolling || (mousekey_get_report().buttons & MOUSE_BTN3)) {
        report.h = wheel_steps(&remainder_h, x * PS2_MOUSE_X_MULTIPLIER, trackball.scroll_h, trackball.invert_h);
        report.v = wheel_steps(&remainder_v, y * PS2_MOUSE_Y_MULTIPLIER, trackball.scroll_v, trackball.invert_v);
        remainder_x = remainder_y = 0;
    } else {
        remainder_h = remainder_v = 0;
        report.x                  = pointer_steps(&remainder_x, x);
        report.y                  = pointer_steps(&remainder_y, -y);
    }
    if (x || y) ps2_mouse_moved_user(&report);
    send_mouse(report);
}
