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
#ifdef SKK_NATIVE_ENABLE
#    include "vnoiram_skk_native.h"
#endif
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
 * モード・状態 (§2, §12)
 * ================================================================ */

// mods4: 左右を畳み込んだ4カテゴリ修飾(§11.3)。MOD_MASK_*(8bit)とは別物
#define SKK_M_CTRL 0x1
#define SKK_M_SFT  0x2
#define SKK_M_ALT  0x4
#define SKK_M_GUI  0x8

enum {
    SKK_OFF,
    SKK_HIRA,
    SKK_KATA,
    SKK_HKATA,
    SKK_ZEN_EI,
    SKK_LATIN,
    SKK_ABBREV,
    SKK_HENKAN,
};

static uint8_t skk_mode      = SKK_OFF;
static uint8_t skk_prev_kana = SKK_HIRA; // HENKAN復帰先(§2.1)
static bool    skk_kouho;                // ▼フラグ(§5.3)
static bool    skk_okuri_wait;           // 送り待ち(§5.2.1)
static bool    skk_okuri_fire_pending;   // emission完了後の自動SPC予約(逸脱5)
static bool    skk_zenei_dirty;          // ZEN_EIの入力有無(§4.4)

// 未確定スタック(§9.1): 各要素1byte。'a'..'z' = 不成立子音(BS復帰用に文字を保持)、
// 0xFF = かな/数字・記号1文字ぶんのユニット(かな長2は2要素)
#define SKK_STACK_MAX 32
#define SKK_ELEM_UNIT 0xFF
static uint8_t skk_stack[SKK_STACK_MAX];
static uint8_t skk_stack_len;

static char    skk_cbuf[2];     // 子音保留バッファ(§9.2、最大2)
static uint8_t skk_cbuf_len;

static char    skk_pending[SKK_AZIK_MAX_IN]; // AZIK保留(§7.2、最大4)
static uint8_t skk_pending_len;
static bool    skk_pending_sent; // 送出済みフラグ(BS復帰由来§9.3。このとき保留は1文字)

// リリース消費ビットマップ(§11.4)
static uint8_t skk_suppressed[(MATRIX_ROWS * MATRIX_COLS + 7) / 8];

// modガード(§11.1、深さカウンタ式)
static uint8_t skk_guard_real, skk_guard_weak, skk_guard_depth;

// host_preedit(§3.0): IME上に未確定文字が存在するか
static bool skk_host_preedit(void) {
    return skk_stack_len > 0 || skk_cbuf_len > 0;
}

static bool skk_mode_is_kana(uint8_t m) {
    return m == SKK_HIRA || m == SKK_KATA || m == SKK_HKATA;
}

/* ================================================================
 * suppressed ビットマップ (§11.4)
 * ================================================================ */

static void skk_suppress_set(keyrecord_t *rec) {
    uint16_t idx = (uint16_t)rec->event.key.row * MATRIX_COLS + rec->event.key.col;
    if (idx >= MATRIX_ROWS * MATRIX_COLS) return;
    skk_suppressed[idx >> 3] |= (uint8_t)(1 << (idx & 7));
}

// 解放イベント: bitが立っていれば消費(trueを返しクリア)、なければ素通し
static bool skk_suppress_check_clear(keyrecord_t *rec) {
    uint16_t idx = (uint16_t)rec->event.key.row * MATRIX_COLS + rec->event.key.col;
    if (idx >= MATRIX_ROWS * MATRIX_COLS) return false;
    uint8_t mask = (uint8_t)(1 << (idx & 7));
    if (skk_suppressed[idx >> 3] & mask) {
        skk_suppressed[idx >> 3] &= ~mask;
        return true;
    }
    return false;
}

/* ================================================================
 * 送出プリミティブ (§11.1, §11.2 + 逸脱3)
 * ================================================================ */

static void skk_tap_delay(void) {
#if SKK_TAP_DELAY_MS > 0
    wait_ms(SKK_TAP_DELAY_MS);
#endif
}

static void skk_guard_begin(void) {
    if (skk_guard_depth++ == 0) {
        skk_guard_real = get_mods();
        skk_guard_weak = get_weak_mods();
        clear_mods();
        clear_weak_mods();
        send_keyboard_report(); // 「修飾なし」をホストに確定してからtap(§11.1)
    }
}

static void skk_guard_end(void) {
    if (--skk_guard_depth == 0) {
        set_mods(skk_guard_real);
        set_weak_mods(skk_guard_weak);
        send_keyboard_report();
    }
}

static void skk_send_key(uint16_t kc) {
    skk_guard_begin();
    tap_code16(kc);
    skk_tap_delay();
    skk_guard_end();
}

// 確定シーケンス(§2の表): HIRA/HENKAN→Enter、KATA→F7+Enter、HKATA→F8+Enter、ZEN_EI→F9+Enter
static void skk_send_commit_seq(uint8_t mode) {
    skk_guard_begin();
    switch (mode) {
        case SKK_KATA:   tap_code(KC_F7); skk_tap_delay(); break;
        case SKK_HKATA:  tap_code(KC_F8); skk_tap_delay(); break;
        case SKK_ZEN_EI: tap_code(KC_F9); skk_tap_delay(); break;
        default: break;
    }
    tap_code(KC_ENT);
    skk_tap_delay();
    skk_guard_end();
}

// IME ON/OFF 明示送信(§1.3): ON=変換→かな、OFF=無変換→英数 の順次tap
static void skk_send_ime(bool on) {
    skk_guard_begin();
    tap_code(on ? KC_INT4 : KC_INT5);
    skk_tap_delay();
    tap_code(on ? KC_LNG1 : KC_LNG2);
    skk_tap_delay();
    skk_guard_end();
#if SKK_IME_SWITCH_DELAY_MS > 0
    wait_ms(SKK_IME_SWITCH_DELAY_MS);
#endif
}

