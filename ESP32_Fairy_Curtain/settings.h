/**
 * @file    settings.h
 * @brief   User settings – edited in the web interface, stored in flash (NVS).
 *
 * Values are kept in one struct. Readers take a copy (get()), the web
 * interface writes a whole new struct (set()), which is saved at once.
 * Both are protected by a mutex: the network task, the Bluetooth task and
 * the main loop read the settings at the same time.
 *
 * WiFi credentials are stored under separate keys, so a firmware update that
 * changes the settings layout falls back to defaults but keeps the WiFi.
 * New fields always go to the END of Values (see Settings::begin).
 *
 * The MQTT connection (struct Mqtt) is stored on its own as well: only
 * mqtt_bridge needs it, and its password must not get into the JSON that the
 * web page and the settings export read.
 */
#pragma once

#include <stdint.h>
#include <ArduinoJson.h>

namespace Settings {

  /// Curtains controlled together (parallel control), see fairy_ble.h.
  constexpr uint8_t GROUP_MAX = 6;

  struct Values {
    // Device
    char     hostname[32];
    char     timeZone[48];        // POSIX TZ string
    uint8_t  language;            // LANG_CS / LANG_EN
    // Position
    double   homeLat;
    double   homeLon;
    char     homeName[48];        // only for display in the web interface
    // Aircraft
    bool     planeEnabled;
    uint16_t planeRadiusKm;
    uint16_t planePeriodS;
    uint16_t planeMinShowS;
    uint16_t planeMinAltM;
    bool     planeCallsignOnly;
    bool     planeColorAlt;       // colour by altitude, else planeColor
    uint8_t  planeColor;          // curtain colour byte
    bool     viewEnabled;         // viewing sector
    uint16_t viewDirDeg;
    uint8_t  viewHalfDeg;
    uint16_t viewRangeKm;
    // Radar
    bool     radarEnabled;
    uint16_t rainRadiusKm;
    uint8_t  rainMinDbz;
    uint8_t  radarFrames;         // 1..RADAR_FRAMES_MAX (only the newest is shown)
    uint8_t  radarSource;         // RADAR_SRC_*
    bool     radarBorder;         // state border on the radar picture
    // Clock and forecast
    uint8_t  clockColor;          // curtain colour byte
    uint8_t  dateColor;
    bool     clockDate;
    bool     forecastEnabled;
    uint16_t forecastEveryS;      // clock this long between two forecasts
    uint16_t forecastShowS;       // forecast shown this long
    // Screens
    uint8_t  screenMode;          // Station::Mode, remembered over restarts
    uint8_t  rotateMask;          // bit 0 clock, 1 forecast, 2 radar, 3 aircraft, 4 motif
    uint16_t rotateS;
    bool     rotateRadarDry;
    uint8_t  autoPlane;           // auto mode: 0 at once, 1 now and then, 2 never
    uint16_t autoPlaneEveryS;
    uint16_t autoPlaneShowS;
    // Brightness and night
    uint8_t  brightDay;           // percent 1..100
    uint8_t  brightNight;
    uint8_t  nightMode;           // 0 off, 1 time range, 2 sunset..sunrise
    uint16_t nightStartMin;       // minutes after midnight
    uint16_t nightEndMin;
    uint8_t  nightAction;         // 0 dim, 1 curtain off
    bool     nightClockOnly;
    // Curtain (Bluetooth)
    bool     fairyEnabled;        // false = Bluetooth link closed (phone app can connect)
    char     fairyMac[18];        // "aa:bb:cc:dd:ee:ff", "" = take the first curtain found
    uint16_t fairyRotation;       // mounting: 0 / 90 / 180 / 270 clockwise
    bool     fairyFlipH;
    bool     fairyFlipV;
    uint16_t fairyRefreshMin;     // send the same picture again (0 = never)
    // Motifs (added in 0.1.1 – new fields always at the end)
    uint16_t motifId;             // Motifs id shown on the motif screen
    bool     motifCycle;          // go through the selected motifs in turn
    uint16_t motifCycleS;         // seconds per motif when cycling
    // Time (added later – new fields always at the end)
    char     ntpServer[64];       // own NTP server, "" = pool.ntp.org + time.google.com
    uint8_t  dateFormat;          // date under the clock, 0..DATE_FMT_COUNT-1 (config.h)
    // Parallel control: these curtains get the same picture, one after the
    // other (connect, send, disconnect). All empty = only fairyMac, link kept.
    char     fairyGroup[GROUP_MAX][18];
    // Taken from petus 0.1.5 (redrawing speed, motif selection and movement).
    // extMark tells real values from padding bytes of an older, shorter blob;
    // a wrong mark resets everything below it to defaults.
    uint16_t extMark;             // SETTINGS_EXT_MARK
    uint8_t  fairySpeed;          // FAIRY_SPEED_*
    uint16_t motifSelUser;        // own motifs selected for the playback, bit per slot
    uint32_t motifSelBuiltin;     // built-in motifs selected, bit per id
    uint8_t  motifFx[48];         // Effects::pack() per motif, index = Motifs::fxIndex()
    uint16_t extMark2;            // same guard for the fields below
    uint8_t  musicGain;           // music mode: curtain microphone gain 1..100
  };

  /// Number of curtains in the parallel control list (entries are packed).
  uint8_t groupCount(const Values& v);

  /// Load from flash (defaults when empty or from another layout).
  void begin();

  /// Copy of the current values.
  Values get();

  /// Replace all values and save them to flash.
  void set(const Values& v);

  /// Back to defaults and forget the WiFi.
  void factoryReset();

  // WiFi credentials
  void wifi(char* ssid, size_t ssidCap, char* pass, size_t passCap);
  void setWifi(const char* ssid, const char* pass);
  void clearWifi();

  // Connection to the MQTT server (mqtt_bridge.h). Empty host = MQTT off.
  struct Mqtt {
    char     host[64];
    uint16_t port;
    char     client[33];          // client name, also the device name in Home Assistant
    char     user[49];            // "" = no login
    char     pass[65];
    char     topic[41];           // %topic%
    char     fullTopic[65];       // like Tasmota: %prefix%/%topic%/, prefix = cmnd / stat / tele
    bool     discovery;           // announce the entities to Home Assistant
  };
  Mqtt mqtt();
  void setMqtt(const Mqtt& m);
  /// The password is never in the output, only "mqttPassSet".
  void mqttToJson(const Mqtt& m, JsonObject out);
  /// Keys present in json onto m; an empty password leaves the stored one,
  /// an empty user name clears it. Returns true when something changed.
  bool mqttFromJson(JsonObjectConst json, Mqtt& m);

  // JSON form used by the web interface and for export / import.
  void toJson(const Values& v, JsonObject out);
  /// Apply the keys present in json onto v; values are range-checked.
  void fromJson(JsonObjectConst json, Values& v);

}  // namespace Settings
