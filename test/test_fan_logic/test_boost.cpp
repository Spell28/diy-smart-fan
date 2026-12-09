// Поправка «слабее / сильнее» к ступени «Авто».

#include <unity.h>

#include "sim.h"

// Поправка «слабее / сильнее» сдвигает итог, а запас и задержки автоматики остаются прежними.
void test_boost_shifts_auto_stage() {
  Sim s;
  s.run(150, 10);
  s.fan.setMode(FanMode::Auto, 0, 1);
  TEST_ASSERT_EQUAL(6, s.run(150, 1));
  TEST_ASSERT_EQUAL(6, s.run(165, 20));  // автоматика держит 5 с запасом 10 Вт
  TEST_ASSERT_EQUAL(7, s.run(172, 10));
}

void test_boost_resets_after_stop() {
  Sim s;
  s.run(150, 10);
  s.fan.setMode(FanMode::Auto, 0, 1);
  TEST_ASSERT_EQUAL(0, s.run(0, 91));
  TEST_ASSERT_EQUAL(0, s.fan.boost());
  TEST_ASSERT_EQUAL(5, s.run(150, 6));
}

void test_boost_set_before_start() {
  Sim s;
  s.fan.setMode(FanMode::Auto, 0, 2);
  TEST_ASSERT_EQUAL(0, s.run(0, 10));
  TEST_ASSERT_EQUAL(7, s.run(150, 10));
  TEST_ASSERT_EQUAL(8, s.run(250, 10));
}

// Быстрые «Авто» и «+» приходят одним запросом. Ручная ступень при этом гаснет, но это
// не остановка автоматики: поправка ждёт старта.
void test_boost_survives_switch_from_manual() {
  Sim s;
  s.fan.setMode(FanMode::Manual, 3);
  s.run(0, 100);
  s.fan.setMode(FanMode::Auto, 0, 1);
  TEST_ASSERT_EQUAL(0, s.run(0, 10));
  TEST_ASSERT_EQUAL(6, s.run(150, 10));
}

void test_negative_boost_never_weakens_heart_stage() {
  Sim s;
  s.run(150, 10);
  s.fan.setMode(FanMode::Auto, 0, -2);
  TEST_ASSERT_EQUAL(3, s.run(150, 1));
  s.wearStrap(170);
  TEST_ASSERT_EQUAL(8, s.run(150, 6));
  s.hr = 100;
  TEST_ASSERT_EQUAL(1, s.run(60, 60));  // не ниже 1
}

void test_high_hr_never_weakens_boosted_stage() {
  Sim s;
  s.run(150, 10);
  s.fan.setMode(FanMode::Auto, 0, 1);
  s.wearStrap(170);
  TEST_ASSERT_EQUAL(6, s.run(150, 1));  // пока ждём ступень 8, поправка остаётся
}

// Пульс скачет у порога, а ступень 8 и так выбрана по мощности: реле щёлкать не должны.
void test_boost_does_not_flap_near_hr_limit() {
  Sim s;
  s.fan.settings.hrHyst = 0;
  s.wearStrap(166);
  s.run(230, 10);
  s.fan.setMode(FanMode::Auto, 0, -2);
  for (int i = 0; i < 60; i++) {
    s.hr = i % 2 ? 166 : 163;
    TEST_ASSERT_EQUAL(8, s.run(230, 2));
  }
  s.hr = 150;
  TEST_ASSERT_EQUAL(8, s.run(230, 64));
  TEST_ASSERT_EQUAL(6, s.run(230, 2));
}

// Станок пропал: пульс ступень не меняет и с поправкой.
void test_boost_holds_stage_during_trainer_loss() {
  Sim s;
  s.run(250, 10);
  s.fan.setMode(FanMode::Auto, 0, -2);
  TEST_ASSERT_EQUAL(6, s.run(250, 1));
  s.wearStrap(170);
  TEST_ASSERT_EQUAL(6, s.run(0, 20, false));
  TEST_ASSERT_EQUAL(8, s.run(250, 1));
  s.hr = 100;
  TEST_ASSERT_EQUAL(8, s.run(0, 20, false));
}

void test_button_counts_from_boosted_stage() {
  Sim s;
  s.run(150, 10);
  s.fan.setMode(FanMode::Auto, 0, 1);
  s.run(150, 1);
  s.fan.nextManual();
  TEST_ASSERT_EQUAL(7, s.run(150, 1));
  TEST_ASSERT_EQUAL(0, s.fan.boost());
}

void test_boost_is_clamped() {
  FanLogic f;
  f.setMode(FanMode::Auto, 0, 5);
  TEST_ASSERT_EQUAL(2, f.boost());
  f.setMode(FanMode::Auto, 0, -5);
  TEST_ASSERT_EQUAL(-2, f.boost());
  f.setMode(FanMode::Off, 0, 1);
  TEST_ASSERT_EQUAL(0, f.boost());
}

void runBoostTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_boost_shifts_auto_stage);
  RUN_TEST(test_boost_resets_after_stop);
  RUN_TEST(test_boost_set_before_start);
  RUN_TEST(test_boost_survives_switch_from_manual);
  RUN_TEST(test_negative_boost_never_weakens_heart_stage);
  RUN_TEST(test_boost_holds_stage_during_trainer_loss);
  RUN_TEST(test_button_counts_from_boosted_stage);
  RUN_TEST(test_boost_is_clamped);
  RUN_TEST(test_high_hr_never_weakens_boosted_stage);
  RUN_TEST(test_boost_does_not_flap_near_hr_limit);
}
