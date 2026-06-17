#include "ui.h"

#include <lvgl.h>

#include <algorithm>

#include "config.h"

// Cyrillic-capable font if embedded (font_ru.c), else built-in Montserrat.
#if defined(USE_FONT_RU)
extern const lv_font_t font_ru_12;
extern const lv_font_t font_ru_16;
extern const lv_font_t font_ru_20;
#define FONT_TINY (&font_ru_12)
#define FONT_BODY (&font_ru_16)
#define FONT_HEAD (&font_ru_20)
#else
#define FONT_TINY (&lv_font_montserrat_12)
#define FONT_BODY (&lv_font_montserrat_16)
#define FONT_HEAD (&lv_font_montserrat_20)
#endif
#define FONT_SMALL (&lv_font_montserrat_14)

// ---- theme palette (Pepe-the-Frog green) ----
#if PEPE_THEME
#define COL_BG lv_color_hex(PEPE_BG)
#define COL_HEADER lv_color_hex(PEPE_GREEN_DK)
#define COL_CARD lv_color_hex(0x2F5A1E)      // future block fill
#define COL_CARDBRD lv_color_hex(0x6CA82E)   // future block border
#define COL_NOW lv_color_hex(0x7FC62F)       // ongoing block fill (bright)
#define COL_NOWBRD lv_color_hex(0xBDF06A)    // ongoing block border
#define COL_PASTBG lv_color_hex(0x232E1B)    // past block fill (grayish green)
#define COL_PASTBRD lv_color_hex(0x4A5E3A)   // past block border
#define COL_PASTTX lv_color_hex(0x9DB07F)
#else
#define COL_BG lv_color_black()
#define COL_HEADER lv_color_hex(0x202020)
#define COL_CARD lv_color_hex(0x2A4A6A)
#define COL_CARDBRD lv_palette_main(LV_PALETTE_BLUE)
#define COL_NOW lv_palette_main(LV_PALETTE_BLUE)
#define COL_NOWBRD lv_palette_lighten(LV_PALETTE_BLUE, 2)
#define COL_PASTBG lv_color_hex(0x2A2A2A)
#define COL_PASTBRD lv_color_hex(0x555555)
#define COL_PASTTX lv_color_hex(0x999999)
#endif
#define COL_TEXT lv_color_white()
#define COL_NOWLINE lv_color_hex(0xE53935)  // red current-time line

static lv_obj_t *scr_day;
static lv_obj_t *scr_detail;
static lv_obj_t *lbl_date;
static lv_obj_t *content;  // scrollable timeline grid below the header

static void (*g_day_cb)(int delta) = nullptr;
static std::vector<Event> g_events;
static String g_signature;

enum EvState { EV_PAST, EV_NOW, EV_FUTURE };

static void open_detail(int index);

// User-interaction tracking: auto-scroll to the now-line only kicks in after
// the screen has been idle for TL_IDLE_FOLLOW_MS (so day nav / refresh don't
// yank the view). At boot (never interacted) it follows immediately.
static uint32_t g_lastInteractMs = 0;
static bool g_everInteracted = false;
static void mark_interact() {
  g_everInteracted = true;
  g_lastInteractMs = millis();
}
static bool follow_idle() {
  if (!g_everInteracted) return true;
  return (millis() - g_lastInteractMs) >= TL_IDLE_FOLLOW_MS;
}
static void content_interact_cb(lv_event_t *e) { mark_interact(); }

// ---- loading splash (with an optional, user-provided frog image) ----
// Drop a generated src/pepe_img.c (+ pepe_img.h) in to show an image on the
// splash; without it the splash is just text + spinner. See README.
#if defined(__has_include)
#if __has_include("pepe_img.h")
#include "pepe_img.h"
#define HAVE_FROG_IMAGE 1
#endif
#endif
#ifndef HAVE_FROG_IMAGE
#define HAVE_FROG_IMAGE 0
#endif

static lv_obj_t *g_bootFrog = nullptr;

