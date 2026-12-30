/**
 * @file    settings.cpp
 * @brief   Settings storage (Preferences / NVS) and JSON conversion.
 */
#include "settings.h"
#include "config.h"
#include "debug.h"
#include "frame.h"
#include "effects.h"

#include <Arduino.h>
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <string.h>
#include <stddef.h>
#include <stdio.h>

namespace {

constexpr const char* NVS_NAMESPACE = "fairycurtain";
constexpr const char* KEY_VALUES    = "cfg";
constexpr const char* KEY_LAYOUT    = "cfgver";
constexpr const char* KEY_SSID      = "ssid";
constexpr const char* KEY_PASS      = "pass";
constexpr const char* KEY_MQTT      = "mqtt1";   // blob, new name when struct Mqtt changes

// Bump when Values changes so old blobs are not misread.
constexpr uint16_t LAYOUT_VERSION = 1;
constexpr uint16_t SETTINGS_EXT_MARK = 0xE713;
constexpr uint16_t SETTINGS_EXT_MARK2 = 0x6A1D;
constexpr uint8_t  FX_DEFAULT = Effects::pack(FX_NONE, 1);

Settings::Values  s_values;
Settings::Mqtt    s_mqtt;
SemaphoreHandle_t s_mutex = nullptr;

void copyStr(char* dst, size_t cap, const char* src) {
  snprintf(dst, cap, "%s", src ? src : "");
}

template <typename T>
T clampT(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

// "HH:MM" <-> minutes after midnight
void minutesToText(uint16_t m, char* out) {
  m %= 1440;                                   // 0..23:59
  snprintf(out, 6, "%02u:%02u", (unsigned)(m / 60) % 24, (unsigned)m % 60);
}
bool textToMinutes(const char* t, uint16_t* m) {
  unsigned h, mi;
  if (!t || sscanf(t, "%u:%u", &h, &mi) != 2 || h > 23 || mi > 59) return false;
  *m = h * 60 + mi;
  return true;
}

void save(const Settings::Values& v) {
  Preferences p;
  p.begin(NVS_NAMESPACE, false);
  p.putBytes(KEY_VALUES, &v, sizeof(v));
  p.putUShort(KEY_LAYOUT, LAYOUT_VERSION);
  p.end();
}

}  // namespace

namespace Settings {

namespace {

// Factory defaults (do not touch WiFi).
Values defaults() {
  Values v;
  memset(&v, 0, sizeof(v));
  copyStr(v.hostname, sizeof(v.hostname), DEFAULT_HOSTNAME);
  copyStr(v.timeZone, sizeof(v.timeZone), DEFAULT_TIME_ZONE);
  v.language = DEFAULT_LANGUAGE;
  v.homeLat = DEFAULT_HOME_LAT;
  v.homeLon = DEFAULT_HOME_LON;
  copyStr(v.homeName, sizeof(v.homeName), DEFAULT_HOME_NAME);

  v.planeEnabled      = DEFAULT_PLANE_ENABLED;
  v.planeRadiusKm     = DEFAULT_PLANE_RADIUS_KM;
  v.planePeriodS      = DEFAULT_PLANE_PERIOD_S;
  v.planeMinShowS     = DEFAULT_PLANE_MIN_SHOW_S;
  v.planeMinAltM      = DEFAULT_PLANE_MIN_ALT_M;
  v.planeCallsignOnly = DEFAULT_PLANE_CALLSIGN_ONLY;
  v.planeColorAlt     = DEFAULT_PLANE_COLOR_ALT;
  v.planeColor        = DEFAULT_PLANE_COLOR;
  v.viewEnabled = DEFAULT_VIEW_ENABLED;
  v.viewDirDeg  = DEFAULT_VIEW_DIR_DEG;
  v.viewHalfDeg = DEFAULT_VIEW_HALF_DEG;
  v.viewRangeKm = DEFAULT_VIEW_RANGE_KM;

  v.radarEnabled = DEFAULT_RADAR_ENABLED;
  v.rainRadiusKm = DEFAULT_RAIN_RADIUS_KM;
  v.rainMinDbz   = DEFAULT_RAIN_MIN_DBZ;
  v.radarFrames  = DEFAULT_RADAR_FRAMES;
  v.radarSource  = DEFAULT_RADAR_SOURCE;
  v.radarBorder  = true;

  v.clockColor      = DEFAULT_CLOCK_COLOR;
  v.dateColor       = PX_CYAN;
  v.clockDate       = true;
  v.forecastEnabled = DEFAULT_FORECAST_ENABLED;
  v.forecastEveryS  = DEFAULT_FORECAST_EVERY_S;
  v.forecastShowS   = DEFAULT_FORECAST_SHOW_S;

  v.screenMode      = DEFAULT_SCREEN_MODE;
  v.rotateMask      = DEFAULT_ROTATE_MASK;
  v.rotateS         = DEFAULT_ROTATE_S;
  v.rotateRadarDry  = DEFAULT_ROTATE_RADAR_DRY;
  v.autoPlane       = DEFAULT_AUTO_PLANE;
  v.autoPlaneEveryS = DEFAULT_AUTO_PLANE_EVERY_S;
  v.autoPlaneShowS  = DEFAULT_AUTO_PLANE_SHOW_S;

  v.brightDay      = DEFAULT_BRIGHT_DAY;
  v.brightNight    = DEFAULT_BRIGHT_NIGHT;
  v.nightMode      = DEFAULT_NIGHT_MODE;
  v.nightStartMin  = DEFAULT_NIGHT_START_MIN;
  v.nightEndMin    = DEFAULT_NIGHT_END_MIN;
  v.nightAction    = DEFAULT_NIGHT_ACTION;
  v.nightClockOnly = DEFAULT_NIGHT_CLOCK_ONLY;

  v.fairyEnabled    = DEFAULT_FAIRY_ENABLED;
  v.fairyMac[0]     = '\0';
  v.fairyRotation   = DEFAULT_FAIRY_ROTATION;
  v.fairyFlipH      = DEFAULT_FAIRY_FLIP_H;
  v.fairyFlipV      = DEFAULT_FAIRY_FLIP_V;
  v.fairyRefreshMin = DEFAULT_FAIRY_REFRESH_MIN;

  v.motifId     = 0;
  v.motifCycle  = false;
  v.motifCycleS = DEFAULT_MOTIF_CYCLE_S;

  v.ntpServer[0] = '\0';                       // default servers
  v.dateFormat   = DEFAULT_DATE_FORMAT;
  for (auto& g : v.fairyGroup) g[0] = '\0';   // no parallel control
  v.extMark         = SETTINGS_EXT_MARK;
  v.fairySpeed      = DEFAULT_FAIRY_SPEED;
  v.motifSelUser    = 0xFFFF;                  // everything selected
  v.motifSelBuiltin = 0xFFFFFFFFu;
  memset(v.motifFx, FX_DEFAULT, sizeof(v.motifFx));
  v.extMark2        = SETTINGS_EXT_MARK2;
  v.musicGain       = DEFAULT_MUSIC_GAIN;
  return v;
}

// "aa:bb:cc:dd:ee:ff", lower case (as stored)
bool storedMac(const char* m) {
  for (int i = 0; i < 17; i++) {
    const char c = m[i];
    if (i % 3 == 2) { if (c != ':') return false; }
    else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }
  return m[17] == '\0';
}

// Group list: valid addresses only, no duplicates, packed to the front.
void packGroup(Values& v) {
  char out[GROUP_MAX][18] = {};
  uint8_t n = 0;
  for (uint8_t k = 0; k < GROUP_MAX; k++) {
    char* a = v.fairyGroup[k];
    a[17] = '\0';
    if (!storedMac(a)) continue;
    bool dup = false;
    for (uint8_t i = 0; i < n; i++) dup |= strcmp(out[i], a) == 0;
    if (!dup) memcpy(out[n++], a, 18);
  }
  memcpy(v.fairyGroup, out, sizeof(out));
}

// NTP server name: letters, digits, '.', '-' and ':' (IPv6) only, like a host
// name or an IP address. Copies the cleaned name to out; false = invalid.
bool ntpFromText(const char* t, char* out, size_t cap) {
  size_t n = 0;
  for (const char* p = t ? t : ""; *p; p++) {
    const char c = tolower(*p);
    if (c == ' ' || c == '\t') continue;       // stray spaces from copy & paste
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == ':')) return false;
    if (n >= cap - 1) return false;
    out[n++] = c;
  }
  out[n] = '\0';
  return true;
}

// MQTT names differ per board (last 4 hex digits of the MAC, like the set-up
// network): two devices with one client name would throw each other out.
Mqtt mqttDefaults() {
  Mqtt m;
  memset(&m, 0, sizeof(m));
  const uint64_t mac = ESP.getEfuseMac();
  snprintf(m.client, sizeof(m.client), "%s_%02X%02X", DEFAULT_MQTT_NAME,
           (unsigned)((mac >> 32) & 0xFF), (unsigned)((mac >> 40) & 0xFF));
  copyStr(m.topic, sizeof(m.topic), m.client);
  copyStr(m.fullTopic, sizeof(m.fullTopic), DEFAULT_MQTT_FULL_TOPIC);
  m.port      = DEFAULT_MQTT_PORT;
  m.discovery = DEFAULT_MQTT_DISCOVERY;
  return m;
}

// Values that may be garbage after a layout change -> back to defaults.
void sanitize(Values& v) {
  const Values d = defaults();
  v.hostname[sizeof(v.hostname) - 1] = '\0';
  v.timeZone[sizeof(v.timeZone) - 1] = '\0';
  v.homeName[sizeof(v.homeName) - 1] = '\0';
  v.fairyMac[sizeof(v.fairyMac) - 1] = '\0';
  if (v.language > LANG_EN)              v.language    = d.language;
  if (v.radarSource > RADAR_SRC_MAX)     v.radarSource = d.radarSource;
  if (v.radarSource == RADAR_SRC_CHMU_MASKED) v.radarSource = RADAR_SRC_CHMU;   // older firmware
  if (!Draw::validColor(v.planeColor))   v.planeColor  = d.planeColor;
  if (!Draw::validColor(v.clockColor) || v.clockColor == PX_OFF) v.clockColor = d.clockColor;
  if (!Draw::validColor(v.dateColor))    v.dateColor   = d.dateColor;
  if (v.fairyRotation % 90 || v.fairyRotation > 270) v.fairyRotation = 0;
  if (v.brightDay < 1 || v.brightDay > 100)     v.brightDay   = d.brightDay;
  if (v.brightNight < 1 || v.brightNight > 100) v.brightNight = d.brightNight;
  if (v.radarFrames < 1 || v.radarFrames > RADAR_FRAMES_MAX) v.radarFrames = d.radarFrames;
  if (v.motifCycleS < 10 || v.motifCycleS > 3600) v.motifCycleS = d.motifCycleS;
  // Older layouts end before ntpServer: padding bytes there -> default servers
  v.ntpServer[sizeof(v.ntpServer) - 1] = '\0';
  {
    char tmp[sizeof(v.ntpServer)];
    if (!ntpFromText(v.ntpServer, tmp, sizeof(tmp))) v.ntpServer[0] = '\0';
  }
  if (v.dateFormat >= DATE_FMT_COUNT) v.dateFormat = d.dateFormat;
  packGroup(v);                                // older layouts: padding bytes -> empty
  if (v.extMark != SETTINGS_EXT_MARK) {          // settings of an older firmware
    v.extMark         = d.extMark;
    v.fairySpeed      = d.fairySpeed;
    v.motifSelUser    = d.motifSelUser;
    v.motifSelBuiltin = d.motifSelBuiltin;
    memcpy(v.motifFx, d.motifFx, sizeof(v.motifFx));
  }
  if (v.extMark2 != SETTINGS_EXT_MARK2) {
    v.extMark2  = d.extMark2;
    v.musicGain = d.musicGain;
  }
  if (v.musicGain < 1 || v.musicGain > 100) v.musicGain = d.musicGain;
  for (uint8_t& fx : v.motifFx) if (!Effects::valid(fx)) fx = FX_DEFAULT;
  if (v.fairySpeed > FAIRY_SPEED_DELTA) v.fairySpeed = d.fairySpeed;
#if FAIRY_LITE
  // Lite build: nothing downloads over HTTPS, so these stay off.
  v.planeEnabled    = false;
  v.radarEnabled    = false;
  v.forecastEnabled = false;
#endif
}

}  // namespace

