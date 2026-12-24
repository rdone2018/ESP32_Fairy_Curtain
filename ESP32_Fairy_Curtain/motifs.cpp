/**
 * @file    motifs.cpp
 * @brief   Christmas motif library and user motifs (see motifs.h).
 *
 * Built-in motifs are 20 x 20 pixel art, one character per point:
 *   .  off       W white     R red       O orange    Y yellow
 *   L  lime      G green     T cyan      B blue      V violet    P pink
 *
 * User motifs: NVS namespace "fcmotifs", key "m<slot>", one blob of
 * sizeof(Stored) bytes per motif (name + 400 colour bytes, row by row).
 * 16 motifs take about 7 kB of the 20 kB NVS partition.
 * Deleted built-in motifs: key "hidden", one bit per built-in id (the pixel
 * art stays in the firmware, so they can be restored).
 * Edited built-in motifs: key "b<id>", the same blob as a user motif (name
 * "" = the original, translated name). Deleting the key = the original again.
 */
#include "motifs.h"
#include "effects.h"
#include "config.h"
#include "debug.h"

#include <Arduino.h>
#include <Preferences.h>
#include <string.h>
#include <stdio.h>

namespace {

struct Builtin {
  const char* cs;
  const char* en;
  const char* rows[CURTAIN_H];
};

// Pixel art (tuned on rendered previews). Keep each row exactly 20 chars.
const Builtin BUILTIN[] = {
  { "Stromeček", "Christmas tree", {
    ".........YY.........",
    "........YYYY........",
    ".........YY.........",
    ".........GG.........",
    "........GGGG........",
    ".......GGRGGG.......",
    "......GGGGGGGG......",
    ".......GGGGBG.......",
    "......GGYGGGGG......",
    ".....GGGGGGRGGG.....",
    "....GGGGGGGGGGGG....",
    "......GGGGGGGG......",
    ".....GGBGGGGGYGG....",
    "....GGGGGGRGGGGGG...",
    "...GGRGGGGGGGGBGGG..",
    "..GGGGGGGGGGGGGGGGG.",
    ".........OO.........",
    ".........OO.........",
    "........OOOO........",
    "....................",
  }},
  { "Hvězda", "Star", {
    "....................",
    ".........YY.........",
    ".........YY.........",
    "........YYYY........",
    "........YYYY........",
    ".......YYYYYY.......",
    "YYYYYYYYYYYYYYYYYYYY",
    ".YYYYYYYYYYYYYYYYYY.",
    "...YYYYYYYYYYYYYY...",
    ".....YYYYYYYYYY.....",
    "......YYYYYYYY......",
    "......YYYYYYYY......",
    ".....YYYYYYYYYY.....",
    ".....YYYYYYYYYY.....",
    "....YYYYY..YYYYY....",
    "....YYYY....YYYY....",
    "...YYYY......YYYY...",
    "...YY..........YY...",
    "..Y..............Y..",
    "....................",
  }},
  { "Kometa", "Comet", {
    "....................",
    "..............Y.....",
    ".............YYY....",
    "...........YYYYYYY..",
    "............YYYYY...",
    "............YY.YY...",
    "...........YO.......",
    "..........YO........",
    ".........OO.........",
    "........OO..W.......",
    ".......OY...........",
    "......OO.....W......",
    ".....OY.............",
    "....OO..W...........",
    "...OO...............",
    "..OY........W.......",
    ".OO.................",
    "OO....W.............",
    "O...................",
    "....................",
  }},
  { "Sněhová vločka", "Snowflake", {
    "....................",
    ".........WW.........",
    ".......W.WW.W.......",
    "........WWWW........",
    "..W......WW......W..",
    "...W.....WW.....W...",
    "..W.W....WW....W.W..",
    ".....W...WW...W.....",
    "......W..TT..W......",
    "..........TT........",
    ".WWWWWWWWTTTTWWWWWW.",
    "..........TT........",
    "......W..TT..W......",
    ".....W...WW...W.....",
    "..W.W....WW....W.W..",
    "...W.....WW.....W...",
    "..W......WW......W..",
    "........WWWW........",
    ".......W.WW.W.......",
    ".........WW.........",
  }},
  { "Sněhulák", "Snowman", {
    ".......BBBBBB.......",
    ".......BBBBBB.......",
    ".....BBBBBBBBBB.....",
    "......WWWWWWWW......",
    ".....WW.WWWW.WW.....",
    ".....WWWWOOWWWWW....",
    ".....WWWWWOOOWWW....",
    "......WW.W.W.WW.....",
    ".......WWWWWWW......",
    "......RRRRRRRRR.....",
    ".....WWWWWWWRRWW....",
    "....WWWWWWWWRRWWW...",
    "...WWWWWW.WWWWWWWW..",
    "...WWWWWWWWWWWWWWW..",
    "...WWWWWW.WWWWWWWW..",
    "...WWWWWWWWWWWWWWW..",
    "...WWWWWW.WWWWWWWW..",
    "....WWWWWWWWWWWWW...",
    ".....WWWWWWWWWWW....",
    "....................",
  }},
  { "Zvonek", "Bell", {
    "....................",
    "......RR....RR......",
    ".....RRRR..RRRR.....",
    "......RRRRRRRR......",
    "........RRRR........",
    ".........YY.........",
    "........YYYY........",
    ".......YYYYYY.......",
    "......YYYYYYYY......",
    "......YYYYYYYY......",
    "......YYYYYYYY......",
    ".....YYYYYYYYYY.....",
    ".....YYYYYYYYYY.....",
    "....YYYYYYYYYYYY....",
    "....YYYYYYYYYYYY....",
    "...YYYYYYYYYYYYYY...",
    "..YYYYYYYYYYYYYYYY..",
    "..YYYYYYYYYYYYYYYY..",
    ".........OO.........",
    "........OOOO........",
  }},
  { "Adventní věnec", "Advent wreath", {
    "....................",
    "..Y....Y....Y....Y..",
    "..O....O....O....O..",
    ".YOY..YOY..YOY..YOY.",
    "..Y....Y....Y....Y..",
    "..W....W....W....W..",
    ".VVV..VVV..PPP..VVV.",
    ".VVV..VVV..PPP..VVV.",
    ".VVV..VVV..PPP..VVV.",
    ".VVV..VVV..PPP..VVV.",
    ".VVV..VVV..PPP..VVV.",
    ".VVV..VVV..PPP..VVV.",
    "GGGGGGGGGGGGGGGGGGGG",
    "GGRGGGGGGRGGGGGGGRGG",
    "GGGGGRGGGGGGGRGGGGGG",
    ".GGGGGGGGGGGGGGGGGG.",
    "..GGGGGGGGGGGGGGGG..",
    "....................",
    "....................",
    "....................",
  }},
  { "Dárek", "Gift", {
    "....................",
    "......YY....YY......",
    ".....Y..Y..Y..Y.....",
    ".....Y...YY...Y.....",
    "......YY.YY.YY......",
    "........YYYY........",
    "..RRRRRRRYYRRRRRRR..",
    "..RRRRRRRYYRRRRRRR..",
    "..YYYYYYYYYYYYYYYY..",
    "..RRRRRRRYYRRRRRRR..",
    "...RRRRRRYYRRRRRR...",
    "...RRRRRRYYRRRRRR...",
    "...RRRRRRYYRRRRRR...",
    "...RRRRRRYYRRRRRR...",
    "...RRRRRRYYRRRRRR...",
    "...RRRRRRYYRRRRRR...",
    "...RRRRRRYYRRRRRR...",
    "...RRRRRRYYRRRRRR...",
    "...RRRRRRYYRRRRRR...",
    "....................",
  }},
  { "Cukrová hůlka", "Candy cane", {
    "....................",
    "........RRWWR.......",
    "......WRRWWRRWW.....",
    ".....RW......RRW....",
    ".....RW.......WR....",
    ".....WR.......WR....",
    ".....W........RW....",
    "..............RW....",
    "..............WR....",
    "..............WR....",
    ".............RRW....",
    ".............RW.....",
    ".............WW.....",
    ".............WR.....",
    ".............RR.....",
    ".............RW.....",
    ".............WW.....",
    ".............WR.....",
    ".............RR.....",
    "....................",
  }},
  { "Baňka", "Bauble", {
    ".........YY.........",
    "........Y..Y........",
    ".........YY.........",
    "........OOOO........",
    "........OOOO........",
    "......RRRRRRRR......",
    ".....RRWWRRRRRR.....",
    "....RRWWRRRRRRRR....",
    "...RRWRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRR...",
    "..YYYYYYYYYYYYYYYY..",
    "..RRYRRYRRYRRYRRYR..",
    "..YYYYYYYYYYYYYYYY..",
    "...RRRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRR...",
    "....RRRRRRRRRRRR....",
    ".....RRRRRRRRRR.....",
    "......RRRRRRRR......",
    "........RRRR........",
    "....................",
  }},
  { "Perníček", "Gingerbread man", {
    "........OOOO........",
    ".......OOOOOO.......",
    "......OOWOOWOO......",
    "......OOOOOOOO......",
    "......OOWWWWOO......",
    ".......OOOOOO.......",
    "..OOOOOOOOOOOOOOOO..",
    ".OOOWOOOOROOOOOWOOO.",
    ".OOOWOOOOOOOOOOWOOO.",
    "..OO...OOROOO...OO..",
    ".......OOOOOO.......",
    ".......OOOROO.......",
    "......OOOOOOOO......",
    "......OOOOOOOO......",
    ".....OOOO..OOOO.....",
    "....OOOO....OOOO....",
    "...OWOO......OOWO...",
    "...OWO........OWO...",
    "...OOO........OOO...",
    "....................",
  }},
  { "Cesmína", "Holly", {
    "....................",
    "....................",
    "..G..............G..",
    ".GGG............GGG.",
    ".GGGG..........GGGG.",
    "..GGGG........GGGG..",
    ".GGGGGG......GGGGGG.",
    "..GGGGGG....GGGGGG..",
    "...GGGGGG..GGGGGG...",
    "....GGGGGGGGGGGG....",
    ".....GGGGGGGGGG.....",
    ".....RRR....RRR.....",
    ".....RWR....RWR.....",
    ".....RRR....RRR.....",
    "........RRRR........",
    "........RWRR........",
    "........RRRR........",
    "....................",
    "....................",
    "....................",
  }},
  { "Santova čepice", "Santa hat", {
    "....................",
    "..............WW....",
    ".............WWWW...",
    ".............WWWW...",
    "............RRWW....",
    "..........RRRR......",
    ".........RRRRR......",
    "........RRRRRR......",
    ".......RRRRRRR......",
    "......RRRRRRRRR.....",
    ".....RRRRRRRRRR.....",
    ".....RRRRRRRRRRR....",
    "....RRRRRRRRRRRR....",
    "....RRRRRRRRRRRRR...",
    "...RRRRRRRRRRRRRR...",
    "..WWWWWWWWWWWWWWWW..",
    "..WWWWWWWWWWWWWWWW..",
    "..WWWWWWWWWWWWWWWW..",
    "....................",
    "....................",
  }},
  { "Kapr", "Carp", {
    "....................",
    "....................",
    "........OO..........",
    ".......OOOO.........",
    "......YYYYYYO.......",
    "....YYYYYYYYYYY..OO.",
    "...YYYOYYOYYOYYYOOO.",
    "..YYWYYYYYYYYYYYYOO.",
    ".YYYYYOYYOYYOYYYOOO.",
    ".OYYYYYYYYYYYYYYYOO.",
    "..YYYYOYYOYYOYYYOOO.",
    "...YYYYYYYYYYYYYOOO.",
    "....YYYYYYYYYYY..OO.",
    "......OYYYYYO.......",
    ".......OO.OO........",
    "....................",
    "....................",
    "....TT..TT....TT....",
    "..TT..TT..TTTT..TT..",
    "....................",
  }},
};
constexpr uint8_t ART_COUNT = sizeof(BUILTIN) / sizeof(BUILTIN[0]);
// The last built-in motif is drawn in code: "PF" + the coming year.
constexpr uint8_t PF_ID       = ART_COUNT;
constexpr uint8_t BUILTIN_ALL = ART_COUNT + 1;

constexpr const char* NVS_NS = "fcmotifs";
constexpr uint8_t STORED_VER = 1;

struct Stored {
  uint8_t ver;
  char    name[Motifs::MOTIF_NAME_LEN];
  uint8_t px[CURTAIN_PIXELS];
};

constexpr const char* NVS_HIDDEN = "hidden";   // built-in motifs deleted by the user

char     s_names[Motifs::USER_MAX][Motifs::MOTIF_NAME_LEN];
char     s_bnames[ART_COUNT][Motifs::MOTIF_NAME_LEN];   // edited built-in: own name ("" = original)
uint16_t s_used    = 0;           // bit per slot
uint32_t s_hidden  = 0;           // bit per built-in motif (the firmware keeps them, just not shown)
uint32_t s_edited  = 0;           // bit per built-in motif with an edited picture in NVS ("b<id>")
uint32_t s_version = 1;

static_assert(BUILTIN_ALL <= 32, "hidden mask holds 32 built-in motifs");

bool saveHidden() {
  Preferences p;
  p.begin(NVS_NS, false);
  const bool ok = p.putUInt(NVS_HIDDEN, s_hidden) == sizeof(uint32_t);
  p.end();
  if (!ok) DEBUG_LOG("MOTIF", "Saving the hidden built-in motifs failed (flash full?)");
  return ok;
}

void key(uint8_t slot, char* out) { snprintf(out, 6, "m%u", slot); }
void bkey(uint8_t id, char* out)  { snprintf(out, 6, "b%u", id); }   // edited built-in motif

uint8_t charColor(char c) {
  switch (c) {
    case 'W': return PX_WHITE;
    case 'R': return PX_RED;
    case 'O': return PX_ORANGE;
    case 'Y': return PX_YELLOW;
    case 'L': return 45;
    case 'G': return PX_GREEN;
    case 'T': return PX_CYAN;
    case 'B': return PX_BLUE;
    case 'V': return PX_PURPLE;
    case 'P': return PX_PINK;
    default:  return PX_OFF;
  }
}

void drawPf(Frame& f, const struct tm* t) {
  f.clear();
  // "PF" in the 3x5 font, doubled to 6x10 points per letter
  Frame small;
  small.clear();
  Draw::text3x5(small, 0, 0, "PF", PX_RED);
  for (int y = 0; y < 5; y++)
    for (int x = 0; x < 7; x++)
      if (small.get(x, y) != PX_OFF) Draw::fillRect(f, 3 + x * 2, 1 + y * 2, 2, 2, PX_RED);
  if (t) {
    // In December wish for the coming year, otherwise for the current one
    char year[6];
    snprintf(year, sizeof(year), "%d", t->tm_year + 1900 + (t->tm_mon == 11 ? 1 : 0));
    const int w = Draw::text3x5Width(year);
    Draw::text3x5(f, (CURTAIN_W - w + 1) / 2, 13, year, PX_YELLOW);
  }
  static const int8_t SNOW[][2] = {{0, 0}, {18, 1}, {1, 11}, {19, 10}, {0, 19}, {18, 19}, {9, 11}};
  for (auto& p : SNOW) f.set(p[0], p[1], PX_WHITE);
}

int slotOf(uint16_t id) {
  if (id < Motifs::USER_BASE || id >= Motifs::USER_BASE + Motifs::USER_MAX) return -1;
  return id - Motifs::USER_BASE;
}

bool readKey(const char* k, Stored& s) {
  Preferences p;
  p.begin(NVS_NS, true);
  const bool ok = p.getBytesLength(k) == sizeof(Stored) &&
                  p.getBytes(k, &s, sizeof(Stored)) == sizeof(Stored) &&
                  s.ver == STORED_VER;
  p.end();
  if (ok) s.name[Motifs::MOTIF_NAME_LEN - 1] = '\0';
  return ok;
}

bool readSlot(uint8_t slot, Stored& s) {
  char k[6];
  key(slot, k);
  return readKey(k, s);
}

bool writeKey(const char* k, const Stored& s) {
  Preferences p;
  p.begin(NVS_NS, false);
  const size_t written = p.putBytes(k, &s, sizeof(s));
  p.end();
  return written == sizeof(s);
}

}  // namespace