static void hide_boot_frog() {
  if (g_bootFrog) {
    lv_obj_delete(g_bootFrog);
    g_bootFrog = nullptr;
  }
}
// Full-screen splash on the top layer: (image) + LOADING + spinner. Shown at
// boot and on day change; removed when the day finishes rendering.
static void show_boot_frog() {
  hide_boot_frog();
  lv_obj_t *cont = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(cont);
  lv_obj_set_size(cont, SCREEN_W, SCREEN_H);
  lv_obj_set_style_bg_color(cont, COL_BG, 0);
  lv_obj_set_style_bg_opa(cont, LV_OPA_COVER, 0);
  lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(cont, 12, 0);

#if HAVE_FROG_IMAGE
  lv_obj_t *img = lv_image_create(cont);
  lv_image_set_src(img, &pepe_img);
#endif

  lv_obj_t *lbl = lv_label_create(cont);
  lv_obj_set_style_text_font(lbl, FONT_HEAD, 0);
  lv_obj_set_style_text_color(lbl, lv_color_hex(PEPE_GREEN_LT), 0);
  lv_label_set_text(lbl, "LOADING");

  lv_obj_t *sp = lv_spinner_create(cont);
  lv_obj_set_size(sp, 32, 32);
  lv_obj_set_style_arc_color(sp, lv_color_hex(PEPE_GREEN), LV_PART_INDICATOR);

  g_bootFrog = cont;
}

// ---- callbacks ----
static void day_arrow_cb(lv_event_t *e) {
  if (!g_day_cb) return;
  mark_interact();
  int delta = (int)(intptr_t)lv_event_get_user_data(e);
  show_boot_frog();
  g_day_cb(delta);
}

static void day_gesture_cb(lv_event_t *e) {
  if (!g_day_cb) return;
  mark_interact();
  lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_active());
  if (dir == LV_DIR_LEFT) {
    show_boot_frog();
    g_day_cb(+1);
  } else if (dir == LV_DIR_RIGHT) {
    show_boot_frog();
    g_day_cb(-1);
  }
}

static void event_click_cb(lv_event_t *e) {
  open_detail((int)(intptr_t)lv_event_get_user_data(e));
}

static void detail_back_cb(lv_event_t *e) { lv_screen_load(scr_day); }

// ---- header ----
static lv_obj_t *make_header_button(lv_obj_t *parent, const char *txt,
                                    int delta) {
  lv_obj_t *btn = lv_button_create(parent);
  lv_obj_set_size(btn, 44, 32);
  lv_obj_set_style_bg_color(btn, COL_NOW, 0);
  lv_obj_add_event_cb(btn, day_arrow_cb, LV_EVENT_CLICKED,
                      (void *)(intptr_t)delta);
  lv_obj_t *l = lv_label_create(btn);
  lv_label_set_text(l, txt);
  lv_obj_center(l);
  return btn;
}

static void build_header() {
  lv_obj_t *header = lv_obj_create(scr_day);
  lv_obj_set_size(header, SCREEN_W, 40);
  lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_set_style_pad_all(header, 4, 0);
  lv_obj_set_style_border_width(header, 0, 0);
  lv_obj_set_style_radius(header, 0, 0);
  lv_obj_set_style_bg_color(header, COL_HEADER, 0);
  lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);

  make_header_button(header, LV_SYMBOL_LEFT, -1);
  lv_obj_t *btn_next = make_header_button(header, LV_SYMBOL_RIGHT, +1);
  lv_obj_align(btn_next, LV_ALIGN_RIGHT_MID, 0, 0);

  lbl_date = lv_label_create(header);
  lv_obj_set_style_text_font(lbl_date, FONT_HEAD, 0);
  lv_obj_set_style_text_color(lbl_date, COL_TEXT, 0);
  lv_label_set_text(lbl_date, "--");
  lv_obj_center(lbl_date);
}

static String today_ymd() {
  time_t now = time(nullptr);
  if (now < 1609459200) return String();
  struct tm t;
  localtime_r(&now, &t);
  char buf[11];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02d", t.tm_year + 1900, t.tm_mon + 1,
           t.tm_mday);
  return String(buf);
}

static int minutes_of_day(time_t t) {
  struct tm tm;
  localtime_r(&t, &tm);
  return tm.tm_hour * 60 + tm.tm_min;
}