void begin() {
  s_mutex = xSemaphoreCreateMutex();
  s_values = defaults();

  Preferences p;
  p.begin(NVS_NAMESPACE, true);
  // Fields are only ever added at the end of Values. A shorter blob comes
  // from an older firmware: take what it has, the new fields keep defaults
  // (sanitize() catches padding bytes that landed in a new field).
  const size_t len = p.getBytesLength(KEY_VALUES);
  bool stored = false;
  if (p.getUShort(KEY_LAYOUT, 0) == LAYOUT_VERSION && len > 0 && len <= sizeof(Values)) {
    static Values tmp;
    if (p.getBytes(KEY_VALUES, &tmp, sizeof(tmp)) == len) {
      memcpy(&s_values, &tmp, len);
      stored = true;
      if (len != sizeof(Values)) DEBUG_LOG("CFG", "Older settings layout (%u B), new fields set to defaults", (unsigned)len);
    }
  }
  s_mqtt = mqttDefaults();
  if (p.getBytesLength(KEY_MQTT) == sizeof(Mqtt)) p.getBytes(KEY_MQTT, &s_mqtt, sizeof(s_mqtt));
  p.end();
  sanitize(s_values);

  DEBUG_LOG("CFG", "%s, position %.4f %.4f (%s), curtain %s", stored ? "Loaded" : "Defaults",
            s_values.homeLat, s_values.homeLon, s_values.homeName,
            s_values.fairyMac[0] ? s_values.fairyMac : "(first found)");
}

