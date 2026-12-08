/**
 * @file    frame.cpp
 * @brief   Drawing helpers and fonts (see frame.h).
 */
#include "frame.h"

#include <math.h>

namespace {

// 3x5 glyphs: 5 rows, 3 bits each (bit 2 = left column), 15 bits total.
struct Glyph { char ch; uint16_t bits; };
constexpr uint16_t G(uint8_t r0, uint8_t r1, uint8_t r2, uint8_t r3, uint8_t r4) {
  return (r0 << 12) | (r1 << 9) | (r2 << 6) | (r3 << 3) | r4;
}
// Rows written in binary: 0b101 = X.X
constexpr Glyph FONT3x5[] = {
  {'0', G(0b111, 0b101, 0b101, 0b101, 0b111)},
  {'1', G(0b010, 0b110, 0b010, 0b010, 0b111)},
  {'2', G(0b111, 0b001, 0b111, 0b100, 0b111)},
  {'3', G(0b111, 0b001, 0b111, 0b001, 0b111)},
  {'4', G(0b101, 0b101, 0b111, 0b001, 0b001)},
  {'5', G(0b111, 0b100, 0b111, 0b001, 0b111)},
  {'6', G(0b111, 0b100, 0b111, 0b101, 0b111)},
  {'7', G(0b111, 0b001, 0b001, 0b010, 0b010)},
  {'8', G(0b111, 0b101, 0b111, 0b101, 0b111)},
  {'9', G(0b111, 0b101, 0b111, 0b001, 0b111)},
  {'-', G(0b000, 0b000, 0b111, 0b000, 0b000)},
  {'+', G(0b000, 0b010, 0b111, 0b010, 0b000)},
  {'*', G(0b010, 0b101, 0b010, 0b000, 0b000)},   // degree sign
  {'/', G(0b001, 0b001, 0b010, 0b100, 0b100)},
  {'A', G(0b010, 0b101, 0b111, 0b101, 0b101)},
  {'B', G(0b110, 0b101, 0b110, 0b101, 0b110)},
  {'C', G(0b011, 0b100, 0b100, 0b100, 0b011)},
  {'E', G(0b111, 0b100, 0b110, 0b100, 0b111)},
  {'F', G(0b111, 0b100, 0b110, 0b100, 0b100)},
  {'I', G(0b111, 0b010, 0b010, 0b010, 0b111)},
  {'K', G(0b101, 0b101, 0b110, 0b101, 0b101)},
  {'L', G(0b100, 0b100, 0b100, 0b100, 0b111)},
  {'N', G(0b110, 0b101, 0b101, 0b101, 0b101)},
  {'O', G(0b111, 0b101, 0b101, 0b101, 0b111)},
  {'P', G(0b110, 0b101, 0b110, 0b100, 0b100)},
  {'R', G(0b110, 0b101, 0b110, 0b101, 0b101)},
  {'S', G(0b111, 0b100, 0b111, 0b001, 0b111)},
  {'T', G(0b111, 0b010, 0b010, 0b010, 0b010)},
  {'W', G(0b101, 0b101, 0b101, 0b111, 0b101)},
};

// Narrow characters (1 px wide)
bool narrow(char ch) { return ch == '.' || ch == ':'; }

const Glyph* find(char ch) {
  for (const Glyph& g : FONT3x5) if (g.ch == ch) return &g;
  return nullptr;
}

// 3x7 digits: 7 rows of 3 bits (bit 2 = left column).
constexpr uint8_t FONT3x7[10][7] = {
  {0b111, 0b101, 0b101, 0b101, 0b101, 0b101, 0b111},   // 0
  {0b010, 0b110, 0b010, 0b010, 0b010, 0b010, 0b111},   // 1
  {0b111, 0b001, 0b001, 0b111, 0b100, 0b100, 0b111},   // 2
  {0b111, 0b001, 0b001, 0b111, 0b001, 0b001, 0b111},   // 3
  {0b101, 0b101, 0b101, 0b111, 0b001, 0b001, 0b001},   // 4
  {0b111, 0b100, 0b100, 0b111, 0b001, 0b001, 0b111},   // 5
  {0b111, 0b100, 0b100, 0b111, 0b101, 0b101, 0b111},   // 6
  {0b111, 0b001, 0b001, 0b010, 0b010, 0b010, 0b010},   // 7
  {0b111, 0b101, 0b101, 0b111, 0b101, 0b101, 0b111},   // 8
  {0b111, 0b101, 0b101, 0b111, 0b001, 0b001, 0b111},   // 9
};

}  // namespace

