/**
 * @file    mqtt_bridge.cpp
 * @brief   MQTT client, commands, states, Home Assistant discovery (see mqtt_bridge.h).
 */
#include "mqtt_bridge.h"
#include "config.h"
#include "debug.h"
#include "settings.h"
#include "station.h"
#include "fairy_ble.h"
#include "motifs.h"
#include "sky_data.h"
#include "radar_palette.h"
#include "fetcher.h"
#include "wifi_setup.h"
#include "web.h"

#include <Arduino.h>
#include <ESPmDNS.h>
#include <mqtt_client.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

namespace {

// -----------------------------------------------------------------------------
//  What is exposed
// -----------------------------------------------------------------------------
enum class Kind : uint8_t { Switch, Number, Select, Text, Button, Sensor, Binary };

constexpr uint8_t CFG   = 1;      // a setting: id = key of /api/config
constexpr uint8_t SKY   = 2;      // not in the lite build
constexpr uint8_t RADAR = 4;      // needs PSRAM
constexpr uint8_t BOOLV = 8;      // select over a true / false setting

struct Item {
  const char* id;                 // key in STATE and command name
  const char* name;               // name in Home Assistant
  Kind        kind;
  uint8_t     flags;
  float       lo, hi, step;       // Number
  const char* unit;
  // Select: "label=value|label=value", nullptr = made at run time
  // Button: "command=payload"; Sensor, Binary: path in SENSOR; Text: pattern
  const char* opts;
  const char* icon;
};

#define COLORS "White=255|Red=0|Orange=15|Yellow=30|Green=60|Cyan=90|Blue=120|Violet=140|Pink=160"
#define HHMM   "^([01][0-9]|2[0-3]):[0-5][0-9]$"
constexpr const char* MODES = "Automatic=0|Rotation=5|Clock=1|Aircraft=2|Radar=3|Forecast=4|Motif=6";   // Station::Mode
constexpr size_t PLACE_MAX = sizeof(Settings::Values::homeName) - 1;

const Item ITEMS[] = {
  // Status
  { "power",          "Curtain",                 Kind::Switch, 0, 0,0,0, nullptr, nullptr, "mdi:curtains" },
  { "music1",         "Music 1",                 Kind::Button, 0, 0,0,0, nullptr, "music=1", "mdi:music-note" },
  { "music2",         "Music 2",                 Kind::Button, 0, 0,0,0, nullptr, "music=2", "mdi:music-note" },
  { "music3",         "Music 3",                 Kind::Button, 0, 0,0,0, nullptr, "music=3", "mdi:music-note" },
  { "music4",         "Music 4",                 Kind::Button, 0, 0,0,0, nullptr, "music=4", "mdi:music-note" },
  { "music0",         "Music off",               Kind::Button, 0, 0,0,0, nullptr, "music=0", "mdi:music-note-off" },
  { "mode",           "Screen mode",             Kind::Select, 0, 0,0,0, nullptr, MODES, "mdi:monitor" },
  // Curtain
  { "curtainScan",    "Search for curtains",     Kind::Button, 0, 0,0,0, nullptr, "curtainScan=", "mdi:bluetooth" },
  { "curtain",        "Connected curtain",       Kind::Select, 0, 0,0,0, nullptr, nullptr, "mdi:bluetooth-connect" },
  { "curtainConnect", "Connect curtain",         Kind::Button, 0, 0,0,0, nullptr, "curtainConnect=", "mdi:bluetooth-connect" },
  { "curtainRemove",  "Remove curtain",          Kind::Button, 0, 0,0,0, nullptr, "curtainRemove=", "mdi:bluetooth-off" },
  { "fairyRot",       "Mounting rotation",       Kind::Select, CFG, 0,0,0, nullptr, "0°=0|90°=90|180°=180|270°=270", "mdi:rotate-right" },
  { "fairyFlipH",     "Mirror horizontally",     Kind::Switch, CFG, 0,0,0, nullptr, nullptr, "mdi:flip-horizontal" },
  { "fairyFlipV",     "Mirror vertically",       Kind::Switch, CFG, 0,0,0, nullptr, nullptr, "mdi:flip-vertical" },
  // Motifs
  { "motifCycle",     "Motifs playback",         Kind::Select, CFG | BOOLV, 0,0,0, nullptr, "Go through the selected motifs=1|One motif=0", "mdi:play-box-multiple" },
  { "motifCycleS",    "Motifs seconds per motif", Kind::Number, CFG, 10,3600,1, "s", nullptr, "mdi:timer-outline" },
  { "motif",          "Motif",                   Kind::Select, 0, 0,0,0, nullptr, nullptr, "mdi:pine-tree" },
  // Location
  { "place",          "Location name",           Kind::Text,   CFG, 0,0,0, nullptr, nullptr, "mdi:map-marker" },
  { "lat",            "Location latitude",       Kind::Number, CFG, -85,85,0.001f, "°", nullptr, "mdi:latitude" },
  { "lon",            "Location longitude",      Kind::Number, CFG, -180,180,0.001f, "°", nullptr, "mdi:longitude" },
  // Aircraft
  { "planeOn",        "Aircraft show",           Kind::Switch, CFG | SKY, 0,0,0, nullptr, nullptr, "mdi:airplane" },
  { "planeRadius",    "Aircraft radius",         Kind::Number, CFG | SKY, 1,100,1, "km", nullptr, "mdi:map-marker-radius" },
  { "planeMinAlt",    "Aircraft minimum altitude", Kind::Number, CFG | SKY, 0,15000,1, "m", nullptr, "mdi:altimeter" },
  { "planeCallsign",  "Aircraft with a callsign only", Kind::Switch, CFG | SKY, 0,0,0, nullptr, nullptr, "mdi:airplane-check" },
  { "planePeriod",    "Aircraft poll interval",  Kind::Number, CFG | SKY, 5,300,1, "s", nullptr, "mdi:timer-outline" },
  { "planeMinShow",   "Aircraft show at least",  Kind::Number, CFG | SKY, 0,120,1, "s", nullptr, "mdi:timer-outline" },
  { "planeColAlt",    "Aircraft colour by altitude", Kind::Switch, CFG | SKY, 0,0,0, nullptr, nullptr, "mdi:palette" },
  { "planeCol",       "Aircraft colour",         Kind::Select, CFG | SKY, 0,0,0, nullptr, COLORS, "mdi:palette" },
  { "viewOn",         "Viewing direction use",   Kind::Switch, CFG | SKY, 0,0,0, nullptr, nullptr, "mdi:compass" },
  { "viewDir",        "Viewing direction",       Kind::Number, CFG | SKY, 0,359,1, "°", nullptr, "mdi:compass" },
  { "viewHalf",       "Viewing direction half width", Kind::Number, CFG | SKY, 5,90,1, "°", nullptr, "mdi:angle-acute" },
  { "viewRange",      "Viewing direction range", Kind::Number, CFG | SKY, 1,50,1, "km", nullptr, "mdi:map-marker-distance" },
  // Radar
  { "radarOn",        "Radar show",              Kind::Switch, CFG | SKY | RADAR, 0,0,0, nullptr, nullptr, "mdi:radar" },
  { "radarSrc",       "Radar source",            Kind::Select, CFG | SKY | RADAR, 0,0,0, nullptr, "CHMI=0|RainViewer=2", "mdi:database" },
  { "rainRadius",     "Radar rain radius",       Kind::Number, CFG | SKY | RADAR, 5,500,1, "km", nullptr, "mdi:map-marker-radius" },
  { "rainDbz",        "Radar intensity threshold", Kind::Number, CFG | SKY | RADAR, 4,60,4, "dBZ", nullptr, "mdi:weather-pouring" },
  { "radarBorder",    "Radar state border",      Kind::Switch, CFG | SKY | RADAR, 0,0,0, nullptr, nullptr, "mdi:map-outline" },
  // Clock and weather
  { "clockCol",       "Clock colour",            Kind::Select, CFG, 0,0,0, nullptr, COLORS, "mdi:palette" },
  { "clockDate",      "Clock date",              Kind::Switch, CFG, 0,0,0, nullptr, nullptr, "mdi:calendar" },
  { "dateFmt",        "Clock date format",       Kind::Select, CFG, 0,0,0, nullptr, "D.M (8.12)=0|D.M. (8.12.)=1|DD.MM (08.12)=2|DD:MM (08:12)=3|DD/MM (08/12)=4|MM/DD (12/08)=5|DD-MM (08-12)=6", "mdi:calendar" },
  { "dateCol",        "Clock date colour",       Kind::Select, CFG, 0,0,0, nullptr, COLORS, "mdi:palette" },
  { "fcOn",           "Forecast show",           Kind::Switch, CFG | SKY, 0,0,0, nullptr, nullptr, "mdi:weather-partly-cloudy" },
  { "fcEvery",        "Forecast every",          Kind::Number, CFG | SKY, 5,3600,1, "s", nullptr, "mdi:timer-outline" },
  { "fcShow",         "Forecast show for",       Kind::Number, CFG | SKY, 5,600,1, "s", nullptr, "mdi:timer-outline" },
  // Display
  { "autoPlane",      "Automatic mode aircraft", Kind::Select, CFG | SKY, 0,0,0, nullptr, "Show at once=0|Now and then=1|Never=2", "mdi:airplane" },
  { "autoPlaneShow",  "Automatic mode aircraft show for", Kind::Number, CFG | SKY, 10,600,1, "s", nullptr, "mdi:timer-outline" },
  { "autoPlaneEvery", "Automatic mode aircraft pause", Kind::Number, CFG | SKY, 10,3600,1, "s", nullptr, "mdi:timer-outline" },
  { "rotClock",       "Rotation clock",          Kind::Switch, CFG, 0,0,0, nullptr, nullptr, "mdi:clock-outline" },
  { "rotForecast",    "Rotation forecast",       Kind::Switch, CFG | SKY, 0,0,0, nullptr, nullptr, "mdi:weather-partly-cloudy" },
  { "rotRadar",       "Rotation radar",          Kind::Switch, CFG | SKY | RADAR, 0,0,0, nullptr, nullptr, "mdi:radar" },
  { "rotRadarDry",    "Rotation radar without rain", Kind::Switch, CFG | SKY | RADAR, 0,0,0, nullptr, nullptr, "mdi:radar" },
  { "rotPlane",       "Rotation aircraft",       Kind::Switch, CFG | SKY, 0,0,0, nullptr, nullptr, "mdi:airplane" },
  { "rotMotif",       "Rotation motif",          Kind::Switch, CFG, 0,0,0, nullptr, nullptr, "mdi:pine-tree" },
  { "rotS",           "Rotation interval",       Kind::Number, CFG, 10,3600,1, "s", nullptr, "mdi:timer-outline" },
  { "brightDay",      "Brightness day",          Kind::Number, CFG, 1,100,1, "%", nullptr, "mdi:brightness-7" },
  { "brightNight",    "Brightness night",        Kind::Number, CFG, 1,100,1, "%", nullptr, "mdi:brightness-4" },
  { "nightMode",      "Night mode",              Kind::Select, CFG, 0,0,0, nullptr, "Off=0|Time range=1|Sunset to sunrise=2", "mdi:weather-night" },
  { "nightStart",     "Night from",              Kind::Text,   CFG, 0,0,0, nullptr, HHMM, "mdi:clock-start" },
  { "nightEnd",       "Night to",                Kind::Text,   CFG, 0,0,0, nullptr, HHMM, "mdi:clock-end" },
  { "nightAction",    "Night action",            Kind::Select, CFG, 0,0,0, nullptr, "Dim=0|Curtain off=1", "mdi:weather-night" },
  { "nightClockOnly", "Night clock only",        Kind::Switch, CFG, 0,0,0, nullptr, nullptr, "mdi:clock-outline" },
  // System
  { "musicGain",      "Microphone gain",         Kind::Number, CFG, 1,100,1, "%", nullptr, "mdi:microphone" },
  // Read only (tele/.../SENSOR)
  { "sScreen",        "Screen now",              Kind::Sensor, 0, 0,0,0, nullptr, "screen", "mdi:monitor" },
  { "sMusic",         "Music mode",              Kind::Sensor, 0, 0,0,0, nullptr, "music", "mdi:music" },
  { "sCurtain",       "Curtain connection",      Kind::Sensor, 0, 0,0,0, nullptr, "curtain.state", "mdi:bluetooth" },
  { "sFound",         "Curtains found",          Kind::Sensor, 0, 0,0,0, nullptr, "curtains.count", "mdi:curtains" },
  { "sPlane",         "Aircraft nearby",         Kind::Sensor, SKY, 0,0,0, nullptr, "aircraft.flight", "mdi:airplane" },
  { "sPlaneKm",       "Aircraft distance",       Kind::Sensor, SKY, 0,0,0, "km", "aircraft.distKm", "mdi:map-marker-distance" },
  { "sRain",          "Rain nearby",             Kind::Binary, SKY | RADAR, 0,0,0, nullptr, "rain.nearby", "mdi:weather-pouring" },
  { "sRainKm",        "Rain distance",           Kind::Sensor, SKY | RADAR, 0,0,0, "km", "rain.distKm", "mdi:map-marker-distance" },
  { "sTemp",          "Forecast temperature",    Kind::Sensor, SKY, 0,0,0, "°C", "forecast.temp", "mdi:thermometer" },
};
constexpr uint8_t ITEM_COUNT = sizeof(ITEMS) / sizeof(ITEMS[0]);

bool available(const Item& it) {
  if (FAIRY_LITE && (it.flags & SKY)) return false;
  return !(it.flags & RADAR) || Fetcher::radarAvailable();
}

bool modeUsable(int m) {
  if (m < 0 || m >= Station::MODE_COUNT || !Station::modeAvailable((Station::Mode)m)) return false;
  return (Station::Mode)m != Station::Mode::Radar || Fetcher::radarAvailable();
}

// Calls fn(label, value) for every "label=value"; fn returns true to stop.
template <typename F>
bool eachOption(const char* opts, F fn) {
  for (const char* p = opts; p && *p; ) {
    const char* end = strchr(p, '|');
    const size_t len = end ? (size_t)(end - p) : strlen(p);
    char one[48];
    snprintf(one, sizeof(one), "%.*s", (int)len, p);
    char* eq = strrchr(one, '=');
    if (eq) {
      *eq = '\0';
      if (fn((const char*)one, atoi(eq + 1))) return true;
    }
    p = end ? end + 1 : nullptr;
  }
  return false;
}

String optionLabel(const char* opts, int value) {
  String out(value);                             // not in the list: the number
  eachOption(opts, [&](const char* label, int v) {
    if (v != value) return false;
    out = label;
    return true;
  });
  return out;
}

// Whole text is one integer / one number
bool wholeInt(const char* t, int* v) {
  char* end;
  const long n = strtol(t, &end, 10);
  if (end == t || *end) return false;
  *v = (int)n;
  return true;
}
bool wholeNumber(const char* t, double* v) {
  char* end;
  *v = strtod(t, &end);
  return end != t && !*end && isfinite(*v);
}

// Label (case does not matter) or its number
bool optionValue(const char* opts, const char* text, int* value) {
  int n = 0;
  const bool number = wholeInt(text, &n);
  return eachOption(opts, [&](const char* label, int v) {
    if (strcasecmp(label, text) != 0 && !(number && n == v)) return false;
    *value = v;
    return true;
  });
}

// 1 on, 0 off, 2 toggle, -1 unknown
int onOff(const char* t) {
  if (!strcasecmp(t, "on")     || !strcasecmp(t, "true")  || !strcmp(t, "1")) return 1;
  if (!strcasecmp(t, "off")    || !strcasecmp(t, "false") || !strcmp(t, "0")) return 0;
  if (!strcasecmp(t, "toggle") || !strcmp(t, "2")) return 2;
  return -1;
}

// -----------------------------------------------------------------------------
//  Connection
// -----------------------------------------------------------------------------
struct Command {
  char name[24];
  char data[96];
};
constexpr uint8_t QUEUE_LEN = 8;

enum Error : uint8_t { ERR_NONE, ERR_UNREACHABLE, ERR_LOGIN, ERR_CLIENT, ERR_REFUSED, ERR_MEMORY };
const char* const ERROR_NAMES[] = { "", "unreachable", "login", "client", "refused", "memory" };

Settings::Mqtt           s_cfg;                 // copy of the settings in use
esp_mqtt_client_handle_t s_client = nullptr;    // loop task only
QueueHandle_t            s_queue  = nullptr;
// Written by the callback, read by the loop
volatile bool    s_connected  = false;
volatile bool    s_newSession = false;
volatile uint8_t s_error      = ERR_NONE;
// Fixed while a client exists
char s_cmnd[128], s_stat[128], s_tele[128];     // topics up to the last '/'
char s_subscribe[130];

bool     s_restart   = false;
uint32_t s_startAt   = 0;         // no start before this millis() (0 = at once)
uint32_t s_lostAt    = 0;         // not connected since (millis)
bool     s_clearHa   = false;     // discovery switched off: remove the entities
char     s_dev[16]   = "";        // "fairy_a1b2c3", identity in Home Assistant

// Publishing
uint8_t  s_discNext    = ITEM_COUNT;            // next row to announce
bool     s_discRemove  = false;
bool     s_motifsDirty = false, s_curtainsDirty = false;
uint32_t s_motifVer    = 0;
uint32_t s_discMs = 0, s_stateMs = 0, s_sensorCheckMs = 0, s_sensorMs = 0;
uint32_t s_stateHash = 0, s_sensorHash = 0;
uint32_t s_curtainsHash = 0;
JsonDocument s_curtains;          // options of the "curtain" select: "address name"

uint32_t hashOf(const String& s) {
  uint32_t h = 2166136261u;                      // FNV-1a
  for (size_t i = 0; i < s.length(); i++) h = (h ^ (uint8_t)s[i]) * 16777619u;
  return h ? h : 1;                              // 0 = nothing sent yet
}

// Full topic of a prefix, always with one '/' at the end
void makeTopic(const char* prefix, char* out, size_t cap) {
  String t = s_cfg.fullTopic;
  t.replace("%prefix%", prefix);
  t.replace("%topic%", s_cfg.topic);
  while (t.endsWith("/")) t.remove(t.length() - 1);
  snprintf(out, cap, "%s/", t.c_str());
}

bool publish(const char* base, const char* name, const char* data, size_t len, bool retain) {
  char topic[160];
  snprintf(topic, sizeof(topic), "%s%s", base, name);
  return s_client && s_connected && esp_mqtt_client_publish(s_client, topic, data, len, 0, retain) >= 0;
}

// Runs in the MQTT task (or inside publish() in the loop task when the link
// breaks there): no locks, no Settings, only flags and the queue.
void onEvent(void*, esp_event_base_t, int32_t id, void* data) {
  const esp_mqtt_event_t* e = (const esp_mqtt_event_t*)data;
  switch (id) {
    case MQTT_EVENT_CONNECTED:
      esp_mqtt_client_subscribe_single(e->client, s_subscribe, 0);
      s_error      = ERR_NONE;
      s_newSession = true;
      s_connected  = true;
      break;
    case MQTT_EVENT_DISCONNECTED:
      s_connected = false;
      break;
    case MQTT_EVENT_ERROR:
      if (e->error_handle && e->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
        switch (e->error_handle->connect_return_code) {
          case MQTT_CONNECTION_REFUSE_BAD_USERNAME:
          case MQTT_CONNECTION_REFUSE_NOT_AUTHORIZED: s_error = ERR_LOGIN; break;
          case MQTT_CONNECTION_REFUSE_ID_REJECTED:    s_error = ERR_CLIENT; break;
          default:                                    s_error = ERR_REFUSED; break;
        }
      } else {
        s_error = ERR_UNREACHABLE;
      }
      break;
    case MQTT_EVENT_DATA: {
      const size_t base = strlen(s_cmnd);
      Command c;
      if (e->retain || !e->topic || e->current_data_offset != 0 || e->data_len != e->total_data_len ||
          (size_t)e->topic_len <= base || (size_t)e->topic_len - base >= sizeof(c.name) ||
          (size_t)e->data_len >= sizeof(c.data) || memcmp(e->topic, s_cmnd, base) != 0) break;
      memcpy(c.name, e->topic + base, e->topic_len - base);
      c.name[e->topic_len - base] = '\0';
      if (e->data_len) memcpy(c.data, e->data, e->data_len);
      c.data[e->data_len] = '\0';
      xQueueSend(s_queue, &c, 0);                // full queue: the command is lost
      break;
    }
    default: break;
  }
}

void stop() {
  if (!s_client) return;
  publish(s_tele, "LWT", "Offline", 7, true);    // a proper goodbye does not send the last will
  esp_mqtt_client_stop(s_client);
  esp_mqtt_client_destroy(s_client);
  s_client     = nullptr;
  s_connected  = false;
  s_newSession = false;
  xQueueReset(s_queue);
  DEBUG_LOG("MQTT", "Stopped");
}

// "homeassistant.local" and similar: the system DNS does not know these names.
bool isLocalName() {
  const size_t n = strlen(s_cfg.host);
  return n > 6 && strcmp(s_cfg.host + n - 6, ".local") == 0;
}

void retryLater() {
  s_startAt = millis() + 30000;
  if (!s_startAt) s_startAt = 1;
}

void start() {
  char ip[16] = "";
  if (isLocalName()) {
    char name[sizeof(s_cfg.host)];
    snprintf(name, sizeof(name), "%.*s", (int)(strlen(s_cfg.host) - 6), s_cfg.host);
    const IPAddress a = MDNS.queryHost(name, 1500);
    if ((uint32_t)a == 0) {
      DEBUG_LOG("MQTT", "%s not found", s_cfg.host);
      s_error = ERR_UNREACHABLE;
      retryLater();
      return;
    }
    snprintf(ip, sizeof(ip), "%u.%u.%u.%u", a[0], a[1], a[2], a[3]);
  }
  makeTopic("cmnd", s_cmnd, sizeof(s_cmnd));
  makeTopic("stat", s_stat, sizeof(s_stat));
  makeTopic("tele", s_tele, sizeof(s_tele));
  snprintf(s_subscribe, sizeof(s_subscribe), "%s#", s_cmnd);
  char lwt[140];
  snprintf(lwt, sizeof(lwt), "%sLWT", s_tele);

  esp_mqtt_client_config_t c = {};               // the client copies all the texts
  c.broker.address.hostname  = ip[0] ? ip : s_cfg.host;
  c.broker.address.port      = s_cfg.port;
  c.broker.address.transport = MQTT_TRANSPORT_OVER_TCP;
  c.credentials.client_id    = s_cfg.client;
  if (s_cfg.user[0]) {
    c.credentials.username = s_cfg.user;
    c.credentials.authentication.password = s_cfg.pass;
  }
  c.session.last_will.topic  = lwt;
  c.session.last_will.msg    = "Offline";
  c.session.last_will.retain = 1;
  c.session.keepalive        = 60;
  c.network.timeout_ms       = 5000;
  c.network.reconnect_timeout_ms = 15000;
  c.buffer.size              = 1024;

  s_error  = ERR_NONE;
  s_client = esp_mqtt_client_init(&c);
  if (s_client) {
    esp_mqtt_client_register_event(s_client, MQTT_EVENT_ANY, onEvent, nullptr);
    if (esp_mqtt_client_start(s_client) != ESP_OK) {
      esp_mqtt_client_destroy(s_client);
      s_client = nullptr;
    }
  }
  if (!s_client) {
    s_error = ERR_MEMORY;
    retryLater();
  }
  s_lostAt = millis();
  DEBUG_LOG("MQTT", "%s:%u as %s, commands %s", s_cfg.host, s_cfg.port, s_cfg.client,
            s_client ? s_subscribe : "- NOT STARTED");
}

// -----------------------------------------------------------------------------
//  Commands (loop task)
// -----------------------------------------------------------------------------
// A setting goes the same way as from the web page. nullptr = done, else why not.
const char* commandSetting(const Item& it, const char* data) {
  JsonDocument doc;
  switch (it.kind) {
    case Kind::Switch: {
      int on = onOff(data);
      if (on < 0) return "ON, OFF or TOGGLE expected";
      if (on == 2) {
        JsonDocument now;
        Settings::toJson(Settings::get(), now.to<JsonObject>());
        on = !now[it.id].as<bool>();
      }
      doc[it.id] = on != 0;
      break;
    }
    case Kind::Select: {
      int v;
      if (!optionValue(it.opts, data, &v)) return "unknown value";
      if (it.flags & BOOLV) doc[it.id] = v != 0;
      else                  doc[it.id] = v;
      break;
    }
    case Kind::Number: {
      double v;
      if (!wholeNumber(data, &v)) return "number expected";
      if (v < it.lo || v > it.hi) return "out of range";
      if (it.step < 1) doc[it.id] = v;
      else             doc[it.id] = (int)lround(v);
      break;
    }
    case Kind::Text:
      if (it.opts) {                             // HH:MM is the only pattern
        unsigned h, m;
        char rest;
        if (sscanf(data, "%2u:%2u%c", &h, &m, &rest) != 2 || h > 23 || m > 59) return "HH:MM expected";
      } else if (strlen(data) > PLACE_MAX) {
        return "too long";
      }
      doc[it.id] = data;
      break;
    default: return "read only";
  }
  Web::applyConfig(doc.as<JsonObjectConst>());
  return nullptr;
}

const char* commandMotif(const char* data) {
  char* end;
  const long id = strtol(data, &end, 10);        // "3" or "3 Snowman"
  if (end == data || (*end && *end != ' ') || id < 0 || id > 999 || !Motifs::exists(id)) return "unknown motif";
  JsonDocument doc;
  doc["motifId"]    = id;
  doc["motifCycle"] = false;
  Web::applyConfig(doc.as<JsonObjectConst>());
  Station::setMode(Station::Mode::Motif);
  return nullptr;
}

const char* commandCurtain(const char* name, const char* data) {
  char addr[18];
  snprintf(addr, sizeof(addr), "%s", data);      // "address" or "address name"
  if (!strcasecmp(name, "curtainScan")) { FairyBle::scan(); return nullptr; }
  if (!strcasecmp(name, "curtainAdd"))  return FairyBle::groupSet(addr, true) ? nullptr : "invalid address or list full";
  const bool any = !data[0] || !strcasecmp(data, "None");
  if (!strcasecmp(name, "curtainRemove")) {
    const Settings::Values v = Settings::get();
    if (any) snprintf(addr, sizeof(addr), "%s", v.fairyMac);
    bool known = any || !strcasecmp(addr, v.fairyMac);
    const bool chosen = known;
    for (uint8_t k = 0; k < Settings::groupCount(v); k++) known |= !strcasecmp(addr, v.fairyGroup[k]);
    if (!known) return "not a remembered curtain";
    if (addr[0]) FairyBle::groupSet(addr, false);
    if (chosen)  FairyBle::forget();
    return nullptr;
  }
  // curtain, curtainConnect: that one, or the remembered one again
  if (any) { FairyBle::reconnect(); return nullptr; }
  return FairyBle::switchTo(addr) ? nullptr : "invalid address";
}

const char* command(const char* name, const char* data) {
  if (!strcasecmp(name, "power")) {
    const int on = onOff(data);
    if (on < 0) return "ON, OFF or TOGGLE expected";
    Station::setCurtainOff(on == 2 ? !Station::curtainOff() : on == 0);
    return nullptr;
  }
  if (!strcasecmp(name, "music")) {
    int m;
    if (!strcasecmp(data, "off")) m = 0;
    else if (!wholeInt(data, &m) || m < 0 || m > FairyBle::MUSIC_MODES) return "0 to 4 expected";
    FairyBle::music((uint8_t)m);
    return nullptr;
  }
  if (!strcasecmp(name, "mode")) {
    int m = -1;
    if (!optionValue(MODES, data, &m)) {         // also the names of the web API (AUTO, PLANE...)
      for (uint8_t i = 0; i < Station::MODE_COUNT; i++)
        if (!strcasecmp(data, Station::modeName((Station::Mode)i))) m = i;
    }
    if (m < 0) return "unknown mode";
    if (!modeUsable(m)) return "not on this board";
    Station::setMode((Station::Mode)m);
    return nullptr;
  }
  if (!strcasecmp(name, "motif"))        return commandMotif(data);
  if (!strncasecmp(name, "curtain", 7)) {
    const char* rest = name + 7;
    if (!*rest || !strcasecmp(rest, "Scan") || !strcasecmp(rest, "Connect") ||
        !strcasecmp(rest, "Add") || !strcasecmp(rest, "Remove")) return commandCurtain(name, data);
  }
  for (const Item& it : ITEMS) {
    if (!(it.flags & CFG) || strcasecmp(name, it.id) != 0) continue;
    return available(it) ? commandSetting(it, data) : "not on this board";
  }
  return "unknown command";
}

void runCommands() {
  Command c;
  if (xQueueReceive(s_queue, &c, 0) != pdTRUE) return;
  const char* why = command(c.name, c.data);
  DEBUG_LOG("MQTT", "%s %s: %s", c.name, c.data, why ? why : "ok");
  JsonDocument doc;
  doc["command"] = (const char*)c.name;
  doc["result"]  = why ? why : "ok";
  String out;
  serializeJson(doc, out);
  publish(s_stat, "RESULT", out.c_str(), out.length(), false);
  s_stateMs = millis() - 900;                    // show the change soon, a burst at once
}

// -----------------------------------------------------------------------------
//  States
// -----------------------------------------------------------------------------
String motifLabel(uint16_t id) {
  char nm[Motifs::MOTIF_NAME_LEN + 8] = "";
  Motifs::name(id, LANG_EN, nm, sizeof(nm));
  return String(id) + " " + nm;
}

// Curtains to choose from: found by the last scan + the remembered one.
void updateCurtains(JsonObjectConst status) {
  const Settings::Values v = Settings::get();
  JsonDocument list;
  JsonArray a = list.to<JsonArray>();
  a.add("None");                                 // a select must not be empty
  bool have = !v.fairyMac[0];
  for (JsonObjectConst d : status["seen"].as<JsonArrayConst>()) {
    const char* addr = d["addr"] | "";
    if (!addr[0]) continue;
    a.add(String(addr) + " " + (d["name"] | ""));
    have |= !strcasecmp(addr, v.fairyMac);
  }
  if (!have) {
    const bool same = !strcasecmp(status["addr"] | "", v.fairyMac) && (status["name"] | "")[0];
    a.add(same ? String(v.fairyMac) + " " + (status["name"] | "") : String(v.fairyMac));
  }
  String text;
  serializeJson(list, text);
  const uint32_t h = hashOf(text);
  if (h != s_curtainsHash) {
    s_curtainsHash  = h;
    s_curtains      = list;
    s_curtainsDirty = true;
  }
}

void publishState() {
  const Settings::Values v = Settings::get();
  JsonDocument cfg, doc;
  Settings::toJson(v, cfg.to<JsonObject>());
  doc["power"] = Station::curtainOff() ? "OFF" : "ON";
  doc["music"] = FairyBle::music();
  doc["mode"]  = optionLabel(MODES, (int)Station::mode());
  const uint16_t now = Station::currentMotif();
  doc["motif"] = motifLabel(v.motifCycle && Motifs::exists(now) ? now : v.motifId);
  String curtain = "None";
  if (v.fairyMac[0])
    for (JsonVariantConst o : s_curtains.as<JsonArrayConst>())
      if (!strncasecmp(o | "", v.fairyMac, 17)) curtain = o.as<const char*>();
  doc["curtain"] = curtain;
  for (const Item& it : ITEMS) {
    if (!(it.flags & CFG) || !available(it)) continue;
    const JsonVariantConst val = cfg[it.id].as<JsonVariantConst>();
    if (it.kind == Kind::Switch)      doc[it.id] = val.as<bool>() ? "ON" : "OFF";
    else if (it.kind == Kind::Select) doc[it.id] = optionLabel(it.opts, val.as<int>());
    else                              doc[it.id] = val;
  }
  String out;
  serializeJson(doc, out);
  const uint32_t h = hashOf(out);
  if (h != s_stateHash && publish(s_stat, "STATE", out.c_str(), out.length(), true)) s_stateHash = h;
}

void publishSensor() {
  JsonDocument cur, doc;
  FairyBle::statusJson(cur.to<JsonObject>());
  updateCurtains(cur.as<JsonObjectConst>());

  doc["screen"] = Station::screenNameNow();
  doc["night"]  = Station::nightNow();
  doc["music"]  = FairyBle::music();
  JsonObject c = doc["curtain"].to<JsonObject>();
  c["state"] = cur["state"].as<JsonVariantConst>();
  c["addr"]  = cur["addr"].as<JsonVariantConst>();
  c["name"]  = cur["name"].as<JsonVariantConst>();
  if (!cur["error"].isNull()) c["error"] = cur["error"].as<JsonVariantConst>();
  JsonArray g = c["group"].to<JsonArray>();
  for (JsonObjectConst d : cur["group"].as<JsonArrayConst>()) g.add(d["addr"]);
  JsonObject f = doc["curtains"].to<JsonObject>();
  f["count"] = cur["seen"].size();
  f["list"]  = cur["seen"].as<JsonVariantConst>();

  if (!FAIRY_LITE) {
    const Settings::Values cfg = Settings::get();
    SkyData::State& s = SkyData::lock();
    JsonObject p = doc["aircraft"].to<JsonObject>();
    const bool plane = cfg.planeEnabled && s.planeNearby;
    p["nearby"] = plane;
    if (plane) {
      p["flight"]   = String(s.plane.callsign[0] ? s.plane.callsign : s.plane.reg[0] ? s.plane.reg : s.plane.hex);
      p["type"]     = String(s.plane.type);
      p["distKm"]   = roundf(s.plane.distKm * 10) / 10;
      p["altM"]     = (int)s.plane.altM;
      p["speedKmh"] = (int)s.plane.speedKmh;
      p["count"]    = s.planeCount;
    }
    JsonObject r = doc["rain"].to<JsonObject>();
    const bool rain = cfg.radarEnabled && s.rain.nearby;
    r["nearby"] = rain;
    if (rain) {
      r["distKm"] = (int)s.rain.nearestKm;
      r["maxDbz"] = RadarPalette::levelToDbz(s.rain.maxLevel);
    }
    JsonObject w = doc["forecast"].to<JsonObject>();
    if (cfg.forecastEnabled && s.forecast.valid) {
      w["temp"]        = roundf(s.forecast.temp * 10) / 10;
      w["code"]        = s.forecast.code;        // WMO weather code
      w["windMs"]      = roundf(s.forecast.windMs * 10) / 10;
      w["todayMax"]    = (int)lroundf(s.forecast.day[0].tMax);
      w["todayMin"]    = (int)lroundf(s.forecast.day[0].tMin);
      w["tomorrowMax"] = (int)lroundf(s.forecast.day[1].tMax);
      w["tomorrowMin"] = (int)lroundf(s.forecast.day[1].tMin);
    }
    SkyData::unlock();
  }

  String out;
  serializeJson(doc, out);
  const uint32_t h = hashOf(out), now = millis();
  if (h == s_sensorHash && now - s_sensorMs < MQTT_SENSOR_PERIOD_MS) return;
  // Always moving, so not part of the comparison
  doc["wifiRssi"] = WifiSetup::rssi();
  doc["uptime"]   = now / 1000;
  doc["heap"]     = ESP.getFreeHeap();
  out = "";
  serializeJson(doc, out);
  if (publish(s_tele, "SENSOR", out.c_str(), out.length(), false)) {
    s_sensorHash = h;
    s_sensorMs   = now;
  }
}

// -----------------------------------------------------------------------------
//  Home Assistant discovery: one retained message per row of the table
// -----------------------------------------------------------------------------
const char* component(Kind k) {
  switch (k) {
    case Kind::Switch: return "switch";
    case Kind::Number: return "number";
    case Kind::Select: return "select";
    case Kind::Text:   return "text";
    case Kind::Button: return "button";
    case Kind::Sensor: return "sensor";
    case Kind::Binary: return "binary_sensor";
  }
  return "sensor";
}

void selectOptions(const Item& it, JsonArray a) {
  if (!strcmp(it.id, "curtain")) {
    a.set(s_curtains.as<JsonArrayConst>());
  } else if (!strcmp(it.id, "motif")) {
    for (uint16_t id = 0; id < Motifs::USER_BASE + Motifs::USER_MAX; id++)
      if (Motifs::exists(id)) a.add(motifLabel(id));
  } else {
    const bool mode = it.opts == MODES;
    eachOption(it.opts, [&](const char* label, int v) {
      if (!mode || modeUsable(v)) a.add(String(label));
      return false;
    });
  }
}

bool announce(const Item& it, bool remove) {
  char base[48], name[48];
  snprintf(base, sizeof(base), MQTT_HA_PREFIX "/%s/", component(it.kind));
  snprintf(name, sizeof(name), "%s/%s/config", s_dev, it.id);
  if (remove || !available(it)) return publish(base, name, "", 0, true);   // empty = no such entity

  JsonDocument d;
  const String stat = String(s_stat) + "STATE", tele = String(s_tele) + "SENSOR";
  d["name"]    = it.name;
  d["uniq_id"] = String(s_dev) + "_" + it.id;
  d["avty_t"]  = String(s_tele) + "LWT";
  d["pl_avail"]     = "Online";
  d["pl_not_avail"] = "Offline";
  if (it.icon) d["ic"] = it.icon;
  if (it.unit) d["unit_of_meas"] = it.unit;
  if (it.flags & CFG) d["ent_cat"] = "config";

  if (it.kind == Kind::Sensor || it.kind == Kind::Binary) {
    d["stat_t"] = tele;
    const String path = String("value_json.") + it.opts;
    d["val_tpl"] = it.kind == Kind::Binary ? String("{{ 'ON' if ") + path + " else 'OFF' }}"
                                           : String("{{ ") + path + " | default(None) }}";
    if (const char* dot = strchr(it.opts, '.')) {   // the whole object as attributes
      d["json_attr_t"]   = tele;
      d["json_attr_tpl"] = String("{{ value_json.") + String(it.opts).substring(0, dot - it.opts) + " | tojson }}";
    }
  } else if (it.kind == Kind::Button) {
    const char* eq = strchr(it.opts, '=');
    d["cmd_t"] = String(s_cmnd) + String(it.opts).substring(0, eq - it.opts);
    d["payload_press"] = String(eq + 1);
  } else {
    d["cmd_t"]   = String(s_cmnd) + it.id;
    d["stat_t"]  = stat;
    d["val_tpl"] = String("{{ value_json.") + it.id + " }}";
    if (it.kind == Kind::Number) {
      d["min"] = it.lo;
      d["max"] = it.hi;
      d["step"] = it.step;
    } else if (it.kind == Kind::Select) {
      selectOptions(it, d["options"].to<JsonArray>());
    } else if (it.kind == Kind::Text) {
      d["max"] = it.opts ? 5 : (int)PLACE_MAX;
      if (it.opts) d["pattern"] = it.opts;
    }
  }

  JsonObject dev = d["dev"].to<JsonObject>();
  dev["ids"].to<JsonArray>().add(String(s_dev));
  dev["name"] = String(s_cfg.client);
  dev["mf"]   = "chiptron.cz";
  dev["mdl"]  = FW_NAME FW_EDITION;
  dev["sw"]   = FW_VERSION " (" __DATE__ ")";
  char ip[16];
  WifiSetup::ipText(ip, sizeof(ip));
  dev["configuration_url"] = String("http://") + ip + "/";

  String out;
  serializeJson(d, out);
  return publish(base, name, out.c_str(), out.length(), true);
}

bool announceById(const char* id) {
  for (const Item& it : ITEMS) if (!strcmp(it.id, id)) return announce(it, false);
  return true;
}

// One message per pass, so the web page stays responsive. true = still busy.
bool discovery() {
  const uint32_t now = millis();
  if (s_discNext < ITEM_COUNT) {
    if (now - s_discMs < 20) return true;
    s_discMs = now;
    if (announce(ITEMS[s_discNext], s_discRemove)) s_discNext++;
    if (s_discNext == ITEM_COUNT) {
      if (s_discRemove) s_clearHa = false;
      s_sensorHash = 0;                          // values for the entities just made
      s_sensorCheckMs = now - MQTT_SENSOR_MIN_MS;
      DEBUG_LOG("MQTT", "Home Assistant entities %s", s_discRemove ? "removed" : "announced");
    }
    return true;
  }
  if (!s_cfg.discovery) return false;
  if (s_motifVer != Motifs::version()) { s_motifVer = Motifs::version(); s_motifsDirty = true; }
  if (s_motifsDirty   && announceById("motif"))   s_motifsDirty   = false;
  if (s_curtainsDirty && announceById("curtain")) s_curtainsDirty = false;
  return false;
}

}  // namespace