Values get() {
  xSemaphoreTake(s_mutex, portMAX_DELAY);
  const Values v = s_values;
  xSemaphoreGive(s_mutex);
  return v;
}

uint8_t groupCount(const Values& v) {
  uint8_t n = 0;
  while (n < GROUP_MAX && v.fairyGroup[n][0]) n++;
  return n;
}

void set(const Values& in) {
  Values v = in;
  sanitize(v);
  xSemaphoreTake(s_mutex, portMAX_DELAY);
  s_values = v;
  xSemaphoreGive(s_mutex);
  save(v);
  DEBUG_LOG("CFG", "Saved");
}

void factoryReset() {
  set(defaults());
  setMqtt(mqttDefaults());
  clearWifi();
  DEBUG_LOG("CFG", "Factory reset");
}

// -----------------------------------------------------------------------------
//  WiFi
// -----------------------------------------------------------------------------
void wifi(char* ssid, size_t ssidCap, char* pass, size_t passCap) {
  Preferences p;
  p.begin(NVS_NAMESPACE, true);
  copyStr(ssid, ssidCap, p.getString(KEY_SSID, "").c_str());
  copyStr(pass, passCap, p.getString(KEY_PASS, "").c_str());
  p.end();
}

void setWifi(const char* ssid, const char* pass) {
  Preferences p;
  p.begin(NVS_NAMESPACE, false);
  p.putString(KEY_SSID, ssid);
  p.putString(KEY_PASS, pass);
  p.end();
  DEBUG_LOG("CFG", "WiFi \"%s\" saved", ssid);
}

