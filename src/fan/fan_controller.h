#pragma once
// Вентилятор: логика (lib/FanLogic), реле, кнопка и настройки в памяти ESP32.
//
// С логикой работает только основной цикл. Другие задачи (веб-сервер) читают снимок
// настроек и кладут команды в «почтовый ящик», который loop() разбирает на следующем
// шаге, поэтому гонок нет.

#include <FanLogic.h>

#include <array>
#include <cstdint>

#include "relays.h"

namespace fan {

using RelayMap = std::array<uint8_t, relays::kStages>;

void begin();  // настройки из памяти, кнопка. Реле к этому моменту уже выключены.
void loop();   // команды из ящика → логика → реле

// Что вентилятор делает сейчас.
struct State {
  FanMode mode;
  int stage;  // с поправкой boost; 0, пока вентилятор придержан (setSuspended)
  int boost;
  int avgPower;        // Вт
  const char* reason;  // почему логика выбрала ступень; setSuspended его не меняет
};
State state();  // только из loop(): логика без блокировок
void printStatus();

// --- Из любой задачи ----------------------------------------------------------

struct Snapshot {
  FanSettings settings;
  RelayMap map;
};
Snapshot snapshot();  // текущие настройки и таблица реле

// Применятся в loop() в течение ~10 мс; настройки сохраняются в памяти.
void requestMode(FanMode mode, int manualStage = 0, int boost = 0);
// «Слабее» и «сильнее»: подействует, только если вентилятор ещё в этом режиме, а в ручном — и
// не на ступени 0. Экран пульта мог отстать, и «сильнее» не должно включать выключенное.
void requestAdjust(FanMode mode, int manualStage, int boost);
bool requestSettings(const FanSettings& settings);  // false — не прошли проверку
bool requestRelayMap(const RelayMap& map);          // false — не 8 чисел 1..8

// Придержать вентилятор на время обновления: пока включено, loop() держит реле на 0.
// Режим и ручную ступень не трогает — после setSuspended(false) вентилятор вернётся к ним сам.
// Команды пульта и кнопки принимаются и подействуют после снятия: «Выкл» не потеряется.
void setSuspended(bool on);
bool suspended();

}  // namespace fan
