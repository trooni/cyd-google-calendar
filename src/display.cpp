#include "display.h"

#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <lvgl.h>

#include "config.h"

static TFT_eSPI tft = TFT_eSPI();
static SPIClass touchSPI(HSPI);

// Partial render buffer: SCREEN_W x 40 px, 16 bpp.
static const uint32_t kBufPx = SCREEN_W * 40;
static uint8_t lvBuf[kBufPx * 2];

// --- XPT2046 raw read (touch on its own HSPI bus) ---
static uint16_t readXPT(uint8_t cmd) {
  digitalWrite(TS_CS, LOW);
  touchSPI.transfer(cmd);
  uint16_t val = touchSPI.transfer16(0x0000);
  digitalWrite(TS_CS, HIGH);
  return val >> 3; // 12-bit result
}

bool touch_read_raw(uint16_t &x, uint16_t &y, uint16_t &z) {
  // PENIRQ is the reliable press signal across the whole panel; the Z1
  // pressure reading is position-dependent (drops toward one X edge), so it
  // must NOT gate detection. Read IRQ first, before any SPI conversion.
  if (digitalRead(TS_IRQ) != LOW) return false;
  z = readXPT(0xB0); // Z1, for diagnostics only
  x = readXPT(0xD0);
  y = readXPT(0x90);
  return true;
}

// Map a raw ADC reading within [lo, hi] to [0, outMax], clamped.
static int32_t mapClamp(int32_t raw, int32_t lo, int32_t hi, int32_t outMax,
                        bool invert) {
  if (hi == lo) return 0;
  int32_t v = (int32_t)((int64_t)(raw - lo) * outMax / (hi - lo));
  if (invert) v = outMax - v;
  if (v < 0) v = 0;
  if (v > outMax) v = outMax;
  return v;
}

// --- LVGL callbacks ---
static uint32_t tick_cb(void) { return millis(); }

static void flush_cb(lv_display_t *disp, const lv_area_t *area,
                     uint8_t *px_map) {
  uint32_t w = area->x2 - area->x1 + 1;
  uint32_t h = area->y2 - area->y1 + 1;
  tft.startWrite();
  tft.setAddrWindow(area->x1, area->y1, w, h);
  tft.pushColors((uint16_t *)px_map, w * h, true); // swap bytes for RGB565
  tft.endWrite();
  lv_display_flush_ready(disp);
}

static void indev_read_cb(lv_indev_t *indev, lv_indev_data_t *data) {
  static int32_t lastX = 0, lastY = 0;
  uint16_t rx, ry, rz;
  if (touch_read_raw(rx, ry, rz)) {
    int32_t sx = TS_SWAP_XY ? ry : rx;
    int32_t sy = TS_SWAP_XY ? rx : ry;
    lastX = mapClamp(sx, TS_RAW_MIN_X, TS_RAW_MAX_X, SCREEN_W - 1, TS_INVERT_X);
    lastY = mapClamp(sy, TS_RAW_MIN_Y, TS_RAW_MAX_Y, SCREEN_H - 1, TS_INVERT_Y);
    data->state = LV_INDEV_STATE_PRESSED;
  } else {
    data->state = LV_INDEV_STATE_RELEASED;
  }
  data->point.x = lastX;
  data->point.y = lastY;
}

void display_init() {
  // Touch bus
  pinMode(TS_CS, OUTPUT);
  digitalWrite(TS_CS, HIGH);
  pinMode(TS_IRQ, INPUT);
  touchSPI.begin(TS_CLK, TS_DOUT, TS_DIN, TS_CS);
  touchSPI.setFrequency(1000000);
  touchSPI.setBitOrder(MSBFIRST);
  touchSPI.setDataMode(SPI_MODE0);

  // Display
  tft.init();
  tft.setRotation(TFT_ROTATION);
  tft.fillScreen(TFT_BLACK);

  // LVGL
  lv_init();
  lv_tick_set_cb(tick_cb);

  lv_display_t *disp = lv_display_create(SCREEN_W, SCREEN_H);
  lv_display_set_flush_cb(disp, flush_cb);
  lv_display_set_buffers(disp, lvBuf, NULL, sizeof(lvBuf),
                         LV_DISPLAY_RENDER_MODE_PARTIAL);

  // Dark theme so backgrounds are dark and text is readable.
  lv_theme_t *th = lv_theme_default_init(
      disp, lv_palette_main(LV_PALETTE_BLUE), lv_palette_main(LV_PALETTE_CYAN),
      true /* dark */, LV_FONT_DEFAULT);
  lv_display_set_theme(disp, th);

  lv_indev_t *indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, indev_read_cb);
}