void clearWifi() {
  Preferences p;
  p.begin(NVS_NAMESPACE, false);
  p.remove(KEY_SSID);
  p.remove(KEY_PASS);
  p.end();
}

// -----------------------------------------------------------------------------
//  JSON
// -----------------------------------------------------------------------------
namespace {

// Curtain colour from JSON (number 0..180, 254, 255); ignored when invalid.
void colorFromJson(JsonVariantConst j, uint8_t* c, bool allowOff = true) {
  if (!j.is<int>()) return;
  const int v = j.as<int>();
  if (v < 0 || v > 255 || !Draw::validColor((uint8_t)v)) return;
  if (!allowOff && v == PX_OFF) return;
  *c = (uint8_t)v;
}

// "aa:bb:cc:dd:ee:ff" (any case, '-' allowed) -> lower case with ':'; "" clears.
bool macFromText(const char* t, char* out) {
  if (!t) return false;
  if (!t[0]) { out[0] = '\0'; return true; }
  char m[18];
  size_t n = 0;
  for (const char* p = t; *p; p++) {
    const char c = tolower(*p);
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')) {
      if (n == 17) return false;
      if (n % 3 == 2) m[n++] = ':';
      m[n++] = c;
    } else if (c != ':' && c != '-' && c != ' ') {
      return false;
    }
  }
  if (n != 17) return false;
  m[17] = '\0';
  memcpy(out, m, 18);
  return true;
}

}  // namespace

