// Тесты логики вентилятора на компьютере, без платы:  pio test -e native
//
// Сценарии считаются для FTP 189 (так удобнее сверять числа); отдельный тест
// проверяет зоны для FTP по умолчанию.

#include <unity.h>

#include <initializer_list>

#include "sim.h"

void runBoostTests();
void runCoolingTests();
void runWarmupTests();
void runSafetyTests();

void setUp() {}
void tearDown() {}

void test_default_ftp_zones() {
  FanLogic f;
  TEST_ASSERT_EQUAL(201, f.settings.ftp);
  const int bounds[7] = {90, 111, 131, 151, 171, 191, 211};
  for (int z = 1; z <= 7; z++) TEST_ASSERT_EQUAL(bounds[z - 1], f.settings.zoneBound(z));
}

void test_settings_validation() {
  FanSettings s;
  TEST_ASSERT_TRUE(s.valid());  // значения по умолчанию
  s.ftp = 0;
  TEST_ASSERT_FALSE(s.valid());
  s = FanSettings{};
  s.zonePct[3] = s.zonePct[2];  // зоны должны строго возрастать
  TEST_ASSERT_FALSE(s.valid());
  s = FanSettings{};
  s.stopMs = 0;
  TEST_ASSERT_FALSE(s.valid());
  s = FanSettings{};
  s.hrMax = 0;  // 0 — порог пульса выключен, это допустимо
  TEST_ASSERT_TRUE(s.valid());
}

void test_zones_ftp189() {
  Sim s;
  const int table[][2] = {{84, 1},  {85, 2},  {103, 2}, {104, 3}, {123, 4},
                          {142, 5}, {161, 6}, {180, 7}, {198, 8}, {400, 8}};
  for (auto& row : table) TEST_ASSERT_EQUAL(row[1], s.fan.zoneFor(row[0], 0));
}

void test_idle_after_boot() {
  Sim s;
  TEST_ASSERT_EQUAL(0, s.run(0, 30));
}

void test_start_takes_5s() {
  Sim s;
  double t = s.timeToChange(150, 20);
  TEST_ASSERT_EQUAL(5, s.fan.stage());
  TEST_ASSERT_TRUE(t >= 5 && t <= 6);
}

void test_hysteresis_no_flapping() {
  Sim s;
  s.run(150, 10);
  TEST_ASSERT_EQUAL(0, s.flips(155, 166, 60));  // граница 161, запас ±10
  TEST_ASSERT_EQUAL(5, s.fan.stage());
}

void test_up_needs_margin_and_delay() {
  Sim s;
  s.run(150, 10);
  double t = s.timeToChange(172, 20);  // 161 + 10 + 1
  TEST_ASSERT_EQUAL(6, s.fan.stage());
  TEST_ASSERT_TRUE(t >= 5 && t <= 11);  // среднее за 5 с + задержка 5 с
}

void test_short_burst_ignored() {
  Sim s;
  s.run(150, 10);
  s.run(300, 1);
  s.run(150, 10);
  TEST_ASSERT_EQUAL(5, s.fan.stage());
}

void test_down_after_35s() {
  Sim s;
  s.run(200, 10);
  TEST_ASSERT_EQUAL(8, s.fan.stage());
  double t = s.timeToChange(120, 60);
  TEST_ASSERT_TRUE(t >= 35 && t <= 41);
  TEST_ASSERT_EQUAL(4, s.fan.stage());
}

void test_gradual_decline_keeps_timer() {
  Sim s;
  s.run(200, 10);
  int start = s.fan.stage();
  double t = 0;
  for (int w = 200; w >= 120 && s.fan.stage() == start; w -= 2) s.run(w, 0.75), t += 0.75;
  while (s.fan.stage() == start && t < 90) s.run(120, 0.25), t += 0.25;
  TEST_ASSERT_TRUE(t <= 45);
}

