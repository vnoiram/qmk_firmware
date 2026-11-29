#include QMK_KEYBOARD_H

#include "vnoiram_skk_native.h"
#include "skk_native/skk_native_tables.h"

#ifdef SKK_NATIVE_DICTIONARY
#    define SKK_STRINGIFY_(value) #value
#    define SKK_STRINGIFY(value) SKK_STRINGIFY_(value)
#    include SKK_STRINGIFY(SKK_NATIVE_DICTIONARY)
#else
#    define SKK_NATIVE_DICTIONARY_COUNT 0
#endif

enum { HIRA, KATA, HALF_KATA, LATIN, FULLWIDTH };
enum { DIRECT, READING, ABBREV };
enum { CTRL = 1 };
enum { PREFIX = -2, NO_RULE = -1 };

static bool active;
static uint8_t script;
static uint8_t composition;
static char pending[SKK_NATIVE_MAX_INPUT + 1];
static uint8_t pending_len;
static char reading[96];
static size_t reading_len;
static size_t okuri_at;
static char okuri_key;
static const char *candidates;
static const char *candidate;

bool skk_native_is_active(void) {
    return active;
}

void skk_native_cancel(void) {
    composition = DIRECT;
    pending_len = 0;
    reading_len = 0;
    reading[0] = '\0';
    okuri_key = 0;
    okuri_at = 0;
    candidates = candidate = NULL;
}

void skk_native_set_active(bool enabled) {
    skk_native_cancel();
    script = HIRA;
    active = enabled;
}

static const char *find_candidates(const char *key) {
#if SKK_NATIVE_DICTIONARY_COUNT > 0
    size_t first = 0, last = SKK_NATIVE_DICTIONARY_COUNT;
    while (first < last) {
        size_t mid = first + (last - first) / 2;
        int order = strcmp(key, dictionary[mid].reading);
        if (order == 0) return dictionary[mid].words;
        if (order < 0) last = mid;
        else first = mid + 1;
    }
#else
    (void)key;
#endif
    return NULL;
}

static void start_candidates(void) {
    char key[sizeof(reading) + 1];
    size_t stem = okuri_key ? okuri_at : reading_len;
    if (!stem) return;
    memcpy(key, reading, stem);
    if (okuri_key) key[stem++] = okuri_key;
    key[stem] = '\0';
    candidates = candidate = find_candidates(key);
}

static void commit(void) {
    if (candidate) {
        skk_native_send_text(candidate);
        if (okuri_key) skk_native_send_text(reading + okuri_at);
    } else if (reading_len) {
        skk_native_send_text(reading);
    }
    skk_native_cancel();
}

static bool emit(const char *text) {
    if (composition == DIRECT) {
        skk_native_send_text(text);
        return true;
    }
    size_t len = strlen(text);
    if (len >= sizeof(reading) - reading_len) {
        commit();
        skk_native_send_text(text);
        return false;
    }
    memcpy(reading + reading_len, text, len + 1);
    reading_len += len;
    return true;
}

// Find the first rule >= the pending key sequence. Its prefix also decides
// whether subsequent keystrokes can complete the sequence.
static int find_rule(const char *keys) {
    size_t first = 0, last = ARRAY_SIZE(kana_rules);
    while (first < last) {
        size_t mid = first + (last - first) / 2;
        if (strcmp(kana_rules[mid].keys, keys) < 0) first = mid + 1;
        else last = mid;
    }
    if (first == ARRAY_SIZE(kana_rules)) return NO_RULE;
    if (!strcmp(kana_rules[first].keys, keys)) return (int)first;
    return strncmp(kana_rules[first].keys, keys, strlen(keys)) == 0 ? PREFIX : NO_RULE;
}

static uint8_t output_script(void) {
    return composition == DIRECT ? script : HIRA;
}

static void flush_pending(void) {
    if (!pending_len) return;
    static const char *const nasal[] = {"ん", "ン", "ﾝ"};
    if (pending[0] == 'n') {
        emit(nasal[output_script()]);
        memmove(pending, pending + 1, --pending_len);
    }
    pending[pending_len] = '\0';
    if (pending_len) emit(pending);
    pending_len = 0;
}

static int match_input(char input) {
    if (pending_len >= SKK_NATIVE_MAX_INPUT) return NO_RULE;
    pending[pending_len] = input;
    pending[pending_len + 1] = '\0';
    return find_rule(pending);
}

