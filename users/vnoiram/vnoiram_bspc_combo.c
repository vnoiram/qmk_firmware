#include "vnoiram_bspc_combo.h"
#include "vnoiram_layer_enum.h"
#ifdef MINE_AUTO_SHIFT_ENABLE
#include "vnoiram_auto_shift.h"
#endif
#ifdef MINE_SKK_ENABLE
#include "vnoiram_skk.h"
#endif

typedef enum {
    BSPC_IDLE,
    BSPC_PENDING,     // BSPC 押下中、パートナー待ち
    BSPC_REGISTERED,  // BSPC ホールド中（キーリピート）
    BSPC_COMBO,       // コンボ発火済み、BSPC まだ押下中
    BSPC_SKK_REPEAT,  // SKK追跡中のホールド: ファーム簡易リピート(OSリピート不可視対策)
} bspc_state_t;

// SKK統合: ホストへBSを出す直前にSKKの§9.3判定を通す。
// false = SKKが消費(保留のサイレント破棄・▽脱出) → BSを送らない
static inline bool bspc_skk_filter(void) {
#ifdef MINE_SKK_ENABLE
    return skk_filter_bspc();
#else
    return true;
#endif
}

static bspc_state_t bspc_state = BSPC_IDLE;
static uint16_t     bspc_timer = 0;

typedef struct {
    uint16_t partner;
    uint16_t action;
} bspc_combo_entry_t;

static const bspc_combo_entry_t bspc_combos[] = {
#define BSPC_COMBO(p, a) {p, a},
#include "bspc_combo_table.h"
#undef BSPC_COMBO
};

static uint16_t bspc_get_combo(uint16_t kc) {
    for (uint8_t i = 0; i < ARRAY_SIZE(bspc_combos); i++) {
        if (bspc_combos[i].partner == kc)
            return bspc_combos[i].action;
    }
    return 0;
}

// bspc_combo_table.h に無いキーは LT(BSPC_FALLBACK_LAYER, KC_BSPC) 相当で解決する:
// 現在のレイヤスタックに BSPC_FALLBACK_LAYER を重ねたと仮定し、
// 高い方から見て最初に _______ でない層のキーコードを採用する(QMKのlayer_switch_get_layer相当)。
static uint16_t bspc_resolve_action(uint16_t keycode, keyrecord_t *record) {
    uint16_t combo_action = bspc_get_combo(keycode);
    if (combo_action) return combo_action;
#ifdef BSPC_FALLBACK_LAYER
    layer_state_t layers = (layer_state | default_layer_state) | ((layer_state_t)1 << BSPC_FALLBACK_LAYER);
    for (int8_t i = MAX_LAYER - 1; i >= 0; i--) {
        if (layers & ((layer_state_t)1 << i)) {
            uint16_t action = keymap_key_to_keycode(i, record->event.key);
            if (action != KC_TRNS) return action;
        }
    }
#endif
    return 0;
}

bool process_record_user_bspc_combo(uint16_t keycode, keyrecord_t *record) {
    // ---- BSPC ----
    if (keycode == KC_BSPC) {
        if (record->event.pressed) {
            bspc_state = BSPC_PENDING;
            bspc_timer = timer_read();
        } else {
            if      (bspc_state == BSPC_PENDING)    { if (bspc_skk_filter()) tap_code(KC_BSPC); }
            else if (bspc_state == BSPC_REGISTERED) unregister_code(KC_BSPC);
            // BSPC_SKK_REPEAT: 送出済み(簡易リピート中) → 停止のみ
            bspc_state = BSPC_IDLE;
        }
        return false;
    }

    // BSPC 保留/コンボ中でなければコンボ判定は不要(通常タイピングを軽量に)
    if (bspc_state != BSPC_PENDING && bspc_state != BSPC_COMBO) {
        return true;
    }

    uint16_t combo_action = bspc_resolve_action(keycode, record);

    // ---- パートナーキー(コンボ表 or フォールバックレイヤ) ----
    if (combo_action) {
        if (record->event.pressed) {
            // BSPC が先に押されていた → コンボ発火
            bspc_state = BSPC_COMBO;
#ifdef MINE_SKK_ENABLE
            // コンボ送出はSKKを通らない編集操作(§10外部操作) → 追跡クリア
            skk_on_external_edit();
#endif
#ifdef MINE_AUTO_SHIFT_ENABLE
            // auto-shift 対象キーなら hold-detect に委譲（押下時は送出しない）
            if (!process_record_user_auto_shift(combo_action, record)) {
                return false;
            }
#endif
            tap_code16(combo_action);
        } else if (bspc_state == BSPC_COMBO) {
#ifdef MINE_AUTO_SHIFT_ENABLE
            // 対象キーなら release で hold 時間を見て送出（JTU変換込み）
            process_record_user_auto_shift(combo_action, record);
#endif
        }
        return false;  // コンボ中のパートナー押下/リリースは消費
    }

#ifndef BSPC_FALLBACK_LAYER
    // ---- 無関係キー(フォールバックレイヤ未設定時のみ: 従来どおりBSPCを送ってから素通し) ----
    if (record->event.pressed && bspc_state == BSPC_PENDING) {
        if (bspc_skk_filter()) tap_code(KC_BSPC);
        bspc_state = BSPC_IDLE;
    }
#endif

    return true;
}

void bspc_combo_scan(void) {
    if (bspc_state == BSPC_PENDING && timer_elapsed(bspc_timer) > BSPC_COMBO_TIMEOUT) {
#ifdef MINE_SKK_ENABLE
        if (!skk_bspc_repeat_native()) {
            // SKK追跡中: OSオートリピートは追跡から不可視なため、
            // フィルタ経由の1発tapを SKK_BSPC_REPEAT_MS 間隔で繰り返す
            if (bspc_skk_filter()) tap_code(KC_BSPC);
            bspc_state = BSPC_SKK_REPEAT;
            bspc_timer = timer_read();
            return;
        }
#endif
        register_code(KC_BSPC);
        bspc_state = BSPC_REGISTERED;
    }
#ifdef MINE_SKK_ENABLE
    if (bspc_state == BSPC_SKK_REPEAT && timer_elapsed(bspc_timer) > SKK_BSPC_REPEAT_MS) {
        if (bspc_skk_filter()) tap_code(KC_BSPC);
        bspc_timer = timer_read();
    }
#endif
}
