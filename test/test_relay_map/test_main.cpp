// Тесты таблицы реле на компьютере, без платы:  pio test -e native
//
// Ошибка здесь — не тот отвод мотора 220 В, поэтому все восемь комбо выписаны явно.

#include <RelayMap.h>
#include <unity.h>

#include <initializer_list>

void setUp() {}
void tearDown() {}

void test_selectors_for_every_combo() {
  const char* const expected[relaymap::kStages] = {
      // R2 R3 R4 R5
      "0001", "1001", "1101", "1111",  // 1–4 «мягко»
      "0000", "1000", "1100", "1110",  // 5–8 «сильно»
  };
  for (int combo = 1; combo <= relaymap::kStages; combo++) {
    const relaymap::Selectors s = relaymap::selectors(combo);
    const char got[] = {s.r2 ? '1' : '0', s.r3 ? '1' : '0', s.r4 ? '1' : '0', s.r5 ? '1' : '0', 0};
    TEST_ASSERT_EQUAL_STRING(expected[combo - 1], got);
  }
}

void test_permutation_is_valid() {
  const uint8_t map[] = {1, 5, 2, 6, 3, 7, 4, 8};
  TEST_ASSERT_TRUE(relaymap::valid(map));
}

void test_repeats_are_valid() {
  const uint8_t map[] = {2, 2, 3, 5, 4, 6, 7, 8};
  TEST_ASSERT_TRUE(relaymap::valid(map));
}

void test_out_of_range_is_rejected_at_any_place() {
  for (int i = 0; i < relaymap::kStages; i++) {
    for (uint8_t bad : {0, 9}) {
      uint8_t map[] = {1, 2, 3, 4, 5, 6, 7, 8};
      map[i] = bad;
      TEST_ASSERT_FALSE(relaymap::valid(map));
    }
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_selectors_for_every_combo);
  RUN_TEST(test_permutation_is_valid);
  RUN_TEST(test_repeats_are_valid);
  RUN_TEST(test_out_of_range_is_rejected_at_any_place);
  return UNITY_END();
}
