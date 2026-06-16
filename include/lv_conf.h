// Minimal LVGL 9.x configuration for the ESP32 CYD calendar display.
// Anything not set here falls back to LVGL's internal defaults.
#ifndef LV_CONF_H
#define LV_CONF_H

// Don't pull C headers when this file is included from an assembly (.S) unit;
// the Xtensa stdint.h is not assembler-safe.
#ifndef __ASSEMBLER__
#include <stdint.h>
#endif

// 16-bit color to match the ST7789 / TFT_eSPI RGB565 pipeline.
#define LV_COLOR_DEPTH 16

// LVGL heap for objects and the (small) render machinery.
#define LV_MEM_SIZE (48U * 1024U)

// Tick is provided from code via lv_tick_set_cb(millis) — see display.cpp.
// (No LV_TICK_CUSTOM; that is the v9 idiomatic approach.)

// Default refresh / input read periods (ms).
#define LV_DEF_REFR_PERIOD 16
#define LV_DPI_DEF 130

// --- Logging to Serial for bring-up/debug ---
#define LV_USE_LOG 1
#if LV_USE_LOG
  #define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
  #define LV_LOG_PRINTF 1
#endif

// --- Fonts (Latin / Montserrat). Cyrillic is added as a custom font. ---
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14

// Needed so custom (converted) bitmap fonts can be used.
#define LV_FONT_FMT_TXT_LARGE 0
#define LV_USE_FONT_COMPRESSED 0

// --- Widgets used by the UI ---
#define LV_USE_LABEL 1
#define LV_USE_BUTTON 1
#define LV_USE_LIST 1
#define LV_USE_IMAGE 1
#define LV_USE_LINE 1
#define LV_USE_SPINNER 1

#endif // LV_CONF_H
