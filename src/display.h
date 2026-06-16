#pragma once
#include <stdint.h>

// Initializes TFT_eSPI, the XPT2046 touch bus, and wires both into LVGL
// (display flush callback, pointer input device, and the millis() tick).
// Call once from setup() before building any UI.
void display_init();

// Raw touch read, exposed for one-time calibration. Returns true while
// pressed; x/y are 12-bit ADC values, z is the pressure (Z1).
bool touch_read_raw(uint16_t &x, uint16_t &y, uint16_t &z);