void test_heart_rate_override() {
  Sim s;
  s.run(100, 10);
  s.wearStrap(170);
  TEST_ASSERT_EQUAL(8, s.run(100, 6));
  s.hr = 150;
  TEST_ASSERT_EQUAL(3, s.run(100, 40));  // 100 Вт в запасе 10 Вт от границы 104 — держим 3
  TEST_ASSERT_EQUAL(2, s.run(90, 45));
}

void test_heart_rate_hysteresis() {
  Sim s;
  s.run(100, 10);
  s.hrOn = true;
  int changes = 0, prev = s.fan.stage();
  for (int i = 0; i < 120; i++) {
    s.hr = i % 2 ? 162 : 166;
    s.run(100, 1);
    if (s.fan.stage() != prev) changes++, prev = s.fan.stage();
  }
  TEST_ASSERT_EQUAL(1, changes);
  TEST_ASSERT_EQUAL(8, s.fan.stage());
}

void test_stop_after_90s() {
  Sim s;
  s.run(150, 10);
  TEST_ASSERT_TRUE(s.run(0, 89) > 0);
  TEST_ASSERT_EQUAL(0, s.run(0, 2));
  TEST_ASSERT_EQUAL(5, s.run(150, 6));
}

void test_trainer_lost_holds_then_stops() {
  Sim s;
  s.run(150, 10);
  TEST_ASSERT_EQUAL(5, s.run(0, 60, false));
  TEST_ASSERT_EQUAL(0, s.run(0, 241, false));
}

void test_manual_and_button() {
  Sim s;
  s.run(150, 10);
  s.fan.nextManual();
  TEST_ASSERT_EQUAL(6, s.run(150, 1));
  s.fan.setMode(FanMode::Manual, 2);
  TEST_ASSERT_EQUAL(2, s.run(300, 30));
  s.fan.setMode(FanMode::Manual, 8);
  s.fan.nextManual();
  TEST_ASSERT_EQUAL(0, s.run(0, 1));
  s.fan.setMode(FanMode::Off);
  TEST_ASSERT_EQUAL(0, s.run(300, 10));
  // Авто сразу берёт среднее за 5 с — в нём ещё 300 Вт, поэтому сначала 8,
  // а до 5 опускается с обычной задержкой понижения.
  s.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(8, s.run(150, 0.5));
  TEST_ASSERT_EQUAL(5, s.run(150, 45));
}

// Ручной → Авто: ступень сразу по мощности, без задержки и без «запаса» от ручной ступени.
void test_back_to_auto_resyncs_immediately() {
  Sim s;
  s.run(150, 10);  // Авто: 150 Вт → ступень 5
  TEST_ASSERT_EQUAL(5, s.fan.stage());
  s.fan.setMode(FanMode::Manual, 8);
  TEST_ASSERT_EQUAL(8, s.run(150, 30));
  s.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(5, s.run(150, 0.5));  // не ждём 35 с понижения

  s.fan.setMode(FanMode::Manual, 1);
  s.run(150, 10);
  s.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(5, s.run(150, 0.5));  // и вверх тоже сразу

  s.fan.setMode(FanMode::Manual, 6);  // 6-я рядом: 150 Вт в запасе от границы 161
  s.run(155, 10);
  s.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(5, s.run(155, 45));  // запас не держит ручную ступень

  s.fan.setMode(FanMode::Off);
  s.run(150, 5);
  s.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(5, s.run(150, 0.5));  // из «Выкл» — тоже сразу
}

void test_erg_intervals_one_switch_each() {
  Sim s;
  int changes = 0, prev = 0;
  for (int k = 0; k < 6; k++) {
    for (int i = 0; i < 240; i++) {
      int watts = (k % 2 ? 200 : 100) + (i % 8 < 4 ? 4 : -4);  // ±4 Вт шум
      s.t += 250;
      int stage = s.fan.update({s.t, true, watts, false, 0});
      if (stage != prev) changes++, prev = stage;
    }
  }
  TEST_ASSERT_EQUAL(6, changes);
}

