/**
 * @file    station.cpp
 * @brief   Screen selection, night mode and animation timing (see station.h).
 */
#include "station.h"
#include "config.h"
#include "health.h"
#include "debug.h"
#include "fairy_ble.h"
#include "motifs.h"
#include "effects.h"
#include "frame.h"
#include "screens.h"
#include "sky_data.h"
#include "fetcher.h"
#include "time_sync.h"
#include "radar_palette.h"
#include "settings.h"
#include "wifi_setup.h"
#include "sun.h"

#include <Arduino.h>
#include <math.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace {

enum class Screen : uint8_t { Setup, Connecting, Ip, Off, Clock, Plane, Radar, Forecast, Test, Motif, Preview };

bool s_manualOff = false;                // curtain switched off from the web (not saved)

const char* screenName(Screen s) {
  switch (s) {
    case Screen::Setup:      return "setup AP";
    case Screen::Connecting: return "connecting";
    case Screen::Ip:         return "IP address";
    case Screen::Off:        return s_manualOff ? "off" : "off (night)";
    case Screen::Clock:      return "clock";
    case Screen::Plane:      return "aircraft";
    case Screen::Radar:      return "radar";
    case Screen::Forecast:   return "forecast";
    case Screen::Test:       return "test";
    case Screen::Motif:      return "motif";
    case Screen::Preview:    return "editor";
  }
  return "?";
}

Station::Mode s_mode        = Station::Mode::Auto;
Screen        s_screen      = Screen::Connecting;
uint32_t      s_screenSince = 0;
uint32_t      s_idleSince   = 0;         // clock/forecast cycle started here
uint32_t      s_lastFrame   = 0;
uint32_t      s_lastKey     = 0;         // content of the picture handed to the curtain
bool          s_haveKey     = false;
bool          s_night       = false;
uint32_t      s_testUntil   = 0;         // test picture shown until (millis)
uint32_t      s_previewUntil = 0;        // editor picture shown until (millis)
Frame         s_preview;                 // the editor picture
uint32_t      s_previewVer  = 0;         // +1 with every new editor picture
uint16_t      s_motif       = 0;         // motif on the motif screen
uint32_t      s_motifSince  = 0;         // when it was switched (cycling)
uint8_t       s_fx          = 0;         // its effect; 0 on every other screen
uint32_t      s_fxStepMs    = 0;         // last step of a drawn effect
Frame         s_frame;                   // picture the curtain should show
bool          s_haveFrame   = false;
SemaphoreHandle_t s_frameMx = nullptr;   // s_frame is read by the web server

// The aircraft shown last – kept for planeMinShowS after it leaves.
Aircraft      s_shownPlane;
bool          s_havePlane   = false;
uint8_t       s_shownCount  = 0;         // aircraft in range when last seen
uint32_t      s_planeSeenMs = 0;         // last time an aircraft was around

// Is it night now (local time t)?
bool isNight(const struct tm& t, const Settings::Values& cfg) {
  const int now = t.tm_hour * 60 + t.tm_min;
  int from, to;
  if (cfg.nightMode == 1) {
    from = cfg.nightStartMin;
    to   = cfg.nightEndMin;
  } else if (cfg.nightMode == 2) {
    // Local offset from UTC right now (handles summer time), then sun times
    const time_t now_t = time(nullptr);
    struct tm utc;
    gmtime_r(&now_t, &utc);
    int offset = (t.tm_hour * 60 + t.tm_min) - (utc.tm_hour * 60 + utc.tm_min);
    if (t.tm_yday != utc.tm_yday) offset += (t.tm_yday > utc.tm_yday || t.tm_yday == 0) ? 1440 : -1440;
    if (offset > 900)  offset -= 1440;           // year boundary
    if (offset < -900) offset += 1440;
    int rise, set;
    if (!Sun::times(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                    cfg.homeLat, cfg.homeLon, offset, &rise, &set)) return false;
    from = set;
    to   = rise;
  } else {
    return false;
  }
  return (from <= to) ? (now >= from && now < to)     // e.g. 01:00–05:00
                      : (now >= from || now < to);    // over midnight
}

