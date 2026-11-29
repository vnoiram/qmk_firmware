# JTU(js to us key `jtu_custom_keycodes.c`)の使い方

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

# Mouse Guard (`vnoiram_mouse_guard.c`)

タイプ直後のトラックボール誤操作を抑制するガード。
有効化したキーマップでは、通常キー押下から一定時間、トラックボール移動・スクロール・マウスボタン・Keyball のスクロールモード操作をホストへ送らない。

## 有効化

- キーマップの `rules.mk` に `MINE_MOUSE_GUARD_ENABLE = yes`
- ガード時間は既定 `500ms`
- 変更する場合はキーマップ側の `config.h` に `#define MINE_MOUSE_GUARD_MS 300` のように指定する

## ガード対象

- トラックボールの `x/y` 移動
- スクロールモード中の `h/v` スクロール
- `MS_*` / `MS_BTN*`
- `SCRL_TO` / `SCRL_MO` / `SCRL_DVI` / `SCRL_DVD`

リリースイベントは止めないため、押下済みのマウスボタンや `SCRL_MO` が stuck しにくい。

---

# SKK+AZIK (`vnoiram_skk.c`)

** TESTED VERSION EXPERIMENTAL FEATURES **

`qmk_skk_azik_spec_v3.2.4.md`準拠の SKK 風入力+AZIK 拡張打鍵の翻訳レイヤ。
無設定の MS-IME に標準ローマ字と標準操作キー(SPC/Enter/ESC/BS/F7/F8/F9)だけを送る。
実装計画と仕様からの逸脱一覧はリポジトリ直下 `skk_implementation_plan.md` と
`vnoiram_skk.c` 冒頭コメントを参照。

## 有効化

- キーマップの `rules.mk` に `MINE_SKK_ENABLE = yes`
- `SKK_TOG` キーコードを keymap.c の任意の位置に配置(オン/オフトグル。未配置だと起動できない)
- テーブル(`azik_qmk_table.h` / `azik_kana_len.h`)は本ディレクトリに同梱。
  再生成はリポジトリ直下の gen.py → gen3.py → gen4.py → gen2b.py(要 corvusskk の config.xml、スクリプト内のパス調整)
  その他のSKKからの移植の場合は自前でスクリプトを実装してください。

通常の `MINE_SKK_ENABLE = yes` 構成はホストの MS-IME を使い、QMK Unicode は不要。
内蔵辞書と Unicode 送信を追加する場合だけ、同じキーマップの `rules.mk` に
`SKK_NATIVE_ENABLE = yes` を設定する。SKK がオフのとき、`SKK_TOG` 単独で従来方式、
Shift と同時押しで内蔵辞書方式になる。どちらも `SKK_TOG` で終了する。
内蔵辞書エンジンは `vnoiram_skk_native.c`、Unicode 送信は `vnoiram_skk_native_unicode.c` にある。
辞書を使う場合は `skk_native/generate_skk.py` で生成したヘッダーを
`SKK_NATIVE_DICTIONARY` に指定する。基板のフラッシュ容量に合わせた設定はキーマップ側で行う。

## モード操作キー(既定値、config.h で変更可)

**これ以外の組み合わせの場合、既存の機能との競合が懸念されます。必ず設定/ファームウェアのバックアップ の上、正常に機能するかどうかを確認し、必要に応じてパッチを当ててください。**

| キー | 動作 |
|---|---|
| `SKK_TOG` | SKK オン/オフ(オンで IME ON、オフで IME OFF を明示送信。ただし`SKK_INITIAL_MODE`が`SKK_LATIN`の場合のみオンでも IME OFF) |
| Tab | HIRA⇔KATA(▽中でなければ)。▽中は全角カタカナ化(F7+Enter相当)で確定し、prev_kanaへ戻る |
| Ctrl+Tab | ⇔HKATA(▽中でなければ)。▽中は半角カナ化(F8+Enter相当)で確定し、prev_kanaへ戻る |
| l | → LATIN(直接入力)。**AZIK未送出保留が残っている間は優先的にAZIK側の照合に使われ、mode遷移は起きない**(下記「単打モード操作キーの優先順位」参照) |
| Shift+L | → ZEN_EI(全角英数) |
| / | → ABBREV(英字挿入。Enter/Ctrl+j で HIRA 復帰)。lと同様にAZIK保留があれば照合優先 |
| Ctrl+j | モードに応じて復帰/確定(▼中は候補Enter確定、▽中はprev_kanaへ、ZEN_EIはdirtyなら確定、LATIN/ABBREVはIME ON+HIRAへ) |
| Shift+英字 | ▽開始(変換)・▽中は送り仮名(ただし`SKK_KEY_LATIN`に紐づく文字のShiftは対象外の固定除外あり) |