static void feed_kana(char input, int rule) {
    if (rule == NO_RULE && pending_len) {
        if (pending_len == 1 && pending[0] == input && input != 'n') {
            static const char *const small_tsu[] = {"っ", "ッ", "ｯ"};
            emit(small_tsu[output_script()]);
            return;
        }
        flush_pending();
        rule = match_input(input);
    }
    if (rule == PREFIX) {
        ++pending_len;
    } else if (rule == NO_RULE) {
        char text[] = {input, '\0'};
        emit(text);
    } else {
        pending_len = 0;
        if (emit(kana_rules[rule].output[output_script()]) && okuri_key) start_candidates();
    }
}

static bool handle_candidate(uint16_t key, uint8_t mods, char input) {
    if ((key == KC_SPC && !mods) || (key == KC_N && mods == CTRL)) {
        candidate += strlen(candidate) + 1;
        if (!*candidate) candidate = candidates;
    } else if (input == 'x' || (key == KC_P && mods == CTRL)) {
        const char *previous = candidates;
        while (previous + strlen(previous) + 1 < candidate) previous += strlen(previous) + 1;
        candidate = previous;
    } else if (input >= '1' && input <= '9') {
        const char *selected = candidates;
        for (char index = '1'; index < input && *selected; ++index) selected += strlen(selected) + 1;
        if (*selected) {
            candidate = selected;
            commit();
        }
    } else if ((key == KC_ESC && !mods) || (key == KC_G && mods == CTRL) || (key == KC_BSPC && !mods) || (key == KC_H && mods == CTRL)) {
        candidates = candidate = NULL;
    } else {
        return false;
    }
    return true;
}

static void erase_input(void) {
    if (pending_len) {
        --pending_len;
    } else if (reading_len) {
        // Remove one UTF-8 code point, including all continuation bytes.
        do {
            --reading_len;
        } while (reading_len && ((uint8_t)reading[reading_len] & 0xc0) == 0x80);
        reading[reading_len] = '\0';
    } else {
        skk_native_cancel();
    }
    if (okuri_key && reading_len <= okuri_at && !pending_len) okuri_key = 0;
}

bool skk_native_process(uint16_t key, uint8_t mods, char input) {
    if (candidate && handle_candidate(key, mods, input)) return true;

    if ((!mods && key == KC_ENT) || (mods == CTRL && key == KC_M)) {
        if (!pending_len && composition == DIRECT) return false;
        flush_pending();
        commit();
        return true;
    }
    if ((!mods && key == KC_ESC) || (mods == CTRL && key == KC_G)) {
        if (!pending_len && composition == DIRECT) return false;
        skk_native_cancel();
        return true;
    }
    if ((!mods && key == KC_BSPC) || (mods == CTRL && key == KC_H)) {
        if (!pending_len && composition == DIRECT) return false;
        erase_input();
        return true;
    }
    if (mods == CTRL && key == KC_J) {
        flush_pending();
        commit();
        script = HIRA;
        return true;
    }
    if (!mods && key == KC_TAB && script <= HALF_KATA) {
        flush_pending();
        commit();
        script = (script + 1) % (HALF_KATA + 1);
        return true;
    }
    if (!input) {
        // Modifier and layer taps also pass here. Leave the reading available
        // for the next key so holding Shift can mark the okuri.
        return false;
    }
    if (candidate) commit();
    if (composition == ABBREV) {
        if (input == ' ') start_candidates();
        else emit((char[]){input, '\0'});
        return true;
    }
    if (script == LATIN) return false;
    if (script == FULLWIDTH) {
        skk_native_send_text(fullwidth_latin[(uint8_t)input - ' ']);
        return true;
    }

    int rule = match_input(input);
    if (pending_len && rule != NO_RULE) {
        feed_kana(input, rule);
        return true;
    }
    if (input == ' ' && composition == READING) {
        flush_pending();
        start_candidates();
        return true;
    }
    if (composition == DIRECT && (input == 'l' || input == 'L' || input == '/')) {
        flush_pending();
        if (input == '/') composition = ABBREV;
        else script = input == 'l' ? LATIN : FULLWIDTH;
        return true;
    }

    for (size_t i = 0; i < ARRAY_SIZE(conversion_points); ++i) {
        if (input != conversion_points[i].start) continue;
        flush_pending();
        if (composition == DIRECT) {
            composition = READING;
        } else if (reading_len && !okuri_key && conversion_points[i].okuri) {
            okuri_at = reading_len;
            okuri_key = conversion_points[i].okuri;
        }
        input = conversion_points[i].lower;
        rule = match_input(input);
        break;
    }
    feed_kana(input, rule);
    return true;
}
