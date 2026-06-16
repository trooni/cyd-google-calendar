#pragma once
#include <Arduino.h>

// Connects to WiFi (blocking, up to WIFI_CONNECT_TIMEOUT_MS) and starts NTP
// time sync using TZ_INFO. Returns true if WiFi connected.
bool net_begin();

// True if WiFi is currently connected.
bool net_connected();

// Blocks until the system clock looks valid (NTP synced) or timeout. Returns
// true on success.
bool net_wait_for_time(uint32_t timeout_ms);

// Returns today's local date as "YYYY-MM-DD", offset by dayOffset days
// (0 = today, +1 = tomorrow, -1 = yesterday). Empty string if time not set.
String net_date_for_offset(int dayOffset);
