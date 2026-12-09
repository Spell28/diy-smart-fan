// Вентилятор не должен дуть бесконечно и щёлкать реле зря.

#include <unity.h>

#include "sim.h"

namespace {
constexpr double kHour = 3600;
}

// Сбой станка: после финиша раз в 80 с приходит один пакет с ваттами. «Авто» всё равно
// выключается через 90 с и больше не включается.
void test_stray_packets_do_not_hold_auto() {
  Sim s;
  s.run(150, 60);
  for (int i = 0; i < 10; i++) {
    s.run(0, 79.75);
    s.run(150, 0.25);
  }
  TEST_ASSERT_EQUAL(0, s.run(0, 3));
  TEST_ASSERT_EQUAL_STRING("стоп: педали не крутят", s.fan.reason());
}

// Два оборота педалей на финише — ещё не «снова крутят»: стоп считается от остановки.
void test_short_stroke_does_not_reset_stop() {
  Sim s;
  s.run(150, 60);
  s.run(0, 80);
  s.run(150, 2.5);
  TEST_ASSERT_EQUAL(0, s.run(0, 8));
}

// Станок шлёт несколько ватт без педалей (маховик, помеха) — это не педалирование.
void test_trickle_power_is_not_pedalling() {
  Sim s;
  s.run(150, 60);
  TEST_ASSERT_EQUAL(0, s.run(5, 91));
  TEST_ASSERT_EQUAL(0, s.run(5, 60));
}

// Светофор в игре: минуту стоим, потом едем. Ветер не гаснет, отсчёт стопа начинается заново.
void test_traffic_light_keeps_wind() {
  Sim s;
  s.run(150, 60);
  TEST_ASSERT_TRUE(s.run(0, 60) > 0);
  TEST_ASSERT_TRUE(s.run(150, 4) > 0);
  TEST_ASSERT_TRUE(s.run(0, 85) > 0);
}

// Пульс высокий, но педали задеты один раз — ступень 8 не включается.
void test_stray_packets_with_high_hr_do_not_start() {
  Sim s;
  s.wearStrap(180);
  for (int i = 0; i < 20; i++) {
    TEST_ASSERT_EQUAL(0, s.run(0, 10));
    s.run(200, 0.5);
  }
  TEST_ASSERT_EQUAL(0, s.run(0, 3));
}

// Случайный пакет и сразу «Авто» из «Выкл»: реле не дёргаются.
void test_auto_right_after_stray_packet_stays_off() {
  Sim s;
  s.fan.setMode(FanMode::Off);
  s.run(0, 120);
  s.run(150, 0.25);
  s.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(0, s.run(0, 0.5));
  TEST_ASSERT_EQUAL(0, s.run(0, 5));
}

// Ручной режим без педалей: 3 ч после выбора — «Выкл».
void test_manual_turns_off_after_3h() {
  Sim s;
  s.fan.setMode(FanMode::Manual, 6);
  TEST_ASSERT_EQUAL(6, s.run(0, kHour * 3 - 1, false));
  TEST_ASSERT_EQUAL(0, s.run(0, 2, false));
  TEST_ASSERT_EQUAL(static_cast<int>(FanMode::Off), static_cast<int>(s.fan.mode()));
}

// Каждый выбор (пульт, кнопка, «слабее/сильнее») продлевает ещё на 3 ч.
void test_manual_choice_extends() {
  Sim s;
  s.fan.setMode(FanMode::Manual, 6);
  s.run(0, kHour * 2, false);
  s.fan.nextManual();
  TEST_ASSERT_EQUAL(7, s.run(0, kHour * 2, false));
  s.fan.setMode(FanMode::Manual, 3);
  TEST_ASSERT_EQUAL(3, s.run(0, kHour * 3 - 1, false));
  TEST_ASSERT_EQUAL(0, s.run(0, 2, false));
}