// Rotation state
uint8_t  s_rotIdx   = 0;                 // index into ROTATION
uint32_t s_rotSince = 0;                 // current rotation screen shown since
// "Now and then" aircraft in auto mode: cycle starts when an aircraft appears
uint32_t s_planeCycleStart = 0;
bool     s_planeAround     = false;

bool planeAvailable(const SkyData::State& s, const Settings::Values& cfg, uint32_t now) {
  const bool fresh = s.planeValid && (now - s.planeUpdatedMs) < 3UL * cfg.planePeriodS * 1000UL;
  return cfg.planeEnabled && fresh && s.planeNearby;
}

bool forecastAvailable(const SkyData::State& s, const Settings::Values& cfg, uint32_t now) {
  return cfg.forecastEnabled && s.forecast.valid && now - s.forecastUpdatedMs < FORECAST_MAX_AGE_MS;
}

bool rainAvailable(const SkyData::State& s, const Settings::Values& cfg) {
  return cfg.radarEnabled && s.radarFrames > 0 && s.rain.nearby;
}

// Clock, and every forecastEveryS the forecast for forecastShowS. The cycle
// restarts whenever we come back from another screen.
Screen clockOrForecast(const SkyData::State& s, const Settings::Values& cfg, uint32_t now) {
  if (s_screen != Screen::Clock && s_screen != Screen::Forecast) s_idleSince = now;
  if (forecastAvailable(s, cfg, now)) {
    const uint32_t every  = cfg.forecastEveryS * 1000UL;
    const uint32_t period = every + cfg.forecastShowS * 1000UL;
    if ((now - s_idleSince) % period >= every) return Screen::Forecast;
  }
  return Screen::Clock;
}

// --- Auto -------------------------------------------------------------------
Screen autoScreen(const SkyData::State& s, const Settings::Values& cfg, uint32_t now) {
  if (s_night && cfg.nightClockOnly) return Screen::Clock;

  // Aircraft
  const bool plane = planeAvailable(s, cfg, now);
  if (plane && !s_planeAround) s_planeCycleStart = now;    // a new one appeared
  s_planeAround = plane;
  if (plane && cfg.autoPlane == 0) return Screen::Plane;   // at once
  if (plane && cfg.autoPlane == 1) {                       // now and then
    const uint32_t show   = cfg.autoPlaneShowS * 1000UL;
    const uint32_t period = show + cfg.autoPlaneEveryS * 1000UL;
    if ((now - s_planeCycleStart) % period < show) return Screen::Plane;
  }
  // Keep the aircraft a moment after it left, so the screen does not flicker.
  if (cfg.autoPlane == 0 && s_screen == Screen::Plane &&
      now - s_screenSince < cfg.planeMinShowS * 1000UL) return Screen::Plane;

  // Rain nearby -> radar instead of clock / forecast
  if (rainAvailable(s, cfg)) return Screen::Radar;

  return clockOrForecast(s, cfg, now);
}

// --- Rotate -----------------------------------------------------------------
constexpr uint8_t ROT_N = 5;
constexpr Screen ROTATION[ROT_N] = { Screen::Clock, Screen::Forecast, Screen::Radar, Screen::Plane, Screen::Motif };

bool rotationHas(uint8_t i, const SkyData::State& s, const Settings::Values& cfg, uint32_t now) {
  if (!(cfg.rotateMask & (1 << i))) return false;            // not chosen
  switch (ROTATION[i]) {
    case Screen::Clock:    return true;
    case Screen::Forecast: return forecastAvailable(s, cfg, now);
    case Screen::Radar:    return cfg.radarEnabled && s.radarFrames > 0 &&
                                  (s.rain.nearby || cfg.rotateRadarDry);
    case Screen::Plane:    return planeAvailable(s, cfg, now);
    case Screen::Motif:    return true;
    default:               return false;
  }
}

