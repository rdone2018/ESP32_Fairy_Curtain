/**
 * @file    ESP32_Fairy_Curtain.ino
 * @brief   ESP32 Fairy Curtain – clock, nearby aircraft, weather and precipitation
 *          radar on a "Hello Fairy" Bluetooth LED curtain (20x20 RGB LED),
 *          configured from a web page.
 *
 * The ESP32-S3 is not wired to the curtain at all: it connects to the
 * curtain's own controller over Bluetooth LE (like the Hello Fairy app) and
 * sends whole 20x20 pictures. The data part (adsb.fi, ČHMÚ, Open-Meteo),
 * the WiFi set-up and the web interface come from LED_Matrix_Panel
 * (github.com/petus/LED_Matrix_Panel).
 *
 * Hardware:
 *   - ESP32-S3 board with PSRAM, e.g. LaskaKit ESP32-S3-DEVKit (only WiFi
 *     and Bluetooth LE are used, no pins). The classic ESP32 and ESP32-C3
 *     lack the RAM for Bluetooth + WiFi + HTTPS at the same time.
 *   - Hello Fairy LED curtain 2x2 m, 20 strings x 20 LED (e.g. from Action)
 *
 * Arduino IDE board settings (ESP32S3 Dev Module):
 *   PSRAM: as on the module (OPI / QSPI / Disabled), Flash Size: 16MB,
 *   Partition: 16M Flash (3MB APP/9.9MB FATFS)  – two app slots, so OTA works
 *   (with a 4 MB / 8 MB module use "Minimal SPIFFS (1.9MB APP with OTA)")
 *
 * Lite build (classic ESP32, e.g. ESP32-WROOM-32 with 4 MB): board "ESP32 Dev
 *   Module", Flash Size 4MB, Partition "Minimal SPIFFS (1.9MB APP with OTA)".
 *   FAIRY_LITE switches on by itself (config.h): motifs, editor and clock (NTP)
 *   only – no aircraft, forecast or radar, nothing over HTTPS.
 *
 * Libraries (Arduino Library Manager):
 *   - "NimBLE-Arduino" by h2zero, version 2.x (newest) – Bluetooth LE client
 *   - "ArduinoJson" by Benoit Blanchon, v7   – adsb.fi answers, web API
 *   - "PNGdec" by Larry Bank (newest)        – radar PNG decoding
 *   build_opt.h (in this folder) sets the PNGdec line buffer and a smaller
 *   NimBLE stack; the IDE passes it to the libraries too. WebServer, DNSServer, ESPmDNS,
 *   Preferences, Update and the MQTT client (esp_mqtt) come with the ESP32 core (3.x).
 *
 * First start:
 *   The ESP32 opens the WiFi network "ESP32-Fairy-Curtain-XXXX" (the curtain shows
 *   a blue WiFi sign with "AP"). Join it with a phone, the settings page opens
 *   (or go to 192.168.4.1), choose the home WiFi. After connecting the curtain
 *   shows a green WiFi sign, the page is then at http://esp32-fairy-curtain.local/.
 *   The first curtain called "Hello Fairy-…" that is found is remembered.
 *   The phone app cannot connect while the ESP32 holds the curtain – switch
 *   "Control the curtain" off on the Curtain tab to use the app.
 *
 * Project structure:
 *   ESP32_Fairy_Curtain.ino  setup() and loop()
 *   config.h           geometry, Bluetooth timing, defaults, limits, debug
 *   fairy_ble.h/.cpp   Bluetooth link to the curtain (own task, reconnects)
 *   frame.h/.cpp       20x20 picture, colours, fonts, mounting correction
 *   screens.h/.cpp     clock, aircraft, weather, radar, set-up pictures
 *   motifs.h/.cpp      Christmas motif library + user motifs from the editor
 *   station.h/.cpp     which screen to show, night mode, brightness
 *   settings.h/.cpp    user settings in flash (NVS) + JSON for the web
 *   wifi_setup.h/.cpp  home WiFi, set-up access point, captive portal, mDNS
 *   web.h/.cpp         web server, JSON API, firmware update
 *   mqtt_bridge.h/.cpp MQTT client: commands, states, Home Assistant discovery
 *   web_page.h         the settings page (HTML/CSS/JS, Czech + English)
 *   sky_data.h/.cpp    data shared between network task and station (mutex)
 *   fetcher.h/.cpp     background network task (core 0)
 *   net.h/.cpp         HTTPS helpers
 *   time_sync.h/.cpp   clock from the HTTP "Date" header
 *   sun.h/.cpp         sunrise / sunset for the night mode
 *   adsb.h/.cpp        nearest aircraft from adsb.fi + count in range
 *   forecast.h/.cpp    weather from Open-Meteo
 *   chmu.h/.cpp, rainviewer.h/.cpp, png_stream.h  radar download + decoding
 *   radar_map.h/.cpp, radar_palette.h   radar grid and projection
 *   health.h/.cpp      watchdog, memory guard, controlled restart
 *   debug.h/.cpp, console.h/.cpp  log (UART + native USB) and test keys
 *
 * Author: chiptron.cz
 */
#include "config.h"
#include "debug.h"
#include "settings.h"
#include "fairy_ble.h"
#include "motifs.h"
#include "wifi_setup.h"
#include "web.h"
#include "mqtt_bridge.h"
#include "station.h"
#include "console.h"
#include "health.h"

#include <esp_system.h>

// Why did the chip (re)start? Helps to spot power problems (brownout).
const char* resetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "power on";
    case ESP_RST_SW:       return "software restart";
    case ESP_RST_PANIC:    return "crash (panic)";
    case ESP_RST_BROWNOUT: return "BROWNOUT – supply voltage dropped";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "watchdog";
    default:               return "other";
  }
}

void setup() {
  DEBUG_BEGIN();
  DEBUG_LOG("MAIN", "=== %s %s%s ===", FW_NAME, FW_VERSION, FW_EDITION);
  DEBUG_LOG("MAIN", "Reset reason: %s", resetReason());

  Settings::begin();
  Motifs::begin();
  Station::begin();        // big buffers first, while the heap is in one piece
  FairyBle::begin();       // Bluetooth before WiFi (both share the radio)
  WifiSetup::begin();
  Web::begin();
  Mqtt::begin();
  Console::begin();
  Health::begin();         // watchdog last: setup() above may take a while
}

void loop() {
  WifiSetup::loop();
  Web::loop();
  Mqtt::loop();
  Console::update();
  Station::update();
  Health::loop();
  delay(1);                // let the idle task and WiFi breathe
}
