/**
 * @file    web.cpp
 * @brief   Web server and JSON API (see web.h).
 */
#include "web.h"
#include "web_page.h"
#include "config.h"
#include "health.h"
#include "debug.h"
#include "settings.h"
#include "station.h"
#include "sky_data.h"
#include "wifi_setup.h"
#include "time_sync.h"
#include "fetcher.h"
#include "radar_palette.h"
#include "fairy_ble.h"
#include "frame.h"
#include "motifs.h"
#include "effects.h"
#include "mqtt_bridge.h"

#include <Arduino.h>
#include <WebServer.h>
#include <Update.h>
#include <ArduinoJson.h>
#include <string.h>
#include <math.h>

namespace {

WebServer s_srv(80);
uint32_t  s_rebootAt = 0;          // restart a moment after answering

void sendJson(const JsonDocument& doc, int code = 200) {
  String out;
  serializeJson(doc, out);
  s_srv.send(code, "application/json", out);
}

void sendError(const char* msg, int code = 400) {
  s_srv.send(code, "text/plain", msg);
}

// Parse the request body as JSON object. Sends an error and returns false on failure.
bool readBody(JsonDocument& doc) {
  if (!s_srv.hasArg("plain")) { sendError("missing body"); return false; }
  const String body = s_srv.arg("plain");
  if (deserializeJson(doc, body.c_str(), body.length()) || !doc.is<JsonObject>()) {
    sendError("invalid JSON");
    return false;
  }
  return true;
}

void sendConfig() {
  DEBUG_LOG("WEB", "Config requested");
  JsonDocument doc;
  Settings::toJson(Settings::get(), doc.to<JsonObject>());
  Settings::mqttToJson(Settings::mqtt(), doc.as<JsonObject>());
  sendJson(doc);
}

// Settings sent by the page or from a backup file: also the MQTT connection.
void applyAll(JsonObjectConst json) {
  Web::applyConfig(json);
  Settings::Mqtt m = Settings::mqtt();
  if (Settings::mqttFromJson(json, m)) {
    Settings::setMqtt(m);
    Mqtt::restart();
  }
}

// -----------------------------------------------------------------------------
//  Handlers
// -----------------------------------------------------------------------------
void handlePage() {
  DEBUG_LOG("WEB", "Page requested (host %s)", s_srv.hostHeader().c_str());
  s_srv.sendHeader("Cache-Control", "no-store");
  [[maybe_unused]] const uint32_t t0 = millis();
  s_srv.send_P(200, "text/html; charset=utf-8", WEB_PAGE);
  DEBUG_LOG("WEB", "Page sent (%u B) in %lu ms", (unsigned)strlen(WEB_PAGE),
            (unsigned long)(millis() - t0));
}

// Build date for the page header: "Dec  9 2026" (__DATE__) -> "2026-12-09"
const char* buildDate() {
  static char out[11] = "";
  if (!out[0]) {
    static const char MONTHS[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char* d = __DATE__;
    const char m[4] = { d[0], d[1], d[2], '\0' };
    const char* p = strstr(MONTHS, m);
    snprintf(out, sizeof(out), "%.4s-%02d-%02d", d + 7, p ? (int)(p - MONTHS) / 3 + 1 : 0, atoi(d + 4));
  }
  return out;
}

void handleStatus() {
  JsonDocument doc;
  struct tm t;
  if (TimeSync::now(&t)) {
    char buf[40];
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
    doc["time"] = buf;
    snprintf(buf, sizeof(buf), "%d.%d.%d", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900);
    doc["date"] = buf;
  }
  doc["screen"] = Station::screenNameNow();
  doc["mode"]   = Station::modeName(Station::mode());
  doc["night"]  = Station::nightNow();
  doc["off"]    = Station::curtainOff();
  doc["music"]  = FairyBle::music();
  doc["fw"]     = String(FW_NAME " - ") + buildDate() + FW_EDITION;   // page header
  doc["lite"]   = FAIRY_LITE != 0;            // no aircraft, forecast, radar
  doc["heap"]    = ESP.getFreeHeap();
  doc["heapMax"] = ESP.getMaxAllocHeap();
  doc["uptime"]  = millis() / 1000;

  JsonObject w = doc["wifi"].to<JsonObject>();
  const bool connected = WifiSetup::state() == WifiSetup::State::Connected;
  char ip[16];
  WifiSetup::ipText(ip, sizeof(ip));
  w["connected"] = connected;
  w["ssid"]      = WifiSetup::staSsid();
  w["ip"]        = ip;
  w["rssi"]      = connected ? WifiSetup::rssi() : 0;
  w["ap"]        = WifiSetup::apActive();
  w["apSsid"]    = WifiSetup::apSsid();

  const Settings::Values cfg = Settings::get();
  SkyData::State& s = SkyData::lock();
  JsonObject p = doc["plane"].to<JsonObject>();
  p["on"]     = cfg.planeEnabled;
  p["nearby"] = s.planeNearby;
  if (s.planeNearby) {
    p["callsign"] = s.plane.callsign;
    p["reg"]      = s.plane.reg;
    p["hex"]      = s.plane.hex;
    p["type"]     = s.plane.type;
    p["distKm"]   = s.plane.distKm;
    p["altM"]     = (int)s.plane.altM;
    p["speedKmh"] = (int)s.plane.speedKmh;
    p["count"]    = s.planeCount;
  }
  JsonObject r = doc["radar"].to<JsonObject>();
  r["on"]     = cfg.radarEnabled && Fetcher::radarAvailable();
  r["noPsram"] = !Fetcher::radarAvailable();
  r["frames"] = s.radarFrames;
  r["src"]    = s.rain.source;                 // RADAR_SRC_* of the frames shown
  if (s.rain.timeUtc[0]) {                    // YYYYMMDDHHMM -> "HH:MM UTC"
    char buf[12];
    snprintf(buf, sizeof(buf), "%.2s:%.2s UTC", s.rain.timeUtc + 8, s.rain.timeUtc + 10);
    r["newest"] = buf;
  }
  r["nearby"]    = s.rain.nearby;
  r["nearestKm"] = (int)s.rain.nearestKm;
  r["maxDbz"]    = RadarPalette::levelToDbz(s.rain.maxLevel);
  JsonObject f = doc["forecast"].to<JsonObject>();
  f["on"] = cfg.forecastEnabled;
  if (s.forecast.valid) {
    f["temp"]   = roundf(s.forecast.temp * 10) / 10;
    f["code"]   = s.forecast.code;
    f["wind"]   = roundf(s.forecast.windMs * 10) / 10;
    f["todayMax"]    = (int)lroundf(s.forecast.day[0].tMax);
    f["todayMin"]    = (int)lroundf(s.forecast.day[0].tMin);
    f["tomorrowMax"] = (int)lroundf(s.forecast.day[1].tMax);
    f["tomorrowMin"] = (int)lroundf(s.forecast.day[1].tMin);
  }
  SkyData::unlock();

  FairyBle::statusJson(doc["curtain"].to<JsonObject>());
  Mqtt::statusJson(doc["mqtt"].to<JsonObject>());

  // The picture the curtain should show: 400 colour bytes as hex, row by row
  Frame fr;
  if (Station::currentFrame(&fr)) {
    static const char HEX_DIGITS[] = "0123456789abcdef";
    char hex[CURTAIN_PIXELS * 2 + 1];
    for (int i = 0; i < CURTAIN_PIXELS; i++) {
      hex[i * 2]     = HEX_DIGITS[fr.px[i] >> 4];
      hex[i * 2 + 1] = HEX_DIGITS[fr.px[i] & 0xF];
    }
    hex[CURTAIN_PIXELS * 2] = '\0';
    doc["frame"] = hex;
    // Movement done by the curtain itself – the web page imitates it
    const uint8_t fx = Station::currentFx();
    if (Effects::native(fx)) {
      doc["fx"]      = Effects::kind(fx);
      doc["fxSpeed"] = Effects::speed(fx);
    }
  }

  sendJson(doc);
}

void handleConfigPost() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  applyAll(doc.as<JsonObjectConst>());
  sendConfig();
}

void handleScan() {
  JsonDocument doc;
  doc["done"] = WifiSetup::scanResults(doc["networks"].to<JsonArray>());
  const uint32_t age = WifiSetup::scanAgeS();
  if (age != 0xFFFFFFFF) doc["ageS"] = age;
  sendJson(doc);
}

void handleWifi() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  const char* ssid = doc["ssid"] | "";
  const char* pass = doc["pass"] | "";
  if (!ssid[0] || strlen(ssid) > 32 || strlen(pass) > 64) { sendError("invalid SSID or password"); return; }
  s_srv.send(200, "application/json", "{\"ok\":true}");
  WifiSetup::connectTo(ssid, pass);
}

