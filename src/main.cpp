#include <Arduino.h>
#include <lvgl.h>

#include <vector>

#include "calendar.h"
#include "config.h"
#include "display.h"
#include "net.h"
#include "ui.h"

#ifdef CALIBRATE
// Touch calibration mode: print raw ADC readings so the TS_* constants in
// config.h can be tuned. Touch the four corners and note the min/max raw
// values, whether axes are swapped, and which directions are inverted.
void setup() {
  Serial.begin(115200);
  delay(300);
  display_init();
  Serial.println("CALIBRATE: touch the screen corners; note raw x/y ranges.");
}
void loop() {
  uint16_t x, y, z;
  if (touch_read_raw(x, y, z)) {
    Serial.printf("raw  x=%4u  y=%4u  z=%4u\n", x, y, z);
  }
  delay(80);
}
#else

static int g_dayOffset = 0;          // 0 = today
static bool g_reloadPending = true;  // do an initial load
static unsigned long g_lastRefresh = 0;

static void doReload(bool spinner) {
  g_lastRefresh = millis();

  if (!net_connected()) {
    Serial.println("main: WiFi down, reconnecting...");
    net_begin();
  }

  String date = net_date_for_offset(g_dayOffset);
  if (date.isEmpty()) {
    ui_show_error("No time (NTP not synced)");
    return;
  }
  if (!net_connected()) {
    ui_show_error("No WiFi");
    return;
  }

  if (spinner) {
    ui_show_loading();
    lv_refr_now(NULL);  // paint the spinner before the blocking fetch
  }

  std::vector<Event> events;
  if (calendar_fetch_day(date, events)) {
    ui_show_day(date, events);
  } else {
    ui_show_error("Fetch failed");
  }
}

static void onDayChange(int delta) {
  g_dayOffset += delta;
  Serial.printf("main: day offset -> %d\n", g_dayOffset);
  g_reloadPending = true;
}

void setup() {
  Serial.begin(115200);
  delay(300);

  display_init();
  ui_init();
  ui_set_day_change_cb(onDayChange);

  ui_show_loading();
  lv_refr_now(NULL);

  net_begin();
  net_wait_for_time(10000);
}

void loop() {
  lv_timer_handler();

  if (g_reloadPending) {
    g_reloadPending = false;
    doReload(true);
  } else if (millis() - g_lastRefresh >= REFRESH_INTERVAL_MS) {
    doReload(false);  // silent periodic refresh of the current day
  }

  delay(5);
}
#endif // CALIBRATE
