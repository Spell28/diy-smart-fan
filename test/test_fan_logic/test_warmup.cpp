// Разминка: слабый ветер, пока не разогрелся.

#include <unity.h>

#include <utility>

#include "sim.h"

// Ещё не разогрелся: разминка включена, ремень надет.
Sim coldRider(int hr) {
  Sim s;
  s.fan.settings.warmHr = 120;
  s.wearStrap(hr);
  return s;
}

void test_warmup_until_hr() {
  Sim s = coldRider(100);
  TEST_ASSERT_EQUAL(2, s.run(150, 60));
  TEST_ASSERT_EQUAL_STRING("разминка", s.fan.reason());
  s.hr = 120;
  TEST_ASSERT_EQUAL(4, s.run(150, 6));  // снизу ступень 5 — от 152 Вт
}

void test_warmup_until_5_minutes() {
  Sim s = coldRider(100);
  TEST_ASSERT_EQUAL(2, s.run(150, 299));
  TEST_ASSERT_EQUAL(4, s.run(150, 7));
}

void test_no_warmup_without_strap() {
  Sim s = coldRider(100);
  s.hrOn = false;
  TEST_ASSERT_EQUAL(5, s.run(150, 10));
  s.hrOn = true;  // ремень подключился позже
  TEST_ASSERT_EQUAL(5, s.run(150, 60));
}

void test_warmup_lifts_when_strap_lost() {
  Sim s = coldRider(100);
  s.run(150, 20);
  s.hrOn = false;
  TEST_ASSERT_EQUAL(2, s.run(150, 14));
  TEST_ASSERT_EQUAL(4, s.run(150, 10));
}

void test_warmup_repeats_only_after_long_rest() {
  for (auto [rest, stage] : {std::pair{890, 5}, std::pair{902, 2}}) {
    Sim s = coldRider(130);
    s.run(150, 400);
    s.hr = 90;
    s.run(0, rest);
    TEST_ASSERT_EQUAL(stage, s.run(150, 10));
  }
}

// Пульс подскочил или ступень выбрали руками ещё до педалей — это не тренировка.
void test_nothing_before_first_pedals_cancels_warmup() {
  Sim s = coldRider(125);
  s.run(0, 5);
  s.hr = 80;
  s.run(0, 60);
  TEST_ASSERT_EQUAL(2, s.run(150, 20));

  s = coldRider(80);
  s.fan.setMode(FanMode::Manual, 5);
  s.run(0, 60);
  s.fan.setMode(FanMode::Auto);
  s.run(0, 5);
  TEST_ASSERT_EQUAL(2, s.run(150, 20));
}

void test_warmup_counts_in_manual_mode() {
  Sim s = coldRider(100);
  s.fan.setMode(FanMode::Manual, 2);
  s.run(150, 301);
  s.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(5, s.run(150, 1));
}

void test_heart_stage_beats_warmup() {
  Sim s = coldRider(170);
  s.fan.settings.warmHr = 200;
  TEST_ASSERT_EQUAL(8, s.run(150, 8));
}

// «Сильнее» на разминке прибавляет ступень, но саму разминку не отменяет.
void test_boost_works_in_warmup() {
  // Старые ватты и пульс, которые плата помнит после обрыва, следующую разминку не отменяют.
  Sim stale = coldRider(130);
  stale.run(150, 400);
  stale.hrOn = false;
  stale.run(150, 1000, false);
  stale.wearStrap(90);
  TEST_ASSERT_EQUAL(2, stale.run(150, 20));

  Sim s = coldRider(100);
  s.run(150, 20);
  s.fan.setMode(FanMode::Auto, 0, 1);
  TEST_ASSERT_EQUAL(3, s.run(150, 1));
  TEST_ASSERT_EQUAL(3, s.run(150, 30));
  TEST_ASSERT_EQUAL_STRING("разминка", s.fan.reason());
}

void runWarmupTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_warmup_until_hr);
  RUN_TEST(test_warmup_until_5_minutes);
  RUN_TEST(test_no_warmup_without_strap);
  RUN_TEST(test_warmup_lifts_when_strap_lost);
  RUN_TEST(test_warmup_repeats_only_after_long_rest);
  RUN_TEST(test_nothing_before_first_pedals_cancels_warmup);
  RUN_TEST(test_warmup_counts_in_manual_mode);
  RUN_TEST(test_heart_stage_beats_warmup);
  RUN_TEST(test_boost_works_in_warmup);
}