void handleWifiForget() {
  s_srv.send(200, "application/json", "{\"ok\":true}");
  WifiSetup::forget();
}

void handleMode() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  const char* m = doc["mode"] | "";
  Station::Mode mode;
  if      (!strcmp(m, "AUTO"))     mode = Station::Mode::Auto;
  else if (!strcmp(m, "CLOCK"))    mode = Station::Mode::Clock;
  else if (!strcmp(m, "PLANE"))    mode = Station::Mode::Plane;
  else if (!strcmp(m, "RADAR"))    mode = Station::Mode::Radar;
  else if (!strcmp(m, "FORECAST")) mode = Station::Mode::Forecast;
  else if (!strcmp(m, "ROTATE"))   mode = Station::Mode::Rotate;
  else if (!strcmp(m, "MOTIF"))    mode = Station::Mode::Motif;
  else { sendError("unknown mode"); return; }
  if (!Station::modeAvailable(mode)) { sendError("not in the lite build"); return; }
  if (mode == Station::Mode::Radar && !Fetcher::radarAvailable()) {
    sendError("no radar on this board (no PSRAM)");
    return;
  }
  Station::setMode(mode);
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

// {"on": true|false} - curtain on / off by hand
void handlePower() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  if (!doc["on"].is<bool>()) { sendError("missing \"on\""); return; }
  Station::setCurtainOff(!doc["on"].as<bool>());
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

