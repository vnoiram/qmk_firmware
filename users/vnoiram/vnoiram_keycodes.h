#pragma once
// keyball 以外(corne 等)でも使えるよう、keyball ライブラリがある場合だけ取り込む
#if __has_include("lib/keyball/keyball.h")
#  include "lib/keyball/keyball.h"
#  ifndef VNOIRAM_KEYCODE_BASE
#    define VNOIRAM_KEYCODE_BASE KEYBALL_SAFE_RANGE
#  endif
#else
#  include "quantum.h"
#  ifndef VNOIRAM_KEYCODE_BASE
#    define VNOIRAM_KEYCODE_BASE SAFE_RANGE
#  endif
#endif

enum custom_keycodes {
  // CTRL_J = VNOIRAM_KEYCODE_BASE,
  // MY_SPACE,
  // MY_RESET,
#if defined(ALT_TAB_ENABLE) || defined(ALT_TAB_BY_LAYER_ENABLE)
  MY_ALT_TAB = VNOIRAM_KEYCODE_BASE,
#ifdef JTU_ENABLE
  JTU_TOGGLE,
#endif
#ifdef TO_KEY_ENABLE
  TO_KEY_TIME,
#endif
#else
  // ALT_TAB disabled
  // ALT_TAB_LEFT,
  // ALT_TAB_UP,
  // ALT_TAB_DOWN,
  // ALT_TAB_RGHT,
  // ALT_TAB_ENT,
  // ALT_TAB_ESC,
#ifdef JTU_ENABLE
  JTU_TOGGLE = VNOIRAM_KEYCODE_BASE,
#ifdef TO_KEY_ENABLE
  TO_KEY_TIME,
#endif
#else
#ifdef TO_KEY_ENABLE
  TO_KEY_TIME = VNOIRAM_KEYCODE_BASE,
#endif
#endif
#endif
#ifdef MINE_LEADER_ENABLE
  MY_LEADER,
#endif
  MY_WIN_ALTF4,
  MY_WIN_FQUIT,
  MY_WIN_RECYCLE,
  MY_WIN_NOTE,
#ifdef MINE_SKK_ENABLE
  SKK_TOG,
#endif
  VNOIRAM_SAFE_RANGE,
};
