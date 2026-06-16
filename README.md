# CYD Frog Calendar

A Google Calendar day view on the ESP32 "Cheap Yellow Display" (ESP32-2432S028).
Events are drawn as blocks on a timeline (like Google Calendar / Outlook), with
a live red current-time line. Swipe or tap ◀ ▶ to change days, tap an event for
details. Auto-refreshes every minute. Green frog theme with a loading splash.

No Google OAuth on the device: a small **Google Apps Script** web app reads your
calendar and returns ready JSON; the board just does one HTTPS GET.

## Hardware

- Board: **ESP32-2432S028** (CYD), USB-C revision
- Display: 240×320 **ST7789**, portrait
- Touch: resistive **XPT2046** (separate HSPI bus)
- USB-serial: CH340

## Setup

### 1. Deploy the Apps Script

1. Open <https://script.google.com> → New project, paste [`gas/Code.gs`](gas/Code.gs).
2. Set `SECRET` to a long random string (optionally set `CAL_ID`).
3. Deploy → New deployment → **Web app**, *Execute as* **Me**, *Who has access*
   **Anyone**. Copy the `/exec` URL.
4. Check in a browser: `<EXEC_URL>?token=<SECRET>&date=2026-06-15` returns JSON.

### 2. Configure secrets

Copy `include/secrets.h.example` → `include/secrets.h` (gitignored) and fill in:

| Macro           | Value                                    |
| --------------- | ---------------------------------------- |
| `WIFI_SSID`     | Wi-Fi network name                       |
| `WIFI_PASSWORD` | Wi-Fi password                           |
| `GAS_URL`       | the Apps Script `/exec` URL              |
| `GAS_TOKEN`     | the same string as `SECRET` in Code.gs   |

### 3. Build & flash

Requires [PlatformIO](https://platformio.org/). Then:

```bash
pio run -e esp32dev -t upload   # build + flash the app
pio device monitor              # serial @ 115200
```

> Flashing note: if upload fails with `Wrong boot mode detected (0x13)`, hold the
> **BOOT** button during "Connecting…". After a successful upload, release BOOT
> and press **RST** to run the firmware.

### 4. Calibrate touch (once per board)

```bash
pio run -e calibrate -t upload && pio device monitor
```

Touch the four corners, read the raw X/Y ranges, and set `TS_RAW_*`,
`TS_SWAP_XY`, `TS_INVERT_X/Y` in `include/config.h`. Then flash `esp32dev` again.

## Configuration (`include/config.h`)

| Macro | Description |
| --- | --- |
| `REFRESH_INTERVAL_MS` | How often the shown day is re-fetched (default 60 s) |
| `TZ_INFO` | POSIX timezone string (e.g. `"MSK-3"`) |
| `NTP_SERVER_1/2` | NTP servers for the clock |
| `WIFI_CONNECT_TIMEOUT_MS`, `HTTP_TIMEOUT_MS` | Network timeouts |
| `MAX_EVENTS` | Max events rendered per day |
| `TFT_ROTATION`, `SCREEN_W/H` | Display orientation/size |
| `TS_*` | Touch pins + calibration (see step 4) |
| `TL_PX_PER_HOUR` | Timeline density (pixels per hour) |
| `TL_MIN_BLOCK_PX` | Min event block height (short events stay small) |
| `TL_TIME_MIN_PX` | Show the time line only on blocks at least this tall |
| `TL_RANGE_PAD_HOURS` | Padding around first/last event |
| `TL_EMPTY_START_HOUR`, `TL_EMPTY_END_HOUR` | Grid window for an empty day |
| `TL_NOW_FOLLOW` | Auto-scroll to keep the now-line in view |
| `TL_NOW_UPDATE_MS` | Now-line update period |
| `TL_IDLE_FOLLOW_MS` | Auto-scroll only after this idle time (default 3 min) |
| `PEPE_THEME` | `1` green theme, `0` neutral |
| `PEPE_FROG_ON_DAY_CHANGE` | Show the splash when switching days |
| `PEPE_GREEN*`, `PEPE_BG` | Theme colors |

## Project layout

```
gas/Code.gs            Apps Script web app (server side)
include/config.h       tunable settings
include/secrets.h      your Wi-Fi + Apps Script creds (gitignored)
include/lv_conf.h      LVGL config
src/display.cpp        TFT + XPT2046 touch wired into LVGL
src/net.cpp            Wi-Fi + NTP
src/calendar.cpp       fetch + JSON parse
src/ui.cpp             timeline UI, now-line, detail screen, splash
src/main.cpp           setup/loop, day navigation, refresh
src/font_ru_*.c        DejaVu Latin+Cyrillic fonts (generated)
tools/conv.py          image → LVGL C array helper
```

## Optional: splash image & fonts (Docker)

The Cyrillic fonts (`src/font_ru_*.c`) are committed and build out of the box.
The loading splash shows just text + spinner unless you add an image.

To add a splash image, put it at `tools/frog.jpg` and generate `src/pepe_img.c`
(auto-detected at build via `__has_include`; gitignored so artwork isn't
committed):

```bash
docker run --rm -v "$PWD:/work" -w /work python:3-slim \
  bash -c "pip install -q pillow && python tools/conv.py"
```

To regenerate fonts (e.g. different size):

```bash
docker run --rm -v "$PWD:/work" -w /work node:20-slim bash -c "\
  apt-get update -qq && apt-get install -y -qq fonts-dejavu-core && \
  npm i -g lv_font_conv && \
  lv_font_conv --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf \
    --size 16 --bpp 4 --no-compress --format lvgl \
    --range 0x20-0x7F --range 0x400-0x4FF -o src/font_ru_16.c"
```

## Notes

- The display/driver combo for this board is `ST7789_DRIVER` + `TFT_RGB_ORDER=TFT_BGR`
  + `TFT_INVERSION_OFF` (see `platformio.ini`).
- Touch presses are detected via the **PENIRQ pin**, not the Z pressure value
  (which is position-dependent on this panel).
- Apps Script responds with chunked transfer-encoding, so the device reads the
  body with `HTTPClient::getString()`.