補足: 上表の「Tab」「Ctrl+Tab」は実装上、▽中とそれ以外で**別々の設定項目**(`SKK_KEY_KATA_TOGGLE`/`SKK_KEY_HENKAN_KATA` 等)に分かれています。詳細と変更方法は次の「モード操作キーのカスタマイズ」を参照してください。

## モード操作キーのカスタマイズ

上表のキーはすべて `users/vnoiram/config.h` に `#ifndef` ガード付きで定義されている既定値です。変更する場合は **このファイルを直接編集せず**、使用するキーマップ側の `config.h`(例: `keyboards/keyball/keyball39/keymaps/vnoiram/config.h`)に同名の `#define` を追記してください。キーマップ側の `config.h` はこのファイルより先に読み込まれるため、`#ifndef` により後勝ちではなく**先勝ち(キーマップ側が優先)**で上書きできます。

```cpp
// keyboards/keyball/keyball39/keymaps/vnoiram/config.h
#define SKK_KEY_LATIN KC_QUOT // l キーの代わりに ' キーで LATIN に入る
```

### 設定できるキーの一覧(既定値と実装箇所)

| define名 | 既定値 | 効く場面 | 判定箇所(`vnoiram_skk.c`) |
|---|---|---|---|
| `SKK_KEY_KATA_TOGGLE` | `KC_TAB` | HIRA/KATA/HKATA中(▽外) | `skk_mode_key_action()` |
| `SKK_KEY_HKATA_TOGGLE` | `LCTL(KC_TAB)` | HIRA/KATA/HKATA中(▽外) | 同上 |
| `SKK_KEY_HENKAN_KATA` | `KC_TAB` | ▽(SKK_HENKAN)中のみ | 同上 |
| `SKK_KEY_HENKAN_HKATA` | `LCTL(KC_TAB)` | ▽(SKK_HENKAN)中のみ | 同上 |
| `SKK_KEY_LATIN` | `KC_L` | かな系+▽中 | 同上 |
| `SKK_KEY_ZEN_EI` | `LSFT(KC_L)` | かな系+▽中 | 同上 |
| `SKK_KEY_ABBREV` | `KC_SLSH` | かな系+▽中 | 同上 |
| `SKK_KEY_KANA_RETURN` | `LCTL(KC_J)` | 全モード共通(最優先で判定) | 同上、および `skk_handle_kouho()` |

**注意**: `config.h` には他に `SKK_KEY_ZSYM_PREFIX`(既定 `KC_Z`)という define もありますが、`vnoiram_skk.c` 側からは一切参照されていません(grep で使用箇所なしを確認済み)。AZIK の z拡張(`z-` 等)はテーブル側に `'z'` 始まりの打鍵列としてハードコードされているだけで、この define を変更しても z拡張の挙動は変わりません。実質的に未使用の設定項目です。

**重要**: `SKK_KEY_KATA_TOGGLE`/`SKK_KEY_HKATA_TOGGLE` と `SKK_KEY_HENKAN_KATA`/`SKK_KEY_HENKAN_HKATA` は見た目上同じ「Tab的な動作」に見えますが、**▽(SKK_HENKAN)に入っているかどうかで別々の設定項目が参照されます**。既定値はどちらも同じ物理キー(Tab/Ctrl+Tab)ですが、Tabの動作だけを変えたい場合は**4つとも**揃えて変更しないと、▽中と▽外でキーが食い違います。

### キー指定の書式

- 修飾なしの単一キー: `KC_L` のように QMK の通常キーコードをそのまま指定します。
- 修飾つきキー: `LCTL(KC_TAB)` / `LSFT(KC_L)` のように QMK の modifier マクロで包んで指定します。`LCTL`/`LSFT`/`LALT`/`LGUI` およびその組み合わせ(`LCTL(LSFT(KC_X))` 等)に対応しています。
- 左右の Ctrl/Shift/Alt/GUI は区別されません(`skk_key_matches()` が `(mods >> 4) | mods` で左右を畳み込んで比較するため、`LCTL(...)` と指定しても物理的には右Ctrlでも一致します)。

### 単打モード操作キーの優先順位(§7.3)