void toJson(const Values& v, JsonObject o) {
  char buf[8];
  o["hostname"] = v.hostname;
  o["tz"]       = v.timeZone;
  o["lang"]     = v.language == LANG_EN ? "en" : "cs";
  o["lat"]      = v.homeLat;
  o["lon"]      = v.homeLon;
  o["place"]    = v.homeName;

  o["planeOn"]       = v.planeEnabled;
  o["planeRadius"]   = v.planeRadiusKm;
  o["planePeriod"]   = v.planePeriodS;
  o["planeMinShow"]  = v.planeMinShowS;
  o["planeMinAlt"]   = v.planeMinAltM;
  o["planeCallsign"] = v.planeCallsignOnly;
  o["planeColAlt"]   = v.planeColorAlt;
  o["planeCol"]      = v.planeColor;
  o["viewOn"]    = v.viewEnabled;
  o["viewDir"]   = v.viewDirDeg;
  o["viewHalf"]  = v.viewHalfDeg;
  o["viewRange"] = v.viewRangeKm;

  o["radarOn"]     = v.radarEnabled;
  o["rainRadius"]  = v.rainRadiusKm;
  o["rainDbz"]     = v.rainMinDbz;
  o["radarSrc"]    = v.radarSource;
  o["radarBorder"] = v.radarBorder;

  o["clockCol"]  = v.clockColor;
  o["dateCol"]   = v.dateColor;
  o["clockDate"] = v.clockDate;
  o["fcOn"]    = v.forecastEnabled;
  o["fcEvery"] = v.forecastEveryS;
  o["fcShow"]  = v.forecastShowS;

  o["rotClock"]    = (v.rotateMask & 1) != 0;
  o["rotForecast"] = (v.rotateMask & 2) != 0;
  o["rotRadar"]    = (v.rotateMask & 4) != 0;
  o["rotPlane"]    = (v.rotateMask & 8) != 0;
  o["rotMotif"]    = (v.rotateMask & 16) != 0;
  o["rotS"]        = v.rotateS;
  o["rotRadarDry"] = v.rotateRadarDry;
  o["autoPlane"]      = v.autoPlane;
  o["autoPlaneEvery"] = v.autoPlaneEveryS;
  o["autoPlaneShow"]  = v.autoPlaneShowS;

  o["brightDay"]   = v.brightDay;
  o["brightNight"] = v.brightNight;
  o["nightMode"]   = v.nightMode;
  minutesToText(v.nightStartMin, buf); o["nightStart"] = String(buf);
  minutesToText(v.nightEndMin, buf);   o["nightEnd"]   = String(buf);
  o["nightAction"]    = v.nightAction;
  o["nightClockOnly"] = v.nightClockOnly;

  o["fairyOn"]      = v.fairyEnabled;
  o["fairyMac"]     = v.fairyMac;
  o["fairyRot"]     = v.fairyRotation;
  o["fairyFlipH"]   = v.fairyFlipH;
  o["fairyFlipV"]   = v.fairyFlipV;
  o["fairyRefresh"] = v.fairyRefreshMin;

  o["motifId"]     = v.motifId;
  o["motifCycle"]  = v.motifCycle;
  o["motifCycleS"] = v.motifCycleS;

  o["ntp"] = v.ntpServer;
  o["dateFmt"] = v.dateFormat;
  JsonArray g = o["fairyGroup"].to<JsonArray>();
  for (uint8_t k = 0; k < groupCount(v); k++) g.add(String(v.fairyGroup[k]));
  o["fairySpeed"]   = v.fairySpeed;
  o["musicGain"]    = v.musicGain;
  o["motifSel"]     = v.motifSelBuiltin;        // bit masks
  o["motifSelUser"] = v.motifSelUser;
  char fx[sizeof(v.motifFx) * 2 + 1];           // two hex digits per motif: speed, effect
  for (size_t i = 0; i < sizeof(v.motifFx); i++) snprintf(fx + i * 2, 3, "%02x", v.motifFx[i]);
  o["motifFx"] = String(fx);
}

