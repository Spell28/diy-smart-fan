// Обдув после финиша.

#include <unity.h>

#include "sim.h"

// Едем 150 Вт с пульсом 140, остывание включено.
Sim hotRider() {
  Sim s;
  s.fan.settings.coolHr = 110;
  s.wearStrap(140);
  s.run(150, 10);
  return s;
}

void test_cooling_holds_until_hr_drops() {
  Sim s = hotRider();
  TEST_ASSERT_EQUAL(2, s.run(0, 60));
  TEST_ASSERT_EQUAL(2, s.run(0, 60));
  TEST_ASSERT_EQUAL_STRING("остываете", s.fan.reason());
  s.hr = 109;
  TEST_ASSERT_EQUAL(0, s.run(0, 1));
  s.hr = 140;
  TEST_ASSERT_EQUAL(0, s.run(0, 5));
}

void test_cooling_ends_after_5_minutes() {
  Sim s = hotRider();
  TEST_ASSERT_EQUAL(2, s.run(0, 299));
  TEST_ASSERT_EQUAL(0, s.run(0, 2));
}

void test_cooling_ends_after_5_minutes_without_trainer() {
  Sim s = hotRider();
  s.run(0, 120);
  TEST_ASSERT_EQUAL(2, s.run(0, 170, false));
  TEST_ASSERT_EQUAL(0, s.run(0, 15, false));

  // Станок пропадал ещё до остывания: время обрыва тоже входит в 5 минут.
  Sim returned = hotRider();
  returned.run(0, 60);
  returned.run(0, 200, false);
  TEST_ASSERT_TRUE(returned.run(0, 35) > 0);
  TEST_ASSERT_EQUAL(0, returned.run(0, 10));
}

void test_cooling_ends_without_strap() {
  Sim s = hotRider();
  s.run(0, 120);
  s.hrOn = false;
  TEST_ASSERT_EQUAL(2, s.run(0, 14));
  TEST_ASSERT_EQUAL(0, s.run(0, 2));
}

void test_cooling_replaces_stage8_after_stop() {
  Sim s = hotRider();
  s.hr = 170;
  TEST_ASSERT_EQUAL(8, s.run(0, 80));
  TEST_ASSERT_EQUAL(2, s.run(0, 11));  // сразу, без задержки понижения
}

void test_cooling_ignores_down_delay() {
  Sim slow = hotRider();
  slow.fan.settings.downDelayMs = 300000;
  TEST_ASSERT_EQUAL(2, slow.run(0, 91));

  Sim quick = hotRider();
  quick.fan.settings.downDelayMs = 3000;
  TEST_ASSERT_EQUAL(2, quick.run(0, 91));
}

// Закончил и сразу выключил станок.
void test_cooling_when_trainer_switched_off() {
  Sim s = hotRider();
  s.run(0, 20);
  TEST_ASSERT_EQUAL(2, s.run(0, 71, false));
  TEST_ASSERT_EQUAL(2, s.run(0, 208, false));
  TEST_ASSERT_EQUAL(0, s.run(0, 2, false));

  Sim noStrap = hotRider();
  noStrap.run(0, 20);
  noStrap.run(0, 71, false);
  noStrap.hrOn = false;
  TEST_ASSERT_EQUAL(0, noStrap.run(0, 16, false));
}

// Связь оборвалась на ходу — это не финиш, ветер остаётся прежним.
void test_trainer_loss_while_riding_is_not_cooling() {
  Sim s = hotRider();
  TEST_ASSERT_EQUAL(5, s.run(0, 250, false));
}

void test_cooling_never_raises_stage() {
  Sim s;
  s.fan.settings.coolHr = 110;
  s.wearStrap(140);
  s.run(60, 10);
  TEST_ASSERT_EQUAL(1, s.run(0, 120));
  s.hr = 170;
  TEST_ASSERT_EQUAL(1, s.run(0, 60));
}

void test_cooling_at_exact_hr() {
  Sim s = hotRider();
  s.hr = 110;
  TEST_ASSERT_EQUAL(2, s.run(0, 120));
}

void test_pedal_touch_does_not_start_cooling() {
  Sim s;
  s.fan.settings.coolHr = 110;
  s.wearStrap(140);
  s.run(50, 1);
  TEST_ASSERT_EQUAL(0, s.run(0, 92));
  TEST_ASSERT_EQUAL_STRING("стоп: педали не крутят", s.fan.reason());
}

void test_off_cancels_cooling() {
  Sim s = hotRider();
  s.run(0, 120);
  s.fan.setMode(FanMode::Off);
  s.run(0, 1);
  s.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(0, s.run(0, 5));

  Sim manual = hotRider();
  manual.run(0, 120);
  manual.fan.setMode(FanMode::Manual, 5);
  manual.run(0, 1);
  manual.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(0, manual.run(0, 5));
}

void test_pedalling_ends_cooling() {
  Sim s = hotRider();
  s.run(0, 120);
  TEST_ASSERT_EQUAL(4, s.run(150, 12));  // снизу ступень 5 — с запасом, от 152 Вт
}

void test_boost_in_cooling() {
  Sim stronger = hotRider();
  stronger.fan.setMode(FanMode::Auto, 0, 2);
  TEST_ASSERT_EQUAL(2, stronger.run(0, 120));
  TEST_ASSERT_EQUAL(0, stronger.fan.boost());
  TEST_ASSERT_EQUAL(2, stronger.run(30, 1));  // задели педаль — ветер не прыгает

  Sim weaker = hotRider();
  weaker.fan.setMode(FanMode::Auto, 0, -1);
  TEST_ASSERT_EQUAL(1, weaker.run(0, 120));
}

// На спуске станок пропал на секунду: это не финиш, ветер и поправка остаются.
void test_short_loss_while_coasting_is_not_finish() {
  Sim s = hotRider();
  s.fan.setMode(FanMode::Auto, 0, 1);
  s.run(0, 12);
  TEST_ASSERT_EQUAL(6, s.run(0, 1, false));
  s.hr = 109;
  TEST_ASSERT_EQUAL(6, s.run(0, 10));
  TEST_ASSERT_EQUAL(1, s.fan.boost());
}

void test_slow_pedalling_is_not_cooling() {
  Sim s = hotRider();
  TEST_ASSERT_EQUAL(1, s.run(50, 60));
}

void runCoolingTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_cooling_holds_until_hr_drops);
  RUN_TEST(test_cooling_ends_after_5_minutes);
  RUN_TEST(test_cooling_ends_after_5_minutes_without_trainer);
  RUN_TEST(test_cooling_ends_without_strap);
  RUN_TEST(test_cooling_replaces_stage8_after_stop);
  RUN_TEST(test_cooling_never_raises_stage);
  RUN_TEST(test_off_cancels_cooling);
  RUN_TEST(test_pedalling_ends_cooling);
  RUN_TEST(test_cooling_ignores_down_delay);
  RUN_TEST(test_cooling_when_trainer_switched_off);
  RUN_TEST(test_trainer_loss_while_riding_is_not_cooling);
  RUN_TEST(test_cooling_at_exact_hr);
  RUN_TEST(test_pedal_touch_does_not_start_cooling);
  RUN_TEST(test_boost_in_cooling);
  RUN_TEST(test_short_loss_while_coasting_is_not_finish);
  RUN_TEST(test_slow_pedalling_is_not_cooling);
}