// ASCII → US解釈の(keycode, shift要否)。同定不能はfalse
static bool skk_ascii_to_key(char c, uint16_t *kc, bool *sft) {
    *sft = false;
    if (c >= 'a' && c <= 'z') { *kc = KC_A + (c - 'a'); return true; }
    if (c >= 'A' && c <= 'Z') { *kc = KC_A + (c - 'A'); *sft = true; return true; }
    if (c == '0') { *kc = KC_0; return true; }
    if (c >= '1' && c <= '9') { *kc = KC_1 + (c - '1'); return true; }
    switch (c) {
        case ' ':  *kc = KC_SPC;  return true;
        case '!':  *kc = KC_1;    *sft = true; return true;
        case '@':  *kc = KC_2;    *sft = true; return true;
        case '#':  *kc = KC_3;    *sft = true; return true;
        case '$':  *kc = KC_4;    *sft = true; return true;
        case '%':  *kc = KC_5;    *sft = true; return true;
        case '^':  *kc = KC_6;    *sft = true; return true;
        case '&':  *kc = KC_7;    *sft = true; return true;
        case '*':  *kc = KC_8;    *sft = true; return true;
        case '(':  *kc = KC_9;    *sft = true; return true;
        case ')':  *kc = KC_0;    *sft = true; return true;
        case '-':  *kc = KC_MINS; return true;
        case '_':  *kc = KC_MINS; *sft = true; return true;
        case '=':  *kc = KC_EQL;  return true;
        case '+':  *kc = KC_EQL;  *sft = true; return true;
        case '[':  *kc = KC_LBRC; return true;
        case '{':  *kc = KC_LBRC; *sft = true; return true;
        case ']':  *kc = KC_RBRC; return true;
        case '}':  *kc = KC_RBRC; *sft = true; return true;
        case '\\': *kc = KC_BSLS; return true;
        case '|':  *kc = KC_BSLS; *sft = true; return true;
        case ';':  *kc = KC_SCLN; return true;
        case ':':  *kc = KC_SCLN; *sft = true; return true;
        case '\'': *kc = KC_QUOT; return true;
        case '"':  *kc = KC_QUOT; *sft = true; return true;
        case '`':  *kc = KC_GRV;  return true;
        case '~':  *kc = KC_GRV;  *sft = true; return true;
        case ',':  *kc = KC_COMM; return true;
        case '<':  *kc = KC_COMM; *sft = true; return true;
        case '.':  *kc = KC_DOT;  return true;
        case '>':  *kc = KC_DOT;  *sft = true; return true;
        case '/':  *kc = KC_SLSH; return true;
        case '?':  *kc = KC_SLSH; *sft = true; return true;
    }
    return false;
}

// ASCII 1文字送出。記号は JTU 経由(逸脱3)、英字は直接tap。
// weak shift は1文字単位で report を送って制御
static void skk_send_ascii_char(char c) {
    uint16_t kc;
    bool     sft;
    if (!skk_ascii_to_key(c, &kc, &sft)) return;

    skk_guard_begin();
    bool handled = false;
#ifdef JTU_ENABLE
    if (!(kc >= KC_A && kc <= KC_Z)) {
        // 英字以外(数字・記号)は JTU に委譲(is_jtu_active に応じて JIS 変換)。
        // ガード内で mods はクリア済みのため jtu 側の lshift 判定は false になり、
        // S(kc) を渡すことで as_sft 側の経路を確実に通す
        keyrecord_t fake   = {0};
        fake.event.pressed = true;
        handled = !process_record_user_jtu(sft ? S(kc) : kc, &fake);
    }
#endif
    if (!handled) {
        if (sft) {
            add_weak_mods(MOD_BIT(KC_LSFT));
            send_keyboard_report();
        }
        tap_code(kc);
        if (sft) {
            del_weak_mods(MOD_BIT(KC_LSFT));
            send_keyboard_report();
        }
    }
    skk_tap_delay();
    skk_guard_end();
}

/* ================================================================
 * 入力同定 (§11.6入力側・US解釈固定 — 逸脱3)
 * ================================================================ */

// (keycode, mods4) → ASCII。Shift+英字は▽開始で先取りされるためここでは非対象。
// 同定不能は 0
static char skk_identify(uint16_t base, uint8_t mods4) {
    if (mods4 & ~(uint8_t)SKK_M_SFT) return 0;
    bool sft = (mods4 & SKK_M_SFT) != 0;
    if (base >= KC_A && base <= KC_Z) return sft ? 0 : (char)('a' + (base - KC_A));
    if (base >= KC_1 && base <= KC_0) {
        static const char plain[10] PROGMEM = "1234567890";
        static const char shift[10] PROGMEM = "!@#$%^&*()";
        uint8_t i = base - KC_1;
        return (char)pgm_read_byte(sft ? &shift[i] : &plain[i]);
    }
    switch (base) {
        case KC_SPC:  return sft ? 0 : ' ';
        case KC_MINS: return sft ? '_' : '-';
        case KC_EQL:  return sft ? '+' : '=';
        case KC_LBRC: return sft ? '{' : '[';
        case KC_RBRC: return sft ? '}' : ']';
        case KC_BSLS: return sft ? '|' : '\\';
        case KC_SCLN: return sft ? ':' : ';';
        case KC_QUOT: return sft ? '"' : '\'';
        case KC_GRV:  return sft ? '~' : '`';
        case KC_COMM: return sft ? '<' : ',';
        case KC_DOT:  return sft ? '>' : '.';
        case KC_SLSH: return sft ? '?' : '/';
    }
    return 0;
}

/* ================================================================
 * 未確定文字追跡 (§9.1, §9.2)
 * ================================================================ */

static void skk_clear_tracking(void) {
    skk_stack_len          = 0;
    skk_cbuf_len           = 0;
    skk_pending_len        = 0;
    skk_pending_sent       = false;
    skk_okuri_wait         = false;
    skk_okuri_fire_pending = false;
    skk_kouho              = false;
}

// スタックpush。満杯なら現モードの確定シーケンスで強制確定+全クリア(§9.1)。
// ▽中はprev_kanaへ遷移してからpushする
static void skk_stack_push(uint8_t e) {
    if (skk_stack_len >= SKK_STACK_MAX) {
        skk_send_commit_seq(skk_mode);
        bool was_henkan = (skk_mode == SKK_HENKAN);
        skk_stack_len   = 0;
        skk_cbuf_len    = 0;
        if (was_henkan) {
            skk_mode       = skk_prev_kana;
            skk_kouho      = false;
            skk_okuri_wait = false;
        }
    }
    skk_stack[skk_stack_len++] = e;
}