namespace Draw {

uint8_t fromRgb(uint8_t r8, uint8_t g8, uint8_t b8) {
  const float r = r8 / 255.0f, g = g8 / 255.0f, b = b8 / 255.0f;
  const float mx = fmaxf(r, fmaxf(g, b)), mn = fminf(r, fminf(g, b));
  const float d  = mx - mn;
  if (mx <= 0.05f) return PX_OFF;
  if (d / mx <= 0.10f) return PX_WHITE;
  float h;
  if (mx == r)      h = fmodf((g - b) / d, 6.0f);
  else if (mx == g) h = (b - r) / d + 2.0f;
  else              h = (r - g) / d + 4.0f;
  h *= 60.0f;
  if (h < 0) h += 360.0f;
  int v = (int)lroundf(h / 2.0f);
  if (v >= 180) v = 0;                         // 360° is red again
  return (uint8_t)v;
}

void fillRect(Frame& f, int x, int y, int w, int h, uint8_t c) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) f.set(i, j, c);
}

int text3x5Width(const char* s) {
  int w = 0;
  for (const char* p = s; *p; p++) {
    if (w) w += 1;                              // gap
    w += narrow(*p) ? 1 : (*p == ' ' ? 2 : 3);
  }
  return w;
}

int text3x5(Frame& f, int x, int y, const char* s, uint8_t c) {
  const int x0 = x;
  bool first = true;
  for (const char* p = s; *p; p++) {
    if (!first) x += 1;
    first = false;
    const char ch = *p;
    if (ch == '.') { f.set(x, y + 4, c); x += 1; continue; }
    if (ch == ':') { f.set(x, y + 1, c); f.set(x, y + 3, c); x += 1; continue; }
    if (ch == ' ') { x += 2; continue; }
    const Glyph* g = find(ch);
    if (g) {
      for (int row = 0; row < 5; row++) {
        const uint8_t bits = (g->bits >> ((4 - row) * 3)) & 0x7;
        for (int col = 0; col < 3; col++)
          if (bits & (0x4 >> col)) f.set(x + col, y + row, c);
      }
    }
    x += 3;
  }
  return x - x0;
}

void digit3x7(Frame& f, int x, int y, char d, uint8_t c) {
  if (d < '0' || d > '9') {                    // unknown -> dash
    fillRect(f, x, y + 3, 3, 1, c);
    return;
  }
  const uint8_t* rows = FONT3x7[d - '0'];
  for (int row = 0; row < 7; row++)
    for (int col = 0; col < 3; col++)
      if (rows[row] & (0x4 >> col)) f.set(x + col, y + row, c);
}

void transform(const Frame& in, Frame& out, uint16_t rot, bool flipH, bool flipV) {
  const int turns = (rot / 90) % 4;
  out.clear();
  for (int i = 0; i < CURTAIN_PIXELS; i++) {
    int x = i % CURTAIN_W, y = i / CURTAIN_W;
    for (int t = 0; t < turns; t++) {          // clockwise (square 20x20)
      const int nx = CURTAIN_W - 1 - y;
      y = x;
      x = nx;
    }
    if (flipH) x = CURTAIN_W - 1 - x;
    if (flipV) y = CURTAIN_H - 1 - y;
    out.px[y * CURTAIN_W + x] = in.px[i];
  }
}

}  // namespace Draw