void fromJson(JsonObjectConst j, Values& v) {
  if (j["hostname"].is<const char*>()) {
    // Host names: letters, digits and '-' only
    char h[sizeof(v.hostname)];
    size_t n = 0;
    for (const char* p = j["hostname"].as<const char*>(); *p && n < sizeof(h) - 1; p++) {
      const char c = tolower(*p);
      if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-') h[n++] = c;
    }
    h[n] = '\0';
    if (n) copyStr(v.hostname, sizeof(v.hostname), h);
  }
  if (j["tz"].is<const char*>() && strlen(j["tz"].as<const char*>()) > 2) {
    copyStr(v.timeZone, sizeof(v.timeZone), j["tz"]);
  }
  if (j["lang"].is<const char*>()) v.language = strcmp(j["lang"].as<const char*>(), "en") == 0 ? LANG_EN : LANG_CS;
  if (j["lat"].is<double>()) v.homeLat = clampT(j["lat"].as<double>(), -85.0, 85.0);
  if (j["lon"].is<double>()) v.homeLon = clampT(j["lon"].as<double>(), -180.0, 180.0);
  if (j["place"].is<const char*>()) copyStr(v.homeName, sizeof(v.homeName), j["place"]);

  if (j["planeOn"].is<bool>())       v.planeEnabled      = j["planeOn"];
  if (j["planeRadius"].is<int>())    v.planeRadiusKm     = clampT(j["planeRadius"].as<int>(), 1, 100);
  if (j["planePeriod"].is<int>())    v.planePeriodS      = clampT(j["planePeriod"].as<int>(), 5, 300);
  if (j["planeMinShow"].is<int>())   v.planeMinShowS     = clampT(j["planeMinShow"].as<int>(), 0, 120);
  if (j["planeMinAlt"].is<int>())    v.planeMinAltM      = clampT(j["planeMinAlt"].as<int>(), 0, 15000);
  if (j["planeCallsign"].is<bool>()) v.planeCallsignOnly = j["planeCallsign"];
  if (j["planeColAlt"].is<bool>())   v.planeColorAlt     = j["planeColAlt"];
  colorFromJson(j["planeCol"], &v.planeColor, false);
  if (j["viewOn"].is<bool>())   v.viewEnabled = j["viewOn"];
  if (j["viewDir"].is<int>())   v.viewDirDeg  = ((j["viewDir"].as<int>() % 360) + 360) % 360;
  if (j["viewHalf"].is<int>())  v.viewHalfDeg = clampT(j["viewHalf"].as<int>(), 5, 90);
  if (j["viewRange"].is<int>()) v.viewRangeKm = clampT(j["viewRange"].as<int>(), 1, 50);

  if (j["radarOn"].is<bool>())     v.radarEnabled = j["radarOn"];
  if (j["rainRadius"].is<int>())   v.rainRadiusKm = clampT(j["rainRadius"].as<int>(), 5, 500);
  if (j["rainDbz"].is<int>())      v.rainMinDbz   = clampT(j["rainDbz"].as<int>(), 4, 60);
  if (j["radarSrc"].is<int>())     v.radarSource  = clampT(j["radarSrc"].as<int>(), 0, RADAR_SRC_MAX);
  if (j["radarBorder"].is<bool>()) v.radarBorder  = j["radarBorder"];

  colorFromJson(j["clockCol"], &v.clockColor, false);
  colorFromJson(j["dateCol"],  &v.dateColor,  false);
  if (j["clockDate"].is<bool>()) v.clockDate = j["clockDate"];
  if (j["fcOn"].is<bool>())    v.forecastEnabled = j["fcOn"];
  if (j["fcEvery"].is<int>())  v.forecastEveryS  = clampT(j["fcEvery"].as<int>(), 5, 3600);
  if (j["fcShow"].is<int>())   v.forecastShowS   = clampT(j["fcShow"].as<int>(), 5, 600);

  // Rotation screens: each key alone sets / clears its bit
  static const char* const ROT_KEYS[5] = { "rotClock", "rotForecast", "rotRadar", "rotPlane", "rotMotif" };
  for (uint8_t i = 0; i < 5; i++) {
    if (j[ROT_KEYS[i]].is<bool>()) {
      if (j[ROT_KEYS[i]].as<bool>()) v.rotateMask |= (1 << i);
      else                           v.rotateMask &= ~(1 << i);
    }
  }
  if (j["rotS"].is<int>())            v.rotateS         = clampT(j["rotS"].as<int>(), 10, 3600);
  if (j["rotRadarDry"].is<bool>())    v.rotateRadarDry  = j["rotRadarDry"];
  if (j["autoPlane"].is<int>())       v.autoPlane       = clampT(j["autoPlane"].as<int>(), 0, 2);
  if (j["autoPlaneEvery"].is<int>())  v.autoPlaneEveryS = clampT(j["autoPlaneEvery"].as<int>(), 10, 3600);
  if (j["autoPlaneShow"].is<int>())   v.autoPlaneShowS  = clampT(j["autoPlaneShow"].as<int>(), 10, 600);

  if (j["brightDay"].is<int>())   v.brightDay   = clampT(j["brightDay"].as<int>(), 1, 100);
  if (j["brightNight"].is<int>()) v.brightNight = clampT(j["brightNight"].as<int>(), 1, 100);
  if (j["nightMode"].is<int>())   v.nightMode   = clampT(j["nightMode"].as<int>(), 0, 2);
  textToMinutes(j["nightStart"] | "", &v.nightStartMin);
  textToMinutes(j["nightEnd"] | "", &v.nightEndMin);
  if (j["nightAction"].is<int>())     v.nightAction    = clampT(j["nightAction"].as<int>(), 0, 1);
  if (j["nightClockOnly"].is<bool>()) v.nightClockOnly = j["nightClockOnly"];

  if (j["fairyOn"].is<bool>())  v.fairyEnabled = j["fairyOn"];
  if (j["fairyMac"].is<const char*>()) macFromText(j["fairyMac"].as<const char*>(), v.fairyMac);
  if (j["fairyGroup"].is<JsonArrayConst>()) {           // whole list (import, API)
    char g[GROUP_MAX][18] = {};
    uint8_t n = 0;
    for (JsonVariantConst a : j["fairyGroup"].as<JsonArrayConst>())
      if (n < GROUP_MAX && a.is<const char*>() && macFromText(a.as<const char*>(), g[n]) && g[n][0]) n++;
    memcpy(v.fairyGroup, g, sizeof(g));                 // set() packs and removes duplicates
  }
  if (j["fairyRot"].is<int>()) {
    const int r = j["fairyRot"].as<int>();
    if (r == 0 || r == 90 || r == 180 || r == 270) v.fairyRotation = r;
  }
  if (j["fairyFlipH"].is<bool>())  v.fairyFlipH = j["fairyFlipH"];
  if (j["fairyFlipV"].is<bool>())  v.fairyFlipV = j["fairyFlipV"];
  if (j["fairyRefresh"].is<int>()) v.fairyRefreshMin = clampT(j["fairyRefresh"].as<int>(), 0, 1440);

  if (j["motifId"].is<int>())     v.motifId     = clampT(j["motifId"].as<int>(), 0, 999);
  if (j["motifCycle"].is<bool>()) v.motifCycle  = j["motifCycle"];
  if (j["motifCycleS"].is<int>()) v.motifCycleS = clampT(j["motifCycleS"].as<int>(), 10, 3600);

  if (j["ntp"].is<const char*>()) {            // "" = default servers; invalid = unchanged
    char n[sizeof(v.ntpServer)];
    if (ntpFromText(j["ntp"].as<const char*>(), n, sizeof(n))) copyStr(v.ntpServer, sizeof(v.ntpServer), n);
  }
  if (j["dateFmt"].is<int>()) v.dateFormat = clampT(j["dateFmt"].as<int>(), 0, DATE_FMT_COUNT - 1);
  if (j["fairySpeed"].is<int>())        v.fairySpeed = clampT(j["fairySpeed"].as<int>(), 0, FAIRY_SPEED_DELTA);
  if (j["musicGain"].is<int>())         v.musicGain  = clampT(j["musicGain"].as<int>(), 1, 100);
  if (j["motifSel"].is<uint32_t>())     v.motifSelBuiltin = j["motifSel"];
  if (j["motifSelUser"].is<uint16_t>()) v.motifSelUser    = j["motifSelUser"];
  if (j["motifFx"].is<const char*>()) {
    const char* t = j["motifFx"];
    for (size_t i = 0; i < sizeof(v.motifFx) && t[0] && t[1]; i++, t += 2) {
      const char hex[3] = { t[0], t[1], '\0' };
      const uint8_t fx = strtoul(hex, nullptr, 16);
      if (Effects::valid(fx)) v.motifFx[i] = fx;
    }
  }
}