static void skk_push_units(uint8_t n) {
    while (n--) skk_stack_push(SKK_ELEM_UNIT);
}

static void skk_push_zanchi(char c) {
    skk_stack_push((uint8_t)c); // 不成立残置(preedit_units +0 相当、§9.2)
}

static bool skk_is_vowel(char c) {
    return c == 'a' || c == 'i' || c == 'u' || c == 'e' || c == 'o';
}

static bool skk_is_cluster2(char c0, char c1) {
    for (uint8_t i = 0; i < SKK_CLUSTER_COUNT; i++) {
        if ((char)pgm_read_byte(&skk_clusters[i][0]) == c0 &&
            (char)pgm_read_byte(&skk_clusters[i][1]) == c1) return true;
    }
    return false;
}

// かな長(§9.4): (子音保留, 母音) が kana_len2 表にあれば2、なければ1
static uint8_t skk_kana_len(const char *cb, uint8_t n, char v) {
    for (uint8_t i = 0; i < SKK_KANA_LEN2_COUNT; i++) {
        if ((char)pgm_read_byte(&skk_kana_len2[i].v) != v) continue;
        char c0 = (char)pgm_read_byte(&skk_kana_len2[i].c[0]);
        char c1 = (char)pgm_read_byte(&skk_kana_len2[i].c[1]);
        if (n == 1 && c1 == '\0' && c0 == cb[0]) return 2;
        if (n == 2 && c0 == cb[0] && c1 == cb[1]) return 2;
    }
    return 1;
}

// トラッカーのかな成立イベント(§9.2)
enum {
    SKK_EV_NONE,   // 成立なし(保留継続・残置)
    SKK_EV_KANA,   // かな成立(「ん」以外)
    SKK_EV_KANA_N, // 「ん」成立(§5.2.1: 送り待ちは発火せず継続)
    SKK_EV_UNIT,   // 数字・記号ユニット
};

// 送出1文字ごとの追跡状態遷移(§9.2の表)
static uint8_t skk_track_char(char c) {
    if (c >= 'a' && c <= 'z') {
        if (skk_is_vowel(c)) {
            if (skk_cbuf_len) {
                uint8_t n    = skk_kana_len(skk_cbuf, skk_cbuf_len, c);
                skk_cbuf_len = 0;
                skk_push_units(n);
            } else {
                skk_push_units(1);
            }
            return SKK_EV_KANA;
        }
        // 子音
        if (skk_cbuf_len == 0) {
            skk_cbuf[0]  = c;
            skk_cbuf_len = 1;
            return SKK_EV_NONE;
        }
        if (skk_cbuf_len == 1) {
            char p0 = skk_cbuf[0];
            if (p0 == 'n' && c == 'n') { // nn → ん
                skk_cbuf_len = 0;
                skk_push_units(1);
                return SKK_EV_KANA_N;
            }
            if (p0 == c) { // 同一子音連続(nn除く) → っ、保留は新子音
                skk_push_units(1);
                skk_cbuf[0] = c;
                return SKK_EV_KANA;
            }
            if (skk_is_cluster2(p0, c)) { // 拗音クラスタ → 2文字保留
                skk_cbuf[1]  = c;
                skk_cbuf_len = 2;
                return SKK_EV_NONE;
            }
            if (p0 == 'n' && c != 'y') { // nの後に母音・y以外 → ん、保留は新子音
                skk_push_units(1);
                skk_cbuf[0] = c;
                return SKK_EV_KANA_N;
            }
            // その他の異種子音連続 → 先行子音を不成立残置、保留は新子音
            skk_push_zanchi(p0);
            skk_cbuf[0] = c;
            return SKK_EV_NONE;
        }
        // クラスタ2文字保留中に子音: 1文字目を残置し、2文字目+新子音で再判定
        {
            char p1 = skk_cbuf[1];
            skk_push_zanchi(skk_cbuf[0]);
            skk_cbuf[0]  = p1;
            skk_cbuf_len = 1;
            return skk_track_char(c);
        }
    }
    // 非英字(数字・記号・'-'等): 先行保留を解決してから unit push
    if (skk_cbuf_len) {
        if (skk_cbuf_len == 1 && skk_cbuf[0] == 'n') { // n+非英字 → ん成立(n- → んー)
            skk_cbuf_len = 0;
            skk_push_units(1);
        } else {
            for (uint8_t i = 0; i < skk_cbuf_len; i++) skk_push_zanchi(skk_cbuf[i]);
            skk_cbuf_len = 0;
        }
    }
    skk_push_units(1);
    return SKK_EV_UNIT;
}

/* ================================================================
 * トラッカー連動送出 (§7.1送出方式)
 * ================================================================ */

// 1文字送出+追跡。AZIK出力・保留吐き出し・G2読みは必ずこれを通す
static void skk_emit_char(char c) {
    skk_send_ascii_char(c);
    uint8_t ev = skk_track_char(c);
    // 送り待ち(§5.2.1): 「ん」以外のかな成立で発火予約。実発火はemission完了後(逸脱5)
    if (ev == SKK_EV_KANA && skk_mode == SKK_HENKAN && skk_okuri_wait) {
        skk_okuri_fire_pending = true;
    }
}

static void skk_send_str_P(const uint8_t *p, uint8_t n) {
    while (n--) skk_emit_char((char)pgm_read_byte(p++));
}

static void skk_send_str(const char *s) {
    while (*s) skk_emit_char(*s++);
}

/* ================================================================
 * 確定・取消の共通手順 (§3.0, §6.1, §10)
 * ================================================================ */

// 未送出AZIK保留の吐き出し(§3.0手順①)。送出済み保留(BS復帰由来)は
// IME上に既存のため吐かずにクリアのみ(§5.1)
static void skk_flush_local_pending(void) {
    if (skk_pending_sent) {
        skk_pending_len  = 0;
        skk_pending_sent = false;
        return;
    }
    if (!skk_pending_len) return;
    char    buf[SKK_AZIK_MAX_IN];
    uint8_t n = skk_pending_len;
    memcpy(buf, skk_pending, n);
    skk_pending_len = 0;
    for (uint8_t i = 0; i < n; i++) skk_emit_char(buf[i]);
}

