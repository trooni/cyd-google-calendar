#include "calendar.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include "config.h"
#include "secrets.h"

bool calendar_fetch_day(const String &dateYMD, std::vector<Event> &out) {
  out.clear();

  WiFiClientSecure client;
  client.setInsecure(); // simple TLS; can be pinned to GTS root later
  client.setTimeout(HTTP_TIMEOUT_MS / 1000);

  HTTPClient http;
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS); // Apps Script -> 302
  http.setTimeout(HTTP_TIMEOUT_MS);

  String url = String(GAS_URL) + "?token=" + GAS_TOKEN + "&date=" + dateYMD;

  if (!http.begin(client, url)) {
    Serial.println("calendar: http.begin failed");
    return false;
  }

  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("calendar: GET failed, code=%d\n", code);
    http.end();
    return false;
  }

  // getString() decodes chunked transfer-encoding (Apps Script uses it);
  // reading the raw stream directly would feed chunk-length prefixes to the
  // parser and fail with InvalidInput.
  String payload = http.getString();
  http.end();

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, payload);

  if (err) {
    Serial.printf("calendar: JSON parse error: %s\n", err.c_str());
    Serial.printf("calendar: payload len=%d, starts: %.80s\n", payload.length(),
                  payload.c_str());
    return false;
  }
  if (doc["error"].is<const char *>()) {
    Serial.printf("calendar: server error: %s\n",
                  doc["error"].as<const char *>());
    return false;
  }

  JsonArray events = doc["events"].as<JsonArray>();
  for (JsonObject e : events) {
    if ((int)out.size() >= MAX_EVENTS) break;
    Event ev;
    ev.title = e["title"].as<const char *>() ? e["title"].as<const char *>() : "";
    ev.start = (time_t)(e["start"].as<int64_t>() / 1000);
    ev.end = (time_t)(e["end"].as<int64_t>() / 1000);
    ev.allDay = e["allDay"].as<bool>();
    ev.location =
        e["location"].as<const char *>() ? e["location"].as<const char *>() : "";
    ev.description = e["description"].as<const char *>()
                         ? e["description"].as<const char *>()
                         : "";
    out.push_back(ev);
  }

  Serial.printf("calendar: %s -> %d events\n", dateYMD.c_str(),
                (int)out.size());
  return true;
}

String calendar_format_time(const Event &ev) {
  if (ev.allDay) return String("All day");
  struct tm s, e;
  localtime_r(&ev.start, &s);
  localtime_r(&ev.end, &e);
  char buf[16];
  snprintf(buf, sizeof(buf), "%02d:%02d-%02d:%02d", s.tm_hour, s.tm_min,
           e.tm_hour, e.tm_min);
  return String(buf);
}
