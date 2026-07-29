#pragma once
#include QMK_KEYBOARD_H
#include "vnoiram_keycodes.h"

bool process_record_user_jtu(uint16_t keycode, keyrecord_t *record);

// JTU(JIS変換)が現在有効かどうか
bool jtu_is_active(void);