// 未確定確定(§3.0): 吐き出し → host_preedit真なら遷移元モードの確定シーケンス
static void skk_commit_preedit(void) {
    skk_flush_local_pending();
    if (skk_host_preedit()) skk_send_commit_seq(skk_mode);
    skk_clear_tracking();
}

// z拡張前段専用(§6.1): トリガー保留は消費済みクリア(吐かない)。
// 発火前から存在していた host_preedit のみ確定
static void skk_commit_host_preedit_only(void) {
    skk_pending_len  = 0;
    skk_pending_sent = false;
    if (skk_host_preedit()) skk_send_commit_seq(skk_mode);
    skk_clear_tracking();
}

// 取消(§3.0): 未送出保留は破棄、host_preedit真ならESC送出。
// 何かした(=物理ESCを消費すべき)なら true
static bool skk_cancel_preedit(void) {
    bool did = false;
    if (skk_pending_len && !skk_pending_sent) did = true;
    skk_pending_len  = 0;
    skk_pending_sent = false;
    if (skk_host_preedit()) {
        skk_send_key(KC_ESC);
        did = true;
    }
    skk_clear_tracking();
    return did;
}

// §10動作: 保留破棄+追跡全クリア+HENKAN/▼中はprev_kanaへ。モード維持・IME送出なし
static void skk_abandon(void) {
    bool was_henkan = (skk_mode == SKK_HENKAN);
    skk_clear_tracking();
    skk_zenei_dirty = false;
    if (was_henkan) skk_mode = skk_prev_kana;
}

void skk_on_external_edit(void) {
#ifdef SKK_NATIVE_ENABLE
    if (skk_native_is_active()) skk_native_cancel();
#endif
    if (skk_mode != SKK_OFF) skk_abandon();
}


// get skk mode on/off
bool skk_is_active(void) {
#ifdef SKK_NATIVE_ENABLE
    if (skk_native_is_active()) return true;
#endif
    return skk_mode != SKK_OFF;
}

/* ================================================================
 * 照合層 (§7.2, §7.3, §6.1)
 * ================================================================ */

enum {
    SKK_MATCH_NONE,
    SKK_MATCH_AZIK,
    SKK_MATCH_G1,
    SKK_MATCH_G2,
};

typedef struct {
    uint8_t        kind;   // exact ヒットの種別
    const uint8_t *out_p;  // AZIK: 出力キー列(PROGMEM)
    uint8_t        out_len;
    char           g1sym;
    const char    *g2yomi; // 文字列リテラル(RAM)
    bool           longer; // より長いエントリの真の前方一致あり
} skk_match_t;

// blob(+かな系のみz拡張)を線形走査し exact/longer を判定(§7.2)
static void skk_match(const char *seq, uint8_t len, bool with_zext, skk_match_t *m) {
    m->kind   = SKK_MATCH_NONE;
    m->longer = false;

    const uint8_t *p = azik_blob;
    uint8_t        hdr;
    while ((hdr = pgm_read_byte(p)) != 0) {
        uint8_t in_len  = hdr >> 5;
        uint8_t out_len = hdr & 0x1F;
        if (in_len >= len) {
            bool pref = true;
            for (uint8_t i = 0; i < len; i++) {
                if ((char)pgm_read_byte(p + 1 + i) != seq[i]) { pref = false; break; }
            }
            if (pref) {
                if (in_len == len) {
                    m->kind    = SKK_MATCH_AZIK;
                    m->out_p   = p + 1 + in_len;
                    m->out_len = out_len;
                } else {
                    m->longer = true;
                }
            }
        }
        p += 1 + in_len + out_len;
    }

    if (!with_zext) return;

    for (uint8_t i = 0; i < ARRAY_SIZE(zext_g1); i++) {
        char    in[3];
        in[0] = (char)pgm_read_byte(&zext_g1[i].in[0]);
        in[1] = (char)pgm_read_byte(&zext_g1[i].in[1]);
        in[2] = '\0';
        uint8_t in_len = in[1] ? 2 : 1;
        if (in_len >= len && memcmp(in, seq, len) == 0) {
            if (in_len == len) {
                m->kind  = SKK_MATCH_G1;
                m->g1sym = (char)pgm_read_byte(&zext_g1[i].key);
            } else {
                m->longer = true;
            }
        }
    }
    for (uint8_t i = 0; i < ARRAY_SIZE(zext_g2); i++) {
        const char *in     = (const char *)pgm_read_ptr(&zext_g2[i].in);
        uint8_t     in_len = (uint8_t)strlen(in);
        if (in_len >= len && memcmp(in, seq, len) == 0) {
            if (in_len == len) {
                m->kind   = SKK_MATCH_G2;
                m->g2yomi = (const char *)pgm_read_ptr(&zext_g2[i].yomi);
            } else {
                m->longer = true;
            }
        }
    }
}

// --- z拡張発火(§6.1) ---

// G1: 前段確定(トリガー保留は吐かない) → 記号 → Enter で即確定。モード維持
static void skk_fire_g1(char sym) {
    skk_commit_host_preedit_only();
    skk_send_ascii_char(sym);
    skk_send_key(KC_ENT);
}

// G2: 前段確定 → HENKANへ内部遷移 → 読みをトラッカー経由でpush → SPC → ▼ON
static void skk_fire_g2(const char *yomi) {
    skk_commit_host_preedit_only();
    skk_prev_kana = skk_mode;
    skk_mode      = SKK_HENKAN;
    skk_send_str(yomi);
    skk_send_key(KC_SPC);
    skk_kouho = true;
}

static void skk_fire(const skk_match_t *m) {
    switch (m->kind) {
        case SKK_MATCH_AZIK: skk_send_str_P(m->out_p, m->out_len); break;
        case SKK_MATCH_G1:   skk_fire_g1(m->g1sym); break;
        case SKK_MATCH_G2:   skk_fire_g2(m->g2yomi); break;
    }
}

