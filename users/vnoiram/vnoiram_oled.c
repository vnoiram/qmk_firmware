#ifdef MINE_OLED_ENABLE

#include "quantum.h"
#include "i2c_master.h"
#include "vnoiram_oled.h"
#ifdef MINE_SKK_ENABLE
#include "vnoiram_skk.h"
#endif
#include "vnoiram_font.h"
#include "jtu_custom_keycodes.h"
#include "lib/keyball/keyball.h"

#define OLED_ADDR    (0x3C << 1)
#define OLED_TIMEOUT 100

static void ssd1306_set_pos(uint8_t page, uint8_t col) {
    uint8_t buf[4] = {
        0x00,
        0xB0 | (page & 0x07),
        0x00 | (col & 0x0F),
        0x10 | ((col >> 4) & 0x07),
    };
    i2c_transmit(OLED_ADDR, buf, 4, OLED_TIMEOUT);
}

// font_glyphs は実際に描画する文字だけを持つ最小テーブル(gen_font.py生成)。
// 未使用の文字が来ることは無い想定だが、見つからない場合は空白を送る。
static void ssd1306_write_char(char c) {
    uint8_t buf[7] = {0x40, 0, 0, 0, 0, 0, 0};
    if (c != ' ') {
        for (uint8_t i = 0; i < FONT_GLYPH_COUNT; i++) {
            if ((char)pgm_read_byte(&font_glyphs[i].c) == c) {
                memcpy_P(&buf[1], font_glyphs[i].g, 6);
                break;
            }
        }
    }
    i2c_transmit(OLED_ADDR, buf, 7, OLED_TIMEOUT);
}

static void ssd1306_write_str(const char *s) {
    while (*s) ssd1306_write_char(*s++);
}

void mine_oled_init(void) {
    i2c_init();

    if (!is_keyboard_master()) {
        uint8_t off[2] = {0x00, 0xAE};
        i2c_transmit(OLED_ADDR, off, 2, OLED_TIMEOUT);
        return;
    }

    // SSD1306 128x32 init (page addressing mode)
    static const uint8_t init_cmds[] PROGMEM = {
        0x00,       // command stream
        0xAE,       // display off
        0xD5, 0x80, // display clock divide/oscillator
        0xA8, 0x1F, // multiplex ratio (32 lines)
        0x40,       // display start line 0
        0x8D, 0x14, // charge pump enable
        0x20, 0x02, // page addressing mode
        0xA1,       // segment remap (mirror)
        0xC8,       // COM output scan direction reversed
        0xD3, 0x00, // display offset = 0
        0xDA, 0x02, // COM pins sequential (128x32)
        0x81, 0xFF, // contrast maximum
        0xD9, 0xF1, // pre-charge period
        0xDB, 0x20, // VCOMH deselect level
        0xA4,       // display follows RAM
        0xA6,       // normal (non-inverted)
        0x2E,       // deactivate scroll
        0xAF,       // display on
    };
    i2c_transmit_P(OLED_ADDR, init_cmds, sizeof(init_cmds), OLED_TIMEOUT);

    // Clear all 4 pages (8 bytes of zeros per transmit × 16 = 128 cols per page)
    uint8_t clr[9] = {0x40, 0, 0, 0, 0, 0, 0, 0, 0};
    for (uint8_t p = 0; p < 4; p++) {
        ssd1306_set_pos(p, 0);
        for (uint8_t i = 0; i < 16; i++) {
            i2c_transmit(OLED_ADDR, clr, sizeof(clr), OLED_TIMEOUT);
        }
    }
}

void mine_oled_render(void) {
    if (!is_keyboard_master()) return;

    ssd1306_set_pos(0, 0);
    // "JTU ON " or "JTU OFF" — both 7 chars, same column width
    ssd1306_write_str(jtu_is_active() ? "J 1" : "J 0");
    ssd1306_write_str(skk_is_active() ? "S 1 " : "S 0 ");

    uint8_t cpi = keyball_get_cpi();
    ssd1306_write_str(" CPI ");
    ssd1306_write_char('0' + cpi / 10);
    ssd1306_write_char('0' + cpi % 10);
    ssd1306_write_str("00 DIV ");
    ssd1306_write_char('0' + keyball_get_scroll_div());
    ssd1306_write_char(' ');
}

#elif defined(OLED_ENABLE)

#include "quantum.h"
#include "lib/oledkit/oledkit.h"
#include "jtu_custom_keycodes.h"
#ifdef MINE_SKK_ENABLE
#include "vnoiram_skk.h"
#endif
#include "vnoiram_oled.h"
#include "lib/keyball/keyball.h"

#if defined(MASTER_RIGHT) || defined(MASTER_LEFT)

void oledkit_render_logo_user(void) { }

bool oled_task_user(void) {
    if (!is_keyboard_master()) {
        oled_off();
        return false;
    }
    oledkit_render_info_user();
    return true;
}

#endif /* MASTER_RIGHT / MASTER_LEFT */

void oledkit_render_info_user(void) {
    oled_write(jtu_is_active() ? PSTR("J 1 ") : PSTR("J 0 "), false);
    oled_write(skk_is_active() ? PSTR("S 1 ") : PSTR("S 0 "), false);

    uint8_t cpi = keyball_get_cpi();
    oled_write_P(PSTR("CPI "), false);
    oled_write_char('0' + cpi / 10, false);
    oled_write_char('0' + cpi % 10, false);
    oled_write_P(PSTR("00"), false);

    oled_write_P(PSTR(" DIV "), false);
    oled_write_char('0' + keyball_get_scroll_div(), false);
    oled_write_P(PSTR(" "), false);
}

#endif /* MINE_OLED_ENABLE / OLED_ENABLE */
