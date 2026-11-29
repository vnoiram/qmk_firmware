#include "vnoiram_skk_native.h"
#include "unicode.h"

void skk_native_send_text(const char *text) {
    send_unicode_string(text);
}