// 可変長プレフィックス照合(§7.2の4分岐、SHORT_MATCH=0につき3分岐)。
// テーブルが処理した(発火 or 保留)なら true。false なら呼び出し元が c を処理する
// (両ミス時の吐き出しは実行済み)
static bool skk_matcher_feed(char c, bool with_zext) {
    skk_match_t m;

    if (skk_pending_sent) {
        // BS復帰後の送出済み保留: 次の1打鍵の完全一致のみ(§7.2)
        char seq[2] = {skk_pending[0], c};
        skk_match(seq, 2, with_zext, &m);
        skk_pending_len  = 0;
        skk_pending_sent = false;
        if (m.kind != SKK_MATCH_NONE) {
            skk_send_key(KC_BSPC); // IME上の当該子音を消してから出力送出
            skk_cbuf_len = 0;      // 追跡上も消す
            skk_fire(&m);
            return true;
        }
        // ミス: 吐き出し不要(IME上に既存)。新キーを1打鍵目として続行
    } else if (skk_pending_len) {
        char seq[SKK_AZIK_MAX_IN + 1];
        memcpy(seq, skk_pending, skk_pending_len);
        seq[skk_pending_len] = c;
        skk_match(seq, skk_pending_len + 1, with_zext, &m);
        if (m.kind != SKK_MATCH_NONE) {
            skk_pending_len = 0;
            skk_fire(&m);
            return true;
        }
        if (m.longer) {
            skk_pending[skk_pending_len++] = c;
            return true;
        }
        skk_flush_local_pending(); // 両ミス: 吐き出し → cを1打鍵目として再判定
    }

    skk_match(&c, 1, with_zext, &m);
    if (m.kind != SKK_MATCH_NONE) {
        skk_fire(&m);
        return true;
    }
    if (m.longer) {
        skk_pending[0]  = c;
        skk_pending_len = 1;
        return true;
    }
    return false;
}

// 送り待ちの自動SPC実発火(§5.2.1、逸脱5: emission完了後)
static void skk_okuri_fire_check(void) {
    if (!skk_okuri_fire_pending) return;
    skk_okuri_fire_pending = false;
    skk_okuri_wait         = false;
    skk_flush_local_pending(); // 未送出保留を吐いてから変換開始(§5.2と同旨)
    skk_send_key(KC_SPC);
    skk_kouho = true;
}

// 同定済み文字をAZIK層へ。テーブル非対象なら通常送出(トラッカー経由)
static void skk_feed_char(char c) {
    bool with_zext = (skk_mode != SKK_HENKAN); // z拡張はかな系のみ(§6.1)
    if (!skk_matcher_feed(c, with_zext)) skk_emit_char(c);
    skk_okuri_fire_check();
}

/* ================================================================
 * モード操作キー (§2.2, §11.3, §7.3)
 * ================================================================ */

enum {
    SKK_MK_NONE,
    SKK_MK_KATA_TOG,
    SKK_MK_HKATA_TOG,
    SKK_MK_LATIN,
    SKK_MK_ZEN_EI,
    SKK_MK_ABBREV,
    SKK_MK_KANA_RET,
};

// 定義キー(単一キー or Ctrl/Shift修飾つき)との完全一致判定(§11.3)
static bool skk_key_matches(uint16_t def, uint16_t base, uint8_t mods4) {
    uint8_t  dm = 0;
    uint16_t dk = def;
    if (dk >= QK_MODS && dk <= QK_MODS_MAX) {
        dm = QK_MODS_GET_MODS(dk) & 0x0F;
        dk = QK_MODS_GET_BASIC_KEYCODE(dk);
    }
    return base == dk && mods4 == dm;
}

// モード操作キー判定。かな系+HENKANで全キー有効、
// ZEN_EI/LATIN/ABBREVは脱出キー(Ctrl+j)のみ(§2.2)
static uint8_t skk_mode_key_action(uint16_t base, uint8_t mods4) {
    if (skk_key_matches(SKK_KEY_KANA_RETURN, base, mods4)) return SKK_MK_KANA_RET;
    if (!skk_mode_is_kana(skk_mode) && skk_mode != SKK_HENKAN) return SKK_MK_NONE;
    if (skk_mode == SKK_HENKAN) {
        if (skk_key_matches(SKK_KEY_HENKAN_KATA, base, mods4)) return SKK_MK_KATA_TOG;
        if (skk_key_matches(SKK_KEY_HENKAN_HKATA, base, mods4)) return SKK_MK_HKATA_TOG;
    } else {
        if (skk_key_matches(SKK_KEY_KATA_TOGGLE, base, mods4)) return SKK_MK_KATA_TOG;
        if (skk_key_matches(SKK_KEY_HKATA_TOGGLE, base, mods4)) return SKK_MK_HKATA_TOG;
    }
    if (skk_key_matches(SKK_KEY_LATIN, base, mods4)) return SKK_MK_LATIN;
    if (skk_key_matches(SKK_KEY_ZEN_EI, base, mods4)) return SKK_MK_ZEN_EI;
    if (skk_key_matches(SKK_KEY_ABBREV, base, mods4)) return SKK_MK_ABBREV;
    return SKK_MK_NONE;
}

// 単打(修飾なし)モード操作キーか(§7.3: 保留非空なら照合優先の対象)
static bool skk_mode_key_single(uint8_t action) {
    switch (action) {
        case SKK_MK_LATIN:  return (uint16_t)SKK_KEY_LATIN < (uint16_t)QK_MODS;
        case SKK_MK_ABBREV: return (uint16_t)SKK_KEY_ABBREV < (uint16_t)QK_MODS;
        default:            return false;
    }
}