namespace Motifs {

void begin() {
  s_used = 0;
  static Stored s;                  // 425 B, keep it off the stack
  for (uint8_t i = 0; i < USER_MAX; i++) {
    if (readSlot(i, s)) {
      s_used |= (1u << i);
      memcpy(s_names[i], s.name, MOTIF_NAME_LEN);
    }
  }
  s_edited = 0;
  for (uint8_t i = 0; i < ART_COUNT; i++) {
    char k[6];
    bkey(i, k);
    if (readKey(k, s)) {
      s_edited |= (1u << i);
      memcpy(s_bnames[i], s.name, MOTIF_NAME_LEN);
    }
  }
  Preferences p;
  p.begin(NVS_NS, true);
  s_hidden = p.getUInt(NVS_HIDDEN, 0) & ((1ull << BUILTIN_ALL) - 1);
  p.end();
  DEBUG_LOG("MOTIF", "%u built-in (%u edited, %u deleted), %u own motifs",
            BUILTIN_ALL, editedCount(), hiddenCount(), userCount());
}

uint8_t editedCount() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < ART_COUNT; i++) if (s_edited & (1u << i)) n++;
  return n;
}

bool isEdited(uint16_t id)   { return id < ART_COUNT && (s_edited & (1u << id)); }
bool isEditable(uint16_t id) { return exists(id) && id != PF_ID; }

