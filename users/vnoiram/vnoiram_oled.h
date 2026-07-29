#pragma once
#ifdef MINE_OLED_ENABLE
#include "quantum.h"

void mine_oled_init(void);
void mine_oled_render(void);
#endif /* MINE_OLED_ENABLE / OLED_ENABLE */
