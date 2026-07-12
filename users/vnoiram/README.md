# 使い方

## `keymap.c` にコピペする

編集するのは適用したい `keymap.c` のみです

### `custom_keycodes` の追加

`keymap.c` でキーマップが定義されている部分の前に以下のように `custom_keycodes` を定義してください

もちろん、使いたいキーコードのみでも構いません


```cpp
enum custom_keycodes {
  JU_2 = SAFE_RANGE,
  JU_6,
  JU_7,
  JU_8,
  JU_9,
  JU_0,
  JU_MINS,
  JU_EQL,
  JU_LBRC,
  JU_RBRC,
  JU_BSLS,
  JU_SCLN,
  JU_QUOT,
  JU_GRV,
  JU_CAPS
};
```

すでに `custom_keycodes` が定義されている場合は、以下のように追加してください

```cpp
enum custom_keycodes {
  CUSTOM_KEY_CODE_A = SAFE_RANGE,
  CUSTOM_KEY_CODE_B,
  CUSTOM_KEY_CODE_C, // <- コンマを忘れない
  // 以下追加
  JU_2,
  JU_6,
  JU_7,
  JU_8,
  JU_9,
  JU_0,
  JU_MINS,
  JU_EQL,
  JU_LBRC,
  JU_RBRC,
  JU_BSLS,
  JU_SCLN,
  JU_QUOT,
  JU_GRV,
  JU_CAPS
};
```

### `process_record_user(...)` の編集

[`jtu_custom_keycodes.c`](jtu_custom_keycodes.c) に実装されている `process_record_user_jtu(...)` 内から、使いたいキーコードの `case` 文をコピペしてください

また、以下の宣言を関数の先頭に忘れず追加してください

```cpp
  static bool lshift = false;
  static bool rshift = false;
```

例

```cpp
bool process_record_user(uint16_t keycode, keyrecord_t *record) {
  static bool lshift = false; // 追加
  static bool rshift = false; // 追加

  switch (keycode) {
    case CUSTOM_KEY_CODE_A:
      // 処理
      return false;
    case CUSTOM_KEY_CODE_B:
      .
      .
      .
      return false;
    // 以下追加
    case JU_2:
      if (record->event.pressed) {
        lshift = keyboard_report->mods & MOD_BIT(KC_LSFT);
        rshift = keyboard_report->mods & MOD_BIT(KC_RSFT);
        if (lshift || rshift) {
          if (lshift) unregister_code(KC_LSFT);
          if (rshift) unregister_code(KC_RSFT);
          register_code(KC_LBRC);
          unregister_code(KC_LBRC);
          if (lshift) register_code(KC_LSFT);
          if (rshift) register_code(KC_RSFT);
        } else {
          register_code(KC_2);
          unregister_code(KC_2);
        }
      }
      return false;
    case JU_6:
      if (record->event.pressed) {
    .
    .
    .
  }
  return true;
}
```

以上で使うことができます

## ライブラリとして使う

編集するのは以下のファイルです

* `rules.mk`
* `keymap.c`

### ファイル配置

全ファイルを適用したいキーマップディレクトリにコピーしてください

すでに `rules.mk` がある場合は `rules.mk` は不要です

### `rules.mk` の編集

**今回新たに `rules.mk` を作成した場合は、この手順を飛ばしてください**

もともとあった `rules.mk` の先頭にこのディレクトリの `rules.mk` の中身をコピペしてください

もともとあった `rules.mk` に `SRC += ...` のような文があった場合は、最後に `jtu_custom_keycodes.c` を追加します

```mk
...

SRC += something_a.c \
    something_b.c \        # <- バックスラッシュを忘れない
    jtu_custom_keycodes.c  # 追加

...
```

### `keymap.c` の編集

#### ヘッダーファイルの include

ファイルの `#include` の最後に以下を追加します

```cpp
#include "jtu_custom_keycodes.h"
```

#### `custom_keycodes` の編集

**`keymap.c` 内に `custom_keycodes` の定義がない場合は、この手順を飛ばしてください**

`SAFE_RANGE` を `JTU_SAFE_RANGE` に変更します

```cpp
...

enum custom_keycodes {
  CUSTOM_KEY_CODE_A = JTU_SAFE_RANGE, // 変更
  CUSTOM_KEY_CODE_B,
  CUSTOM_KEY_CODE_C
};

...
```

#### `process_record_user(...)` の編集

`process_record_user(...)` の先頭に以下のように `process_record_user_jtu(...)` を追加してください

