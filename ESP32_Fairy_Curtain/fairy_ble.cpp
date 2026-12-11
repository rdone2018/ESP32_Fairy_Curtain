/**
 * @file    fairy_ble.cpp
 * @brief   Bluetooth LE link to the Hello Fairy curtain (see fairy_ble.h).
 *
 * Library: "NimBLE-Arduino" by h2zero, version 2.x (Library Manager).
 *
 * Packet format (all commands and answers):
 *   AA  cmd  len  payload[len]  checksum      checksum = sum of all previous bytes & 0xFF
 *
 *   AA 00 00 AA                 device info request -> AA 00 len … (≥ 31 B)
 *   AA 01 00 AB                 status request      -> AA 01 len …
 *   AA 02 01 01 AE / 00 AD      power on / off      -> ACK AA 02 00 AC
 *   AA D0 04 dir bri spd act    DIY picture control (act 3 clear, 0 draw, 4 end, 1 show)
 *   AA DA n  01 (idxH idxL col)*  pixels, up to 79 per packet, idx = x * 20 + y
 */
#include "fairy_ble.h"
#include "config.h"
#include "health.h"
#include "debug.h"
#include "settings.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/queue.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <string>

namespace {

using FairyBle::State;

constexpr uint32_t    TASK_STACK = 8 * 1024;
constexpr UBaseType_t TASK_PRIO  = 1;
// Dual-core ESP32 / ESP32-S3: core 1 (the network task runs on core 0).
// Single-core ESP32-C3: core 0 – there is no core 1, the task would not start.
constexpr BaseType_t  TASK_CORE  = (portNUM_PROCESSORS > 1) ? 1 : 0;

constexpr uint8_t CMD_INFO   = 0x00;
constexpr uint8_t CMD_STATUS = 0x01;
constexpr uint8_t CMD_POWER  = 0x02;
constexpr uint8_t CMD_LIGHT  = 0x03;            // light mode, payload 03 = music
constexpr uint8_t CMD_DIY    = 0xD0;
constexpr uint8_t CMD_PIXELS = 0xDA;

constexpr uint8_t DIY_SHOW  = 0x01;
constexpr uint8_t DIY_DRAW  = 0x00;
constexpr uint8_t DIY_CLEAR = 0x03;
constexpr uint8_t DIY_END   = 0x04;

constexpr uint8_t PIXELS_PER_PACKET = 79;       // 4 + 1 + 79 * 3 + ... = 242 B
constexpr uint8_t PIXEL_PACKETS     = 6;        // 5 x 79 + 5 = 400
constexpr uint8_t SEEN_MAX          = 6;

// -----------------------------------------------------------------------------
//  Shared state (main loop / web  <->  BLE task)
// -----------------------------------------------------------------------------
struct Wanted {
  Frame    frame;
  bool     haveFrame = false;
  uint32_t version   = 0;     // +1 with every changed picture
  uint8_t  bright    = 100;   // percent
  bool     power     = true;
  uint8_t  music     = 0;      // curtain's own music mode 1..4 (microphone) instead of the picture, 0 off
};

struct Seen {
  char addr[18];
  char name[32];
  int  rssi;
};

struct Info {
  State    state = State::Idle;
  char     addr[18]   = "";
  char     name[32]   = "";
  int      rssi       = 0;
  uint16_t mtu        = 0;
  char     fw[8]      = "";
  char     model[16]  = "";
  uint16_t leds       = 0;
  uint8_t  cols = 0, rows = 0, diyType = 0;
  bool     infoOk     = false;
  bool     mismatch   = false;     // not the 400 LED / 20 x 20 / DIY 3 curtain
  int8_t   curtainOn  = -1;        // last status: 1 on, 0 off, -1 unknown
  int8_t   curtainMode = -1;       // last status mode (1 colour, 2 scene, 3 music …)
  char     error[24]  = "";        // last error code (web translates it)
  uint32_t errorAtMs  = 0;
  uint32_t connectedAtMs = 0;
  uint32_t uploads = 0, uploadFails = 0, links = 0;
  uint32_t lastUploadMs = 0, lastUploadDur = 0;
  Seen     seen[SEEN_MAX];
  uint8_t  seenCount = 0;
  uint32_t lastScanMs = 0;
  bool     scanning = false;       // a scan runs (also while connected)
};

// One curtain of the parallel control list. Only the BLE task writes it
// (under s_mx), the web status reads a copy.
struct Member {
  char     addr[18];
  char     name[32];
  int      rssi;
  int16_t  addrType;          // address type from the scan, -1 = not seen yet
  uint8_t  fails;             // failed visits in a row
  uint32_t backoff, nextTryMs;
  bool     shown;             // what this curtain shows (like the single link)
  uint32_t shownVersion, shownMount, lastUploadMs, okAtMs;
  uint8_t  shownBright;
  int8_t   shownPower;        // -1 unknown
  uint8_t  shownMusic;        // music mode sent, 0 none (no picture shown then)
  char     error[24];
};

SemaphoreHandle_t s_mx = nullptr;
Wanted            s_want;
Info              s_info;
Member            s_group[Settings::GROUP_MAX];
uint8_t           s_groupCount = 0;
uint8_t           s_groupNext  = 0;        // round robin: next curtain to visit
bool              s_groupScanned = false;
uint32_t          s_groupScanMs  = 0;
volatile bool     s_reconnectReq = false;
volatile bool     s_forgetReq    = false;
volatile bool     s_scanReq      = false;

void lock()   { xSemaphoreTake(s_mx, portMAX_DELAY); }
void unlock() { xSemaphoreGive(s_mx); }

void setState(State st) {
  lock();
  const bool changed = s_info.state != st;
  s_info.state = st;
  unlock();
  if (changed) DEBUG_LOG("BLE", "State: %s", FairyBle::stateName(st));
}

void setError(const char* code) {
  lock();
  snprintf(s_info.error, sizeof(s_info.error), "%s", code);
  s_info.errorAtMs = millis();
  unlock();
}

// -----------------------------------------------------------------------------
//  BLE objects and callbacks (callbacks run in the NimBLE host task)
// -----------------------------------------------------------------------------
struct Notif {
  uint8_t len;
  uint8_t data[64];
};

QueueHandle_t                s_queue  = nullptr;
NimBLEClient*                s_client = nullptr;
NimBLERemoteCharacteristic*  s_cmd    = nullptr;
bool                         s_writeWithResponse = false;
volatile bool                s_disconnected = false;
volatile int                 s_discReason   = 0;

class ClientCallbacks : public NimBLEClientCallbacks {
  void onDisconnect(NimBLEClient* client, int reason) override {
    (void)client;
    s_discReason   = reason;
    s_disconnected = true;
  }
};
ClientCallbacks s_clientCb;

void onNotify(NimBLERemoteCharacteristic* chr, uint8_t* data, size_t len, bool isNotify) {
  (void)chr; (void)isNotify;
  Notif n;
  n.len = len > sizeof(n.data) ? sizeof(n.data) : (uint8_t)len;
  memcpy(n.data, data, n.len);
  xQueueSend(s_queue, &n, 0);                   // full queue: drop, never block the host
}

// -----------------------------------------------------------------------------
//  Packets
// -----------------------------------------------------------------------------
uint8_t checksum(const uint8_t* d, size_t n) {
  uint8_t s = 0;
  for (size_t i = 0; i < n; i++) s += d[i];
  return s;
}

size_t buildPacket(uint8_t* out, uint8_t cmd, const uint8_t* payload, uint8_t n) {
  out[0] = 0xAA;
  out[1] = cmd;
  out[2] = n;
  if (n) memcpy(out + 3, payload, n);
  out[3 + n] = checksum(out, 3 + n);
  return 4 + n;
}

bool linkAlive() {
  return s_client && s_cmd && !s_disconnected && s_client->isConnected();
}

// Write one packet. Without response the stack can run out of buffers for a
// moment – a few short retries, then give up (the caller drops the link).
bool writeRaw(const uint8_t* d, size_t n) {
  for (uint8_t attempt = 0; attempt < 5; attempt++) {
    if (!linkAlive()) return false;
    if (s_cmd->writeValue(d, n, s_writeWithResponse)) return true;
    vTaskDelay(pdMS_TO_TICKS(40));
  }
  DEBUG_LOG("BLE", "Write of %u B failed", (unsigned)n);
  return false;
}

bool sendCmd(uint8_t cmd, const uint8_t* payload, uint8_t n) {
  uint8_t buf[16];
  return writeRaw(buf, buildPacket(buf, cmd, payload, n));
}

bool sendDiy(uint8_t action, uint8_t bright = 100) {
  // direction 0 (still), brightness, speed 100, action
  const uint8_t p[4] = { 0x00, bright, 0x64, action };
  return sendCmd(CMD_DIY, p, sizeof(p));
}

// -----------------------------------------------------------------------------
//  Answers
// -----------------------------------------------------------------------------
enum class Rx : uint8_t { None, Ack, Info, Status, Other };

bool framed(const Notif& n) {
  return n.len >= 4 && n.data[0] == 0xAA && n.data[2] == n.len - 4 &&
         checksum(n.data, n.len - 1) == n.data[n.len - 1];
}

// Decode one notification, update Info. *cmd = command byte of an ACK.
Rx handle(const Notif& n, uint8_t* cmd) {
  if (!framed(n)) return Rx::Other;
  *cmd = n.data[1];
  if (n.len == 4) return Rx::Ack;                // AA cmd 00 cs
  const uint8_t* p = n.data + 3;
  const uint8_t  plen = n.data[2];
  if (n.data[1] == CMD_INFO && plen >= 27) {
    lock();
    memcpy(s_info.fw, p, 5);  s_info.fw[5] = '\0';
    size_t m = 0;
    while (m < 15 && m < sizeof(s_info.model) - 1 && p[5 + m] && p[5 + m] >= 0x20 && p[5 + m] < 0x7F) {
      s_info.model[m] = (char)p[5 + m];
      m++;
    }
    s_info.model[m] = '\0';
    s_info.leds    = (uint16_t)(p[20] << 8 | p[21]);
    s_info.cols    = p[22];
    s_info.rows    = p[24];
    s_info.diyType = p[26];
    s_info.infoOk  = true;
    s_info.mismatch = !(s_info.leds == CURTAIN_PIXELS && s_info.cols == CURTAIN_W &&
                        s_info.rows == CURTAIN_H && s_info.diyType == 3);
    unlock();
    return Rx::Info;
  }
  if (n.data[1] == CMD_STATUS && plen >= 5 && p[3] <= 1) {
    lock();
    s_info.curtainOn   = p[3];
    s_info.curtainMode = (int8_t)p[4];
    unlock();
    return Rx::Status;
  }
  return Rx::Other;
}

void drain() {
  Notif n;
  uint8_t cmd;
  while (xQueueReceive(s_queue, &n, 0) == pdTRUE) handle(n, &cmd);
}

// Wait for an answer of the given kind (and command for ACKs).
// Other notifications that arrive meanwhile are processed too.
bool waitFor(Rx kind, uint8_t cmd, uint32_t timeoutMs) {
  const uint32_t start = millis();
  Notif n;
  while (millis() - start < timeoutMs) {
    if (!linkAlive()) return false;
    if (xQueueReceive(s_queue, &n, pdMS_TO_TICKS(20)) == pdTRUE) {
      uint8_t c = 0xFF;
      const Rx r = handle(n, &c);
      if (r == kind && (kind != Rx::Ack || c == cmd)) return true;
    }
  }
  return false;
}

// -----------------------------------------------------------------------------
//  Link
// -----------------------------------------------------------------------------
void closeLink() {
  if (s_client && s_client->isConnected()) {
    s_client->disconnect();
    for (int i = 0; i < 50 && s_client->isConnected(); i++) vTaskDelay(pdMS_TO_TICKS(20));
  }
  s_cmd = nullptr;
  s_disconnected = false;
  xQueueReset(s_queue);
}

bool startsWith(const std::string& s, const char* prefix) {
  return s.compare(0, strlen(prefix), prefix) == 0;
}

int groupIndex(const char* addr) {
  for (uint8_t k = 0; k < s_groupCount; k++)
    if (strcasecmp(s_group[k].addr, addr) == 0) return k;
  return -1;
}

// Scan for curtains and publish the list for the web page (and switching).
// Returns the curtain to connect to: the remembered one, or the strongest when
// nothing is remembered; nullptr = not found. Valid until the next scan.
// While connected (linked = true) the own curtain does not advertise – it is
// put at the top of the list, so the list always shows every curtain.
const NimBLEAdvertisedDevice* scanCurtains(const Settings::Values& cfg, bool linked) {
  lock();
  s_info.scanning = true;
  unlock();
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setActiveScan(true);                     // the name may be in the scan response
  scan->setInterval(100);
  scan->setWindow(60);                           // leave air time to WiFi
  const NimBLEScanResults res = scan->getResults(FAIRY_SCAN_MS, false);

  const NimBLEAdvertisedDevice* target = nullptr;
  Seen seen[SEEN_MAX];
  uint8_t seenCount = 0;
  if (linked) {
    lock();
    snprintf(seen[0].addr, sizeof(seen[0].addr), "%s", s_info.addr);
    snprintf(seen[0].name, sizeof(seen[0].name), "%s", s_info.name);
    seen[0].rssi = s_info.rssi;
    unlock();
    if (s_client && s_client->isConnected()) seen[0].rssi = s_client->getRssi();
    seenCount = 1;
  }
  for (int i = 0; i < res.getCount(); i++) {
    const NimBLEAdvertisedDevice* d = res.getDevice(i);
    if (!d) continue;
    const std::string addr = d->getAddress().toString();
    const std::string name = d->haveName() ? d->getName() : std::string();
    const bool byName = startsWith(name, FAIRY_NAME_PREFIX);
    const bool byAddr = cfg.fairyMac[0] && strcasecmp(addr.c_str(), cfg.fairyMac) == 0;
    const int  gi     = groupIndex(addr.c_str());
    if (!byName && !byAddr && gi < 0) continue;
    if (gi >= 0) {                               // parallel control: now we can connect to it
      lock();
      Member& m = s_group[gi];
      m.addrType = d->getAddress().getType();
      m.rssi     = d->getRSSI();
      m.fails    = 0;
      if (!name.empty()) snprintf(m.name, sizeof(m.name), "%s", name.c_str());
      unlock();
    }
    if (linked && strcasecmp(addr.c_str(), seen[0].addr) == 0) continue;
    if (seenCount < SEEN_MAX) {
      snprintf(seen[seenCount].addr, sizeof(seen[0].addr), "%s", addr.c_str());
      snprintf(seen[seenCount].name, sizeof(seen[0].name), "%s", name.c_str());
      seen[seenCount].rssi = d->getRSSI();
      seenCount++;
    }
    if (cfg.fairyMac[0]) {
      if (byAddr) target = d;                    // the remembered one only
    } else if (!target || d->getRSSI() > target->getRSSI()) {
      target = d;                                // nothing remembered: the strongest
    }
  }
  lock();
  memcpy(s_info.seen, seen, sizeof(seen));
  s_info.seenCount  = seenCount;
  s_info.lastScanMs = millis();
  s_info.scanning   = false;
  unlock();
  DEBUG_LOG("BLE", "Scan: %u curtain(s) seen", seenCount);
  for (uint8_t k = 0; k < seenCount; k++)
    DEBUG_LOG("BLE", "  %u) %s \"%s\" %d dBm%s", k + 1, seen[k].addr, seen[k].name, seen[k].rssi,
              linked && k == 0 ? "  (connected)" : "");
  return linked ? nullptr : target;
}

// Connect to one curtain, check MTU, subscribe, read the info.
bool connectLink(const NimBLEAddress& target, const std::string& name, int rssi) {
  const std::string addr = target.toString();

  // --- Connect ---
  setState(State::Connecting);
  DEBUG_LOG("BLE", "Connecting to %s \"%s\" (%d dBm)", addr.c_str(), name.c_str(), rssi);
  s_disconnected = false;
  xQueueReset(s_queue);
  if (!s_client->connect(target, true)) {
    DEBUG_LOG("BLE", "Connect failed");
    setError("connect");
    return false;
  }

  // --- MTU: one picture packet is 242 B ---
  uint16_t mtu = s_client->getMTU();
  if (mtu < FAIRY_MTU_MIN) {
    s_client->exchangeMTU();
    vTaskDelay(pdMS_TO_TICKS(500));
    mtu = s_client->getMTU();
  }
  DEBUG_LOG("BLE", "MTU %u", mtu);
  if (mtu < FAIRY_MTU_MIN) {
    DEBUG_LOG("BLE", "MTU %u too small for a picture (needs %u)", mtu, FAIRY_MTU_MIN);
    setError("mtu");
    return false;
  }

  // --- GATT ---
  NimBLERemoteService* svc = s_client->getService(FAIRY_SERVICE_UUID);
  NimBLERemoteCharacteristic* cmd = svc ? svc->getCharacteristic(FAIRY_CMD_UUID) : nullptr;
  NimBLERemoteCharacteristic* ntf = svc ? svc->getCharacteristic(FAIRY_NOTIFY_UUID) : nullptr;
  if (!cmd || !ntf) {
    DEBUG_LOG("BLE", "Hello Fairy service / characteristics missing");
    setError("service");
    return false;
  }
  if (!ntf->subscribe(true, onNotify)) {
    DEBUG_LOG("BLE", "Subscribe failed");
    setError("subscribe");
    return false;
  }
  s_writeWithResponse = !cmd->canWriteNoResponse();
  s_cmd = cmd;

  lock();
  snprintf(s_info.addr, sizeof(s_info.addr), "%s", addr.c_str());
  snprintf(s_info.name, sizeof(s_info.name), "%s", name.c_str());
  s_info.rssi = rssi;
  s_info.mtu  = mtu;
  s_info.infoOk = false;
  s_info.mismatch = false;
  s_info.connectedAtMs = millis();
  s_info.links++;
  unlock();

  // --- Device info: is this the 20 x 20 curtain? ---
  static const uint8_t INFO_REQ[] = { 0xAA, 0x00, 0x00, 0xAA };
  if (writeRaw(INFO_REQ, sizeof(INFO_REQ)) && waitFor(Rx::Info, 0, FAIRY_ACK_TIMEOUT_MS)) {
    lock();
    const Info i = s_info;
    unlock();
    DEBUG_LOG("BLE", "Curtain fw %s, model %s, %u LED, %ux%u, DIY type %u%s",
              i.fw, i.model, i.leds, i.cols, i.rows, i.diyType,
              i.mismatch ? "  <-- NOT the 20x20 curtain, pictures may look wrong" : "");
  } else {
    if (!linkAlive()) { setError("disconnected"); return false; }
    DEBUG_LOG("BLE", "No device info answer (continuing)");
  }
  return true;
}

// Scan, pick the curtain, connect (single curtain, link kept open).
bool openLink(const Settings::Values& cfg) {
  setState(State::Scanning);
  const NimBLEAdvertisedDevice* target = scanCurtains(cfg, false);
  if (!target) {
    DEBUG_LOG("BLE", "Curtain %s not found (switched off? phone app connected?)",
              cfg.fairyMac[0] ? cfg.fairyMac : "");
    setError("notFound");
    return false;
  }
  const std::string addr = target->getAddress().toString();
  if (!connectLink(target->getAddress(), target->haveName() ? target->getName() : std::string(),
                   target->getRSSI())) return false;

  // Remember this curtain, so a neighbour's one is never taken later.
  if (!cfg.fairyMac[0]) {
    Settings::Values v = Settings::get();
    snprintf(v.fairyMac, sizeof(v.fairyMac), "%s", addr.c_str());
    Settings::set(v);
    DEBUG_LOG("BLE", "Curtain %s remembered", addr.c_str());
  }
  return true;
}

// -----------------------------------------------------------------------------
//  Commands
// -----------------------------------------------------------------------------
bool requestStatus() {
  static const uint8_t REQ[] = { 0xAA, 0x01, 0x00, 0xAB };
  drain();
  if (!writeRaw(REQ, sizeof(REQ))) return false;
  return waitFor(Rx::Status, 0, FAIRY_ACK_TIMEOUT_MS);
}

bool sendPower(bool on) {
  const uint8_t p = on ? 1 : 0;
  xQueueReset(s_queue);
  if (!sendCmd(CMD_POWER, &p, 1)) return false;
  if (!waitFor(Rx::Ack, CMD_POWER, FAIRY_ACK_TIMEOUT_MS)) {
    // No ACK – ask for the status instead: some firmwares may only answer that.
    bool confirmed = false;
    if (requestStatus()) {
      lock();
      confirmed = s_info.curtainOn == (on ? 1 : 0);
      unlock();
    }
    if (!confirmed) {
      DEBUG_LOG("BLE", "Power %s not confirmed", on ? "on" : "off");
      setError("noAck");
      return false;
    }
  }
  DEBUG_LOG("BLE", "Curtain %s", on ? "ON" : "OFF");
  return true;
}

// The curtain's own music mode: it reacts to sound through its microphone.
// AA 03 09  03, mode << 4 | auto colour, sensitivity, brightness x10 BE16,
// hue BE16, saturation x10 BE16  (official app; modes 1..4 = curtain microphone,
// mode 1 = automatic colours). A picture upload switches back to DIY.
bool sendMusic(uint8_t mode, uint8_t bright) {
  const uint16_t b = (uint16_t)bright * 10, hue = 0, sat = 1000;
  const uint8_t p[9] = { 0x03, (uint8_t)(mode << 4 | 1), FAIRY_MUSIC_SENSITIVITY,
                         (uint8_t)(b >> 8), (uint8_t)b, (uint8_t)(hue >> 8), (uint8_t)hue,
                         (uint8_t)(sat >> 8), (uint8_t)sat };
  xQueueReset(s_queue);
  if (!sendCmd(CMD_LIGHT, p, sizeof(p))) return false;
  if (!waitFor(Rx::Ack, CMD_LIGHT, FAIRY_ACK_TIMEOUT_MS)) {
    // No ACK: the status must report mode 3 (music)
    bool confirmed = false;
    if (requestStatus()) {
      lock();
      confirmed = s_info.curtainMode == 3;
      unlock();
    }
    if (!confirmed) {
      DEBUG_LOG("BLE", "Music mode not confirmed");
      setError("noAck");
      return false;
    }
  }
  DEBUG_LOG("BLE", "Music mode %u ON (brightness %u %%)", mode, bright);
  return true;
}

// Interruptible pause: returns false as soon as the link is gone.
bool pause(uint32_t ms) {
  const uint32_t start = millis();
  while (millis() - start < ms) {
    if (!linkAlive()) return false;
    vTaskDelay(pdMS_TO_TICKS(ms - (millis() - start) > 20 ? 20 : 1));
  }
  return linkAlive();
}

// The whole picture, in the order and with the pauses of the official app.
bool upload(const Frame& view, uint8_t bright, const Settings::Values& cfg) {
  Frame f;
  Draw::transform(view, f, cfg.fairyRotation, cfg.fairyFlipH, cfg.fairyFlipV);

  // 6 packets, pixels in device order (column-major: index = x * 20 + y)
  static uint8_t pkt[PIXEL_PACKETS][4 + 1 + PIXELS_PER_PACKET * 3];
  size_t len[PIXEL_PACKETS];
  uint16_t idx = 0;
  for (uint8_t k = 0; k < PIXEL_PACKETS; k++) {
    uint8_t payload[1 + PIXELS_PER_PACKET * 3];
    uint8_t n = 0;
    payload[n++] = 0x01;                          // DIY canvas slot
    for (uint8_t i = 0; i < PIXELS_PER_PACKET && idx < CURTAIN_PIXELS; i++, idx++) {
      const uint8_t x = idx / CURTAIN_H, y = idx % CURTAIN_H;
      uint8_t c = f.get(x, y);
      if (!Draw::validColor(c)) c = PX_OFF;
      payload[n++] = idx >> 8;
      payload[n++] = idx & 0xFF;
      payload[n++] = c;
    }
    len[k] = buildPacket(pkt[k], CMD_PIXELS, payload, n);
  }

  const uint32_t t0 = millis();
  xQueueReset(s_queue);
  bool ok = sendDiy(DIY_CLEAR) && pause(16) &&
            sendDiy(DIY_DRAW)  && pause(FAIRY_DRAW_SETTLE_MS);
  for (uint8_t k = 0; ok && k < PIXEL_PACKETS; k++) {
    ok = writeRaw(pkt[k], len[k]);
    if (ok && k + 1 < PIXEL_PACKETS) ok = pause(FAIRY_PIXEL_GAP_MS);
  }
  ok = ok && pause(FAIRY_PROCESS_MS) &&
       sendDiy(DIY_END) && pause(20) &&
       sendDiy(DIY_SHOW, bright) && pause(200);
  drain();

  lock();
  if (ok) { s_info.uploads++; s_info.lastUploadMs = millis(); s_info.lastUploadDur = millis() - t0; }
  else    { s_info.uploadFails++; }
  unlock();
  if (ok) DEBUG_LOG("BLE", "Picture sent in %lu ms (brightness %u %%)", (unsigned long)(millis() - t0), bright);
  else    { DEBUG_LOG("BLE", "Picture upload aborted – will be sent again"); setError("write"); }
  return ok;
}

// -----------------------------------------------------------------------------
//  Parallel control: visit the curtains one after the other
// -----------------------------------------------------------------------------
// The curtain keeps its picture after the link is closed, so one link is
// enough: connect, send what changed, disconnect, next curtain.

uint32_t mountKey(const Settings::Values& cfg) {
  return cfg.fairyRotation | (cfg.fairyFlipH ? 0x10000u : 0) | (cfg.fairyFlipV ? 0x20000u : 0);
}

// Follow the list in the settings; keep the state of curtains that stay.
void syncGroup(const Settings::Values& cfg) {
  const uint8_t n = Settings::groupCount(cfg);
  bool same = n == s_groupCount;
  for (uint8_t k = 0; same && k < n; k++) same = strcasecmp(s_group[k].addr, cfg.fairyGroup[k]) == 0;
  if (same) return;
  Member next[Settings::GROUP_MAX];
  for (uint8_t k = 0; k < n; k++) {
    const int old = groupIndex(cfg.fairyGroup[k]);
    if (old >= 0) { next[k] = s_group[old]; continue; }
    memset(&next[k], 0, sizeof(Member));
    snprintf(next[k].addr, sizeof(next[k].addr), "%s", cfg.fairyGroup[k]);
    next[k].addrType   = -1;
    next[k].shownPower = -1;
  }
  lock();
  memcpy(s_group, next, sizeof(Member) * n);
  s_groupCount = n;
  if (s_groupNext >= n) s_groupNext = 0;
  unlock();
  s_groupScanned = false;                        // look for the new ones at once
  DEBUG_LOG("BLE", "Parallel control: %u curtain(s)", n);
}

// Does this curtain need a visit?
bool memberDue(const Member& m, const Wanted& w, uint32_t mount, const Settings::Values& cfg) {
  if (m.shownPower != (w.power ? 1 : 0)) return true;
  if (!w.power) return false;
  if (w.music) return m.shownMusic != w.music || m.shownBright != w.bright;
  if (m.shownMusic) return true;                 // music off: picture again
  if (!m.shown || m.shownVersion != w.version || m.shownMount != mount) return true;
  if (cfg.fairyRefreshMin && millis() - m.lastUploadMs >= cfg.fairyRefreshMin * 60000UL) return true;
  return m.shownBright != w.bright;
}

// Connect, send power / picture / brightness, disconnect.
bool serveMember(uint8_t k, const Wanted& w, const Settings::Values& cfg, uint32_t mount) {
  lock();
  Member m = s_group[k];
  unlock();
  DEBUG_LOG("BLE", "Parallel control %u/%u: %s", k + 1, s_groupCount, m.addr);

  bool ok = connectLink(NimBLEAddress(std::string(m.addr), (uint8_t)m.addrType), std::string(m.name), m.rssi);
  if (ok && m.shownPower != (w.power ? 1 : 0)) {
    ok = sendPower(w.power);
    if (ok) {
      m.shownPower = w.power ? 1 : 0;
      if (w.power) { m.shown = false; m.shownMusic = 0; }   // after power on: send again
    }
  }
  if (ok && w.power && w.music) {
    if (m.shownMusic != w.music || m.shownBright != w.bright) {
      setState(State::Sending);
      ok = sendMusic(w.music, w.bright);
      if (ok) { m.shownMusic = w.music; m.shown = false; m.shownBright = w.bright; }
    }
  } else if (ok && w.power) {
    if (m.shownMusic) { m.shownMusic = 0; m.shown = false; }       // back to the picture
    const bool refreshDue = cfg.fairyRefreshMin && millis() - m.lastUploadMs >= cfg.fairyRefreshMin * 60000UL;
    if (!m.shown || m.shownVersion != w.version || m.shownMount != mount || refreshDue) {
      setState(State::Sending);
      ok = upload(w.frame, w.bright, cfg);
      m.shown = ok;
      if (ok) { m.shownVersion = w.version; m.shownBright = w.bright; m.shownMount = mount; m.lastUploadMs = millis(); }
    } else if (m.shownBright != w.bright) {
      ok = sendDiy(DIY_SHOW, w.bright);
      if (ok) m.shownBright = w.bright;
    }
  }
  closeLink();

  if (ok) {
    m.fails = 0; m.backoff = 0; m.okAtMs = millis(); m.error[0] = '\0';
  } else {
    lock();
    snprintf(m.error, sizeof(m.error), "%s", s_info.error);
    unlock();
    if (m.fails < 255) m.fails++;
    m.backoff   = m.backoff ? (m.backoff * 2 > FAIRY_BACKOFF_MAX_MS ? FAIRY_BACKOFF_MAX_MS : m.backoff * 2) : 2000;
    m.nextTryMs = millis() + m.backoff;
    if (m.fails >= FAIRY_GROUP_FAILS_RESCAN) m.addrType = -1;   // look for it by scan again
    DEBUG_LOG("BLE", "%s failed (%s), next attempt in %lu s", m.addr, m.error, (unsigned long)(m.backoff / 1000));
  }
  lock();
  if (k < s_groupCount && strcmp(s_group[k].addr, m.addr) == 0) s_group[k] = m;
  unlock();
  return ok;
}

// One step of the round: scan when needed, or visit the next curtain that
// needs it, or wait.
void groupStep(const Settings::Values& cfg, const Wanted& w) {
  syncGroup(cfg);
  const uint32_t now = millis();
  bool missing = false;
  for (uint8_t k = 0; k < s_groupCount; k++) missing |= s_group[k].addrType < 0;
  if (s_scanReq || (missing && (!s_groupScanned || now - s_groupScanMs >= FAIRY_GROUP_RESCAN_MS))) {
    s_scanReq = false;
    setState(State::Scanning);
    scanCurtains(cfg, false);
    s_groupScanned = true;
    s_groupScanMs  = millis();
    return;
  }
  const uint32_t mount = mountKey(cfg);
  for (uint8_t step = 0; step < s_groupCount; step++) {
    const uint8_t k = (uint8_t)((s_groupNext + step) % s_groupCount);
    const Member& m = s_group[k];
    if (m.addrType < 0) continue;                                 // not found yet
    if (m.backoff && (int32_t)(now - m.nextTryMs) < 0) continue;  // failed, waiting
    if (!memberDue(m, w, mount, cfg)) continue;
    serveMember(k, w, cfg, mount);
    s_groupNext = (uint8_t)((k + 1) % s_groupCount);
    return;
  }
  setState(State::Group);                        // every curtain up to date
  vTaskDelay(pdMS_TO_TICKS(100));
}

// -----------------------------------------------------------------------------
//  Task
// -----------------------------------------------------------------------------
void task(void*) {
  bool     linkUp = false;
  uint32_t backoff = 0, nextTryMs = 0;
  uint32_t lastPing = 0, lastUpload = 0;
  uint8_t  pingFails = 0;
  // What the curtain shows now (valid only while the link is up)
  bool     shown = false;
  uint32_t shownVersion = 0;
  uint8_t  shownBright = 0;
  uint32_t shownMount = 0;                // rotation / flips used for that picture
  int8_t   shownPower = -1;               // -1 unknown
  uint8_t  shownMusic = 0;                // music mode sent, 0 none (no picture then)

  auto dropLink = [&](const char* why) {
    DEBUG_LOG("BLE", "Link closed: %s (reason %d)", why, (int)s_discReason);
    closeLink();
    linkUp = false;
    shown = false;
    shownPower = -1;
    shownMusic = 0;
    backoff = backoff ? (backoff * 2 > FAIRY_BACKOFF_MAX_MS ? FAIRY_BACKOFF_MAX_MS : backoff * 2) : 2000;
    nextTryMs = millis() + backoff;
    DEBUG_LOG("BLE", "Next attempt in %lu s", (unsigned long)(backoff / 1000));
  };

  Health::watchThisTask();
  for (;;) {
    Health::feed();
    const Settings::Values cfg = Settings::get();

    if (s_forgetReq) {
      s_forgetReq = false;
      Settings::Values v = cfg;
      v.fairyMac[0] = '\0';
      Settings::set(v);
      s_reconnectReq = true;
      DEBUG_LOG("BLE", "Curtain address forgotten");
      continue;                              // re-read the settings
    }
    if (s_reconnectReq) {
      s_reconnectReq = false;
      if (linkUp) { closeLink(); linkUp = false; shown = false; shownPower = -1; shownMusic = 0; }
      backoff = 0;
      nextTryMs = millis();
      lock();                                // parallel control: try every curtain now
      for (uint8_t k = 0; k < s_groupCount; k++) { s_group[k].backoff = 0; s_group[k].shown = false; }
      unlock();
    }

    if (!cfg.fairyEnabled) {
      if (linkUp) { closeLink(); linkUp = false; shown = false; shownPower = -1; shownMusic = 0; DEBUG_LOG("BLE", "Disabled – link closed"); }
      setState(State::Disabled);
      vTaskDelay(pdMS_TO_TICKS(300));
      continue;
    }

    lock();
    const Wanted w = s_want;
    unlock();
    if (!w.haveFrame) { setState(State::Idle); vTaskDelay(pdMS_TO_TICKS(200)); continue; }

    // --- Parallel control: one curtain after the other, no link kept ---
    if (Settings::groupCount(cfg)) {
      if (linkUp) {
        closeLink(); linkUp = false; shown = false; shownPower = -1; shownMusic = 0;
        DEBUG_LOG("BLE", "Parallel control on – single link closed");
      }
      groupStep(cfg, w);
      continue;
    }
    if (s_groupCount) syncGroup(cfg);        // list emptied: back to one curtain

    // --- (Re)connect ---
    if (!linkUp) {
      if (s_scanReq) {                       // not connected: the next attempt scans anyway
        s_scanReq = false;
        backoff = 0;
        nextTryMs = millis();
      }
      if ((int32_t)(millis() - nextTryMs) < 0) { setState(State::Backoff); vTaskDelay(pdMS_TO_TICKS(200)); continue; }
      if (openLink(cfg)) {
        linkUp = true;
        backoff = 0;
        pingFails = 0;
        lastPing = millis();
        setState(State::Ready);
      } else {
        dropLink("open failed");
        continue;
      }
    }

    // --- Connected ---
    drain();
    if (s_disconnected || !s_client->isConnected()) { setError("disconnected"); dropLink("disconnected"); continue; }

    // Look for other curtains without dropping the link (list for switching)
    if (s_scanReq) {
      s_scanReq = false;
      DEBUG_LOG("BLE", "Scanning for curtains (link stays up)");
      scanCurtains(cfg, true);
      continue;
    }

    bool ok = true;
    if (shownPower != (w.power ? 1 : 0)) {
      ok = sendPower(w.power);
      if (ok) {
        shownPower = w.power ? 1 : 0;
        if (w.power) { shown = false; shownMusic = 0; }   // after power on: send again
      }
    }
    if (ok && w.power && w.music) {
      if (shownMusic != w.music || shownBright != w.bright) {
        setState(State::Sending);
        ok = sendMusic(w.music, w.bright);
        if (ok) { shownMusic = w.music; shown = false; shownBright = w.bright; }
      }
    } else if (ok && w.power) {
      if (shownMusic) { shownMusic = 0; shown = false; DEBUG_LOG("BLE", "Music mode OFF – picture again"); }
      const bool refreshDue = cfg.fairyRefreshMin &&
                              millis() - lastUpload >= cfg.fairyRefreshMin * 60000UL;
      const uint32_t mount  = cfg.fairyRotation | (cfg.fairyFlipH ? 0x10000u : 0) | (cfg.fairyFlipV ? 0x20000u : 0);
      const bool newFrame   = !shown || w.version != shownVersion || mount != shownMount || refreshDue;
      if (newFrame && (!shown || millis() - lastUpload >= FAIRY_MIN_FRAME_GAP_MS)) {
        setState(State::Sending);
        ok = upload(w.frame, w.bright, cfg);
        lastUpload = millis();
        if (ok) { shown = true; shownVersion = w.version; shownBright = w.bright; shownMount = mount; }
        else    { shown = false; }
      } else if (shown && w.bright != shownBright) {
        ok = sendDiy(DIY_SHOW, w.bright);    // brightness alone: no new upload
        if (ok) { shownBright = w.bright; DEBUG_LOG("BLE", "Brightness %u %%", w.bright); }
      }
    }

    // --- Keep-alive ---
    if (ok && millis() - lastPing >= FAIRY_PING_MS) {
      lastPing = millis();
      if (requestStatus()) {
        pingFails = 0;
      } else if (++pingFails >= FAIRY_PING_FAILS_MAX) {
        setError("ping");
        ok = false;
      } else {
        DEBUG_LOG("BLE", "No status answer (%u/%u)", pingFails, FAIRY_PING_FAILS_MAX);
      }
    }

    if (!ok) { dropLink("error"); continue; }
    setState(State::Ready);
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

}  // namespace

namespace FairyBle {

void begin() {
  s_mx    = xSemaphoreCreateMutex();
  s_queue = xQueueCreate(16, sizeof(Notif));
  NimBLEDevice::init("");
  NimBLEDevice::setMTU(FAIRY_MTU_WANTED);
  s_client = NimBLEDevice::createClient();
  s_client->setClientCallbacks(&s_clientCb, false);
  s_client->setConnectTimeout(FAIRY_CONNECT_TIMEOUT_MS);   // NimBLE-Arduino 2.x: milliseconds
  xTaskCreatePinnedToCore(task, "fairy", TASK_STACK, nullptr, TASK_PRIO, nullptr, TASK_CORE);
  DEBUG_LOG("BLE", "Bluetooth started");
}

void show(const Frame& f, uint8_t brightPercent) {
  if (brightPercent < 1)   brightPercent = 1;
  if (brightPercent > 100) brightPercent = 100;
  lock();
  if (!s_want.haveFrame || s_want.frame != f) {
    s_want.frame = f;
    s_want.haveFrame = true;
    s_want.version++;
  }
  s_want.bright = brightPercent;
  unlock();
}

void power(bool on) {
  lock();
  s_want.power = on;
  unlock();
}

void music(uint8_t mode) {
  if (mode > MUSIC_MODES) mode = 0;
  lock();
  const bool changed = s_want.music != mode;
  s_want.music = mode;
  unlock();
  if (changed) DEBUG_LOG("BLE", "Music mode %u requested (0 = off)", mode);
}

uint8_t music() {
  lock();
  const uint8_t mode = s_want.music;
  unlock();
  return mode;
}

void reconnect() { s_reconnectReq = true; }
void forget()    { s_forgetReq = true; }
void scan()      { s_scanReq = true; }

static bool validAddr(const char* a) {
  if (!a || strlen(a) != 17) return false;
  for (int i = 0; i < 17; i++) {
    const char c = a[i];
    if (i % 3 == 2) { if (c != ':') return false; }
    else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
  }
  return true;
}

bool switchTo(const char* addr) {
  if (!validAddr(addr)) return false;
  Settings::Values v = Settings::get();
  snprintf(v.fairyMac, sizeof(v.fairyMac), "%s", addr);
  for (char* p = v.fairyMac; *p; p++) if (*p >= 'A' && *p <= 'F') *p = *p - 'A' + 'a';
  if (!v.fairyEnabled) v.fairyEnabled = true;    // switching means: control it
  Settings::set(v);
  DEBUG_LOG("BLE", "Switching to curtain %s", v.fairyMac);
  s_reconnectReq = true;
  return true;
}

bool groupSet(const char* addrIn, bool add) {
  if (!validAddr(addrIn)) return false;
  char addr[18];
  snprintf(addr, sizeof(addr), "%s", addrIn);
  for (char* p = addr; *p; p++) if (*p >= 'A' && *p <= 'F') *p = *p - 'A' + 'a';
  Settings::Values v = Settings::get();
  uint8_t n = Settings::groupCount(v);
  int at = -1;
  for (uint8_t k = 0; k < n; k++) if (strcmp(v.fairyGroup[k], addr) == 0) at = k;
  if (add) {
    if (at >= 0) return true;
    // First one added: the curtain controlled so far stays in the list
    if (n == 0 && v.fairyMac[0] && strcasecmp(v.fairyMac, addr) != 0)
      snprintf(v.fairyGroup[n++], sizeof(v.fairyGroup[0]), "%s", v.fairyMac);
    if (n >= Settings::GROUP_MAX) return false;
    snprintf(v.fairyGroup[n], sizeof(v.fairyGroup[0]), "%s", addr);
    if (!v.fairyEnabled) v.fairyEnabled = true;
  } else {
    if (at < 0) return true;
    v.fairyGroup[at][0] = '\0';                  // set() packs the list
  }
  Settings::set(v);
  DEBUG_LOG("BLE", "Parallel control: %s %s", addr, add ? "added" : "removed");
  return true;
}

bool switchNext() {
  lock();
  const Info i = s_info;
  unlock();
  const char* current = i.addr[0] ? i.addr : Settings::get().fairyMac;
  int at = -1;
  for (uint8_t k = 0; k < i.seenCount; k++)
    if (strcasecmp(i.seen[k].addr, current) == 0) at = k;
  for (uint8_t step = 1; step <= i.seenCount; step++) {
    const uint8_t k = (uint8_t)((at + step + i.seenCount) % i.seenCount);
    if (strcasecmp(i.seen[k].addr, current) != 0) return switchTo(i.seen[k].addr);
  }
  DEBUG_LOG("BLE", "No other curtain seen – scan first (s)");
  return false;
}

State state() {
  lock();
  const State st = s_info.state;
  unlock();
  return st;
}

bool connected() {
  const State st = state();
  return st == State::Ready || st == State::Sending;
}

const char* stateName(State s) {
  switch (s) {
    case State::Disabled:   return "disabled";
    case State::Idle:       return "idle";
    case State::Scanning:   return "scanning";
    case State::Connecting: return "connecting";
    case State::Ready:      return "ready";
    case State::Sending:    return "sending";
    case State::Backoff:    return "backoff";
    case State::Group:      return "group";
  }
  return "?";
}

void statusJson(JsonObject o) {
  // Text fields are passed as (const char*): ArduinoJson may keep a char
  // ARRAY only as a pointer (like a string literal) – and `i` is a local copy
  // that is gone before the JSON is sent (garbage in the web page).
  lock();
  const Info i = s_info;
  const bool power = s_want.power;
  const uint8_t bright = s_want.bright;
  const uint32_t version = s_want.version;
  const uint8_t musicOn = s_want.music;
  const uint8_t gc = s_groupCount;
  Member g[Settings::GROUP_MAX];
  memcpy(g, s_group, sizeof(Member) * gc);
  unlock();
  const uint32_t now = millis();
  // Parallel control list (empty = one curtain, link kept)
  JsonArray ga = o["group"].to<JsonArray>();
  for (uint8_t k = 0; k < gc; k++) {
    JsonObject d = ga.add<JsonObject>();
    d["addr"]  = (const char*)g[k].addr;
    d["name"]  = (const char*)g[k].name;
    d["found"] = g[k].addrType >= 0;
    if (g[k].addrType >= 0) d["rssi"] = g[k].rssi;
    d["upToDate"] = g[k].shownPower == (power ? 1 : 0) &&
                    (!power || (musicOn ? g[k].shownMusic == musicOn && g[k].shownBright == bright
                                        : g[k].shown && !g[k].shownMusic && g[k].shownVersion == version && g[k].shownBright == bright));
    if (g[k].okAtMs) d["okAgo"] = (now - g[k].okAtMs) / 1000;
    if (g[k].error[0]) d["error"] = (const char*)g[k].error;
  }
  o["state"]   = stateName(i.state);
  o["addr"]    = (const char*)i.addr;
  o["name"]    = (const char*)i.name;
  o["rssi"]    = i.rssi;
  o["mtu"]     = i.mtu;
  o["power"]   = power;
  o["music"]   = musicOn;
  o["bright"]  = bright;
  if (i.infoOk) {
    o["fw"]       = (const char*)i.fw;
    o["model"]    = (const char*)i.model;
    o["leds"]     = i.leds;
    o["cols"]     = i.cols;
    o["rows"]     = i.rows;
    o["diyType"]  = i.diyType;
    o["mismatch"] = i.mismatch;
  }
  if (i.curtainOn >= 0) o["curtainOn"] = i.curtainOn == 1;
  if (i.curtainMode >= 0) o["curtainMode"] = i.curtainMode;
  if (i.error[0]) {
    o["error"]    = (const char*)i.error;
    o["errorAgo"] = (now - i.errorAtMs) / 1000;
  }
  if (i.connectedAtMs && (i.state == State::Ready || i.state == State::Sending))
    o["connectedS"] = (now - i.connectedAtMs) / 1000;
  o["uploads"]     = i.uploads;
  o["uploadFails"] = i.uploadFails;
  o["links"]       = i.links;
  if (i.lastUploadMs) {
    o["lastUploadAgo"] = (now - i.lastUploadMs) / 1000;
    o["lastUploadMs"]  = i.lastUploadDur;
  }
  o["scanning"] = i.scanning;
  if (i.lastScanMs) o["scanAgo"] = (now - i.lastScanMs) / 1000;
  JsonArray seen = o["seen"].to<JsonArray>();
  for (uint8_t k = 0; k < i.seenCount; k++) {
    JsonObject d = seen.add<JsonObject>();
    d["addr"] = (const char*)i.seen[k].addr;
    d["name"] = (const char*)i.seen[k].name;
    d["rssi"] = i.seen[k].rssi;
  }
}

void printInfo() {
  lock();
  const Info i = s_info;
  unlock();
  DEBUG_LOG("INFO", "Curtain: %s, %s \"%s\" %d dBm, MTU %u, fw %s, %u LED %ux%u",
            stateName(i.state), i.addr[0] ? i.addr : "-", i.name, i.rssi, i.mtu,
            i.infoOk ? i.fw : "?", i.leds, i.cols, i.rows);
  DEBUG_LOG("INFO", "Curtain: %lu pictures, %lu failed, %lu links, last error \"%s\"",
            (unsigned long)i.uploads, (unsigned long)i.uploadFails, (unsigned long)i.links, i.error);
}

}  // namespace FairyBle
