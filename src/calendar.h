#pragma once
#include <Arduino.h>
#include <time.h>

#include <vector>

struct Event {
  String title;
  time_t start;  // local epoch seconds
  time_t end;
  bool allDay;
  String location;
  String description;
};

// Fetches events for the given day ("YYYY-MM-DD") from the Apps Script web app
// and fills `out` (cleared first, sorted by start, capped to MAX_EVENTS).
// Returns true on a successful fetch+parse.
bool calendar_fetch_day(const String &dateYMD, std::vector<Event> &out);

// Formats an event's time range for display, e.g. "09:00-10:30" or "All day".
String calendar_format_time(const Event &ev);