// モード操作の実行(§3.1遷移表・§8)。常に消費
static void skk_handle_mode_key(uint8_t action) {
    switch (action) {
        case SKK_MK_KATA_TOG:
            if (skk_mode == SKK_HENKAN) {
                // ▽中Tab: 保留吐き出し→F7+Enter(KATA式確定)→prev_kana(§5.2)
                skk_okuri_wait = false;
                skk_flush_local_pending();
                if (skk_host_preedit()) skk_send_commit_seq(SKK_KATA);
                skk_clear_tracking();
                skk_mode = skk_prev_kana;
            } else {
                skk_commit_preedit();
                skk_mode = (skk_mode == SKK_HIRA) ? SKK_KATA : SKK_HIRA; // KATA/HKATA→HIRA
            }
            break;
        case SKK_MK_HKATA_TOG:
            if (skk_mode == SKK_HENKAN) {
                skk_okuri_wait = false;
                skk_flush_local_pending();
                if (skk_host_preedit()) skk_send_commit_seq(SKK_HKATA);
                skk_clear_tracking();
                skk_mode = skk_prev_kana;
            } else {
                skk_commit_preedit();
                skk_mode = (skk_mode == SKK_HKATA) ? SKK_HIRA : SKK_HKATA;
            }
            break;
        case SKK_MK_LATIN:
            skk_commit_preedit();
            skk_send_ime(false);
            skk_mode = SKK_LATIN;
            break;
        case SKK_MK_ZEN_EI:
            skk_commit_preedit();
            skk_zenei_dirty = false;
            skk_mode        = SKK_ZEN_EI;
            break;
        case SKK_MK_ABBREV:
            skk_commit_preedit();
            skk_send_ime(false);
            skk_mode = SKK_ABBREV;
            break;
        case SKK_MK_KANA_RET: // Ctrl+j(§8)
            switch (skk_mode) {
                case SKK_HENKAN:
                    skk_commit_preedit();
                    skk_mode = skk_prev_kana;
                    break;
                case SKK_ZEN_EI:
                    if (skk_zenei_dirty) {
                        skk_send_commit_seq(SKK_ZEN_EI);
                        skk_zenei_dirty = false;
                    }
                    skk_mode = SKK_HIRA;
                    break;
                case SKK_LATIN:
                    skk_send_ime(true);
                    skk_mode = SKK_HIRA;
                    break;
                case SKK_ABBREV:
                    skk_send_ime(true); // 消費(文字送出なし)→IME ON→HIRA(§4.6)
                    skk_mode = SKK_HIRA;
                    break;
                default: // かな系: 何もしない(かなモード宣言)
                    break;
            }
            break;
    }
}

/* ================================================================
 * §10: 修飾つき打鍵・マウス系・customキーコード
 * ================================================================ */

static bool skk_is_external(uint16_t base, uint8_t mods4) {
    if (mods4 & (SKK_M_CTRL | SKK_M_ALT | SKK_M_GUI)) return true; // Shift単独は対象外
    if (IS_MOUSE_KEYCODE(base)) return true;
    if (base >= QK_KB_0) return true; // keyball独自+customキーコード(逸脱6)
    return false;
}

/* ================================================================
 * ▼(候補選択)ハンドラ (§5.3)
 * ================================================================ */

static bool skk_process_key(uint16_t base, uint8_t mods4); // 前方宣言(synthetic再投入)

// 戻り値: 消費したか
static bool skk_handle_kouho(uint16_t base, uint8_t mods4) {
    // Tab/Ctrl+Tab は候補操作としてIMEに委譲(§8)
    if (base == KC_TAB && (mods4 == 0 || mods4 == SKK_M_CTRL)) return false;

    // Ctrl+j → Enterに変換して送出(§5.3)
    if (skk_key_matches(SKK_KEY_KANA_RETURN, base, mods4)) {
        skk_send_key(KC_ENT);
        skk_clear_tracking();
        skk_mode = skk_prev_kana;
        return true;
    }

    // 修飾つき/マウス/custom → §10 → prev_kana
    if (skk_is_external(base, mods4)) {
        skk_abandon();
        return false;
    }

    if (mods4 == 0) {
        switch (base) {
            case KC_ENT: // 素通し + ▼/▽解除 → prev_kana
                skk_clear_tracking();
                skk_mode = skk_prev_kana;
                return false;
            case KC_ESC: // 素通し + ▼解除 → ▽(追跡維持)
                skk_kouho = false;
                return false;
            case KC_SPC:
            case KC_UP:
            case KC_DOWN:
            case KC_LEFT:
            case KC_RGHT:
                return false; // 候補巡回・選択に委ねる
        }
        if (base >= KC_1 && base <= KC_0) return false; // 数字素通し(候補番号選択)
    }

    // 英字(Shift含む)・同定可能記号 → 明示確定+新規処理(v3.2.3)
    bool reproc = (base >= KC_A && base <= KC_Z && (mods4 == 0 || mods4 == SKK_M_SFT)) ||
                  (skk_identify(base, mods4) != 0);
    if (reproc) {
        skk_send_key(KC_ENT); // IMEの自動確定に頼らずQMKが確定させる
        skk_clear_tracking();
        skk_mode = skk_prev_kana;
        skk_process_key(base, mods4); // synthetic再投入(§11.4規約5)
        return true;
    }

    return false; // その他(Fキー等)素通し
}

/* ================================================================
 * モード別ハンドラ (§4, §5)
 * ================================================================ */

