#if defined(ALT_TAB_BY_LAYER_ENABLE) || defined(ALT_TAB_ENABLE)
#  define ALT_TAB_TIMEOUT 85
#endif

#ifdef MINE_SKK_ENABLE
// 初期モード(§2.1): SKK_HIRA/SKK_KATA/SKK_HKATA/SKK_ZEN_EI/SKK_LATIN
#  ifndef SKK_INITIAL_MODE
#    define SKK_INITIAL_MODE SKK_HIRA
#  endif
// モード操作キー(§2.2): 単一キーまたはCtrl/Shift修飾つき単一キー
#  ifndef SKK_KEY_KATA_TOGGLE
#    define SKK_KEY_KATA_TOGGLE KC_TAB
#  endif
#  ifndef SKK_KEY_HKATA_TOGGLE
#    define SKK_KEY_HKATA_TOGGLE LCTL(KC_TAB)
#  endif
#  ifndef SKK_KEY_LATIN
#    define SKK_KEY_LATIN KC_L
#  endif
#  ifndef SKK_KEY_ZEN_EI
#    define SKK_KEY_ZEN_EI LSFT(KC_L)
#  endif
#  ifndef SKK_KEY_ABBREV
#    define SKK_KEY_ABBREV KC_SLSH
#  endif
#  ifndef SKK_KEY_KANA_RETURN
#    define SKK_KEY_KANA_RETURN LCTL(KC_J)
#  endif
#  ifndef SKK_KEY_HENKAN_KATA
#    define SKK_KEY_HENKAN_KATA KC_TAB
#  endif
#  ifndef SKK_KEY_HENKAN_HKATA
#    define SKK_KEY_HENKAN_HKATA LCTL(KC_TAB)
#  endif
#  ifndef SKK_KEY_ZSYM_PREFIX
#    define SKK_KEY_ZSYM_PREFIX KC_Z
#  endif
// 遅延フック(§11.2): 取りこぼし観測時に 10〜30ms へ
#  ifndef SKK_TAP_DELAY_MS
#    define SKK_TAP_DELAY_MS 0
#  endif
#  ifndef SKK_IME_SWITCH_DELAY_MS
#    define SKK_IME_SWITCH_DELAY_MS 0
#  endif
// SKK追跡中のBSホールド簡易リピート間隔(BSPC_COMBO統合)
#  ifndef SKK_BSPC_REPEAT_MS
#    define SKK_BSPC_REPEAT_MS 90
#  endif
#endif
