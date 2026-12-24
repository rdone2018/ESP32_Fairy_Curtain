/**
 * @file    effects.cpp
 * @brief   Drawn effects (see effects.h). Each step changes at most 79 points,
 *          so it fits into one packet for the curtain.
 */
#include "effects.h"
#include "config.h"

namespace {

constexpr uint8_t FLAKES        = 14;
constexpr uint8_t TWINKLES_MAX  = 36;             // changes at most twice as many points
constexpr uint8_t BUILD_HOLD    = 8;              // steps the finished picture stays

struct Flake { int8_t x, y; };

Frame    s_base;
uint8_t  s_fx   = FX_NONE;
uint32_t s_rnd  = 1;
uint16_t s_n    = 0;                              // step number
uint16_t s_lit  = 0;                              // lit points of the motif
int8_t   s_first = 0, s_last = 0;                 // rows with something in them
Flake    s_flake[FLAKES];

uint32_t rnd(uint32_t n) {                        // xorshift, 0..n-1
  s_rnd ^= s_rnd << 13; s_rnd ^= s_rnd >> 17; s_rnd ^= s_rnd << 5;
  return s_rnd % n;
}

void twinkle(Frame& f) {
  f = s_base;
  if (!s_lit) return;
  uint16_t count = s_lit / 10;
  if (count < 3) count = 3;
  if (count > TWINKLES_MAX) count = TWINKLES_MAX;
  for (uint16_t k = 0; k < count; k++) {
    // Coloured points flash white, white ones go out for a moment
    uint16_t left = rnd(s_lit);
    for (uint16_t i = 0; i < CURTAIN_PIXELS; i++) {
      const uint8_t c = s_base.px[i];
      if (c == PX_OFF || left--) continue;
      f.px[i] = c == PX_WHITE ? PX_OFF : PX_WHITE;
      break;
    }
  }
}

void snow(Frame& f) {
  f = s_base;
  // Behind the motif; over it when the picture leaves hardly any dark points
  const bool over = CURTAIN_PIXELS - s_lit < CURTAIN_PIXELS / 4;
  for (Flake& k : s_flake) {
    if (++k.y >= CURTAIN_H) { k.y = 0; k.x = rnd(CURTAIN_W); }
    else if (rnd(4) == 0)   { k.x = (k.x + (rnd(2) ? 1 : CURTAIN_W - 1)) % CURTAIN_W; }
    if (over || f.get(k.x, k.y) == PX_OFF) f.set(k.x, k.y, PX_WHITE);
  }
}

void build(Frame& f) {
  const uint16_t rows = s_last - s_first + 1;
  const uint16_t show = s_n % (rows + BUILD_HOLD) + 1;      // rows drawn, from the top
  f = s_base;
  for (int y = s_first + show; y < CURTAIN_H; y++)
    for (int x = 0; x < CURTAIN_W; x++) f.set(x, y, PX_OFF);
}

}  // namespace

namespace Effects {

uint32_t stepMs(uint8_t b) {
  static const uint16_t MS[SPEEDS] = { FX_STEP_SLOW_MS, FX_STEP_NORMAL_MS, FX_STEP_FAST_MS };
  return MS[speed(b) < SPEEDS ? speed(b) : 1];
}

void start(const Frame& base, uint8_t b, uint32_t seed) {
  s_base = base;
  s_fx   = kind(b);
  s_rnd  = seed ? seed : 1;
  s_n    = 0;
  s_lit  = 0;
  s_first = CURTAIN_H - 1;
  s_last  = 0;
  for (uint16_t i = 0; i < CURTAIN_PIXELS; i++) {
    if (base.px[i] == PX_OFF) continue;
    const int8_t y = i / CURTAIN_W;
    s_lit++;
    if (y < s_first) s_first = y;
    if (y > s_last)  s_last  = y;
  }
  if (!s_lit) s_first = s_last = 0;
  for (Flake& k : s_flake) { k.x = rnd(CURTAIN_W); k.y = rnd(CURTAIN_H); }
}

void step(Frame& out) {
  switch (s_fx) {
    case FX_TWINKLE: twinkle(out); break;
    case FX_SNOW:    snow(out);    break;
    case FX_BUILD:   build(out);   break;
    default:         out = s_base; break;
  }
  s_n++;
}

}  // namespace Effects
