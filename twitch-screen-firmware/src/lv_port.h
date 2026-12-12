#pragma once

#include <stdint.h>

// Initializes TFT_eSPI, the LVGL display (240x240, partial render buffers)
// and the backlight. Call once before any other LVGL code.
void lvPortInit();

// Sets backlight brightness percentage (5..100).
void lvPortSetBrightness(uint8_t percent);

// Feeds the LVGL tick from millis() and runs lv_timer_handler().
// Call every loop iteration.
void lvPortPump();