// かな系+HENKAN統合(§4.1〜4.3, §5.1, §5.2)。戻り値: 消費したか
static bool skk_handle_kana(uint16_t base, uint8_t mods4) {
    // ▽開始/送り待ち: Shift+英字(§5.1)。SKK_KEY_LATINの単打形(l)は除外
    if (mods4 == SKK_M_SFT && base >= KC_A && base <= KC_Z &&
        !((uint16_t)SKK_KEY_LATIN < (uint16_t)QK_MODS && base == (uint16_t)SKK_KEY_LATIN)) {
        char c = (char)('a' + (base - KC_A));
        if (skk_mode == SKK_HENKAN) {
            skk_okuri_wait = true; // 送り待ちON(§5.2.1)。保留はAZIK層で継続
        } else {
            skk_commit_preedit(); // 未送出保留は吐き出し、送出済みはクリア(§5.1)
            skk_prev_kana = skk_mode;
            skk_mode      = SKK_HENKAN;
        }
        skk_feed_char(c);
        return true;
    }

    // Enter: 未確定確定(自送出)。全空なら素通し(§4.1)。▽中はprev_kanaへ(§5.2)
    if (base == KC_ENT && mods4 == 0) {
        if (!skk_host_preedit() && !skk_pending_len) return false;
        bool was_henkan = (skk_mode == SKK_HENKAN);
        skk_commit_preedit();
        if (was_henkan) skk_mode = skk_prev_kana;
        return true;
    }

    // ESC: 取消規則(§3.0)。全空なら素通し。▽中はprev_kanaへ
    if (base == KC_ESC && mods4 == 0) {
        bool was_henkan = (skk_mode == SKK_HENKAN);
        bool did        = skk_cancel_preedit();
        if (was_henkan) skk_mode = skk_prev_kana;
        return did;
    }

    // SPC(§4.1, §5.2): 保留非空なら照合対象。それ以外はモード別の特別処理
    if (base == KC_SPC && mods4 == 0) {
        if (skk_pending_len && !skk_pending_sent) {
            if (skk_matcher_feed(' ', skk_mode != SKK_HENKAN)) {
                skk_okuri_fire_check();
                return true;
            }
            // ミス: 保留は吐き出し済み。SPCを新規処理へ
        }
        if (skk_mode == SKK_HENKAN) {
            // 変換開始(§5.2)。処理前に未送出保留を吐き出す(v3.2.4変更2)
            skk_okuri_wait = false;
            skk_flush_local_pending();
            skk_send_key(KC_SPC);
            skk_kouho = true;
            return true;
        }
        if (skk_host_preedit()) {
            // 素通しするとIMEが変換を開始するため、確定→SPC自送出(§4.1)
            skk_commit_preedit();
            skk_send_key(KC_SPC);
            return true;
        }
        return false; // 全空: 素通し
    }

    // 同定可能な印字キー → AZIK層(逸脱2: 常に消費+自発送出)
    char c = skk_identify(base, mods4);
    if (c) {
        skk_feed_char(c);
        return true;
    }

    // 同定不能(矢印・Fキー等): 保留吐き出し+素通し(§7.2非対象キー)
    skk_flush_local_pending();
    return false;
}

// ZEN_EI(§4.4): 追跡なし・dirtyフラグ方式
static bool skk_handle_zenei(uint16_t base, uint8_t mods4) {
    if (base == KC_ENT && mods4 == 0) {
        if (skk_zenei_dirty) {
            skk_send_commit_seq(SKK_ZEN_EI);
            skk_zenei_dirty = false;
            return true;
        }
        return false;
    }
    if (base == KC_ESC && mods4 == 0) {
        if (skk_zenei_dirty) {
            skk_send_key(KC_ESC);
            skk_zenei_dirty = false;
            return true;
        }
        return false;
    }
    // 印字キー素通し+dirty(Shift+英字は identify 非対象のため個別に拾う)
    if (skk_identify(base, mods4) || (base >= KC_A && base <= KC_Z && mods4 == SKK_M_SFT)) {
        skk_zenei_dirty = true;
    }
    return false;
}

// LATIN(§4.5): 全キー素通し(Ctrl+jはモード操作キー判定で先に処理済み)
static bool skk_handle_latin(uint16_t base, uint8_t mods4) {
    (void)base;
    (void)mods4;
    return false;
}

// ABBREV(§4.6): Enterは消費(送出なし)→IME ON→HIRA。他は全素通し(ESC含む)
static bool skk_handle_abbrev(uint16_t base, uint8_t mods4) {
    if (base == KC_ENT && mods4 == 0) {
        skk_send_ime(true);
        skk_mode = SKK_HIRA;
        return true;
    }
    return false;
}

/* ================================================================
 * SKK_TOG (§3.1)
 * ================================================================ */

static void skk_handle_tog(void) {
    if (skk_mode == SKK_OFF) {
        skk_mode      = SKK_INITIAL_MODE;
        skk_prev_kana = skk_mode_is_kana(skk_mode) ? skk_mode : SKK_HIRA; // §2.1
        skk_clear_tracking();
        skk_zenei_dirty = false;
        skk_send_ime(skk_mode != SKK_LATIN); // LATIN初期はIME OFF、それ以外はON
        return;
    }
    // ON→OFF: 未確定確定 → IME OFF(常に送出・冪等) → OFF
    if (skk_kouho) {
        skk_send_key(KC_ENT); // ▼中は候補をEnter確定
    } else if (skk_mode == SKK_ZEN_EI) {
        if (skk_zenei_dirty) skk_send_commit_seq(SKK_ZEN_EI);
    } else if (skk_mode_is_kana(skk_mode) || skk_mode == SKK_HENKAN) {
        skk_commit_preedit();
    }
    // LATIN/ABBREV: 未確定なし
    skk_clear_tracking();
    skk_zenei_dirty = false;
    skk_send_ime(false);
    skk_mode = SKK_OFF;
}

/* ================================================================
 * マスターディスパッチ (§11.0)
 * ================================================================ */

// 手順4〜7(▼→モード操作キー→§10→モード別)。▼中英字のsynthetic再投入と共用。
// 戻り値: 消費したか
static bool skk_process_key(uint16_t base, uint8_t mods4) {
    // BSPC_COMBO無効構成向けフォールバック(有効時はBSはここへ届かない)
    if (base == KC_BSPC && mods4 == 0) return !skk_filter_bspc();

    // 4. ▼中(§5.3)
    if (skk_kouho) return skk_handle_kouho(base, mods4);

    // 5. モード操作キー(修飾は完全一致§11.3)。§10より先に判定
    uint8_t action = skk_mode_key_action(base, mods4);
    if (action != SKK_MK_NONE) {
        // §7.3: 単打モード操作キー(l, /)はAZIK保留非空なら照合優先
        if (skk_mode_key_single(action) && skk_pending_len &&
            (skk_mode_is_kana(skk_mode) || skk_mode == SKK_HENKAN)) {
            char c = skk_identify(base, mods4);
            if (c && skk_matcher_feed(c, skk_mode != SKK_HENKAN)) {
                skk_okuri_fire_check();
                return true; // ヒット/継続 → AZIK側(遷移しない)
            }
            // ミス: 吐き出し済み → モード操作へ
        }
        skk_handle_mode_key(action);
        return true;
    }

    // 6. §10: Ctrl/Alt/GUIつき打鍵・マウス系・custom → 破棄+クリア+素通し
    if (skk_is_external(base, mods4)) {
        skk_abandon();
        return false;
    }

    // 7. モード別処理
    if (skk_mode_is_kana(skk_mode) || skk_mode == SKK_HENKAN) return skk_handle_kana(base, mods4);
    if (skk_mode == SKK_ZEN_EI) return skk_handle_zenei(base, mods4);
    if (skk_mode == SKK_LATIN) return skk_handle_latin(base, mods4);
    return skk_handle_abbrev(base, mods4);
}

