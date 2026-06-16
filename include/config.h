#pragma once

// Non-secret, in-firmware configuration. Tune these and reflash.
// Secrets (WiFi creds, Apps Script URL/token) live in secrets.h.

// --- Refresh ---
#define REFRESH_INTERVAL_MS 60000UL  // how often the shown day is re-fetched

// --- Time / timezone ---
// POSIX TZ string. Examples:
//   Moscow:         "MSK-3"
//   Central Europe: "CET-1CEST,M3.5.0,M10.5.0/3"
//   New York:       "EST5EDT,M3.2.0,M11.1.0"
#define TZ_INFO "MSK-3"
#define NTP_SERVER_1 "pool.ntp.org"
#define NTP_SERVER_2 "time.google.com"

// --- Network timeouts (ms) ---
#define WIFI_CONNECT_TIMEOUT_MS 20000UL
#define HTTP_TIMEOUT_MS 12000UL

// --- Data ---
#define MAX_EVENTS 40  // max events rendered per day

// --- Display ---
#define TFT_ROTATION 0  // 0 = portrait, 240x320 (pins are in platformio.ini)
#define SCREEN_W 240
#define SCREEN_H 320

// --- Resistive touch (XPT2046, own HSPI bus; pins fixed by the board) ---
#define TS_CLK 25
#define TS_DIN 32   // MOSI -> touch DIN
#define TS_DOUT 39  // MISO <- touch DOUT
#define TS_CS 33
#define TS_IRQ 36
#define TS_PRESS_THRESHOLD 150  // unused for detection (IRQ pin is used); kept
                                // for the calibration tool's diagnostics

// Touch calibration: raw ADC range -> screen pixels. Run the `calibrate` build
// (see README) and set these. SWAP/INVERT match the physical orientation.
#define TS_RAW_MIN_X 600
#define TS_RAW_MAX_X 3800
#define TS_RAW_MIN_Y 250
#define TS_RAW_MAX_Y 3800
#define TS_SWAP_XY 0
#define TS_INVERT_X 1
#define TS_INVERT_Y 0

// --- Timeline day view ---
#define TL_PX_PER_HOUR 60        // vertical pixels per hour
#define TL_GUTTER_PX 34          // left gutter width for hour labels
#define TL_MIN_BLOCK_PX 16       // min block height (short events stay small)
#define TL_TIME_MIN_PX 30        // show the time line only on blocks >= this
#define TL_RANGE_PAD_HOURS 1     // hours of padding around first/last event
#define TL_EMPTY_START_HOUR 8    // grid window for an empty day
#define TL_EMPTY_END_HOUR 20
#define TL_NOW_FOLLOW 1          // auto-scroll to keep the now-line in focus
#define TL_NOW_UPDATE_MS 15000   // now-line position/scroll update period
#define TL_IDLE_FOLLOW_MS 180000 // auto-scroll only after this idle time (3 min)

// --- Theme ---
// 1 = green "frog" palette, 0 = neutral dark/blue.
#define PEPE_THEME 1
// 1 = show the loading splash when switching days (boot splash is always on).
#define PEPE_FROG_ON_DAY_CHANGE 1
// Palette (RGB hex), used when PEPE_THEME = 1.
#define PEPE_GREEN 0x6CA82E     // accents / spinner
#define PEPE_GREEN_DK 0x3E6B1F  // header
#define PEPE_GREEN_LT 0x8FD14F  // highlights / splash text
#define PEPE_BG 0x10210A        // background
