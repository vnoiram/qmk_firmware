#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define ARRAY_SIZE(array) (sizeof(array) / sizeof((array)[0]))

enum { KC_SPC = 0x20, KC_N = 'n', KC_P = 'p', KC_G = 'g', KC_M = 'm', KC_H = 'h', KC_J = 'j' };
enum { KC_ESC = 0x1b, KC_BSPC = 0x08, KC_ENT = 0x0d, KC_TAB = 0x09 };
