// SPDX-License-Identifier: GPL-2.0-or-later

#include "eeconfig.h"
#include "keycode.h"
#include "raw_hid.h"
#include "timer.h"
#include "usb_descriptor.h"
#include "via.h"
#include "via_trackball.h"

// VIA custom channel 0. Keep these IDs in sync with keyboard_via.json.
enum trackball_value {
    id_trackball_speed = 1,
    id_trackball_scroll_h,
    id_trackball_scroll_v,
    id_trackball_invert_h,
    id_trackball_invert_v,
    id_trackball_reset,
    id_trackball_left,
    id_trackball_right,
    id_trackball_both,
    id_trackball_scroll_button,
};

// Use the existing user and keyboard EEPROM words so VIA keymaps don't move.
// Left and right share the keyboard word. The remaining fields fit in the
// user word because supported keycodes end at QK_MODS_MAX (13 bits).
typedef union {
    uint32_t raw;
    struct {
        uint32_t speed : 4;
        uint32_t scroll_h : 5;
        uint32_t scroll_v : 5;
        uint32_t invert_h : 1;
        uint32_t invert_v : 1;
        uint32_t scroll_button : 2;
        uint32_t both : 13;
        uint32_t initialized : 1;
    };
} saved_settings_t;

_Static_assert(sizeof(saved_settings_t) == sizeof(uint32_t), "Trackball settings must fit in user EEPROM");

static const trackball_config_t defaults = {
    .speed         = TRACKBALL_SPEED_MAX - 1,
    .scroll_h      = 3,
    .scroll_v      = 3,
    .left          = MS_BTN1,
    .right         = MS_BTN2,
    .both          = MS_BTN3,
    .scroll_button = TRACKBALL_RIGHT,
};
trackball_config_t trackball;

// VIA sends SET followed by SAVE. Wait for the save reply and a quiet
// interval before asking VIA to read back only the changed controls.
static uint16_t refresh_ids;
static bool     refresh_ready;
static uint32_t last_command;

void housekeeping_task_kb(void) {
    if (!refresh_ids || !refresh_ready || timer_elapsed32(last_command) < 150) return;

    // UI_SYNC_REQUEST v1, targeted channel/value pairs.
    uint8_t report[RAW_EPSIZE] = {0x16, 0x01, 0x01, 0};
    for (uint8_t id = id_trackball_speed; id <= id_trackball_scroll_button; ++id) {
        if (refresh_ids & (1u << id)) {
            uint8_t offset     = 4 + 2 * report[3]++;
            report[offset]     = id_custom_channel;
            report[offset + 1] = id;
        }
    }
    refresh_ids = 0;
    raw_hid_send(report, sizeof(report));
}

static void restore_defaults(void) {
    if (trackball.speed != defaults.speed) refresh_ids |= 1u << id_trackball_speed;
    if (trackball.scroll_h != defaults.scroll_h) refresh_ids |= 1u << id_trackball_scroll_h;
    if (trackball.scroll_v != defaults.scroll_v) refresh_ids |= 1u << id_trackball_scroll_v;
    if (trackball.invert_h != defaults.invert_h) refresh_ids |= 1u << id_trackball_invert_h;
    if (trackball.invert_v != defaults.invert_v) refresh_ids |= 1u << id_trackball_invert_v;
    if (trackball.left != defaults.left) refresh_ids |= 1u << id_trackball_left;
    if (trackball.right != defaults.right) refresh_ids |= 1u << id_trackball_right;
    if (trackball.both != defaults.both) refresh_ids |= 1u << id_trackball_both;
    if (trackball.scroll_button != defaults.scroll_button) refresh_ids |= 1u << id_trackball_scroll_button;
    trackball     = defaults;
    refresh_ready = false;
}

static bool valid_action(uint16_t code) {
    if (IS_QK_MODS(code)) return IS_BASIC_KEYCODE((uint8_t)code);
    return code == KC_NO || IS_MOUSEKEY_BUTTON(code) || IS_BASIC_KEYCODE(code) || IS_MODIFIER_KEYCODE(code) || IS_CONSUMER_KEYCODE(code);
}