// -----------------------------------------------------------------------------
//  MQTT connection
// -----------------------------------------------------------------------------
Mqtt mqtt() {
  xSemaphoreTake(s_mutex, portMAX_DELAY);
  const Mqtt m = s_mqtt;
  xSemaphoreGive(s_mutex);
  return m;
}

void setMqtt(const Mqtt& m) {
  xSemaphoreTake(s_mutex, portMAX_DELAY);
  s_mqtt = m;
  xSemaphoreGive(s_mutex);
  Preferences p;
  p.begin(NVS_NAMESPACE, false);
  p.putBytes(KEY_MQTT, &m, sizeof(m));
  p.end();
  DEBUG_LOG("CFG", "MQTT settings saved");
}

void mqttToJson(const Mqtt& m, JsonObject o) {
  // String(): ArduinoJson copies it, m may be gone before the JSON is sent
  o["mqttHost"]    = String(m.host);
  o["mqttPort"]    = m.port;
  o["mqttClient"]  = String(m.client);
  o["mqttUser"]    = String(m.user);
  o["mqttPassSet"] = m.pass[0] != '\0';
  o["mqttTopic"]   = String(m.topic);
  o["mqttFull"]    = String(m.fullTopic);
  o["mqttHa"]      = m.discovery;
}

namespace {

// Topic text: no spaces, control characters or MQTT wildcards, single
// slashes, none at the start. "" when nothing is left.
void topicFromText(const char* t, char* out, size_t cap) {
  size_t n = 0;
  for (const char* p = t; *p && n < cap - 1; p++) {
    if ((uint8_t)*p <= ' ' || *p == '+' || *p == '#') continue;
    if (*p == '/' && (n == 0 || out[n - 1] == '/')) continue;
    out[n++] = *p;
  }
  out[n] = '\0';
}

}  // namespace