void test_back_to_auto_without_trainer_stops() {
  Sim s;
  s.fan.setMode(FanMode::Manual, 4);
  TEST_ASSERT_EQUAL(4, s.run(0, 5, false));  // станка нет, ручная 4
  s.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(0, s.run(0, 1, false));  // Авто без данных — ручную не держим
}

void test_hr_disabled_with_zero() {
  Sim s;
  s.fan.settings.hrMax = 0;  // порог пульса выключен
  s.run(100, 10);
  s.wearStrap(200);
  TEST_ASSERT_EQUAL(2, s.run(100, 10));
}

void test_hr_stale_releases_stage8() {
  Sim s;
  s.run(100, 10);
  s.wearStrap(170);
  TEST_ASSERT_EQUAL(8, s.run(100, 6));
  s.hrOn = false;  // пульсометр пропал — через 15 с решает мощность
  TEST_ASSERT_EQUAL(8, s.run(100, 45));
  TEST_ASSERT_EQUAL(3, s.run(100, 10));  // 100 Вт в запасе у 104 — ступень 3
}

void test_stop_beats_heart_rate() {
  Sim s;
  s.run(150, 10);
  s.wearStrap(180);  // пульс высокий, но педали стоят 90 с — слезли со станка
  TEST_ASSERT_EQUAL(0, s.run(0, 91));
}

void test_sharp_drop_goes_straight_down() {
  Sim s;
  s.run(250, 10);
  TEST_ASSERT_EQUAL(8, s.fan.stage());
  double t = s.timeToChange(60, 60);  // сразу на ступень 1, а не 8→7→6…
  TEST_ASSERT_EQUAL(1, s.fan.stage());
  TEST_ASSERT_TRUE(t >= 35 && t <= 41);
}

void test_trainer_back_after_short_loss() {
  Sim s;
  s.run(150, 10);
  s.run(0, 20, false);  // станок пропал на 20 с — держим
  TEST_ASSERT_EQUAL(5, s.fan.stage());
  TEST_ASSERT_EQUAL(5, s.run(150, 10));  // вернулся — работаем дальше без стопа
}

void test_long_average_window() {
  Sim s;
  s.fan.settings.avgWindowMs = 30000;  // буфер должен вмещать всё окно
  s.run(100, 25);
  s.run(300, 5);
  // Среднее за 30 с = (25·100 + 5·300) / 30 ≈ 133, а не «последние 16 с»; по зонам это 4.
  TEST_ASSERT_INT_WITHIN(2, 133, s.fan.avgPower());
  TEST_ASSERT_EQUAL(4, s.fan.zoneFor(s.fan.avgPower(), 0));
}

void test_manual_stage_is_clamped() {
  Sim s;
  s.fan.setMode(FanMode::Manual, 12);
  TEST_ASSERT_EQUAL(8, s.run(0, 1));
  s.fan.setMode(FanMode::Manual, -3);
  TEST_ASSERT_EQUAL(0, s.run(0, 1));
}

void test_zone_upper_limit() {
  FanSettings s;
  const uint8_t wide[FanSettings::kZones] = {1, 2, 3, 4, 5, 6, 250};
  for (int i = 0; i < FanSettings::kZones; i++) s.zonePct[i] = wide[i];
  TEST_ASSERT_TRUE(s.valid());
  s.zonePct[6] = 251;
  TEST_ASSERT_FALSE(s.valid());
}

// Задели педаль, проходя мимо, — вентилятор не включается, даже при высоком пульсе.
void test_pedal_touch_does_not_start() {
  Sim s;
  s.run(0, 30);
  s.run(20, 0.25);
  TEST_ASSERT_EQUAL(0, s.run(0, 10));
  TEST_ASSERT_EQUAL(5, s.run(150, 6));  // а настоящий старт — как обычно
}