static bool valid_settings(trackball_config_t config) {
    return config.speed >= 1 && config.speed <= TRACKBALL_SPEED_MAX &&
           config.scroll_h >= 1 && config.scroll_h <= TRACKBALL_SCROLL_MAX &&
           config.scroll_v >= 1 && config.scroll_v <= TRACKBALL_SCROLL_MAX &&
           config.invert_h <= 1 && config.invert_v <= 1 &&
           config.scroll_button <= TRACKBALL_RIGHT &&
           valid_action(config.left) && valid_action(config.right) && valid_action(config.both);
}

void via_init_kb(void) {
    saved_settings_t   saved   = {.raw = eeconfig_read_user()};
    uint32_t           buttons = eeconfig_read_kb();
    trackball_config_t config  = {
        .speed         = saved.speed,
        .scroll_h      = saved.scroll_h,
        .scroll_v      = saved.scroll_v,
        .invert_h      = saved.invert_h,
        .invert_v      = saved.invert_v,
        .left          = (uint16_t)buttons,
        .right         = buttons >> 16,
        .both          = saved.both,
        .scroll_button = saved.scroll_button,
    };
    trackball = saved.initialized && valid_settings(config) ? config : defaults;
}

static void save_settings(void) {
    saved_settings_t saved = {
        .speed         = trackball.speed,
        .scroll_h      = trackball.scroll_h,
        .scroll_v      = trackball.scroll_v,
        .invert_h      = trackball.invert_h,
        .invert_v      = trackball.invert_v,
        .scroll_button = trackball.scroll_button,
        .both          = trackball.both,
        .initialized   = 1,
    };
    eeconfig_update_kb(trackball.left | ((uint32_t)trackball.right << 16));
    eeconfig_update_user(saved.raw);
}

void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    if (!length) return;
    if (length < 2 || data[1] != id_custom_channel) {
        data[0] = id_unhandled;
        return;
    }

    // VIA sends one save after a burst of slider changes.
    if (data[0] == id_custom_save) {
        save_settings();
        last_command  = timer_read32();
        refresh_ready = true;
        return;
    }
    if (length < 4 || (data[0] != id_custom_get_value && data[0] != id_custom_set_value)) {
        data[0] = id_unhandled;
        return;
    }

    last_command = timer_read32();

    trackball_config_t next = trackball;
    bool               set  = data[0] == id_custom_set_value;
    if (data[2] == id_trackball_reset) {
        if (!set) {
            data[3] = 0;
        } else if (data[3] == 1) {
            restore_defaults();
        } else {
            data[0] = id_unhandled;
        }
        return;
    }

    uint8_t  *setting = NULL;
    uint16_t *keycode = NULL;
    // clang-format off
    switch (data[2]) {
        case id_trackball_speed:         setting = &next.speed; break;
        case id_trackball_scroll_h:      setting = &next.scroll_h; break;
        case id_trackball_scroll_v:      setting = &next.scroll_v; break;
        case id_trackball_invert_h:      setting = &next.invert_h; break;
        case id_trackball_invert_v:      setting = &next.invert_v; break;
        case id_trackball_scroll_button: setting = &next.scroll_button; break;
        case id_trackball_left:          keycode = &next.left; break;
        case id_trackball_right:         keycode = &next.right; break;
        case id_trackball_both:          keycode = &next.both; break;
        default: data[0] = id_unhandled; return;
    }
    // clang-format on
    if (keycode) {
        // VIA key pickers transfer the high byte first.
        if (length < 5) {
            data[0] = id_unhandled;
            return;
        }
        if (set) {
            *keycode = ((uint16_t)data[3] << 8) | data[4];
        } else {
            data[3] = *keycode >> 8;
            data[4] = *keycode;
        }
    } else if (set) {
        *setting = data[3];
    } else {
        data[3] = *setting;
    }
    if (set) {
        if (valid_settings(next)) {
            trackball = next;
        } else {
            data[0] = id_unhandled;
        }
    }
}
