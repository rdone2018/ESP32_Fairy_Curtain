/**
 * @file    console.cpp
 * @brief   Serial Monitor command handler for testing.
 */
#include "console.h"
#include "config.h"
#include "debug.h"
#include "fairy_ble.h"

#include "station.h"

#if DEBUG_ENABLED && DEBUG_CONSOLE

namespace {

void printHelp() {
  DEBUG_PRINTLN(F("---------------- Commands ----------------"));
  DEBUG_PRINTLN(F(" m       screen mode: AUTO/CLOCK/PLANE/RADAR/FORECAST/ROTATE/MOTIF"));
  DEBUG_PRINTLN(F(" r       download radar now"));
  DEBUG_PRINTLN(F(" t       test picture on the curtain (15 s)"));
  DEBUG_PRINTLN(F(" c       reconnect the curtain (Bluetooth)"));
  DEBUG_PRINTLN(F(" s       scan for curtains (list in the log)"));
  DEBUG_PRINTLN(F(" n       switch to the next curtain found"));
  DEBUG_PRINTLN(F(" i       system info"));
  DEBUG_PRINTLN(F(" h       this help"));
  DEBUG_PRINTLN(F("------------------------------------------"));
}

void printInfo() {
  DEBUG_LOG("INFO", "%s %s%s", FW_NAME, FW_VERSION, FW_EDITION);
  DEBUG_LOG("INFO", "Chip %s rev %d, %lu MHz",
            ESP.getChipModel(), ESP.getChipRevision(),
            (unsigned long)ESP.getCpuFreqMHz());
  DEBUG_LOG("INFO", "Heap free %lu B (largest %lu B), PSRAM free %lu B",
            (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMaxAllocHeap(),
            (unsigned long)ESP.getFreePsram());
  FairyBle::printInfo();
  Station::printInfo();
}

bool handleModeKey(char c) {
  switch (c) {
    case 'm': Station::cycleMode();    return true;
    case 'r': Station::refreshRadar(); return true;
    case 't': Station::showTest();     return true;
    case 'c': FairyBle::reconnect();   return true;
    case 's': FairyBle::scan();        return true;
    case 'n': FairyBle::switchNext();  return true;
  }
  return false;
}

}  // namespace

namespace Console {

void begin() {
  printHelp();
}

void update() {
  int ch;
  while ((ch = Log::read()) >= 0) {             // UART connector or native USB
    const char c = (char)ch;
    if (c == '\r' || c == '\n' || c == ' ') continue;
    if (handleModeKey(c)) continue;
    switch (c) {
      case 'i': printInfo();                        break;
      case 'h': case '?': printHelp();              break;
      default:
        DEBUG_LOG("CONS", "Unknown command '%c', press h for help", c);
        break;
    }
  }
}

}  // namespace Console

#else  // console disabled – empty stubs, removed by the compiler

namespace Console {
  void begin()  {}
  void update() {}
}

#endif
