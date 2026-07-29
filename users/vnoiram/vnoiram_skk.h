#pragma once
#include QMK_KEYBOARD_H
#include "vnoiram_keycodes.h"

// SKK+AZIK 翻訳レイヤ (qmk_skk_azik_spec_v3.2.4.md 準拠)
// 仕様からの逸脱は vnoiram_skk.c 冒頭コメント参照

bool process_record_user_skk(uint16_t keycode, keyrecord_t *record);

// BSPC_COMBO 統合用 (§9.3 をフィルタ方式で実装):
// bspc_combo がホストへ BS を出す直前に呼ぶ。SKK が §9.3 の判定を行い、
// true = BS を実送出してよい(仕様の「BS素通し」相当)
// false = 送出しない(「消費/サイレント破棄」「▽脱出」相当)
bool skk_filter_bspc(void);

// SKK 追跡中でなければ true = OS オートリピート(register_code)可。
// 追跡中は false = bspc_combo_scan 側の簡易リピートに切り替える
bool skk_bspc_repeat_native(void);

// 上流(bspc_combo のコンボ発火・alt_tab 等)が SKK を通らず編集操作を
// 送出する直前に呼ぶ。§10 動作: 保留破棄+追跡全クリア、HENKAN/▼中は
// prev_kana へ復帰。モード維持・IME 送出なし。冪等
void skk_on_external_edit(void);

// SKK が現在オン(SKK_TOGでオンにした状態、サブモードは問わない)かどうか
bool skk_is_active(void);