uint8_t builtinCount() { return BUILTIN_ALL; }

uint8_t userCount() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < USER_MAX; i++) if (s_used & (1u << i)) n++;
  return n;
}

uint8_t hiddenCount() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < BUILTIN_ALL; i++) if (s_hidden & (1u << i)) n++;
  return n;
}

bool isUser(uint16_t id) { return slotOf(id) >= 0; }

bool exists(uint16_t id) {
  if (id < BUILTIN_ALL) return !(s_hidden & (1u << id));
  const int slot = slotOf(id);
  return slot >= 0 && (s_used & (1u << slot));
}

bool render(uint16_t id, Frame& f, const struct tm* local) {
  static Stored s;
  if (id < ART_COUNT) {
    char k[6];
    bkey(id, k);
    if ((s_edited & (1u << id)) && readKey(k, s)) {  // edited in the web editor
      memcpy(f.px, s.px, CURTAIN_PIXELS);
      for (int i = 0; i < CURTAIN_PIXELS; i++) if (!Draw::validColor(f.px[i])) f.px[i] = PX_OFF;
      return true;
    }
    for (int y = 0; y < CURTAIN_H; y++) {
      const char* row = BUILTIN[id].rows[y];
      for (int x = 0; x < CURTAIN_W; x++) f.px[y * CURTAIN_W + x] = charColor(row[x]);
    }
    return true;
  }
  if (id == PF_ID) { drawPf(f, local); return true; }
  const int slot = slotOf(id);
  if (slot < 0 || !(s_used & (1u << slot)) || !readSlot(slot, s)) { f.clear(); return false; }
  memcpy(f.px, s.px, CURTAIN_PIXELS);
  for (int i = 0; i < CURTAIN_PIXELS; i++) if (!Draw::validColor(f.px[i])) f.px[i] = PX_OFF;
  return true;
}

