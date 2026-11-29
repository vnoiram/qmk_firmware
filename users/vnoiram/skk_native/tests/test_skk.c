#include <assert.h>
#include "qmk_stub.h"
#include "vnoiram_skk_native.h"

static char output[256];

void skk_native_send_text(const char *text) {
    assert(strlen(output) + strlen(text) < sizeof(output));
    strcat(output, text);
}

static void reset(void) {
    skk_native_set_active(true);
    output[0] = '\0';
}

static void type(const char *keys) {
    while (*keys) assert(skk_native_process(0, 0, *keys++));
}

static void press(uint16_t key) {
    assert(skk_native_process(key, 0, 0));
}

static void ctrl(uint16_t key) {
    assert(skk_native_process(key, 1, 0));
}

int main(void) {
    reset();
    type("kzxxLz z~x;");
    assert(strcmp(output, "かん⇒　〜;") == 0);

    reset();
    type("kz");
    press(KC_TAB);
    type("kz");
    press(KC_TAB);
    type("kz");
    assert(strcmp(output, "かんカンｶﾝ") == 0);

    reset();
    type("LQA");
    ctrl(KC_J);
    type("kz");
    assert(strcmp(output, "ＱＡかん") == 0);

    reset();
    type("Ka");
    assert(!*output);
    assert(skk_native_process(KC_SPC, 0, ' '));
    ctrl(KC_N);
    ctrl(KC_P);
    ctrl(KC_N);
    press(KC_ENT);
    assert(strcmp(output, "蚊") == 0);

    reset();
    type("Ka");
    assert(skk_native_process(KC_SPC, 0, ' '));
    type("1");
    assert(strcmp(output, "科") == 0);

    reset();
    type("KaKu");
    press(KC_ENT);
    assert(strcmp(output, "書く") == 0);

    reset();
    type("/abc");
    assert(skk_native_process(KC_SPC, 0, ' '));
    press(KC_ENT);
    assert(strcmp(output, "英字") == 0);

    reset();
    type("Ka");
    assert(skk_native_process(KC_SPC, 0, ' '));
    press(KC_ESC);
    press(KC_BSPC);
    type("i");
    press(KC_ENT);
    assert(strcmp(output, "い") == 0);

    reset();
    type("Za");
    assert(skk_native_process(KC_SPC, 0, ' '));
    press(KC_ENT);
    assert(strcmp(output, "ざ") == 0);

    reset();
    type("n");
    press(KC_BSPC);
    assert(!skk_native_process(KC_ENT, 0, 0));
    assert(!*output);
}