bool mqttFromJson(JsonObjectConst j, Mqtt& m) {
  const Mqtt before = m;
  const Mqtt d = mqttDefaults();
  if (j["mqttPort"].is<int>()) {
    const int p = j["mqttPort"].as<int>();
    if (p >= 1 && p <= 65535) m.port = (uint16_t)p;
  }
  if (j["mqttHost"].is<const char*>()) {       // "" = MQTT off; invalid = unchanged
    const char* t = j["mqttHost"].as<const char*>();
    while (*t == ' ') t++;
    if (strncasecmp(t, "mqtt://", 7) == 0) t += 7;
    char h[sizeof(m.host)];
    if (ntpFromText(t, h, sizeof(h))) {
      char* c = strchr(h, ':');
      if (c && !strchr(c + 1, ':')) {          // "host:port" typed into one field
        const int p = atoi(c + 1);
        if (p >= 1 && p <= 65535) m.port = (uint16_t)p;
        *c = '\0';
      }
      copyStr(m.host, sizeof(m.host), h);
    }
  }
  if (j["mqttClient"].is<const char*>()) {
    copyStr(m.client, sizeof(m.client), j["mqttClient"]);
    if (!m.client[0]) copyStr(m.client, sizeof(m.client), d.client);
  }
  if (j["mqttPass"].is<const char*>() && j["mqttPass"].as<const char*>()[0])
    copyStr(m.pass, sizeof(m.pass), j["mqttPass"]);
  if (j["mqttUser"].is<const char*>()) {
    copyStr(m.user, sizeof(m.user), j["mqttUser"]);
    if (!m.user[0]) m.pass[0] = '\0';
  }
  if (j["mqttTopic"].is<const char*>()) {
    topicFromText(j["mqttTopic"], m.topic, sizeof(m.topic));
    if (!m.topic[0]) copyStr(m.topic, sizeof(m.topic), d.topic);
  }
  if (j["mqttFull"].is<const char*>()) {
    char t[sizeof(m.fullTopic)];
    topicFromText(j["mqttFull"], t, sizeof(t));
    // Without %prefix% commands and states would share one topic
    if (strstr(t, "%prefix%"))   copyStr(m.fullTopic, sizeof(m.fullTopic), t);
    else if (!t[0])              copyStr(m.fullTopic, sizeof(m.fullTopic), d.fullTopic);
    else if (strlen(t) + 10 < sizeof(t))
      snprintf(m.fullTopic, sizeof(m.fullTopic), "%s%s%%prefix%%/", t, t[strlen(t) - 1] == '/' ? "" : "/");
  }
  if (j["mqttHa"].is<bool>()) m.discovery = j["mqttHa"];

  return m.port != before.port || m.discovery != before.discovery ||
         strcmp(m.host, before.host) || strcmp(m.client, before.client) ||
         strcmp(m.user, before.user) || strcmp(m.pass, before.pass) ||
         strcmp(m.topic, before.topic) || strcmp(m.fullTopic, before.fullTopic);
}

}  // namespace Settings
