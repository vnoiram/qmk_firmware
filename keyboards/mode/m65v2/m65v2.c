<<<<<<<< HEAD:keyboards/gray_studio/bd60/bd60.c
/* Copyright 2023 CMM.S Freather
========
/* Copyright 2025 Gondolindrim
>>>>>>>> refs/remotes/origin/master:keyboards/mode/m65v2/m65v2.c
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

<<<<<<<< HEAD:keyboards/gray_studio/bd60/bd60.c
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
========
void keyboard_post_init_kb(void) {
    led_update_kb(host_keyboard_led_state());
    rgblight_set_effect_range(0, 34);
>>>>>>>> refs/remotes/origin/master:keyboards/mode/m65v2/m65v2.c
    keyboard_post_init_user();
}

bool led_update_kb(led_t led_state){
    bool res = led_update_user(led_state);
    if (res) {
<<<<<<<< HEAD:keyboards/gray_studio/bd60/bd60.c
        rgblight_set_layer_state(0, led_state.caps_lock);
    }
========
        hsv_t current_color = rgblight_get_hsv();
        led_state.caps_lock ? rgblight_sethsv_at(current_color.h, current_color.s, current_color.v, 34) : rgblight_sethsv_at(HSV_OFF, 34); 
        led_state.caps_lock ? rgblight_sethsv_at(current_color.h, current_color.s, current_color.v, 35) : rgblight_sethsv_at(HSV_OFF, 35); 
    }   
>>>>>>>> refs/remotes/origin/master:keyboards/mode/m65v2/m65v2.c
    return res;
}
#endif
