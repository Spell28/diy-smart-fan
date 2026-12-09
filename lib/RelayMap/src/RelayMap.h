#pragma once
// Проверка таблицы «ступень → комбо» и какие реле выбора включает каждое комбо.
// Что такое комбо, описано в src/fan/relays.h. Без Arduino и железа, тесты на
// компьютере: `pio test -e native` (test/test_relay_map).

#include <stdint.h>

namespace relaymap {

constexpr int kStages = 8;  // ступеней и комбо поровну

// Реле выбора (true — включено). R1 сюда не входит: он только подаёт и снимает ток.
struct Selectors {
  bool r2, r3, r4, r5;
};

// 8 чисел 1..8, повторы разрешены (зачем — в src/fan/relays.h).
bool valid(const uint8_t combo[kStages]);

Selectors selectors(int combo);  // combo 1..8

}  // namespace relaymap
