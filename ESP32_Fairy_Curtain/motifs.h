/**
 * @file    motifs.h
 * @brief   Christmas motif library (built in) and the user's own motifs
 *          (drawn in the web editor, stored in flash).
 *
 * Every motif has a number (id):
 *   0 .. builtinCount()-1          built-in motifs (pixel art in motifs.cpp,
 *                                   the last one is "PF <year>")
 *   USER_BASE .. USER_BASE+15       user motifs, one NVS blob each
 *
 * All functions are called from the Arduino loop task only (web server and
 * Station run there), so no locking is needed.
 */
#pragma once

#include <stdint.h>
#include <time.h>
#include <ArduinoJson.h>
#include "frame.h"

namespace Motifs {

  constexpr uint8_t  USER_MAX  = 16;
  constexpr uint16_t USER_BASE = 100;
  constexpr uint8_t  MOTIF_NAME_LEN  = 24;     // bytes incl. '\0' (UTF-8)

  /// Read the names of the stored user motifs. Call once in setup().
  void begin();

  uint8_t builtinCount();         // all built-in, deleted ones included
  uint8_t hiddenCount();          // built-in motifs deleted by the user
  uint8_t editedCount();          // built-in motifs edited in place
  uint8_t userCount();
  bool    isUser(uint16_t id);
  bool    exists(uint16_t id);
  bool    isEdited(uint16_t id);    // built-in motif with an edited picture
  bool    isEditable(uint16_t id);  // can be overwritten by save() (all but "PF <year>")

  /// Draw a motif. local = current time (for "PF <year>"), may be nullptr.
  /// Returns false when the motif does not exist (frame is then cleared).
  bool render(uint16_t id, Frame& f, const struct tm* local);

  /// Name of a motif (built-in: Czech or English by lang).
  bool name(uint16_t id, uint8_t lang, char* out, size_t cap);

  /// Save a motif. id = existing motif to overwrite, or -1 for a new user
  /// motif. A built-in motif is edited in place: the picture (and a name, when
  /// it differs from the original one) is stored in flash, the original stays
  /// in the firmware (resetBuiltin()). Returns the id, -1 when all USER_MAX
  /// slots are taken, -2 on a flash error, -3 when the motif cannot be edited.
  int save(int id, const char* name, const Frame& f);

  /// Throw away the edits of a built-in motif (back to the original).
  bool resetBuiltin(uint16_t id);

  /// Delete a motif. A user motif is erased; a built-in one stays in the
  /// firmware but is hidden (remembered in flash, see restoreBuiltin()).
  /// exists() is then false, so playback and cycling skip it.
  /// false = no such motif, or it is the last motif left.
  bool remove(uint16_t id);

  /// Bring back all deleted built-in motifs. Returns how many.
  uint8_t restoreBuiltin();

  /// The next existing motif after id (built-in first, then user), wraps.
  uint16_t next(uint16_t id);

  /// Which motifs the playback goes through: bit per built-in id / user slot.
  struct Selection { uint32_t builtin; uint16_t user; };
  bool selected(uint16_t id, const Selection& sel);
  void select(uint16_t id, bool on, Selection& sel);

  /// The next existing selected motif after id (built-in first, then user),
  /// wraps. Returns fallback when nothing is selected.
  uint16_t next(uint16_t id, const Selection& sel, uint16_t fallback);

  /// Position of a motif in the table of effects (Settings motifFx):
  /// built-in 0..31, own 32..47.
  uint8_t fxIndex(uint16_t id);

  /// +1 after every save / delete – lets the station redraw an edited motif.
  uint32_t version();

  /// {builtin:[{id,name,on,fx,speed,edited?,fixed?}] (not deleted),
  /// user:[{id,name,on,fx,speed}], userMax, hidden}; on = selected for the
  /// playback, fx = effect number (effects.h), speed 0..2
  void listJson(JsonObject out, uint8_t lang, const Selection& sel, const uint8_t* fx);

}  // namespace Motifs