// {"mode": 0..4} (0 = off) or {"on": true|false} - the curtain's own music mode
void handleMusic() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  if (doc["mode"].is<int>()) {
    const int m = doc["mode"].as<int>();
    if (m < 0 || m > FairyBle::MUSIC_MODES) { sendError("mode 0..4"); return; }
    FairyBle::music((uint8_t)m);
  } else if (doc["on"].is<bool>()) {
    FairyBle::music(doc["on"].as<bool>() ? FAIRY_MUSIC_MODE : 0);
  } else {
    sendError("missing \"mode\""); return;
  }
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

// -----------------------------------------------------------------------------
//  Motifs
// -----------------------------------------------------------------------------
// Pixels travel as 800 hex characters: 400 colour bytes, row by row.
bool hexToFrame(const char* hex, Frame& f) {
  if (!hex || strlen(hex) != CURTAIN_PIXELS * 2) return false;
  auto nib = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  };
  for (int i = 0; i < CURTAIN_PIXELS; i++) {
    const int h = nib(hex[i * 2]), l = nib(hex[i * 2 + 1]);
    if (h < 0 || l < 0) return false;
    const uint8_t c = (uint8_t)(h << 4 | l);
    f.px[i] = Draw::validColor(c) ? c : PX_OFF;
  }
  return true;
}

void frameToHex(const Frame& f, char* hex) {
  static const char HEX_DIGITS[] = "0123456789abcdef";
  for (int i = 0; i < CURTAIN_PIXELS; i++) {
    hex[i * 2]     = HEX_DIGITS[f.px[i] >> 4];
    hex[i * 2 + 1] = HEX_DIGITS[f.px[i] & 0xF];
  }
  hex[CURTAIN_PIXELS * 2] = '\0';
}

void handleMotifs() {
  const Settings::Values cfg = Settings::get();
  JsonDocument doc;
  Motifs::listJson(doc.to<JsonObject>(), cfg.language, { cfg.motifSelBuiltin, cfg.motifSelUser }, cfg.motifFx);
  doc["active"] = Station::currentMotif();
  doc["chosen"] = cfg.motifId;
  doc["cycle"]  = cfg.motifCycle;
  sendJson(doc);
}