bool name(uint16_t id, uint8_t lang, char* out, size_t cap) {
  if (id < ART_COUNT) {
    const bool own = (s_edited & (1u << id)) && s_bnames[id][0];   // renamed in the editor
    snprintf(out, cap, "%s", own ? s_bnames[id] : lang == LANG_EN ? BUILTIN[id].en : BUILTIN[id].cs);
    return true;
  }
  if (id == PF_ID)    { snprintf(out, cap, "PF"); return true; }
  const int slot = slotOf(id);
  if (slot < 0 || !(s_used & (1u << slot))) return false;
  snprintf(out, cap, "%s", s_names[slot]);
  return true;
}

int save(int id, const char* nm, const Frame& f) {
  // Built-in motif edited in place: own NVS key, the firmware art stays as the original
  const bool builtin = id >= 0 && id < BUILTIN_ALL;
  if (builtin && !isEditable(id)) return -3;        // PF (drawn in code) or deleted
  int slot = (id >= 0 && !builtin) ? slotOf(id) : -1;
  if (id >= 0 && !builtin && slot < 0) return -3;   // no such motif
  if (!builtin && slot < 0) {
    for (uint8_t i = 0; i < USER_MAX; i++) if (!(s_used & (1u << i))) { slot = i; break; }
    if (slot < 0) return -1;                          // full
  }
  static Stored s;
  memset(&s, 0, sizeof(s));
  s.ver = STORED_VER;
  if (builtin) {
    // The original name (either language) is not stored, so it stays translated
    const bool original = !nm || !nm[0] || !strcmp(nm, BUILTIN[id].cs) || !strcmp(nm, BUILTIN[id].en);
    snprintf(s.name, sizeof(s.name), "%s", original ? "" : nm);
  } else {
    snprintf(s.name, sizeof(s.name), "%s", (nm && nm[0]) ? nm : "Motiv");
  }
  // Do not cut a UTF-8 character in half at the end of the name
  size_t n = strlen(s.name);
  while (n && (s.name[n - 1] & 0xC0) == 0x80) n--;
  if (n && (s.name[n - 1] & 0x80)) {
    const uint8_t lead = s.name[n - 1];
    const size_t need = (lead & 0xE0) == 0xC0 ? 2 : (lead & 0xF0) == 0xE0 ? 3 : 4;
    if (strlen(s.name) - (n - 1) < need) s.name[n - 1] = '\0';
  }
  for (int i = 0; i < CURTAIN_PIXELS; i++) s.px[i] = Draw::validColor(f.px[i]) ? f.px[i] : PX_OFF;

  char k[6];
  if (builtin) bkey(id, k); else key(slot, k);
  if (!writeKey(k, s)) {
    DEBUG_LOG("MOTIF", "Save as %s failed (flash full?)", k);
    return -2;
  }
  if (builtin) {
    s_edited |= (1u << id);
    memcpy(s_bnames[id], s.name, MOTIF_NAME_LEN);
    s_version++;
    DEBUG_LOG("MOTIF", "Built-in %u (%s) edited", id, BUILTIN[id].en);
    return id;
  }
  s_used |= (1u << slot);
  memcpy(s_names[slot], s.name, MOTIF_NAME_LEN);
  s_version++;
  DEBUG_LOG("MOTIF", "Saved \"%s\" as %u", s.name, USER_BASE + slot);
  return USER_BASE + slot;
}

