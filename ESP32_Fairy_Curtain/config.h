/**
 * @file    config.h
 * @brief   Central project configuration – the only file you usually need to edit.
 *
 * Hardware:
 *   - any ESP32-S3 board (tested layout: LaskaKit ESP32-S3-DEVKit), PSRAM recommended
 *   - "Hello Fairy" Bluetooth LED curtain 20x20 (400 LED), e.g. the
 *     "Smart LED curtain lights 2x2 m" sold by Action
 *
 * The ESP32-S3 has no wires to the curtain: it talks to the curtain's own
 * controller over Bluetooth Low Energy, exactly like the Hello Fairy app.
 *
 * Behaviour (position, radii, brightness ...) is set in the web interface and
 * stored in flash – the DEFAULT_* values below are only used on the very first
 * start or after a factory reset.
 */
#pragma once

#include <Arduino.h>

// =============================================================================
//  Firmware identification
// =============================================================================
#define FW_NAME     "ESP32 Fairy Curtain"
#define FW_VERSION  "0.1.3"

// =============================================================================
//  Lite build (classic ESP32)
// =============================================================================
// The classic ESP32 has too little RAM for Bluetooth + WiFi + HTTPS at once.
// The lite build leaves out everything that downloads over HTTPS (aircraft,
// weather forecast, radar) and keeps motifs, the editor and the clock (NTP).
// On by itself on a classic ESP32; to try it on an ESP32-S3 put
// -DFAIRY_LITE=1 into build_opt.h.
#ifndef FAIRY_LITE
#  if CONFIG_IDF_TARGET_ESP32
#    define FAIRY_LITE 1
#  else
#    define FAIRY_LITE 0
#  endif
#endif
#if FAIRY_LITE
#  define FW_EDITION " lite"
#else
#  define FW_EDITION ""
#endif

// =============================================================================
//  Debug output (Serial Monitor)
// =============================================================================
#define DEBUG_ENABLED     1          // 0 = all debug code removed at compile time
#define DEBUG_BAUDRATE    115200
#define DEBUG_CONSOLE     1          // single-key commands over Serial (h = help)
#define DEBUG_USB         1          // log also to the native USB port (ESP32-S3), not only UART

// =============================================================================
//  Health: watchdog and memory guard
// =============================================================================
#define WDT_TIMEOUT_S        90      // a watched task silent this long = restart
                                     // (longer than the slowest HTTPS request)
#define HEAP_CRITICAL_B      (12 * 1024)   // internal RAM below this ...
#define HEAP_CRITICAL_MIN    3             // ... for this many minutes = controlled restart
#define HEAP_LOG_PERIOD_MS   (10UL * 60UL * 1000UL)  // heap line in the log
// HTTPS needs about 40 kB in several pieces; the biggest is the ~17 kB
// receive buffer. Without PSRAM all of it comes from internal RAM.
#define NET_MIN_FREE_B       (24 * 1024)   // with PSRAM: internal RAM free for HTTPS
#define NET_MIN_FREE_NOPSRAM_B (48 * 1024) // without PSRAM: free RAM in total ...
#define NET_MIN_BLOCK_B      (20 * 1024)   // ... and the largest block (TLS receive buffer)

// =============================================================================
//  Curtain geometry (Hello Fairy DIY protocol)
// =============================================================================
#define CURTAIN_W         20
#define CURTAIN_H         20
#define CURTAIN_PIXELS    (CURTAIN_W * CURTAIN_H)

// Colour byte of one pixel – the curtain knows only these:
//   0..180  hue / 2  (0 red, 30 yellow, 60 green, 90 cyan, 120 blue, 150 magenta)
//   254     off
//   255     white
// There is no per-pixel brightness: the whole picture has one brightness.
#define PX_OFF            254
#define PX_WHITE          255
#define PX_RED            0
#define PX_ORANGE         15
#define PX_YELLOW         30
#define PX_GREEN          60
#define PX_CYAN           90
#define PX_BLUE           120
#define PX_PURPLE         140
#define PX_PINK           160