Screen rotateScreen(const SkyData::State& s, const Settings::Values& cfg, uint32_t now) {
  if (s_night && cfg.nightClockOnly) return Screen::Clock;
  const bool due = now - s_rotSince >= cfg.rotateS * 1000UL;
  if (due || !rotationHas(s_rotIdx, s, cfg, now)) {
    // Next screen that has something to show (current one last)
    for (uint8_t k = 1; k <= ROT_N; k++) {
      const uint8_t i = (s_rotIdx + k) % ROT_N;
      if (rotationHas(i, s, cfg, now)) {
        if (i != s_rotIdx || due) s_rotSince = now;
        s_rotIdx = i;
        return ROTATION[i];
      }
    }
    return Screen::Clock;                                    // nothing chosen / available
  }
  return ROTATION[s_rotIdx];
}

Screen chooseScreen(const SkyData::State& s, const Settings::Values& cfg,
                    bool timeOk, uint32_t now) {
  if (s_testUntil && (int32_t)(s_testUntil - now) > 0) return Screen::Test;
  s_testUntil = 0;
  if (s_previewUntil && (int32_t)(s_previewUntil - now) > 0) return Screen::Preview;
  s_previewUntil = 0;

  // Switched off from the web: stays off until switched on again
  if (s_manualOff) return Screen::Off;

  // Network set-up first
  const WifiSetup::State ws = WifiSetup::state();
  if (ws == WifiSetup::State::AccessPoint) return Screen::Setup;
  if (ws == WifiSetup::State::Connecting && !timeOk) return Screen::Connecting;
  const uint32_t online = WifiSetup::connectedForMs();
  if (online && online < IP_SCREEN_MS) return Screen::Ip;

  // "Display off at night" applies in every mode
  if (s_night && cfg.nightAction == 1) return Screen::Off;

  if (!Station::modeAvailable(s_mode)) return autoScreen(s, cfg, now);   // lite build
  switch (s_mode) {
    case Station::Mode::Clock:    return Screen::Clock;
    case Station::Mode::Plane:    return Screen::Plane;
    case Station::Mode::Radar:                 // saved earlier, but no PSRAM now: automatic
      if (Fetcher::radarAvailable()) return Screen::Radar;
      break;
    case Station::Mode::Forecast: return Screen::Forecast;
    case Station::Mode::Rotate:   return rotateScreen(s, cfg, now);
    case Station::Mode::Motif:    return Screen::Motif;
    case Station::Mode::Auto:     break;
  }
  return autoScreen(s, cfg, now);
}

}  // namespace

