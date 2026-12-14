#include "state.h"

AppState S;
portMUX_TYPE gMux = portMUX_INITIALIZER_UNLOCKED;

bool clockNow(const AppState& s, uint32_t nowMs, uint8_t& h, uint8_t& m, uint8_t& sec) {
  if (!s.clock.valid) return false;
  uint32_t t = (s.clock.baseSecs + (nowMs - s.clock.baseMs) / 1000) % 86400UL;
  h = t / 3600;
  m = (t % 3600) / 60;
  sec = t % 60;
  return true;
}