void test_pedal_touch_with_high_hr_does_not_start() {
  Sim s;
  s.wearStrap(170);
  s.run(0, 30);
  s.run(20, 0.25);
  TEST_ASSERT_EQUAL(0, s.run(0, 10));
  TEST_ASSERT_EQUAL(8, s.run(100, 6));
}

// Нули станка около секунды во время разгона не сбивают отсчёт старта.
void test_start_survives_short_zero() {
  Sim s;
  s.run(150, 3);
  s.run(0, 1.25);
  TEST_ASSERT_TRUE(s.run(150, 1.25) > 0);
}

// Перестали крутить, чтобы нажать «Авто» на телефоне: это не случайная педаль, дуем сразу.
void test_off_to_auto_while_coasting_starts() {
  Sim s;
  s.run(200, 10);
  s.fan.setMode(FanMode::Off);
  s.run(200, 10);
  s.wearStrap(170);
  s.run(0, 10);
  s.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(8, s.run(0, 0.5));
}

// Пока станка нет, отсчёт задержки не идёт: после обрыва — полные 5 с заново.
void test_delay_restarts_after_trainer_loss() {
  Sim s;
  s.run(150, 10);
  TEST_ASSERT_EQUAL(5, s.run(220, 4));
  TEST_ASSERT_EQUAL(5, s.run(0, 20, false));
  TEST_ASSERT_EQUAL(5, s.run(220, 0.25));
  TEST_ASSERT_EQUAL(8, s.run(220, 6));
}

// Счётчик миллисекунд переполняется через 49,7 суток — посреди тренировки тоже.
void test_millis_overflow_while_riding() {
  Sim s(0xFFFFFFFF - 20000);
  TEST_ASSERT_EQUAL(5, s.run(150, 10));
  TEST_ASSERT_EQUAL(5, s.run(150, 30));
  TEST_ASSERT_TRUE(s.run(0, 89) > 0);
  TEST_ASSERT_EQUAL(0, s.run(0, 2));
}

void test_millis_overflow_while_trainer_lost() {
  Sim s(0xFFFFFFFF - 60000);
  TEST_ASSERT_EQUAL(5, s.run(150, 10));
  TEST_ASSERT_EQUAL(5, s.run(0, 299, false));
  TEST_ASSERT_EQUAL(0, s.run(0, 3, false));
}

void test_zone_hysteresis_exact_bounds() {
  Sim s;  // ступень 5: 142..160 Вт, запас 10
  TEST_ASSERT_EQUAL(5, s.fan.zoneFor(170, 5));
  TEST_ASSERT_EQUAL(6, s.fan.zoneFor(171, 5));
  TEST_ASSERT_EQUAL(5, s.fan.zoneFor(132, 5));
  TEST_ASSERT_EQUAL(4, s.fan.zoneFor(131, 5));
}

void test_heart_rate_exact_bounds() {
  Sim s;
  TEST_ASSERT_EQUAL(2, s.run(100, 10));
  s.wearStrap(164);
  TEST_ASSERT_EQUAL(2, s.run(100, 8));
  s.hr = 165;
  TEST_ASSERT_EQUAL(8, s.run(100, 6));
  s.hr = 160;
  TEST_ASSERT_EQUAL(8, s.run(100, 50));
  s.hr = 159;
  TEST_ASSERT_EQUAL(3, s.run(100, 40));  // 100 Вт в запасе у границы 104 — 3, а не 2
}

void test_negative_power_is_not_pedalling() {
  Sim s;
  TEST_ASSERT_EQUAL(0, s.run(-10, 20));
}

// Повторное «Авто» в Авто ничего не меняет: задержка понижения идёт дальше.
void test_auto_in_auto_keeps_delay() {
  Sim s;
  s.run(200, 10);
  s.run(120, 10);
  s.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(8, s.run(120, 0.5));
}

