#include "RelayMap.h"

namespace relaymap {

bool valid(const uint8_t combo[kStages]) {
  for (int i = 0; i < kStages; i++) {
    if (combo[i] < 1 || combo[i] > kStages) return false;
  }
  return true;
}

Selectors selectors(int combo) {
  const int tap = (combo - 1) % 4 + 1;  // отвод мотора 1..4
  const bool soft = combo <= 4;
  return {tap >= 2, tap >= 3, tap >= 4, soft};
}

}  // namespace relaymap
