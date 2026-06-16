#include "net.h"

#include <WiFi.h>
#include <time.h>

#include "config.h"
#include "secrets.h"

bool net_begin() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED &&
         millis() - start < WIFI_CONNECT_TIMEOUT_MS) {
    delay(200);
    Serial.print('.');
  }
  Serial.println();

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi: connection failed");
    return false;
  }
  Serial.printf("WiFi: connected, IP %s\n", WiFi.localIP().toString().c_str());

  // Start NTP with the configured timezone.
  configTzTime(TZ_INFO, NTP_SERVER_1, NTP_SERVER_2);
  return true;
}

bool net_connected() { return WiFi.status() == WL_CONNECTED; }

bool net_wait_for_time(uint32_t timeout_ms) {
  uint32_t start = millis();
  time_t now = time(nullptr);
  // Before sync, time() is near epoch 0. Wait until it advances past 2021.
  const time_t kPlausible = 1609459200; // 2021-01-01
  while (now < kPlausible && millis() - start < timeout_ms) {
    delay(200);
    now = time(nullptr);
  }
  if (now < kPlausible) {
    Serial.println("NTP: time sync timed out");
    return false;
  }
  struct tm tmnow;
  localtime_r(&now, &tmnow);
  Serial.printf("NTP: time set to %04d-%02d-%02d %02d:%02d:%02d\n",
                tmnow.tm_year + 1900, tmnow.tm_mon + 1, tmnow.tm_mday,
                tmnow.tm_hour, tmnow.tm_min, tmnow.tm_sec);
  return true;
}

String net_date_for_offset(int dayOffset) {
  time_t now = time(nullptr);
  if (now < 1609459200) return String();
  now += (time_t)dayOffset * 86400;
  struct tm tmd;
  localtime_r(&now, &tmd);
  char buf[11];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02d", tmd.tm_year + 1900,
           tmd.tm_mon + 1, tmd.tm_mday);
  return String(buf);
}
