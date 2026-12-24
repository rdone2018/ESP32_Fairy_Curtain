/**
 * @file    effects.h
 * @brief   Ready-made movement for any motif: scrolling, blinking, twinkle,
 *          snowfall and drawing line by line.
 *
 * Two kinds:
 *   native – the curtain moves the picture itself (one short command, no new
 *            upload): FX_LEFT … FX_BLINK
 *   drawn  – this module makes the next step of the animation and the ESP32
 *            sends the few points that changed: FX_TWINKLE … FX_BUILD
 *
 * Taken from petus/ESP32_Fairy_Curtain 0.1.5 (without the running text).
 * Called from the Arduino loop task only.
 */
#pragma once

#include <stdint.h>
#include "frame.h"

// Stored in the settings and used by the web page – never renumber, only append
enum : uint8_t {
  FX_NONE = 0, FX_LEFT, FX_RIGHT, FX_UP, FX_DOWN, FX_BLINK,
  FX_TWINKLE, FX_SNOW, FX_BUILD, FX_COUNT
};

namespace Effects {

  constexpr uint8_t SPEEDS = 3;                    // 0 slow, 1 normal, 2 fast

  // One byte per motif: effect in the low half, speed in the high half
  constexpr uint8_t pack(uint8_t fx, uint8_t speed) { return fx | speed << 4; }
  constexpr uint8_t kind(uint8_t b)   { return b & 0x0F; }
  constexpr uint8_t speed(uint8_t b)  { return b >> 4; }
  constexpr bool    valid(uint8_t b)  { return kind(b) < FX_COUNT && speed(b) < SPEEDS; }
  constexpr bool    native(uint8_t b) { return kind(b) >= FX_LEFT && kind(b) <= FX_BLINK; }
  constexpr bool    drawn(uint8_t b)  { return kind(b) >= FX_TWINKLE && kind(b) < FX_COUNT; }

  /// Shortest pause between two steps of a drawn effect.
  uint32_t stepMs(uint8_t b);

  /// New picture for a drawn effect.
  void start(const Frame& base, uint8_t b, uint32_t seed);

  /// Next picture of the animation.
  void step(Frame& out);

}  // namespace Effects