// Само предельное значение годится, следующее за ним — уже нет.
template <typename T>
void checkLimit(T FanSettings::* field, T limit, T beyond) {
  FanSettings s;
  s.*field = limit;
  TEST_ASSERT_TRUE(s.valid());
  s.*field = beyond;
  TEST_ASSERT_FALSE(s.valid());
}

void test_settings_every_limit() {
  using S = FanSettings;
  checkLimit<int>(&S::ftp, 50, 49);
  checkLimit<int>(&S::ftp, 600, 601);
  checkLimit<int>(&S::hystW, 3, 2);
  checkLimit<int>(&S::hystW, 50, 51);
  checkLimit<int>(&S::hrMax, 0, -1);
  checkLimit<int>(&S::hrMax, 230, 231);
  checkLimit<int>(&S::hrHyst, 0, -1);
  checkLimit<int>(&S::hrHyst, 30, 31);
  checkLimit<int>(&S::coolHr, 0, -1);
  checkLimit<int>(&S::coolHr, 200, 201);
  checkLimit<int>(&S::warmHr, 0, -1);
  checkLimit<int>(&S::warmHr, 200, 201);
  checkLimit<uint32_t>(&S::upDelayMs, 2000, 1999);
  checkLimit<uint32_t>(&S::upDelayMs, 120000, 120001);
  checkLimit<uint32_t>(&S::downDelayMs, 5000, 4999);
  checkLimit<uint32_t>(&S::downDelayMs, 300000, 300001);
  checkLimit<uint32_t>(&S::stopMs, 10000, 9999);
  checkLimit<uint32_t>(&S::stopMs, 1800000, 1800001);
  checkLimit<uint32_t>(&S::lostMs, 10000, 9999);
  checkLimit<uint32_t>(&S::lostMs, 3600000, 3600001);
  checkLimit<uint32_t>(&S::avgWindowMs, 1000, 999);
  checkLimit<uint32_t>(&S::avgWindowMs, 30000, 30001);

  S s;  // верхний предел зон — в test_zone_upper_limit
  s.zonePct[0] = 1;
  TEST_ASSERT_TRUE(s.valid());
  s.zonePct[0] = 0;
  TEST_ASSERT_FALSE(s.valid());
}

// Рывок ещё 5 с держит среднее высоким, но последние 2 с показывают, что он кончился.
void test_strong_bursts_ignored() {
  const struct {
    int watts;
    double seconds;
  } bursts[] = {{800, 0.25}, {400, 1}, {600, 1}, {1000, 1}, {400, 2}, {800, 2}};
  for (auto& burst : bursts) {
    Sim s;
    s.run(150, 30);
    s.run(burst.watts, burst.seconds);
    for (int i = 0; i < 40; i++) TEST_ASSERT_EQUAL(5, s.run(150, 0.25));
  }
}

// Спринт и начало интервала — не рывок: ступень 8 не позже 7 с.
void test_real_effort_is_not_delayed() {
  Sim sprint;
  sprint.run(150, 30);
  double t = sprint.timeToChange(600, 10);
  TEST_ASSERT_EQUAL(8, sprint.fan.stage());
  TEST_ASSERT_TRUE(t <= 6);

  Sim interval;
  interval.run(100, 30);
  t = interval.timeToChange(250, 15);
  TEST_ASSERT_EQUAL(8, interval.fan.stage());
  TEST_ASSERT_TRUE(t <= 7);
}

// После рывка едем чуть сильнее, чем до него: ступень по новой мощности, а не по рывку.
void test_burst_into_higher_power() {
  Sim s;
  s.run(110, 30);
  TEST_ASSERT_EQUAL(3, s.fan.stage());
  s.run(700, 1);
  for (int i = 0; i < 80; i++) TEST_ASSERT_TRUE(s.run(155, 0.25) <= 5);
  TEST_ASSERT_EQUAL(5, s.fan.stage());
}