static EvState state_for(const Event &ev, time_t now) {
  if (now >= ev.start && now <= ev.end) return EV_NOW;
  if (ev.end < now) return EV_PAST;
  return EV_FUTURE;
}

// ============================ TIMELINE ============================

struct TLBlock {
  lv_obj_t *obj;
  time_t s, e;
};
static std::vector<TLBlock> g_blocks;
static lv_obj_t *g_nowLine = nullptr;
static lv_obj_t *g_nowLabel = nullptr;
static lv_timer_t *g_nowTimer = nullptr;
static int g_startMin = 0;   // grid top, minutes from local midnight
static int g_topOffset = 0;  // px reserved at top (all-day chips)
static int g_totalH = 0;     // total scrollable height
static int g_visibleH = 0;   // viewport height
static bool g_showingToday = false;
static String g_lastShownDate;  // to detect day-change vs same-day refresh

static lv_color_t state_bg(EvState s) {
  if (s == EV_NOW) return COL_NOW;
  if (s == EV_PAST) return COL_PASTBG;
  return COL_CARD;
}

static void apply_block_style(lv_obj_t *o, EvState st) {
  lv_obj_set_style_bg_color(o, state_bg(st), 0);
  lv_color_t brd = (st == EV_NOW) ? COL_NOWBRD
                   : (st == EV_PAST) ? COL_PASTBRD
                                     : COL_CARDBRD;
  lv_obj_set_style_border_color(o, brd, 0);
  lv_obj_set_style_border_width(o, st == EV_NOW ? 2 : 1, 0);
}

static void recolor_blocks(time_t now) {
  for (auto &b : g_blocks) {
    EvState st = (now >= b.s && now <= b.e) ? EV_NOW
                 : (b.e < now)              ? EV_PAST
                                            : EV_FUTURE;
    apply_block_style(b.obj, st);
  }
}

static void position_now(bool anim, bool force) {
  if (!g_nowLine || !g_showingToday) return;
  time_t now = time(nullptr);
  int y = g_topOffset +
          (int)((long)(minutes_of_day(now) - g_startMin) * TL_PX_PER_HOUR / 60);
  if (y < 0) y = 0;
  if (y > g_totalH) y = g_totalH;
  lv_obj_set_y(g_nowLine, y);
  lv_obj_set_y(g_nowLabel, y - 8);
  // Keep the label's HH:MM in sync with the clock (it would otherwise stay
  // frozen at the value set when the day was first built).
  struct tm tmnow;
  localtime_r(&now, &tmnow);
  char buf[6];
  snprintf(buf, sizeof(buf), "%02d:%02d", tmnow.tm_hour, tmnow.tm_min);
  lv_label_set_text(g_nowLabel, buf);
  lv_obj_move_foreground(g_nowLine);
  lv_obj_move_foreground(g_nowLabel);
  recolor_blocks(now);
#if TL_NOW_FOLLOW
  if (force || follow_idle()) {
    int target = y - g_visibleH / 2;
    if (target < 0) target = 0;
    lv_obj_scroll_to_y(content, target, anim ? LV_ANIM_ON : LV_ANIM_OFF);
  }
#endif
}

static void now_timer_cb(lv_timer_t *t) { position_now(true, false); }

static void build_day_screen() {
  scr_day = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_day, COL_BG, 0);
  build_header();

  content = lv_obj_create(scr_day);
  lv_obj_set_size(content, SCREEN_W, SCREEN_H - 40);
  lv_obj_align(content, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_bg_color(content, COL_BG, 0);
  lv_obj_set_style_border_width(content, 0, 0);
  lv_obj_set_style_pad_all(content, 0, 0);
  lv_obj_set_style_radius(content, 0, 0);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  g_visibleH = SCREEN_H - 40;

  lv_obj_add_event_cb(scr_day, day_gesture_cb, LV_EVENT_GESTURE, NULL);
  lv_obj_add_event_cb(content, content_interact_cb, LV_EVENT_PRESSED, NULL);
  lv_obj_add_event_cb(content, content_interact_cb, LV_EVENT_SCROLL_BEGIN, NULL);
}

static void reset_content() {
  lv_obj_clean(content);
  g_blocks.clear();
  g_nowLine = nullptr;
  g_nowLabel = nullptr;
  g_showingToday = false;
}