`SKK_KEY_LATIN`(既定 l)と `SKK_KEY_ABBREV`(既定 /)は「修飾なしの単一キー」である場合に限り、**AZIK未送出保留(打鍵途中のローマ字)が残っていればモード遷移より先にAZIK側の照合を試す**特別扱いがあります(`skk_mode_key_single()`)。これらを修飾つきキー(例: `LSFT(KC_L)`)に変更すると、この優先順位ロジックは適用されなくなり、常に即座にモード遷移が起こるようになります。

### その他の注意点

- `SKK_KEY_KANA_RETURN`(既定 Ctrl+j)は▼(候補選択)中・▽(変換前)中・ZEN_EI/LATIN/ABBREVの全てで動作する特別なキーで、モードを問わず最優先で判定されます。他の設定と衝突させないよう、既存のショートカット(Ctrl+jを使うアプリ等)と重ならないか確認してください。
- `Shift+英字` による▽開始(`skk_handle_kana()`)には、`SKK_KEY_LATIN` に紐づく物理キーへのShiftだけを対象外にする固定的な除外ロジックがあります(既定では Shift+L がこれに該当しますが、ZEN_EI 側で既に処理されるため通常は意識不要です。`SKK_KEY_LATIN` を別のキーに変更した場合、その文字のShiftも同様に▽開始対象外になる点に留意してください)。
- 変更後は必ず `make keyball/keyball39:vnoiram` でビルドを確認し、実機で一通りのモード遷移(HIRA→KATA→HKATA→ZEN_EI→LATIN→ABBREV→SKK_TOGオフ)を試してください。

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

---

# OLED フォント生成 (`gen_font.py`)

`vnoiram_font.c`/`vnoiram_font.h`(OLED表示用の最小フォントテーブル)を手書きせず、表示に使う文字だけを選んで再生成するスクリプト。

## 使い方

1. `gen_font.py` 冒頭の `CHARS` を、表示したい文字だけを含む文字列に編集する(重複していても自動で除去される)。
   ```python
   CHARS = "0123456789JTUCPIDV"  # 例: 数字 + JTU/CPI/DIV表示に使う文字
   ```
   スペースは `vnoiram_oled.c` の `ssd1306_write_char()` 側で特別扱い(常にゼロ埋め表示)されるため `CHARS` に含める必要はない。
2. `python3 users/vnoiram/gen_font.py` を実行する(どのディレクトリから実行してもよい。パスはスクリプト自身の位置から解決される)。
3. `keyboards/keyball/keyball39/keymaps/vnoiram/vnoiram_font.c` と `vnoiram_font.h` が上書き生成される。
4. `make keyball/keyball39:vnoiram` でビルドを確認する。

## 仕組み・制約

- 元データは `keyboards/keyball/lib/logofont/logofont.c` の ASCII ブロック(`0x20`〜`0x7E`、6byte/文字)。この範囲の文字であれば `CHARS` に何を指定しても良い。
- 出力は `{ char c; unsigned char g[6]; }` の構造体配列(`font_glyphs[]`、PROGMEM)。`vnoiram_oled.c` 側は `c` を線形探索して一致したグリフを送出する(該当文字が無い場合は安全側で空白を送る)。文字数が少ないうちは、密な配列+直接インデックスより線形探索の方がテーブルサイズで有利(現状18文字で258B→126Bに削減)。
- `logofont.c` にある Keyball ロゴ(`0x80`〜`0xAF`)や特殊文字(`0xB0`〜`0xC3`)はこのスクリプトの解析範囲外。それらが必要になった場合はスクリプトの `LOGOFONT` パース部分を拡張すること。
- 表示内容(`vnoiram_oled.c` の `mine_oled_render()`)を変更して新しい文字が必要になったら、`vnoiram_oled.c` 側のロジックは触らず `CHARS` を編集して再実行するだけでよい。

# keyball 以外のキーボードで使う

`vnoiram_keycodes.h` は `lib/keyball/keyball.h` が見つかる場合だけ keyball ライブラリを取り込み、カスタムキーコードを `KEYBALL_SAFE_RANGE` から割り当てます。見つからない場合(corne など)は `SAFE_RANGE` から割り当てるため、keyball 固有機能(トラックボール、OLED、マウスガード等)を無効にすればそのまま使えます。

例: corne (foostan/kbd_firmware の `keyboards/crkbd/qmk/qmk_firmware/keymaps/vnoiram`)

```sh
qmk compile -kb crkbd_foostan/rev4_1/standard -km vnoiram
```
