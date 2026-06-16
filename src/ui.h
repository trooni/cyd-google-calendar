#pragma once
#include <Arduino.h>

#include <vector>

#include "calendar.h"

// Builds the LVGL screens. Call once after display_init().
void ui_init();

// Registers a callback invoked when the user requests a different day
// (delta = -1 previous, +1 next), via the on-screen arrows or a swipe.
void ui_set_day_change_cb(void (*cb)(int delta));

// Renders the given day. `dateLabel` is shown in the header (e.g. "2026-06-15").
// Re-rendering the same data is a no-op (keeps scroll position).
void ui_show_day(const String &dateLabel, const std::vector<Event> &events);

// Shows a loading indicator / an error message on the day screen.
void ui_show_loading();
void ui_show_error(const String &msg);