static void make_hour_line(int y) {
  lv_obj_t *line = lv_obj_create(content);
  lv_obj_remove_style_all(line);
  lv_obj_set_pos(line, TL_GUTTER_PX, y);
  lv_obj_set_size(line, SCREEN_W - TL_GUTTER_PX, 1);
  lv_obj_set_style_bg_color(line, lv_color_hex(0x2E4A1E), 0);
  lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
}

static void make_hour_label(int y, int hour) {
  lv_obj_t *l = lv_label_create(content);
  lv_obj_set_style_text_font(l, FONT_SMALL, 0);
  lv_obj_set_style_text_color(l, COL_PASTTX, 0);
  lv_obj_set_pos(l, 2, y - 7);
  char buf[4];
  snprintf(buf, sizeof(buf), "%02d", hour);
  lv_label_set_text(l, buf);
}

static void make_block(int idx, const Event &ev, int x, int y, int w, int h,
                       time_t now, bool isToday) {
  lv_obj_t *card = lv_button_create(content);
  lv_obj_set_pos(card, x, y);
  lv_obj_set_size(card, w, h);
  lv_obj_set_style_pad_hor(card, 3, 0);
  lv_obj_set_style_pad_ver(card, 0, 0);
  lv_obj_set_style_radius(card, 3, 0);
  lv_obj_add_event_cb(card, event_click_cb, LV_EVENT_CLICKED,
                      (void *)(intptr_t)idx);

  EvState st = isToday ? state_for(ev, now) : EV_FUTURE;
  apply_block_style(card, st);

  // Stack time (small) above the title, but only show the time on blocks tall
  // enough for two lines; short events stay compact and proportional.
  lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(card, 0, 0);

  if (h >= TL_TIME_MIN_PX) {
    lv_obj_t *tm = lv_label_create(card);
    lv_obj_set_style_text_font(tm, FONT_TINY, 0);
    lv_obj_set_style_text_color(tm, COL_TEXT, 0);
    lv_label_set_long_mode(tm, LV_LABEL_LONG_DOT);
    lv_obj_set_width(tm, lv_pct(100));
    lv_label_set_text(tm, calendar_format_time(ev).c_str());
  }

  lv_obj_t *ttl = lv_label_create(card);
  lv_obj_set_style_text_font(ttl, FONT_TINY, 0);
  lv_obj_set_style_text_color(ttl, COL_TEXT, 0);
  lv_label_set_long_mode(ttl, LV_LABEL_LONG_DOT);
  lv_obj_set_width(ttl, lv_pct(100));
  lv_label_set_text(ttl, ev.title.c_str());

  g_blocks.push_back({card, ev.start, ev.end});
}