// =============================================================================
//  Bluetooth (Hello Fairy controller)
// =============================================================================
// GATT service and characteristics of the curtain controller
#define FAIRY_SERVICE_UUID   "49535343-fe7d-4ae5-8fa9-9fafd205e455"
#define FAIRY_CMD_UUID       "49535343-8841-43f4-a8d4-ecbe34729bb3"   // write without response
#define FAIRY_NOTIFY_UUID    "49535343-1e4d-4bd9-ba61-23c647249616"   // notify
// Advertised name starts with this (e.g. "Hello Fairy-124DPPPP")
#define FAIRY_NAME_PREFIX    "Hello Fairy"

// Safe upload: 6 packets of up to 79 points, 242 bytes -> ATT MTU >= 245.
// Never longer: after a 257-byte packet the curtain (fw 4.7.2) went silent and
// had to be unplugged, although the link allows 512.
#define FAIRY_MTU_WANTED     517
#define FAIRY_MTU_MIN        245

// Timing. The three upload pauses come from a capture of the official Android
// app. Safe upload always waits that long; fast upload goes on as soon as the
// curtain answers and uses them only as the time-out of a missing answer.
#define FAIRY_SCAN_MS            5000    // one scan for the curtain
#define FAIRY_CONNECT_TIMEOUT_MS 10000
#define FAIRY_ACK_TIMEOUT_MS     3000    // answer to power / info / status
#define FAIRY_PIXEL_GAP_MS       300     // between two DA (pixel) packets
#define FAIRY_DRAW_SETTLE_MS     250     // D0(00) -> first DA
#define FAIRY_PROCESS_MS         1200    // last DA -> D0(04)
#define FAIRY_CMD_GAP_MS         20      // after the short D0 commands
#define FAIRY_SHOW_MS            200     // after D0(01), safe upload only
#define FAIRY_ACK_GAP_MS         10      // fast: answer received -> next packet
#define FAIRY_ACK_WAIT_MS        150     // fast: shortest wait for the answer to a D0 command
// How the picture is sent (setting "fairySpeed", Curtain tab)
#define FAIRY_SPEED_SAFE         0       // like the official app, ~3.2 s
#define FAIRY_SPEED_FAST         1       // wait for answers, lit points only
#define FAIRY_SPEED_DELTA        2       // + only the points that changed, no clearing
#define DEFAULT_FAIRY_SPEED      FAIRY_SPEED_DELTA
// Link lost this soon after a fast upload -> safe uploads until the restart or
// until the speed is changed in the settings
#define FAIRY_FAST_FAIL_MS       10000
// Reconnect back-off after an error: 2, 4, 8 ... up to this
#define FAIRY_BACKOFF_MAX_MS     60000
// While connected, ask for the status this often – a dead link is found even
// when the supervision timeout did not fire (curtain unplugged mid-transfer).
#define FAIRY_PING_MS            20000
// Pings without an answer in a row before the link is dropped and rebuilt
#define FAIRY_PING_FAILS_MAX     3
// Smallest pause between two pictures
#define FAIRY_MIN_FRAME_GAP_MS   300
#define FAIRY_ANIM_GAP_MS        60      // the same between two steps of an effect
#define FAIRY_ANIM_LOG_MS        15000   // steps of an effect: one log line per this time
// Movement the curtain does itself: direction byte of D0(01) "show"
#define FAIRY_MOVE_STILL         0
#define FAIRY_MOVE_BLINK         5
#define FAIRY_MOVE_UP            7       // 7-10: the picture comes back on the other side
#define FAIRY_MOVE_DOWN          8
#define FAIRY_MOVE_LEFT          9
#define FAIRY_MOVE_RIGHT         10
#define FAIRY_MOVE_SPEED_SLOW    20      // 0-100
#define FAIRY_MOVE_SPEED_NORMAL  50
#define FAIRY_MOVE_SPEED_FAST    85
// Parallel control (several curtains, one link at a time): curtains not seen
// yet are looked for again this often; failed curtains wait 2, 4 … 60 s.
#define FAIRY_GROUP_RESCAN_MS    30000
// Music mode (web buttons 1..4): mode used by /api/music {"on": true}
#define FAIRY_MUSIC_MODE         1
// Gain (sensitivity) of the curtain's microphone, 1..100 (System tab)
#define DEFAULT_MUSIC_GAIN       80
// Failed connects in a row before a group curtain is looked for again by scan
#define FAIRY_GROUP_FAILS_RESCAN 3