void handleMotifGet() {
  const int id = s_srv.hasArg("id") ? s_srv.arg("id").toInt() : -1;
  if (id < 0 || !Motifs::exists(id)) { sendError("unknown motif", 404); return; }
  Frame f;
  struct tm t;
  const bool timeOk = TimeSync::now(&t);
  Motifs::render(id, f, timeOk ? &t : nullptr);
  char nm[Motifs::MOTIF_NAME_LEN + 8];
  Motifs::name(id, Settings::get().language, nm, sizeof(nm));
  static char hex[CURTAIN_PIXELS * 2 + 1];
  frameToHex(f, hex);
  JsonDocument doc;
  doc["id"]   = id;
  doc["name"] = (const char*)nm;
  doc["user"] = Motifs::isUser(id);
  doc["edited"]   = Motifs::isEdited(id);
  doc["editable"] = Motifs::isEditable(id);
  doc["px"]   = (const char*)hex;
  sendJson(doc);
}

void handleMotifSave() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  Frame f;
  if (!hexToFrame(doc["px"] | "", f)) { sendError("px must be 800 hex characters"); return; }
  const int id = doc["id"].is<int>() ? doc["id"].as<int>() : -1;
  const int res = Motifs::save(id, doc["name"] | "", f);
  if (res == -1) { sendError("full"); return; }
  if (res == -3) { sendError("not editable"); return; }
  if (res < 0)   { sendError("flash"); return; }
  if (id < 0) {                                  // a new motif takes part in the playback
    Settings::Values v = Settings::get();
    Motifs::Selection sel = { v.motifSelBuiltin, v.motifSelUser };
    if (!Motifs::selected(res, sel)) {
      Motifs::select(res, true, sel);
      v.motifSelUser = sel.user;
      Settings::set(v);
    }
  }
  JsonDocument out;
  out["ok"] = true;
  out["id"] = res;
  sendJson(out);
}

void handleMotifDelete() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  const int id = doc["id"] | -1;
  if (id < 0 || !Motifs::exists(id)) { sendError("unknown motif", 404); return; }
  if (!Motifs::remove(id)) { sendError("last motif"); return; }
  // Deleted the chosen one -> the next motif that is left. An own motif's
  // slot may get another motif later: no movement for it.
  Settings::Values v = Settings::get();
  const uint8_t none = Effects::pack(FX_NONE, 1);
  uint8_t& fx = v.motifFx[Motifs::fxIndex(id)];
  const bool user = Motifs::isUser(id);
  if (v.motifId == id || (user && fx != none)) {
    if (v.motifId == id) v.motifId = Motifs::next(id);
    if (user) fx = none;
    Settings::set(v);
  }
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

void handleMotifReset() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  const int id = doc["id"] | -1;
  if (id < 0 || !Motifs::resetBuiltin(id)) { sendError("not edited"); return; }
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

void handleMotifRestore() {
  JsonDocument doc;
  doc["ok"]       = true;
  doc["restored"] = Motifs::restoreBuiltin();
  sendJson(doc);
}

void handleMotifShow() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  const int id = doc["id"] | -1;
  if (id < 0 || !Motifs::exists(id)) { sendError("unknown motif", 404); return; }
  Settings::Values v = Settings::get();
  v.motifId = id;
  v.motifCycle = false;
  Settings::set(v);
  Station::setMode(Station::Mode::Motif);
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

// {id, on} selects one motif for the playback, {all: true/false} all of them.
// Selecting switches the playback (motifCycle) on.
void handleMotifSelect() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  Settings::Values v = Settings::get();
  Motifs::Selection sel = { v.motifSelBuiltin, v.motifSelUser };
  bool on;
  if (doc["all"].is<bool>()) {
    on = doc["all"];
    sel.builtin = on ? 0xFFFFFFFFu : 0;
    sel.user    = on ? 0xFFFF : 0;
  } else {
    const int id = doc["id"] | -1;
    if (id < 0 || !Motifs::exists(id) || !doc["on"].is<bool>()) { sendError("unknown motif", 404); return; }
    on = doc["on"];
    Motifs::select(id, on, sel);
  }
  v.motifSelBuiltin = sel.builtin;
  v.motifSelUser    = sel.user;
  if (on) v.motifCycle = true;
  Settings::set(v);
  JsonDocument out;
  out["ok"]    = true;
  out["cycle"] = v.motifCycle;
  sendJson(out);
}