namespace Station {

void begin() {
  s_frameMx = xSemaphoreCreateMutex();
  if (Health::psramUsable()) {
    DEBUG_LOG("STAT", "PSRAM %lu B", (unsigned long)ESP.getPsramSize());
  } else {
    DEBUG_LOG("STAT", "No PSRAM – everything runs from internal RAM (%lu B free)",
              (unsigned long)ESP.getFreeHeap());
  }
  const Settings::Values cfg = Settings::get();
  s_mode = (cfg.screenMode < Station::MODE_COUNT) ? (Station::Mode)cfg.screenMode : Station::Mode::Auto;
  if (!modeAvailable(s_mode)) s_mode = Station::Mode::Auto;   // saved by a full build
  DEBUG_LOG("STAT", "Screen mode %s (saved)", modeName(s_mode));
  TimeSync::begin(cfg.timeZone);
  if (!SkyData::begin()) return;
  Fetcher::begin();
  s_screenSince = millis();
}

// -----------------------------------------------------------------------------
//  Draw only when something visible changes
// -----------------------------------------------------------------------------
// Every screen is described by a small number ("key") made from what it shows.
// Only when the key changes a new picture is drawn and handed to FairyBle,
// which compares it again with the picture on the curtain – the curtain gets
// a new upload only when at least one pixel really differs.
namespace {

uint32_t mix(uint32_t h, uint32_t v) {          // FNV-1a style hash step
  for (uint8_t i = 0; i < 4; i++) { h ^= (v >> (i * 8)) & 0xFF; h *= 16777619u; }
  return h;
}

void setFrame(const Frame& f) {
  xSemaphoreTake(s_frameMx, portMAX_DELAY);
  s_frame = f;
  s_haveFrame = true;
  xSemaphoreGive(s_frameMx);
}

FairyBle::Motion motionOf(uint8_t fx) {
  static const uint8_t SPEED[Effects::SPEEDS] =
    { FAIRY_MOVE_SPEED_SLOW, FAIRY_MOVE_SPEED_NORMAL, FAIRY_MOVE_SPEED_FAST };
  FairyBle::Motion m;
  m.animated = Effects::drawn(fx);
  if (!Effects::native(fx)) return m;
  m.speed = SPEED[Effects::speed(fx)];
  switch (Effects::kind(fx)) {
    case FX_LEFT:  m.dx = -1; break;
    case FX_RIGHT: m.dx = 1;  break;
    case FX_UP:    m.dy = -1; break;
    case FX_DOWN:  m.dy = 1;  break;
    default:       m.blink = true; break;
  }
  return m;
}

}  // namespace

void update() {
  const uint32_t now = millis();
  if (now - s_lastFrame < (Effects::drawn(s_fx) ? FRAME_INTERVAL_MS / 4 : FRAME_INTERVAL_MS)) return;
  s_lastFrame = now;

  const Settings::Values cfg = Settings::get();
  struct tm local;
  uint16_t   ms = 0;
  const bool timeOk = TimeSync::now(&local, &ms);

  // Night mode and brightness
  const bool night = timeOk && isNight(local, cfg);
  if (night != s_night) {
    s_night = night;
    DEBUG_LOG("STAT", "Night mode %s", night ? "ON" : "OFF");
  }
  const uint8_t bright = s_night ? cfg.brightNight : cfg.brightDay;

  SkyData::State& s = SkyData::lock();
  const Screen next = chooseScreen(s, cfg, timeOk, now);
  const bool toMotif = next == Screen::Motif && s_screen != Screen::Motif;
  if (next != s_screen) {
    DEBUG_LOG("STAT", "Screen %s -> %s", screenName(s_screen), screenName(next));
    s_screen      = next;
    s_screenSince = now;
  }
  if (planeAvailable(s, cfg, now)) {
    s_shownPlane  = s.plane;
    s_shownCount  = s.planeCount;
    s_havePlane   = true;
    s_planeSeenMs = now;
  } else if (s_havePlane && now - s_planeSeenMs > cfg.planeMinShowS * 1000UL) {
    s_havePlane = false;                         // gone – don't show an old one
  }

  // Motif: the chosen one, or the selected ones in turn – the next one every
  // motifCycleS seconds and whenever the motif screen comes back
  if (cfg.motifCycle) {
    const Motifs::Selection sel = { cfg.motifSelBuiltin, cfg.motifSelUser };
    const bool over = now - s_motifSince >= cfg.motifCycleS * 1000UL;
    if (!Motifs::exists(s_motif) || !Motifs::selected(s_motif, sel) || toMotif ||
        (s_screen == Screen::Motif && over)) {
      s_motif = Motifs::next(s_motif, sel, cfg.motifId);
      s_motifSince = now;
    }
  } else {
    s_motif = cfg.motifId;
  }
  if (!Motifs::exists(s_motif)) s_motif = Motifs::next(s_motif);   // deleted -> the next one
  s_fx = s_screen == Screen::Motif ? cfg.motifFx[Motifs::fxIndex(s_motif)] : 0;
  const FairyBle::Motion motion = motionOf(s_fx);

  // What would this picture show? (settings are part of it: colours, mounting)
  uint32_t key = mix(2166136261u, (uint32_t)s_screen);
  key = mix(key, cfg.clockColor | cfg.dateColor << 8 | cfg.planeColor << 16 |
                 (cfg.clockDate ? 1u << 24 : 0) | (cfg.planeColorAlt ? 1u << 25 : 0) |
                 (cfg.radarBorder ? 1u << 26 : 0));
  key = mix(key, cfg.dateFormat);
  switch (s_screen) {
    case Screen::Setup:
    case Screen::Connecting:
    case Screen::Ip:
    case Screen::Off:
    case Screen::Test:
      break;                                     // static pictures
    case Screen::Motif:
      key = mix(key, s_motif);
      key = mix(key, Effects::drawn(s_fx) ? Effects::kind(s_fx) : 0);   // native: same picture
      key = mix(key, Motifs::version());
      key = mix(key, timeOk ? (uint32_t)(local.tm_year * 12 + local.tm_mon) : 0);   // "PF <year>"
      break;
    case Screen::Preview:
      key = mix(key, s_previewVer);
      break;
    case Screen::Clock:
      key = mix(key, timeOk ? (uint32_t)(local.tm_yday * 1440 + local.tm_hour * 60 + local.tm_min) : 0xFFFFFFFF);
      break;
    case Screen::Plane:
      key = mix(key, s_havePlane);
      if (s_havePlane) {
        key = mix(key, (uint32_t)lroundf(s_shownPlane.trackDeg / 5.0f));
        key = mix(key, (uint32_t)Screens::altitudeColor(s_shownPlane.altM));
      }
      break;
    case Screen::Forecast:
      key = mix(key, s.forecastVersion);
      break;
    case Screen::Radar:
      key = mix(key, s.radarFrames);
      key = mix(key, s.radarVersion);
      key = mix(key, (uint32_t)(cfg.homeLat * 1000) ^ (uint32_t)(cfg.homeLon * 1000));
      break;
  }

  // Curtain power: off at night (if set) and on the Off screen
  FairyBle::power(s_screen != Screen::Off);

  if (s_haveKey && key == s_lastKey) {
    SkyData::unlock();
    // Next step of a drawn effect – only when the curtain has the previous one
    const uint32_t since = now - s_fxStepMs;
    if (Effects::drawn(s_fx) && since >= Effects::stepMs(s_fx) &&
        (FairyBle::delivered() || since >= FX_STEP_OFFLINE_MS)) {
      Frame f;
      Effects::step(f);
      s_fxStepMs = now;
      setFrame(f);
    }
    FairyBle::show(s_frame, bright, motion);     // brightness / movement may have changed
    return;
  }
  s_lastKey  = key;
  s_haveKey  = true;

  Frame f;
  switch (s_screen) {
    case Screen::Setup:      Screens::setupAp(f);    break;
    case Screen::Connecting: Screens::connecting(f); break;
    case Screen::Ip:         Screens::connected(f);  break;
    case Screen::Off:        f.clear();              break;
    case Screen::Test:       Screens::test(f);       break;
    case Screen::Preview:    f = s_preview;          break;
    case Screen::Motif:
      Motifs::render(s_motif, f, timeOk ? &local : nullptr);
      if (Effects::drawn(s_fx)) {
        Effects::start(f, s_fx, esp_random());
        Effects::step(f);
        s_fxStepMs = now;
      }
      break;
    case Screen::Clock:
      Screens::clock(f, timeOk ? &local : nullptr, cfg);
      break;
    case Screen::Plane:
      Screens::plane(f, s_havePlane ? &s_shownPlane : nullptr, cfg);
      break;
    case Screen::Forecast:
      Screens::forecast(f, s.forecast.valid ? &s.forecast : nullptr);
      break;
    case Screen::Radar: {
      const uint8_t frames = s.radarFrames;      // oldest first -> newest is the last one
      Screens::radar(f, frames ? s.grids + (frames - 1) * RadarGrid::BYTES : nullptr, cfg);
      break;
    }
  }
  SkyData::unlock();

  setFrame(f);
  FairyBle::show(f, bright, motion);
}

void showTest() {
  s_testUntil = millis() + 15000;
  if (!s_testUntil) s_testUntil = 1;
  DEBUG_LOG("STAT", "Test picture for 15 s");
}

void showPreview(const Frame& f) {
  s_preview = f;
  s_previewVer++;
  s_previewUntil = millis() + MOTIF_PREVIEW_MS;
  if (!s_previewUntil) s_previewUntil = 1;
}

uint16_t currentMotif() { return s_motif; }

uint8_t currentFx() { return s_fx; }

bool currentFrame(Frame* out) {
  if (!s_frameMx) return false;
  xSemaphoreTake(s_frameMx, portMAX_DELAY);
  const bool ok = s_haveFrame;
  if (ok) *out = s_frame;
  xSemaphoreGive(s_frameMx);
  return ok;
}

void setMode(Mode m) {
  s_mode = m;
  s_rotSince = millis();                         // rotation starts with a full period
  DEBUG_LOG("STAT", "Mode: %s", modeName(s_mode));
  Settings::Values v = Settings::get();          // remember it over a restart
  if (v.screenMode != (uint8_t)m) {
    v.screenMode = (uint8_t)m;
    Settings::set(v);
  }
}

void cycleMode() {
  uint8_t m = (uint8_t)s_mode;
  do { m = (m + 1) % MODE_COUNT; } while (!modeAvailable((Mode)m));
  setMode((Mode)m);
}

bool modeAvailable(Mode m) {
#if FAIRY_LITE
  return m == Mode::Auto || m == Mode::Clock || m == Mode::Rotate || m == Mode::Motif;
#else
  (void)m;
  return true;                                   // radar without PSRAM: see chooseScreen()
#endif
}

Mode mode() { return s_mode; }

const char* modeName(Mode m) {
  switch (m) {
    case Mode::Auto:  return "AUTO";
    case Mode::Clock: return "CLOCK";
    case Mode::Plane: return "PLANE";
    case Mode::Radar: return "RADAR";
    case Mode::Forecast: return "FORECAST";
    case Mode::Rotate:   return "ROTATE";
    case Mode::Motif:    return "MOTIF";
  }
  return "?";
}

const char* screenNameNow() { return screenName(s_screen); }

bool nightNow() { return s_night; }

void setCurtainOff(bool off) {
  if (off == s_manualOff) return;
  s_manualOff = off;
  DEBUG_LOG("STAT", "Curtain switched %s from the web", off ? "off" : "on");
}

bool curtainOff() { return s_manualOff; }

void refreshRadar() {
  DEBUG_LOG("STAT", "Radar refresh requested");
  Fetcher::requestRadar();
}

void printInfo() {
  struct tm t;
  if (TimeSync::now(&t)) {
    DEBUG_LOG("INFO", "Time %02d:%02d:%02d %02d.%02d.%04d",
              t.tm_hour, t.tm_min, t.tm_sec, t.tm_mday, t.tm_mon + 1, t.tm_year + 1900);
  } else {
    DEBUG_LOG("INFO", "Time not set yet");
  }
  SkyData::State& s = SkyData::lock();
  DEBUG_LOG("INFO", "Mode %s, screen %s, WiFi %s, night %s", modeName(s_mode),
            screenName(s_screen),
            WifiSetup::state() == WifiSetup::State::Connected ? "OK" : "down", s_night ? "yes" : "no");
  if (s.planeNearby) {
    DEBUG_LOG("INFO", "Plane %s %s %.1f km", s.plane.callsign, s.plane.type, s.plane.distKm);
  } else {
    DEBUG_LOG("INFO", "No plane nearby");
  }
  DEBUG_LOG("INFO", "Radar %u frames, newest %s UTC, rain nearby %s (%.0f km, %u dBZ)",
            s.radarFrames, s.rain.timeUtc, s.rain.nearby ? "YES" : "no",
            s.rain.nearestKm, RadarPalette::levelToDbz(s.rain.maxLevel));
  if (s.forecast.valid) {
    DEBUG_LOG("INFO", "Forecast now %.1f C, today %.0f/%.0f C, tomorrow %.0f/%.0f C",
              s.forecast.temp, s.forecast.day[0].tMax, s.forecast.day[0].tMin,
              s.forecast.day[1].tMax, s.forecast.day[1].tMin);
  } else {
    DEBUG_LOG("INFO", "No forecast yet");
  }
  SkyData::unlock();
}

}  // namespace Station