bool remove(uint16_t id) {
  if (!exists(id)) return false;
  if (BUILTIN_ALL - hiddenCount() + userCount() <= 1) {
    DEBUG_LOG("MOTIF", "Not deleting %u – it is the last motif", id);
    return false;
  }
  if (id < BUILTIN_ALL) {                           // built-in: only hidden
    s_hidden |= (1u << id);
    saveHidden();
    s_version++;
    DEBUG_LOG("MOTIF", "Deleted built-in %u (%s)", id, id < ART_COUNT ? BUILTIN[id].en : "PF");
    return true;
  }
  const int slot = slotOf(id);
  if (slot < 0) return false;
  char k[6];
  key(slot, k);
  Preferences p;
  p.begin(NVS_NS, false);
  p.remove(k);
  p.end();
  s_used &= ~(1u << slot);
  s_version++;
  DEBUG_LOG("MOTIF", "Deleted %u", id);
  return true;
}

uint16_t next(uint16_t id) {
  // Order: built-in 0..BUILTIN_ALL-1, then the used user slots
  for (int step = 0; step < BUILTIN_ALL + USER_MAX + 1; step++) {
    if (id < BUILTIN_ALL - 1)            id++;
    else if (id == BUILTIN_ALL - 1)      id = USER_BASE;
    else if (id < USER_BASE + USER_MAX - 1 && id >= USER_BASE) id++;
    else                                  id = 0;
    if (exists(id)) return id;
  }
  return 0;
}

