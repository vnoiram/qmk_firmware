# Include my libraries
SRC += vnoiram_matrix_scan_user.c
SRC += vnoiram_process_record_user.c
SRC += vnoiram_tapping_term.c

# ALT_TAB
# option enable and add src
ifeq ($(strip $(ALT_TAB_BY_LAYER_ENABLE)), yes)
  OPT_DEFS += -DALT_TAB_BY_LAYER_ENABLE
	SRC += vnoiram_alt_tab.c
endif
ifeq ($(strip $(ALT_TAB_ENABLE)), yes)
  OPT_DEFS += -DALT_TAB_ENABLE
	SRC += vnoiram_alt_tab.c
endif

# AUTO_SHIFT
ifeq ($(strip $(AUTO_SHIFT_ENABLE)), yes)
  OPT_DEFS += -DAUTO_SHIFT_ENABLE
	SRC += vnoiram_auto_shift.c
endif
ifeq ($(strip $(MINE_AUTO_SHIFT_ENABLE)), yes)
  OPT_DEFS += -DMINE_AUTO_SHIFT_ENABLE
	SRC += vnoiram_auto_shift.c
endif

# JTU
# option enable and add src
ifeq ($(strip $(JTU_ENABLE)), yes)
  OPT_DEFS += -DJTU_ENABLE
	SRC += jtu_custom_keycodes.c
endif

# leader (disabled: replaced by MY_WIN_* single keycodes)
# ifeq ($(strip $(LEADER_ENABLE)), yes)
# 	SRC += vnoiram_leader.c
# endif
# ifeq ($(strip $(MINE_LEADER_ENABLE)), yes)
#   OPT_DEFS += -DMINE_LEADER_ENABLE
# 	SRC += vnoiram_leader.c
# endif

# ONE_HAND_GAME_ENABLE
ifeq ($(strip $(ONE_HAND_GAME_ENABLE)), yes)
  OPT_DEFS += -DONE_HAND_GAME_ENABLE
	# SRC += vnoiram_one_hand_game.c
endif

# oled
ifeq ($(strip $(MINE_OLED_ENABLE)), yes)
    OPT_DEFS += -DMINE_OLED_ENABLE
    SRC += vnoiram_oled.c
else ifeq ($(strip $(OLED_ENABLE)), yes)
    SRC += vnoiram_oled.c
endif

# POINTING_DEVICE_AUTO_MOUSE_ENABLE
ifeq ($(strip $(POINTING_DEVICE_AUTO_MOUSE_ENABLE)), yes)
  OPT_DEFS += -DPOINTING_DEVICE_AUTO_MOUSE_ENABLE
	# vnoiram_auto_mouse_layer.c: 全行コメントで実質空のため除外
	# SRC += vnoiram_auto_mouse_layer.c
endif

# MINE_MOUSE_GUARD
ifeq ($(strip $(MINE_MOUSE_GUARD_ENABLE)), yes)
  OPT_DEFS += -DMINE_MOUSE_GUARD_ENABLE
	SRC += vnoiram_mouse_guard.c
endif

# TAP_DANCE
ifeq ($(strip $(TAP_DANCE_ENABLE)), yes)
  # Include my fancy rgb functions source here
	SRC += vnoiram_tapping.c
endif

# TO_KEY
# option enable and add src
ifeq ($(strip $(TO_KEY_ENABLE)), yes)
  OPT_DEFS += -DTO_KEY_ENABLE
	SRC += vnoiram_to_key.c
endif

# BSPC_COMBO
ifeq ($(strip $(BSPC_COMBO_ENABLE)), yes)
  OPT_DEFS += -DBSPC_COMBO_ENABLE
	SRC += vnoiram_bspc_combo.c
endif

# SKK+AZIK
ifeq ($(strip $(MINE_SKK_ENABLE)), yes)
  OPT_DEFS += -DMINE_SKK_ENABLE
	SRC += vnoiram_skk.c
endif

ifeq ($(strip $(SKK_NATIVE_ENABLE)),yes)
    ifneq ($(strip $(MINE_SKK_ENABLE)),yes)
        $(error SKK_NATIVE_ENABLE requires MINE_SKK_ENABLE=yes)
    endif
    OPT_DEFS += -DSKK_NATIVE_ENABLE
    SRC += vnoiram_skk_native.c
    ifneq ($(strip $(SKK_NATIVE_DICTIONARY)),)
        OPT_DEFS += -DSKK_NATIVE_DICTIONARY=$(abspath $(SKK_NATIVE_DICTIONARY))
    endif
    UNICODE_ENABLE = yes
    SRC += vnoiram_skk_native_unicode.c
endif