// {id, fx, speed}: movement of one motif (numbers in effects.h)
void handleMotifFx() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  const int id = doc["id"] | -1, fx = doc["fx"] | -1, speed = doc["speed"] | 1;
  if (id < 0 || !Motifs::exists(id)) { sendError("unknown motif", 404); return; }
  if (fx < 0 || fx >= FX_COUNT || speed < 0 || speed >= Effects::SPEEDS) { sendError("unknown effect"); return; }
  Settings::Values v = Settings::get();
  v.motifFx[Motifs::fxIndex(id)] = Effects::pack(fx, speed);
  Settings::set(v);
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

void handleMotifPreview() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  Frame f;
  if (!hexToFrame(doc["px"] | "", f)) { sendError("px must be 800 hex characters"); return; }
  Station::showPreview(f);
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

void handleCurtainTest() {
  Station::showTest();
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

void handleCurtainReconnect() {
  FairyBle::reconnect();
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

void handleCurtainForget() {
  FairyBle::forget();
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

void handleCurtainScan() {
  FairyBle::scan();
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

void handleCurtainSelect() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  if (!FairyBle::switchTo(doc["addr"] | "")) { sendError("invalid address"); return; }
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

// {addr, add: true|false} - parallel control list
void handleCurtainGroup() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  if (!FairyBle::groupSet(doc["addr"] | "", doc["add"] | true)) { sendError("invalid address or list full"); return; }
  sendConfig();                                  // the page takes the new list from it
}

void handleExport() {
  JsonDocument doc;
  doc["device"]  = FW_NAME;
  doc["version"] = FW_VERSION;
  Settings::toJson(Settings::get(), doc["settings"].to<JsonObject>());
  Settings::mqttToJson(Settings::mqtt(), doc["settings"].as<JsonObject>());
  String out;
  serializeJsonPretty(doc, out);
  s_srv.sendHeader("Content-Disposition", "attachment; filename=\"esp32-fairy-curtain-nastaveni.json\"");
  s_srv.send(200, "application/json", out);
}

void handleImport() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  // Accept both the export format {settings:{...}} and a bare settings object
  JsonObjectConst src = doc["settings"].is<JsonObjectConst>() ? doc["settings"].as<JsonObjectConst>()
                                                               : doc.as<JsonObjectConst>();
  applyAll(src);
  sendConfig();
}

void handleReboot() {
  s_srv.send(200, "application/json", "{\"ok\":true}");
  s_rebootAt = millis() + 500;
}

void handleReset() {
  Settings::factoryReset();
  s_srv.send(200, "application/json", "{\"ok\":true}");
  s_rebootAt = millis() + 500;
}

// Firmware upload: called repeatedly with chunks, then handleUpdateDone().
void handleUpdateUpload() {
  HTTPUpload& up = s_srv.upload();
  Health::feed();                         // the upload runs inside one loop() call
  if (up.status == UPLOAD_FILE_START) {
    DEBUG_LOG("WEB", "Firmware update: %s", up.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) DEBUG_LOG("WEB", "Update.begin failed: %s", Update.errorString());
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (Update.write(up.buf, up.currentSize) != up.currentSize) {
      DEBUG_LOG("WEB", "Update.write failed: %s", Update.errorString());
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (Update.end(true)) DEBUG_LOG("WEB", "Firmware OK, %u B", up.totalSize);
    else                  DEBUG_LOG("WEB", "Update.end failed: %s", Update.errorString());
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
  }
}

void handleUpdateDone() {
  if (Update.hasError()) {
    sendError(Update.errorString(), 500);
  } else {
    s_srv.send(200, "text/plain", "OK");
    s_rebootAt = millis() + 1000;
  }
}

// Captive portal: in access-point mode every unknown address (the phone's
// connectivity checks like /generate_204 or /hotspot-detect.html) is sent
// to the settings page – that makes the "sign in to network" window appear.
void handleNotFound() {
  DEBUG_LOG("WEB", "%s%s -> %s", s_srv.hostHeader().c_str(), s_srv.uri().c_str(),
            WifiSetup::apActive() ? "redirect" : "404");
  if (WifiSetup::apActive()) {
    s_srv.sendHeader("Location", String("http://") + AP_IP + "/", true);
    s_srv.send(302, "text/plain", "");
    return;
  }
  s_srv.send(404, "text/plain", "Not found");
}

}  // namespace

namespace Web {

// Apply settings from JSON and react to the ones that need more than a save.
void applyConfig(JsonObjectConst json) {
  const Settings::Values before = Settings::get();
  Settings::Values v = before;
  Settings::fromJson(json, v);
  Settings::set(v);

  if (strcmp(before.timeZone, v.timeZone) != 0) TimeSync::begin(v.timeZone);
  if (strcmp(before.ntpServer, v.ntpServer) != 0) Fetcher::requestNtp();
  // Anything that changes what the radar looks for -> download again
  if (before.homeLat != v.homeLat || before.homeLon != v.homeLon ||
      before.rainRadiusKm != v.rainRadiusKm || before.rainMinDbz != v.rainMinDbz ||
      before.radarSource != v.radarSource ||
      (!before.radarEnabled && v.radarEnabled)) {
    Fetcher::requestRadar();
  }
  if (before.homeLat != v.homeLat || before.homeLon != v.homeLon ||
      (!before.forecastEnabled && v.forecastEnabled)) {
    Fetcher::requestForecast();
  }
  // Another curtain chosen -> close the link and look for it now
  if (strcmp(before.fairyMac, v.fairyMac) != 0 || (!before.fairyEnabled && v.fairyEnabled)) {
    FairyBle::reconnect();
  }
}

void begin() {
  s_srv.on("/",                HTTP_GET,  handlePage);
  s_srv.on("/api/status",      HTTP_GET,  handleStatus);
  s_srv.on("/api/config",      HTTP_GET,  sendConfig);
  s_srv.on("/api/config",      HTTP_POST, handleConfigPost);
  s_srv.on("/api/scan",        HTTP_GET,  handleScan);
  s_srv.on("/api/wifi",        HTTP_POST, handleWifi);
  s_srv.on("/api/wifi/forget", HTTP_POST, handleWifiForget);
  s_srv.on("/api/mode",        HTTP_POST, handleMode);
  s_srv.on("/api/power",       HTTP_POST, handlePower);
  s_srv.on("/api/music",       HTTP_POST, handleMusic);
  s_srv.on("/api/curtain/test",      HTTP_POST, handleCurtainTest);
  s_srv.on("/api/motifs",            HTTP_GET,  handleMotifs);
  s_srv.on("/api/motif",             HTTP_GET,  handleMotifGet);
  s_srv.on("/api/motif/save",        HTTP_POST, handleMotifSave);
  s_srv.on("/api/motif/delete",      HTTP_POST, handleMotifDelete);
  s_srv.on("/api/motif/restore",     HTTP_POST, handleMotifRestore);
  s_srv.on("/api/motif/reset",       HTTP_POST, handleMotifReset);
  s_srv.on("/api/motif/show",        HTTP_POST, handleMotifShow);
  s_srv.on("/api/motif/select",      HTTP_POST, handleMotifSelect);
  s_srv.on("/api/motif/fx",          HTTP_POST, handleMotifFx);
  s_srv.on("/api/motif/preview",     HTTP_POST, handleMotifPreview);
  s_srv.on("/api/curtain/reconnect", HTTP_POST, handleCurtainReconnect);
  s_srv.on("/api/curtain/forget",    HTTP_POST, handleCurtainForget);
  s_srv.on("/api/curtain/scan",      HTTP_POST, handleCurtainScan);
  s_srv.on("/api/curtain/select",    HTTP_POST, handleCurtainSelect);
  s_srv.on("/api/curtain/group",     HTTP_POST, handleCurtainGroup);
  s_srv.on("/api/export",      HTTP_GET,  handleExport);
  s_srv.on("/api/import",      HTTP_POST, handleImport);
  s_srv.on("/api/reboot",      HTTP_POST, handleReboot);
  s_srv.on("/api/reset",       HTTP_POST, handleReset);
  s_srv.on("/update",          HTTP_POST, handleUpdateDone, handleUpdateUpload);
  s_srv.onNotFound(handleNotFound);
  s_srv.begin();
  DEBUG_LOG("WEB", "Web server on port 80");
}

void loop() {
  s_srv.handleClient();
  if (s_rebootAt && (int32_t)(millis() - s_rebootAt) > 0) {
    DEBUG_LOG("WEB", "Restarting");
    delay(100);
    ESP.restart();
  }
}

}  // namespace Web