void test_30_30_intervals_keep_wind() {
  Sim s;
  s.run(110, 60);
  s.run(250, 30);
  for (int k = 0; k < 20; k++) {
    for (int i = 0; i < 30; i++) TEST_ASSERT_EQUAL(8, s.run(100, 1));
    for (int i = 0; i < 30; i++) TEST_ASSERT_EQUAL(8, s.run(250, 1));
  }
}

// Станок перезапустили: первые нули после возврата — ещё не «слезли».
void test_trainer_loss_does_not_count_as_stop() {
  Sim s;
  s.run(150, 10);
  TEST_ASSERT_EQUAL(5, s.run(0, 200, false));
  TEST_ASSERT_TRUE(s.run(0, 10) > 0);
  TEST_ASSERT_TRUE(s.run(0, 79) > 0);
  TEST_ASSERT_EQUAL(0, s.run(0, 2));  // а 90 с настоящих нулей — стоп
}

// Нули до обрыва и после него складываются.
void test_stop_timer_pauses_during_loss() {
  Sim s;
  s.run(150, 10);
  s.run(0, 5);
  s.run(0, 100, false);
  TEST_ASSERT_TRUE(s.run(0, 84) > 0);
  TEST_ASSERT_EQUAL(0, s.run(0, 2));
}

// Закончил и выключил станок, а ремня нет: гаснет через 90 с, а не держит ступень 5 минут.
void test_trainer_switched_off_after_finish_stops() {
  Sim s;
  s.run(150, 10);
  s.run(0, 20);
  TEST_ASSERT_EQUAL(5, s.run(0, 69, false));
  TEST_ASSERT_EQUAL(0, s.run(0, 2, false));
}

// Станка не было дольше 5 мин: вентилятор выключен и ждёт педалей, даже после «Авто».
void test_long_loss_needs_pedalling() {
  Sim s;
  s.run(150, 10);
  TEST_ASSERT_EQUAL(0, s.run(0, 310, false));
  TEST_ASSERT_EQUAL(0, s.run(0, 20));
  s.fan.setMode(FanMode::Off);
  s.run(0, 1);
  s.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(0, s.run(0, 10));
  TEST_ASSERT_EQUAL(5, s.run(150, 6));
}

void test_short_hr_dropout_keeps_stage8() {
  Sim s;
  s.wearStrap(166);
  TEST_ASSERT_EQUAL(8, s.run(150, 10));
  s.hr = 162;  // ниже порога, но в запасе: 8 держится
  s.run(150, 30);
  s.hrOn = false;
  TEST_ASSERT_EQUAL(8, s.run(150, 14));
  s.hrOn = true;
  TEST_ASSERT_EQUAL(8, s.run(150, 60));
}

// Возврат в Авто берёт ступень сразу, но только один раз: дальше задержки и запас как обычно.
void test_resync_happens_once() {
  Sim s;
  s.run(150, 10);
  s.fan.setMode(FanMode::Manual, 8);
  s.run(150, 10);
  s.fan.setMode(FanMode::Auto);
  TEST_ASSERT_EQUAL(5, s.run(150, 1));
  TEST_ASSERT_EQUAL(5, s.run(220, 4));
  TEST_ASSERT_EQUAL(8, s.run(220, 8));
}

void test_reason_without_trainer() {
  Sim s;
  s.run(0, 1, false);  // станка ещё не было — держать нечего
  TEST_ASSERT_EQUAL_STRING("нет данных станка", s.fan.reason());
  s.run(150, 10);
  s.run(0, 1, false);
  TEST_ASSERT_EQUAL_STRING("станок пропал, держу", s.fan.reason());
}

void test_adjust_only_in_same_mode() {
  FanLogic f;
  TEST_ASSERT_EQUAL(0, f.stage());
  TEST_ASSERT_TRUE(f.canAdjust(FanMode::Auto));  // вентилятор стоит, но «Авто» включён
  TEST_ASSERT_FALSE(f.canAdjust(FanMode::Manual));
  f.setMode(FanMode::Manual, 3);
  TEST_ASSERT_TRUE(f.canAdjust(FanMode::Manual));
  TEST_ASSERT_FALSE(f.canAdjust(FanMode::Auto));
}