// MT/LT正規化(§11.5)+QK_MODS分解(_SFTレイヤのS(kc))+mods4カテゴリ畳み込み(§11.3)。
// hold解決は素通し(KC_NOを返す)
static uint16_t skk_normalize(uint16_t kc, keyrecord_t *rec, uint8_t *mods4) {
    uint8_t m = get_mods();
    m         = (m | (m >> 4)) & 0x0F; // 左右同一視で Ctrl/Shift/Alt/GUI の4bitへ

    if (kc >= QK_MOD_TAP && kc <= QK_MOD_TAP_MAX) {
        if (rec->tap.count == 0) return KC_NO;
        kc = QK_MOD_TAP_GET_TAP_KEYCODE(kc);
    } else if (kc >= QK_LAYER_TAP && kc <= QK_LAYER_TAP_MAX) {
        if (rec->tap.count == 0) return KC_NO;
        kc = QK_LAYER_TAP_GET_TAP_KEYCODE(kc);
    }
    if (kc >= QK_MODS && kc <= QK_MODS_MAX) {
        m |= QK_MODS_GET_MODS(kc) & 0x0F;
        kc = QK_MODS_GET_BASIC_KEYCODE(kc);
    }
    *mods4 = m;
    return kc;
}

bool process_record_user_skk(uint16_t keycode, keyrecord_t *record) {
    // 1. 解放: suppressedビットが立っていれば消費(§11.4)。OFF中も残bitを処理
    if (!record->event.pressed) return !skk_suppress_check_clear(record);

    // 2. SKK_TOG(全モード共通、OFF中も有効)
    if (keycode == SKK_TOG) {
#ifdef SKK_NATIVE_ENABLE
        if (skk_native_is_active()) {
            skk_native_set_active(false);
            skk_suppress_set(record);
            return false;
        }
        if (get_mods() & MOD_MASK_SHIFT) {
            if (skk_mode != SKK_OFF) skk_handle_tog();
            skk_native_set_active(true);
            skk_suppress_set(record);
            return false;
        }
#endif
        skk_handle_tog();
        skk_suppress_set(record);
        return false;
    }
#ifdef SKK_NATIVE_ENABLE
    if (skk_native_is_active()) {
        uint8_t mods = 0;
        uint16_t base = skk_normalize(keycode, record, &mods);
        if (base == KC_NO) return true;
        char input = skk_identify(base, mods);
        if (mods == SKK_M_SFT && base >= KC_A && base <= KC_Z) {
            input = (char)('A' + base - KC_A);
        }
        if (!skk_native_process(base, mods, input)) {
            if (skk_is_external(base, mods) || base == QK_UNICODE_MODE_NEXT ||
                (base >= KC_RGHT && base <= KC_UP) || base == KC_HOME ||
                base == KC_END || base == KC_DEL) {
                skk_native_cancel();
            }
            return true;
        }
        skk_suppress_set(record);
        return false;
    }
#endif
    if (skk_mode == SKK_OFF) return true;

    // 3. 正規化
    uint8_t  mods4 = 0;
    uint16_t base  = skk_normalize(keycode, record, &mods4);
    if (base == KC_NO) return true;

    // 4〜7
    bool consumed = skk_process_key(base, mods4);
    if (consumed) skk_suppress_set(record); // 物理押下の最終判定でbitを立てる(§11.4規約5)
    return !consumed;
}

/* ================================================================
 * BSフィルタ (§9.3、BSPC_COMBO統合)
 * ================================================================ */

bool skk_filter_bspc(void) {
    if (skk_mode == SKK_OFF || skk_mode == SKK_LATIN || skk_mode == SKK_ABBREV) return true;
    if (skk_mode == SKK_ZEN_EI) return true; // 素通し・dirty維持(§4.4)

    // ▼中: 素通し + ▼解除 → ▽(追跡維持、§5.3)
    if (skk_kouho) {
        skk_kouho = false;
        return true;
    }

    // 未送出AZIK保留: 末尾1文字をサイレント破棄(BS送出なし)
    if (skk_pending_len && !skk_pending_sent) {
        skk_pending_len--;
        return false;
    }

    // 子音保留(送出済み): 素通し + 保留1減
    if (skk_cbuf_len) {
        skk_cbuf_len--;
        if (skk_pending_sent) { // BS復帰保留の実体子音が消えた
            skk_pending_len  = 0;
            skk_pending_sent = false;
        }
        if (skk_okuri_wait && skk_cbuf_len == 0) skk_okuri_wait = false; // §5.2.1
        return true;
    }

    if (skk_stack_len) {
        uint8_t top = skk_stack[--skk_stack_len];
        if (top == SKK_ELEM_UNIT) {
            // かな/数字・記号をpop。pop後末尾が不成立子音なら追加popして
            // 子音保留+AZIK保留(送出済み)に復帰(§9.3)
            if (skk_stack_len && skk_stack[skk_stack_len - 1] != SKK_ELEM_UNIT) {
                char c           = (char)skk_stack[--skk_stack_len];
                skk_cbuf[0]      = c;
                skk_cbuf_len     = 1;
                skk_pending[0]   = c;
                skk_pending_len  = 1;
                skk_pending_sent = true;
            }
        }
        // 末尾=不成立子音のpopはユニット数変化なしの素通し
        return true;
    }

    // すべて空
    if (skk_mode == SKK_HENKAN) { // BSを送出せず▽脱出 → prev_kana(§9.3)
        skk_okuri_wait = false;
        skk_mode       = skk_prev_kana;
        return false;
    }
    return true; // かな系: 素通し
}

bool skk_bspc_repeat_native(void) {
    if (skk_mode == SKK_OFF || skk_mode == SKK_LATIN || skk_mode == SKK_ABBREV ||
        skk_mode == SKK_ZEN_EI) return true;
    // かな系/HENKANで何か追跡中ならファーム簡易リピートへ
    return !(skk_stack_len || skk_cbuf_len || skk_pending_len || skk_kouho ||
             skk_mode == SKK_HENKAN);
}
