<<<<<<<< HEAD:keyboards/typek/typek.c
/* Copyright 2023 Gondolindrim <gondolindrim@acheronproject.com>
========
/* Copyright 2023 CMM.S Freather
>>>>>>>> refs/remotes/origin/master:keyboards/gray_studio/bd60/bd60.c
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "quantum.h"

<<<<<<<< HEAD:keyboards/typek/typek.c
// This function gets called when caps, num, scroll change
bool led_update_kb(led_t led_state) {
    bool res = led_update_user(led_state);
    if (res) {
        led_state.caps_lock? rgblight_setrgb_at(RGB_RED, 0) : rgblight_setrgb_at(RGB_OFF, 0);
    }
    return res;
}

// This function is called when layers change
layer_state_t layer_state_set_kb(layer_state_t state) {
    state = layer_state_set_user(state);
    switch(get_highest_layer(state)) {
        case 1:   
            rgblight_setrgb_at(RGB_GREEN, 1);
            break;
        case 2:   
            rgblight_setrgb_at(RGB_BLUE, 2);
            break;
        default:
            rgblight_setrgb_at(RGB_OFF, 1);
            rgblight_setrgb_at(RGB_OFF, 2);
            break;
    }
    return state;
}
========
#ifdef RGBLIGHT_LAYERS
const rgblight_segment_t PROGMEM my_capslock_layer[] = RGBLIGHT_LAYER_SEGMENTS(
    {0, 1, HSV_WHITE}
);

// Now define the array of layers. Later layers take precedence
const rgblight_segment_t* const PROGMEM my_rgb_layers[] = RGBLIGHT_LAYERS_LIST(
    my_capslock_layer
);

void keyboard_post_init_kb(void){
    rgblight_layers = my_rgb_layers;
    keyboard_post_init_user();
}

bool led_update_kb(led_t led_state){
    bool res = led_update_user(led_state);
    if (res) {
        rgblight_set_layer_state(0, led_state.caps_lock);
    }
    return res;
}
#endif
>>>>>>>> refs/remotes/origin/master:keyboards/gray_studio/bd60/bd60.c
