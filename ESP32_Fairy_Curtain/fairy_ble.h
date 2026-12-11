/**
 * @file    fairy_ble.h
 * @brief   Bluetooth LE link to a "Hello Fairy" LED curtain (20x20 DIY picture).
 *
 * Everything runs in its own FreeRTOS task, so the web page, WiFi and the
 * network task are never blocked by the (slow) curtain:
 *
 *   Station --show(frame, brightness)--> [newest picture wins] --> BLE task --> curtain
 *
 * The task keeps the link alive by itself:
 *   - scans for the curtain (name "Hello Fairy-…", or the stored address),
 *     the first curtain found is remembered in the settings
 *   - checks the MTU (a full picture needs >= 245 B packets) and the
 *     device info (400 LED, 20 x 20, DIY type 3) – a mismatch is reported
 *   - sends the picture with the exact packet order and timing of the
 *     official app: D0(03) D0(00) 6x DA D0(04) D0(01)
 *   - status ping every FAIRY_PING_MS; no answer FAIRY_PING_FAILS_MAX times
 *     in a row, a failed write or a disconnect -> link closed, reconnect
 *     with back-off 2, 4, 8 … 60 s, then the last picture is sent again
 *   - a picture that failed half way is never "assumed" shown: it is sent
 *     completely again after the reconnect
 *
 *
 * Parallel control (settings fairyGroup not empty): no link is kept. The
 * curtains are visited one after the other – connect, send what changed,
 * disconnect – so all of them show the same picture (see groupSet()).
 *
 * Protocol: github.com/nzrutman/hello_fairy_ble (PROTOCOL.md) – thanks!
 */
#pragma once

#include <stdint.h>
#include <ArduinoJson.h>
#include "frame.h"

namespace FairyBle {

  enum class State : uint8_t {
    Disabled,       // switched off in the settings
    Idle,           // waiting for the first picture
    Scanning,
    Connecting,
    Ready,          // connected, picture up to date
    Sending,        // picture upload running
    Backoff,        // error, waiting before the next attempt
    Group,          // parallel control: every curtain up to date, no link open
  };

  /// Start the Bluetooth stack and the task. Call once in setup().
  void begin();

  /// New picture + brightness (1..100 %). Cheap: only copies when it changed.
  void show(const Frame& f, uint8_t brightPercent);

  /// Curtain on / off (night "off", Off screen). Default on.
  void power(bool on);

  /// The curtain's own music mode (web buttons 1..4): it reacts to sound
  /// through its microphone instead of showing the picture. Modes 1..4 are
  /// the four microphone modes of the official app (1 = automatic colours);
  /// 0 = off, the picture is sent again. Not saved (off after a restart).
  /// Works with parallel control.
  constexpr uint8_t MUSIC_MODES = 4;
  void    music(uint8_t mode);
  uint8_t music();

  /// Close the link and look for the curtain again at once (web button,
  /// changed address in the settings).
  void reconnect();

  /// Forget the remembered curtain address (next scan takes the first one).
  void forget();

  /// Look for curtains now. While connected the link stays up; the list
  /// (statusJson "seen") then also contains the connected curtain first.
  void scan();

  /// Switch to another curtain ("aa:bb:cc:dd:ee:ff"): remember it, close the
  /// link and connect to it. false = not a valid address.
  bool switchTo(const char* addr);

  /// Parallel control: add / remove a curtain ("aa:bb:cc:dd:ee:ff"). With at
  /// least one curtain in the list the task visits them in turn: connect,
  /// send power / picture / brightness, disconnect, next one. Adding the first
  /// one keeps the curtain controlled so far in the list. false = invalid
  /// address or list full (Settings::GROUP_MAX).
  bool groupSet(const char* addr, bool add);

  /// Switch to the next curtain of the last scan (Serial console).
  /// false = no other curtain seen.
  bool switchNext();

  State       state();
  const char* stateName(State s);
  bool        connected();

  /// Status for the web page: state, address, RSSI, MTU, firmware, errors,
  /// curtains seen in the last scan.
  void statusJson(JsonObject out);

  /// Debug: print the status to the Serial Monitor.
  void printInfo();

}  // namespace FairyBle