// =============================================================================
//  Access point for the first set-up (open network, no password)
// =============================================================================
#define AP_SSID_PREFIX         "ESP32-Fairy-Curtain-"  // + last 4 hex digits of the MAC
#define AP_IP                  "192.168.4.1"
#define WIFI_CONNECT_TIMEOUT_MS  20000
#define WIFI_AP_RETRY_MS         300000
#define WIFI_AP_CHANNEL          1
#define WIFI_AP_TX_POWER         WIFI_POWER_11dBm
#define WIFI_AP_RESTART_MS       180000
// After the home WiFi connects, the "connected" picture is shown this long.
#define IP_SCREEN_MS             10000

// =============================================================================
//  Default settings – change them in the web interface, not here
// =============================================================================
#define DEFAULT_HOSTNAME        "esp32-fairy-curtain"
#define DEFAULT_HOME_LAT        50.0755          // Praha
#define DEFAULT_HOME_LON        14.4378
#define DEFAULT_HOME_NAME       "Praha"
#define DEFAULT_TIME_ZONE       "CET-1CEST,M3.5.0,M10.5.0/3"

#define DEFAULT_PLANE_ENABLED   true
#define DEFAULT_PLANE_RADIUS_KM 10
#define DEFAULT_PLANE_PERIOD_S  10               // adsb.fi allows 1 request/s
#define DEFAULT_PLANE_MIN_SHOW_S 10
#define DEFAULT_PLANE_MIN_ALT_M 0
#define DEFAULT_PLANE_CALLSIGN_ONLY false
#define DEFAULT_PLANE_COLOR_ALT true             // colour by altitude (else fixed colour)
#define DEFAULT_PLANE_COLOR     PX_YELLOW

#define DEFAULT_RADAR_ENABLED   true
#define DEFAULT_RAIN_RADIUS_KM  50
#define DEFAULT_RAIN_MIN_DBZ    20
#define DEFAULT_RADAR_FRAMES    1                // only the newest frame is shown
// Radar source (stored in NVS as a number – never renumber, only append)
#define RADAR_SRC_CHMU          0
#define RADAR_SRC_CHMU_MASKED   1                // no longer offered; kept so that settings
                                                 // saved by older firmware load as ČHMÚ
#define RADAR_SRC_RAINVIEWER    2
#define RADAR_SRC_MAX           2
#define DEFAULT_RADAR_SOURCE    RADAR_SRC_CHMU

#define LANG_CS                 0
#define LANG_EN                 1
#ifndef DEFAULT_LANGUAGE
#define DEFAULT_LANGUAGE        LANG_CS
#endif

#define DEFAULT_CLOCK_COLOR     PX_WHITE
// Date under the clock (stored as a number – never renumber, only append):
// 0 "8.12", 1 "8.12.", 2 "08.12", 3 "08:12", 4 "08/12", 5 "12/08", 6 "08-12"
// A year does not fit: 20 px are enough for day and month only.
#define DATE_FMT_COUNT          7
#define DEFAULT_DATE_FORMAT     0
#define DEFAULT_VIEW_ENABLED    false
#define DEFAULT_VIEW_DIR_DEG    135
#define DEFAULT_VIEW_HALF_DEG   30
#define DEFAULT_VIEW_RANGE_KM   5
#define DEFAULT_SCREEN_MODE     0                // 0 auto, see Station::Mode
#define DEFAULT_ROTATE_MASK     0x0F             // bit 0 clock, 1 forecast, 2 radar, 3 aircraft, 4 motif
#define DEFAULT_ROTATE_S        30               // rotation: seconds per screen
#define DEFAULT_ROTATE_RADAR_DRY false
#define DEFAULT_AUTO_PLANE      0                // auto: 0 at once, 1 now and then, 2 never
#define DEFAULT_AUTO_PLANE_EVERY_S 60
#define DEFAULT_AUTO_PLANE_SHOW_S  20
#define DEFAULT_FORECAST_ENABLED true
#define DEFAULT_FORECAST_EVERY_S 50
#define DEFAULT_FORECAST_SHOW_S  15