// -----------------------------------------------------------------------------
namespace Mqtt {

void begin() {
  s_cfg   = Settings::mqtt();
  s_queue = xQueueCreate(QUEUE_LEN, sizeof(Command));
  const uint64_t mac = ESP.getEfuseMac();        // byte 0 = first MAC byte
  snprintf(s_dev, sizeof(s_dev), "fairy_%02x%02x%02x", (unsigned)((mac >> 24) & 0xFF),
           (unsigned)((mac >> 32) & 0xFF), (unsigned)((mac >> 40) & 0xFF));
}

void restart() { s_restart = true; }

void loop() {
  if (!s_queue) return;
  if (s_restart) {
    s_restart = false;
    stop();
    const bool before = s_cfg.discovery;
    s_cfg     = Settings::mqtt();
    s_clearHa = !s_cfg.discovery && (before || s_clearHa);
    s_error   = ERR_NONE;
    s_startAt = 0;
  }
  if (!s_client) {
    if (!s_cfg.host[0] || WifiSetup::state() != WifiSetup::State::Connected) return;
    if (s_startAt && (int32_t)(millis() - s_startAt) < 0) return;
    start();
    return;
  }
  if (WifiSetup::apActive()) { stop(); return; }   // set-up network: no server there
  const uint32_t now = millis();
  if (!s_connected) {
    // The client reconnects by itself, but only to the address found at the start
    if (isLocalName() && now - s_lostAt > 5 * 60000UL) stop();
    return;
  }
  s_lostAt = now;
  if (s_newSession) {
    s_newSession = false;
    DEBUG_LOG("MQTT", "Connected");
    publish(s_tele, "LWT", "Online", 6, true);
    s_stateHash = s_sensorHash = 0;
    publishSensor();                             // also fills the list of curtains
    s_sensorCheckMs = now;
    s_discRemove = !s_cfg.discovery;
    s_discNext   = s_cfg.discovery || s_clearHa ? 0 : ITEM_COUNT;
    s_motifVer   = Motifs::version();
    s_motifsDirty = s_curtainsDirty = false;
  }
  runCommands();
  if (discovery()) return;                       // entities first, then their states
  if (now - s_stateMs >= 1000) {
    s_stateMs = now;
    publishState();
  }
  if (now - s_sensorCheckMs >= MQTT_SENSOR_MIN_MS) {
    s_sensorCheckMs = now;
    publishSensor();
  }
}

void statusJson(JsonObject o) {
  o["on"]        = s_cfg.host[0] != '\0';
  o["connected"] = (bool)s_connected;
  if (!s_connected && s_error) o["error"] = ERROR_NAMES[s_error];
}

}  // namespace Mqtt
