#pragma once
// Заезд для тестов: мощность и пульс по времени.

#include <FanLogic.h>

// Прогон с шагом 250 мс — как в прошивке.
struct Sim {
  FanLogic fan;
  uint32_t t;  // мс; начало задаётся, чтобы проверить переполнение счётчика
  bool hrOn = false;
  int hr = 0;

  explicit Sim(uint32_t start = 0) : t(start) {
    fan.settings.ftp = 189;
    fan.settings.coolHr = 0;  // обдув после финиша включают только его тесты
    fan.settings.warmHr = 0;  // разминку проверяют свои тесты — см. coldRider() в test_warmup.cpp
  }

  void wearStrap(int bpm) {
    hrOn = true;
    hr = bpm;
  }

  int run(int watts, double seconds, bool fresh = true) {
    for (int i = 0; i < static_cast<int>(seconds * 4); i++) {
      t += 250;
      fan.update({t, fresh, watts, hrOn, hr});
    }
    return fan.stage();
  }

  // Секунд до первой смены ступени (−1 — не сменилась).
  double timeToChange(int watts, double maxSeconds) {
    int start = fan.stage();
    for (int i = 0; i < static_cast<int>(maxSeconds * 4); i++) {
      t += 250;
      if (fan.update({t, true, watts, hrOn, hr}) != start) return (i + 1) / 4.0;
    }
    return -1;
  }

  // Сколько раз сменилась ступень при чередовании двух мощностей.
  int flips(int a, int b, int seconds) {
    int changes = 0, prev = fan.stage();
    for (int i = 0; i < seconds; i++) {
      run(i % 2 ? a : b, 1);
      if (fan.stage() != prev) changes++, prev = fan.stage();
    }
    return changes;
  }
};