// Крутят педали — ручной режим не выключается, а после 10 минут без педалей — выключается.
void test_manual_stays_while_pedalling() {
  Sim s;
  s.fan.setMode(FanMode::Manual, 4);
  TEST_ASSERT_EQUAL(4, s.run(150, kHour * 3 + 60));
  TEST_ASSERT_EQUAL(4, s.run(0, 599));
  TEST_ASSERT_EQUAL(0, s.run(0, 2));
  // Снова выбрали — работает, как обычно.
  s.fan.setMode(FanMode::Manual, 4);
  TEST_ASSERT_EQUAL(4, s.run(0, 60));
}

// Ручная ступень 0 — вентилятор и так стоит, режим не трогаем.
void test_manual_zero_is_left_alone() {
  Sim s;
  s.fan.setMode(FanMode::Manual, 0);
  s.run(0, kHour * 4, false);
  TEST_ASSERT_EQUAL(static_cast<int>(FanMode::Manual), static_cast<int>(s.fan.mode()));
}

// Настройки прошлых версий с нулевыми задержками и запасом поднимаются до новых пределов,
// остальное не меняется.
void test_old_settings_raised_to_minimums() {
  FanSettings s;
  s.ftp = 250;
  s.hystW = 0;
  s.upDelayMs = 0;
  s.downDelayMs = 1000;
  s.stopMs = 60000;
  TEST_ASSERT_FALSE(s.valid());
  s.raiseToMinimums();
  TEST_ASSERT_TRUE(s.valid());
  TEST_ASSERT_EQUAL(FanSettings::kHystMin, s.hystW);
  TEST_ASSERT_EQUAL_UINT32(FanSettings::kUpDelayMinMs, s.upDelayMs);
  TEST_ASSERT_EQUAL_UINT32(FanSettings::kDownDelayMinMs, s.downDelayMs);
  TEST_ASSERT_EQUAL(250, s.ftp);
  TEST_ASSERT_EQUAL_UINT32(60000, s.stopMs);

  FanSettings fine;  // в пределах — не трогаем
  fine.hystW = 20;
  fine.upDelayMs = 10000;
  fine.raiseToMinimums();
  TEST_ASSERT_EQUAL(20, fine.hystW);
  TEST_ASSERT_EQUAL_UINT32(10000, fine.upDelayMs);
}

// На самых коротких задержках и запасе мощность у границы со скачками ±20 Вт не дёргает
// ступень: при нулях было ~1200 смен в час.
void test_minimum_settings_do_not_flap() {
  Sim s;
  s.fan.settings.hystW = FanSettings::kHystMin;
  s.fan.settings.upDelayMs = FanSettings::kUpDelayMinMs;
  s.fan.settings.downDelayMs = FanSettings::kDownDelayMinMs;
  s.fan.settings.avgWindowMs = FanSettings::kAvgMinMs;
  const int bound = s.fan.settings.zoneBound(4);
  uint32_t noise = 1;
  int changes = 0, prev = s.fan.stage();
  for (int i = 0; i < 3600 * 4; i++) {
    noise = noise * 1103515245u + 12345u;  // свой генератор: тест одинаков везде
    s.run(bound + static_cast<int>((noise >> 16) % 41) - 20, 0.25);
    if (s.fan.stage() != prev) changes++, prev = s.fan.stage();
  }
  TEST_ASSERT_TRUE(changes <= 10);
}

void runSafetyTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_stray_packets_do_not_hold_auto);
  RUN_TEST(test_short_stroke_does_not_reset_stop);
  RUN_TEST(test_trickle_power_is_not_pedalling);
  RUN_TEST(test_traffic_light_keeps_wind);
  RUN_TEST(test_stray_packets_with_high_hr_do_not_start);
  RUN_TEST(test_manual_turns_off_after_3h);
  RUN_TEST(test_manual_choice_extends);
  RUN_TEST(test_manual_stays_while_pedalling);
  RUN_TEST(test_manual_zero_is_left_alone);
  RUN_TEST(test_old_settings_raised_to_minimums);
  RUN_TEST(test_minimum_settings_do_not_flap);
  RUN_TEST(test_auto_right_after_stray_packet_stays_off);
}
