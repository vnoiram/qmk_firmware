#include "vnoiram_mouse_guard.h"

#include "timer.h"
#include "vnoiram_keycodes.h"

#ifndef MINE_MOUSE_GUARD_MS
#    define MINE_MOUSE_GUARD_MS 500
#endif

static uint32_t last_keyboard_event = 0;
static bool     has_keyboard_event  = false;

__attribute__((weak)) report_mouse_t pointing_device_task_keymap(report_mouse_t mouse_report) {
    return mouse_report;
}

static uint16_t basic_keycode(uint16_t keycode) {
    if (IS_QK_MODS(keycode)) {
        return keycode & 0xff;
    }
    if (IS_QK_MOD_TAP(keycode)) {
        return QK_MOD_TAP_GET_TAP_KEYCODE(keycode);
    }
    if (IS_QK_LAYER_TAP(keycode)) {
        return QK_LAYER_TAP_GET_TAP_KEYCODE(keycode);
    }
    return keycode;
}

static bool is_guarded_mouse_key(uint16_t keycode) {
    keycode = basic_keycode(keycode);

    if (IS_MOUSE_KEYCODE(keycode)) {
        return true;
    }

    switch (keycode) {
        case SCRL_TO:
        case SCRL_MO:
        case SCRL_DVI:
        case SCRL_DVD:
            return true;
    }
    return false;
}

static bool is_keyboard_key(uint16_t keycode) {
    keycode = basic_keycode(keycode);

    if (keycode == KC_NO || keycode == KC_TRANSPARENT) {
        return false;
    }
    return !is_guarded_mouse_key(keycode);
}

static bool is_guard_active(void) {
    return has_keyboard_event && timer_elapsed32(last_keyboard_event) < MINE_MOUSE_GUARD_MS;
}

bool vnoiram_mouse_guard_process_record(uint16_t keycode, keyrecord_t *record) {
    if (!record->event.pressed) {
        return true;
    }

    if (is_guarded_mouse_key(keycode)) {
        return !is_guard_active();
    }

    if (is_keyboard_key(keycode)) {
        last_keyboard_event = timer_read32();
        has_keyboard_event  = true;
    }

    return true;
}

report_mouse_t vnoiram_mouse_guard_pointing_device_task(report_mouse_t mouse_report) {
    if (is_guard_active()) {
        mouse_report.x = 0;
        mouse_report.y = 0;
        mouse_report.h = 0;
        mouse_report.v = 0;
    }

    return pointing_device_task_keymap(mouse_report);
}

report_mouse_t pointing_device_task_user(report_mouse_t mouse_report) {
    return vnoiram_mouse_guard_pointing_device_task(mouse_report);
}