bool resetBuiltin(uint16_t id) {
  if (!isEdited(id)) return false;
  char k[6];
  bkey(id, k);
  Preferences p;
  p.begin(NVS_NS, false);
  p.remove(k);
  p.end();
  s_edited &= ~(1u << id);
  s_bnames[id][0] = '\0';
  s_version++;
  DEBUG_LOG("MOTIF", "Built-in %u (%s) back to the original", id, BUILTIN[id].en);
  return true;
}

uint8_t restoreBuiltin() {
  const uint8_t n = hiddenCount();
  if (!n) return 0;
  s_hidden = 0;
  saveHidden();
  s_version++;
  DEBUG_LOG("MOTIF", "%u deleted built-in motifs restored", n);
  return n;
}

bool selected(uint16_t id, const Selection& sel) {
  const int slot = slotOf(id);
  if (slot >= 0) return sel.user & (1u << slot);
  return id < BUILTIN_ALL && (sel.builtin & (1u << id));
}

void select(uint16_t id, bool on, Selection& sel) {
  const int slot = slotOf(id);
  if (slot >= 0) {
    if (on) sel.user |= (1u << slot); else sel.user &= ~(1u << slot);
  } else if (id < BUILTIN_ALL) {
    if (on) sel.builtin |= (1u << id); else sel.builtin &= ~(1u << id);
  }
}