void ui_show_day(const String &dateLabel, const std::vector<Event> &events) {
  hide_boot_frog();
  bool isToday = (dateLabel == today_ymd());

  String sig = dateLabel;
  for (const auto &ev : events) {
    sig += '|';
    sig += String((long)ev.start);
    sig += ev.title;
  }
  if (sig == g_signature) {
    lv_label_set_text(lbl_date, dateLabel.c_str());
    return;
  }
  g_signature = sig;
  g_events = events;
  bool dayChanged = (dateLabel != g_lastShownDate);
  g_lastShownDate = dateLabel;

  lv_label_set_text(lbl_date, dateLabel.c_str());
  reset_content();

  std::vector<int> timed, allday;
  for (size_t i = 0; i < events.size(); ++i) {
    if (events[i].allDay) allday.push_back((int)i);
    else timed.push_back((int)i);
  }

  // --- dynamic hour range ---
  int startHour, endHour;
  if (timed.empty()) {
    startHour = TL_EMPTY_START_HOUR;
    endHour = TL_EMPTY_END_HOUR;
  } else {
    int minS = 24 * 60, maxE = 0;
    for (int i : timed) {
      minS = std::min(minS, minutes_of_day(events[i].start));
      int em = minutes_of_day(events[i].end);
      if (em == 0) em = 24 * 60;
      maxE = std::max(maxE, em);
    }
    startHour = minS / 60 - TL_RANGE_PAD_HOURS;
    endHour = (maxE + 59) / 60 + TL_RANGE_PAD_HOURS;
  }
  time_t now = time(nullptr);
  if (isToday) {
    int nh = minutes_of_day(now) / 60;
    startHour = std::min(startHour, nh);
    endHour = std::max(endHour, nh + 1);
  }
  if (startHour < 0) startHour = 0;
  if (endHour > 24) endHour = 24;
  if (endHour <= startHour) endHour = startHour + 1;

  g_startMin = startHour * 60;
  const int ALLDAY_H = 24;
  g_topOffset = (int)allday.size() * (ALLDAY_H + 2);
  g_totalH = g_topOffset + (endHour - startHour) * TL_PX_PER_HOUR;
  g_showingToday = isToday;

  // All-day chips at the top.
  for (size_t k = 0; k < allday.size(); ++k) {
    const Event &ev = events[allday[k]];
    lv_obj_t *card = lv_button_create(content);
    lv_obj_set_pos(card, 2, (int)k * (ALLDAY_H + 2));
    lv_obj_set_size(card, SCREEN_W - 4, ALLDAY_H);
    lv_obj_set_style_pad_all(card, 3, 0);
    lv_obj_set_style_radius(card, 3, 0);
    lv_obj_set_style_bg_color(card, COL_NOW, 0);
    lv_obj_add_event_cb(card, event_click_cb, LV_EVENT_CLICKED,
                        (void *)(intptr_t)allday[k]);
    lv_obj_t *l = lv_label_create(card);
    lv_obj_set_style_text_font(l, FONT_BODY, 0);
    lv_obj_set_style_text_color(l, COL_TEXT, 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_width(l, SCREEN_W - 16);
    lv_label_set_text(l, ev.title.c_str());
  }

  // Hour grid.
  for (int h = startHour; h <= endHour; ++h) {
    int y = g_topOffset + (h - startHour) * TL_PX_PER_HOUR;
    make_hour_line(y);
    make_hour_label(y, h);
  }

  // --- overlap columns ---
  std::sort(timed.begin(), timed.end(), [&](int a, int b) {
    return events[a].start < events[b].start;
  });
  const int areaW = SCREEN_W - TL_GUTTER_PX;
  std::vector<int> col(timed.size(), 0);
  size_t i = 0;
  while (i < timed.size()) {
    time_t clusterEnd = events[timed[i]].end;
    size_t j = i + 1;
    while (j < timed.size() && events[timed[j]].start < clusterEnd) {
      clusterEnd = std::max(clusterEnd, events[timed[j]].end);
      ++j;
    }
    std::vector<time_t> colEnd;
    for (size_t k = i; k < j; ++k) {
      const Event &ev = events[timed[k]];
      int placed = -1;
      for (size_t c = 0; c < colEnd.size(); ++c) {
        if (colEnd[c] <= ev.start) {
          placed = (int)c;
          colEnd[c] = ev.end;
          break;
        }
      }
      if (placed < 0) {
        placed = (int)colEnd.size();
        colEnd.push_back(ev.end);
      }
      col[k] = placed;
    }
    int cols = (int)colEnd.size();
    int colW = areaW / cols;
    for (size_t k = i; k < j; ++k) {
      const Event &ev = events[timed[k]];
      int top = g_topOffset +
                (int)((long)(minutes_of_day(ev.start) - g_startMin) *
                      TL_PX_PER_HOUR / 60);
      int durMin = (int)((ev.end - ev.start) / 60);
      int hgt = (int)((long)durMin * TL_PX_PER_HOUR / 60);
      if (hgt < TL_MIN_BLOCK_PX) hgt = TL_MIN_BLOCK_PX;
      int x = TL_GUTTER_PX + col[k] * colW;
      make_block(timed[k], ev, x, top, colW - 2, hgt - 1, now, isToday);
    }
    i = j;
  }

  // Bottom spacer fixes the scrollable extent.
  lv_obj_t *sp = lv_obj_create(content);
  lv_obj_remove_style_all(sp);
  lv_obj_set_pos(sp, 0, g_totalH);
  lv_obj_set_size(sp, 1, 1);

  // Now-line (today only).
  if (isToday) {
    g_nowLine = lv_obj_create(content);
    lv_obj_remove_style_all(g_nowLine);
    lv_obj_set_size(g_nowLine, SCREEN_W - TL_GUTTER_PX, 2);
    lv_obj_set_x(g_nowLine, TL_GUTTER_PX);
    lv_obj_set_style_bg_color(g_nowLine, COL_NOWLINE, 0);
    lv_obj_set_style_bg_opa(g_nowLine, LV_OPA_COVER, 0);

    g_nowLabel = lv_label_create(content);
    lv_obj_set_style_text_font(g_nowLabel, FONT_SMALL, 0);
    lv_obj_set_style_text_color(g_nowLabel, COL_NOWLINE, 0);
    lv_obj_set_x(g_nowLabel, 2);
    struct tm tm;
    localtime_r(&now, &tm);
    char buf[6];
    snprintf(buf, sizeof(buf), "%02d:%02d", tm.tm_hour, tm.tm_min);
    lv_label_set_text(g_nowLabel, buf);

    // Center on the now-line when navigating to today; on same-day data
    // refresh, leave the scroll alone (idle-follow still applies via timer).
    position_now(false, dayChanged);
  }
}

void ui_init() {
  build_day_screen();
  scr_detail = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_detail, COL_BG, 0);
  lv_screen_load(scr_day);
  g_nowTimer = lv_timer_create(now_timer_cb, TL_NOW_UPDATE_MS, NULL);
  show_boot_frog();  // frog while the board boots / first load runs
}