#define DEFAULT_BRIGHT_DAY      60               // percent 1–100
#define DEFAULT_BRIGHT_NIGHT    15
#define DEFAULT_NIGHT_MODE      0                // 0 off, 1 time range, 2 sunset–sunrise
#define DEFAULT_NIGHT_START_MIN (22 * 60)
#define DEFAULT_NIGHT_END_MIN   (6 * 60)
#define DEFAULT_NIGHT_ACTION    0                // 0 dim, 1 curtain off
#define DEFAULT_NIGHT_CLOCK_ONLY true

// Motifs
#define DEFAULT_MOTIF_CYCLE_S   30               // seconds per motif when cycling
#define MOTIF_PREVIEW_MS        60000            // editor "show on curtain" lasts this long

// Effects drawn by the ESP32: shortest pause between two steps (the curtain
// may need longer to take the picture)
#define FX_STEP_SLOW_MS         1500
#define FX_STEP_NORMAL_MS       800
#define FX_STEP_FAST_MS         300
#define FX_STEP_OFFLINE_MS      3000             // no curtain answers: next step anyway (web preview)

// MQTT (off until a server is entered on the System tab)
#define DEFAULT_MQTT_PORT       1883
#define DEFAULT_MQTT_NAME       "fairy_curtain"  // client name and topic, + "_1A2B" from the MAC
#define DEFAULT_MQTT_FULL_TOPIC "%prefix%/%topic%/"
#define DEFAULT_MQTT_DISCOVERY  true
#define MQTT_HA_PREFIX          "homeassistant"  // Home Assistant discovery topic
#define MQTT_SENSOR_PERIOD_MS   60000UL          // tele/.../SENSOR at least this often
#define MQTT_SENSOR_MIN_MS      5000UL           // ... and after a change at most this often

// Curtain
#define DEFAULT_FAIRY_ENABLED   true
#define DEFAULT_FAIRY_ROTATION  0                // 0 / 90 / 180 / 270 (clockwise)
#define DEFAULT_FAIRY_FLIP_H    false
#define DEFAULT_FAIRY_FLIP_V    false
#define DEFAULT_FAIRY_REFRESH_MIN 15             // resend the picture (0 = never)

// =============================================================================
//  Fixed limits and timing
// =============================================================================
#define RADAR_FRAMES_MAX       2                 // buffers are sized for this
#define ADSB_BACKOFF_MS        60000UL           // after "429 too many requests"
#define FORECAST_PERIOD_MS    (15UL * 60UL * 1000UL)
#define FORECAST_RETRY_MS     (60UL * 1000UL)
#define FORECAST_MAX_AGE_MS   (3UL * 60UL * 60UL * 1000UL)
#define RADAR_PERIOD_MS        (5UL * 60UL * 1000UL)
#define RADAR_RETRY_MS         (60UL * 1000UL)
#define RV_INDEX_URL           "https://api.rainviewer.com/public/weather-maps.json"
#define RV_ZOOM                6
#define RV_TILE_SIZE           256
#define RV_COLOR               2
// How often the station decides what to show (the curtain itself is slow)
#define FRAME_INTERVAL_MS      200

#define HTTP_USER_AGENT        "ESP32-Fairy-Curtain/" FW_VERSION " (+https://chiptron.cz)"
