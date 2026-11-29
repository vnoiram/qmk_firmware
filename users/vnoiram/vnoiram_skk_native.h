#pragma once

#include <stdbool.h>
#include <stdint.h>

bool skk_native_is_active(void);
void skk_native_cancel(void);
void skk_native_set_active(bool active);
bool skk_native_process(uint16_t key, uint8_t mods, char input);

// Output backend receives one NUL-terminated UTF-8 string per call.
void skk_native_send_text(const char *text);
