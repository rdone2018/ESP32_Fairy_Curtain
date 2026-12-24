/**
 * @file    station.h
 * @brief   Decides which screen is shown.
 *
 * Order:
 *   0. test picture requested from the web       -> colour test (15 s)
 *      motif from the web editor ("show on curtain") -> that picture (60 s)
 *      curtain switched off on the web           -> off
 *   1. WiFi set-up access point                 -> "AP" + WiFi sign
 *   2. connecting to the home WiFi (no time yet) -> yellow WiFi sign
 *   3. first 10 s after connecting               -> green WiFi sign "OK"
 *   4. forced mode (web / console)               -> that screen
 *   5. night: curtain off, or clock only (settings)
 *   6. aircraft within the radius                -> aircraft
 *   7. rain within the radius                    -> radar animation
 *   8. otherwise                                 -> clock
 */
#pragma once

#include <stdint.h>
#include "frame.h"

namespace Station {

  /// Auto     – by situation: clock (+ forecast), radar when it rains nearby,
  ///            aircraft at once / now and then / never (setting autoPlane)
  /// Rotate   – the chosen screens in turn, rotateS seconds each; aircraft
  ///            skipped when none is around, radar when it does not rain
  ///            (unless rotateRadarDry)
  /// Clock … Forecast – one fixed screen
  /// Motif    – Christmas / own motif (one chosen, or the selected ones in turn)
  /// The mode is saved in the settings and survives a restart (numbers are
  /// stored – only append new modes).
  enum class Mode : uint8_t { Auto, Clock, Plane, Radar, Forecast, Rotate, Motif };
  constexpr uint8_t MODE_COUNT = 7;

  /// Start shared data and the network task (WiFi is started separately).
  void begin();

  /// Call from loop() as often as possible – decides every FRAME_INTERVAL_MS
  /// and hands a changed picture to FairyBle (which sends it in the background).
  void update();

  /// Show the colour test picture for a while (web button).
  void showTest();

  /// Show a picture from the motif editor for MOTIF_PREVIEW_MS.
  void showPreview(const Frame& f);

  /// Id of the motif shown on the motif screen right now.
  uint16_t currentMotif();

  /// Effect of the motif on the curtain now (Effects::pack), none elsewhere.
  uint8_t currentFx();

  /// The picture the curtain should show now (web preview), row-major,
  /// curtain colour bytes. Returns false before the first picture.
  bool currentFrame(Frame* out);

  void        setMode(Mode m);
  void        cycleMode();       // Auto -> Clock -> Plane -> Radar -> Forecast -> Rotate -> Auto
  /// Can this firmware show the mode? The lite build (classic ESP32) has no
  /// aircraft, radar or forecast: only Auto, Clock, Rotate and Motif.
  bool        modeAvailable(Mode m);
  Mode        mode();
  const char* modeName(Mode m);
  const char* screenNameNow();
  bool        nightNow();
  /// Curtain switched off by hand (web button): Off screen in every mode,
  /// test picture and editor preview still show. Not saved - on after a restart.
  void        setCurtainOff(bool off);
  bool        curtainOff();
  void        refreshRadar();
  void        printInfo();

}  // namespace Station
