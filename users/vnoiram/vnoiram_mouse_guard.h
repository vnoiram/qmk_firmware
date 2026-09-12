#pragma once

#include "quantum.h"
#include "pointing_device.h"

bool vnoiram_mouse_guard_process_record(uint16_t keycode, keyrecord_t *record);
report_mouse_t vnoiram_mouse_guard_pointing_device_task(report_mouse_t mouse_report);