void test_adjust_never_turns_fan_on() {
  FanLogic f;
  f.setMode(FanMode::Manual, 0);
  TEST_ASSERT_FALSE(f.canAdjust(FanMode::Manual));
  f.setMode(FanMode::Off);
  for (FanMode mode : {FanMode::Auto, FanMode::Manual, FanMode::Off}) {
    TEST_ASSERT_FALSE(f.canAdjust(mode));
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_default_ftp_zones);
  RUN_TEST(test_settings_validation);
  RUN_TEST(test_zones_ftp189);
  RUN_TEST(test_idle_after_boot);
  RUN_TEST(test_start_takes_5s);
  RUN_TEST(test_hysteresis_no_flapping);
  RUN_TEST(test_up_needs_margin_and_delay);
  RUN_TEST(test_short_burst_ignored);
  RUN_TEST(test_down_after_35s);
  RUN_TEST(test_gradual_decline_keeps_timer);
  RUN_TEST(test_heart_rate_override);
  RUN_TEST(test_heart_rate_hysteresis);
  RUN_TEST(test_stop_after_90s);
  RUN_TEST(test_trainer_lost_holds_then_stops);
  RUN_TEST(test_manual_and_button);
  RUN_TEST(test_back_to_auto_resyncs_immediately);
  RUN_TEST(test_erg_intervals_one_switch_each);
  RUN_TEST(test_back_to_auto_without_trainer_stops);
  RUN_TEST(test_hr_disabled_with_zero);
  RUN_TEST(test_hr_stale_releases_stage8);
  RUN_TEST(test_stop_beats_heart_rate);
  RUN_TEST(test_sharp_drop_goes_straight_down);
  RUN_TEST(test_trainer_back_after_short_loss);
  RUN_TEST(test_long_average_window);
  RUN_TEST(test_manual_stage_is_clamped);
  RUN_TEST(test_zone_upper_limit);
  RUN_TEST(test_pedal_touch_does_not_start);
  RUN_TEST(test_pedal_touch_with_high_hr_does_not_start);
  RUN_TEST(test_start_survives_short_zero);
  RUN_TEST(test_off_to_auto_while_coasting_starts);
  RUN_TEST(test_delay_restarts_after_trainer_loss);
  RUN_TEST(test_millis_overflow_while_riding);
  RUN_TEST(test_millis_overflow_while_trainer_lost);
  RUN_TEST(test_zone_hysteresis_exact_bounds);
  RUN_TEST(test_heart_rate_exact_bounds);
  RUN_TEST(test_negative_power_is_not_pedalling);
  RUN_TEST(test_auto_in_auto_keeps_delay);
  RUN_TEST(test_settings_every_limit);
  RUN_TEST(test_strong_bursts_ignored);
  RUN_TEST(test_real_effort_is_not_delayed);
  RUN_TEST(test_burst_into_higher_power);
  RUN_TEST(test_30_30_intervals_keep_wind);
  RUN_TEST(test_trainer_loss_does_not_count_as_stop);
  RUN_TEST(test_stop_timer_pauses_during_loss);
  RUN_TEST(test_long_loss_needs_pedalling);
  RUN_TEST(test_short_hr_dropout_keeps_stage8);
  RUN_TEST(test_resync_happens_once);
  RUN_TEST(test_reason_without_trainer);
  RUN_TEST(test_trainer_switched_off_after_finish_stops);
  RUN_TEST(test_adjust_only_in_same_mode);
  RUN_TEST(test_adjust_never_turns_fan_on);
  runBoostTests();
  runCoolingTests();
  runWarmupTests();
  runSafetyTests();
  return UNITY_END();
}