void ui_set_day_change_cb(void (*cb)(int delta)) { g_day_cb = cb; }

void ui_show_loading() {
  g_signature = "";
  reset_content();
  lv_obj_t *sp = lv_spinner_create(content);
  lv_obj_set_size(sp, 40, 40);
  lv_obj_center(sp);
}

void ui_show_error(const String &msg) {
  hide_boot_frog();
  g_signature = "";
  reset_content();
  lv_obj_t *l = lv_label_create(content);
  lv_obj_set_style_text_font(l, FONT_BODY, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(0xCC4444), 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(l, SCREEN_W - 20);
  lv_label_set_text(l, msg.c_str());
  lv_obj_center(l);
}

// ============================ detail screen ============================
static void add_detail_label(lv_obj_t *col, const char *text,
                             const lv_font_t *font, lv_color_t color) {
  lv_obj_t *l = lv_label_create(col);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, color, 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(l, lv_pct(100));
  lv_label_set_text(l, text);
}

static void open_detail(int index) {
  if (index < 0 || index >= (int)g_events.size()) return;
  const Event &ev = g_events[index];

  lv_obj_clean(scr_detail);

  lv_obj_t *back = lv_button_create(scr_detail);
  lv_obj_set_size(back, 44, 32);
  lv_obj_set_style_bg_color(back, COL_NOW, 0);
  lv_obj_align(back, LV_ALIGN_TOP_LEFT, 4, 4);
  lv_obj_add_event_cb(back, detail_back_cb, LV_EVENT_CLICKED, NULL);
  lv_obj_t *bl = lv_label_create(back);
  lv_label_set_text(bl, LV_SYMBOL_LEFT);
  lv_obj_center(bl);

  lv_obj_t *col = lv_obj_create(scr_detail);
  lv_obj_set_size(col, SCREEN_W, SCREEN_H - 40);
  lv_obj_align(col, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_pad_all(col, 8, 0);
  lv_obj_set_style_pad_row(col, 6, 0);
  lv_obj_set_style_bg_color(col, COL_BG, 0);
  lv_obj_set_style_border_width(col, 0, 0);
  lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);

  add_detail_label(col, ev.title.c_str(), FONT_HEAD, COL_TEXT);
  add_detail_label(col, calendar_format_time(ev).c_str(), FONT_BODY,
                   lv_color_hex(PEPE_GREEN_LT));
  if (ev.location.length())
    add_detail_label(col, ev.location.c_str(), FONT_BODY,
                     lv_color_hex(0xAAAAAA));
  if (ev.description.length())
    add_detail_label(col, ev.description.c_str(), FONT_BODY,
                     lv_color_hex(0xCCCCCC));

  lv_screen_load(scr_detail);
}