uint16_t next(uint16_t id, const Selection& sel, uint16_t fallback) {
  for (int step = 0; step < BUILTIN_ALL + USER_MAX + 1; step++) {
    id = next(id);
    if (selected(id, sel)) return id;
  }
  return exists(fallback) ? fallback : next(fallback);
}

uint8_t fxIndex(uint16_t id) {
  const int slot = slotOf(id);
  return slot >= 0 ? 32 + slot : id & 31;
}

uint32_t version() { return s_version; }

void listJson(JsonObject o, uint8_t lang, const Selection& sel, const uint8_t* fx) {
  auto effect = [&](JsonObject m, uint16_t id) {
    m["on"]    = selected(id, sel);
    m["fx"]    = Effects::kind(fx[fxIndex(id)]);
    m["speed"] = Effects::speed(fx[fxIndex(id)]);
  };
  char nm[MOTIF_NAME_LEN + 8];
  JsonArray b = o["builtin"].to<JsonArray>();
  for (uint8_t i = 0; i < BUILTIN_ALL; i++) {
    if (s_hidden & (1u << i)) continue;
    JsonObject m = b.add<JsonObject>();
    m["id"] = i;
    name(i, lang, nm, sizeof(nm));
    m["name"] = (const char*)nm;                    // copied (pointer to a local buffer)
    if (i == PF_ID)  m["fixed"]  = true;           // drawn in code, cannot be edited
    if (isEdited(i)) m["edited"] = true;
    effect(m, i);
  }
  JsonArray u = o["user"].to<JsonArray>();
  for (uint8_t i = 0; i < USER_MAX; i++) {
    if (!(s_used & (1u << i))) continue;
    JsonObject m = u.add<JsonObject>();
    m["id"] = USER_BASE + i;
    m["name"] = (const char*)s_names[i];
    effect(m, USER_BASE + i);
  }
  o["userMax"] = USER_MAX;
  o["hidden"]  = hiddenCount();
}

}  // namespace Motifs