```cpp
bool process_record_user(uint16_t keycode, keyrecord_t *record) {
  // 以下追加
  bool continue_process = process_record_user_jtu(keycode, record);
  if (continue_process == false) {
    return false;
  }
  // 追加ここまで

...
```

以上で使うことができます

なお、以前に何度かビルドしており、今回 `rules.mk` を編集して、新たにビルドすると失敗することがあります

その時は `qmk_firmware/.build/` 以下のファイルを削除してから `make` コマンドを実行してください

---

# SKK+AZIK (`vnoiram_skk.c`)

`qmk_skk_azik_spec_v3.2.4.md`(リポジトリ直下)準拠の SKK 風入力+AZIK 拡張打鍵の翻訳レイヤ。
無設定の MS-IME に標準ローマ字と標準操作キー(SPC/Enter/ESC/BS/F7/F8/F9)だけを送る。
実装計画と仕様からの逸脱一覧はリポジトリ直下 `skk_implementation_plan.md` と
`vnoiram_skk.c` 冒頭コメントを参照。

## 有効化

- キーマップの `rules.mk` に `MINE_SKK_ENABLE = yes`
- `SKK_TOG` キーコードを keymap.c の任意の位置に配置(オン/オフトグル。未配置だと起動できない)
- テーブル(`azik_qmk_table.h` / `azik_kana_len.h`)は本ディレクトリに同梱。
  再生成はリポジトリ直下の gen.py → gen3.py → gen4.py → gen2b.py(要 config.xml、スクリプト内のパス調整)

## モード操作キー(既定値、config.h で変更可)

| キー | 動作 |
|---|---|
| `SKK_TOG` | SKK オン/オフ(オンで IME ON、オフで IME OFF を明示送信) |
| Tab | HIRA⇔KATA。▽中は全角カタカナ化確定 |
| Ctrl+Tab | ⇔HKATA。▽中は半角カナ化確定 |
| l | → LATIN(直接入力) |
| Shift+L | → ZEN_EI(全角英数) |
| / | → ABBREV(英字挿入。Enter/Ctrl+j で HIRA 復帰) |
| Ctrl+j | かな復帰/確定 |
| Shift+英字 | ▽開始(変換)・▽中は送り仮名 |

## 既知の挙動・運用

- **記号のレイアウト対応は JTU に一元化**: SKK 自発送出の記号(`~` `(` `)` 等)も JTU を通る。
  接続先 OS に合わせて `JTU_TOGGLE` を正しく設定する運用は従来どおり(JIS OS=JTU ON / US OS=JTU OFF)
- **SKK オン中のかな系モードでは記号キーの auto-shift(MINE_AUTO_SHIFT)は効かない**(SKK が消費する)
- **BS は BSPC_COMBO 経由**: SKK 追跡中の BS ホールドは OS オートリピートでなく
  ファーム簡易リピート(`SKK_BSPC_REPEAT_MS`、既定 90ms)になる
- ▼(候補選択)中の候補番号選択は**素の数字キー**で行う(_RNUM 上段の `S(KC_1..0)` は記号扱い →
  明示確定+新規入力になる)
- かな系モード中は Tab/Ctrl+Tab を文字入力・OS 操作に使えない(モード操作キーのため)
- ショートカット(Ctrl/Alt/GUI つき打鍵)・マウス系キーコード・BSPC コンボ・MY_ALT_TAB は
  追跡クリア+素通し(§10)。IME 上の未確定が残った場合の回復は ESC または SKK_TOG 往復

## 実機確認が必要な項目(未検証)

- IME ON/OFF キー(変換/かな・無変換/英数)の OS 実効性(特に Mac/Linux、US 配列 Windows)
- z 拡張 G2 の読み(`tenn`/`kakko` 等)が素の MS-IME で目的記号を上位候補に出すか
- `z-`(～)の G1 直接送出の可否、`z `(全角空白)・`z~`(WAVE DASH)は未対応(分類保留)
- 取りこぼし観測時は `SKK_TAP_DELAY_MS` / `SKK_IME_SWITCH_DELAY_MS` を 10〜30ms へ
- MT(`LSFT_T(KC_Z)` 等)のロールで▽開始が z 系 AZIK に化ける場合は、該当キーに per-key
  `HOLD_ON_OTHER_KEY_PRESS` / `PERMISSIVE_HOLD` を検討(▽開始の主経路は _SFT レイヤの S(kc))
