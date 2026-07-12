// SKK+AZIK 翻訳レイヤ実装 (qmk_skk_azik_spec_v3.2.4.md 準拠)
//
// 仕様からの逸脱(計画 skk_implementation_plan.md で承認済み):
// 1. §9.3 はフィルタ方式で実装: BS は BSPC_COMBO が上流で消費するため、
//    skk_filter_bspc() 経由で判定する。SKK追跡中のBSホールドは
//    OSオートリピートでなくファーム簡易リピート(SKK_BSPC_REPEAT_MS)
// 2. かな系/HENKAN の同定可能な印字キーは素通しせず常に消費+自発送出
//    (下流 MINE_AUTO_SHIFT の hold 化け遮断・OSリピート追跡破綻防止・§11.2順序規約)
// 3. §11.6 は JTU 一元化で置換え: 入力同定は US 解釈固定、自発送出記号は
//    process_record_user_jtu() 直接呼び出し。os_layout 状態は持たない
// 4. 短一致記憶(§7.2規則2)は非コンパイル(SKK_NEED_SHORT_MATCH=0)
// 5. 送り仮名の自動SPC(§5.2.1)は AZIK エントリ送出完了後に発火
// 6. custom キーコード(>= QK_KB_0)は §10 扱い(abandon+素通し)

#include QMK_KEYBOARD_H
#include "vnoiram_skk.h"
#ifdef JTU_ENABLE
#include "jtu_custom_keycodes.h"
#endif
#ifdef CONSOLE_ENABLE
#include "print.h"
#endif

#include "azik_qmk_table.h"
#include "azik_kana_len.h"

#if SKK_NEED_SHORT_MATCH != 0
#error "SKK_NEED_SHORT_MATCH=1: short-match branch (spec 7.2 rule 2) is not implemented"
#endif

/* ================================================================
 * skeleton: 実装は段階的に追加する。現状は全素通し
 * ================================================================ */

bool process_record_user_skk(uint16_t keycode, keyrecord_t *record) {
    (void)keycode;
    (void)record;
    return true;
}

bool skk_filter_bspc(void) {
    return true;
}

bool skk_bspc_repeat_native(void) {
    return true;
}

void skk_on_external_edit(void) {}
