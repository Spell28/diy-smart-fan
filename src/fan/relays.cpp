#include "relays.h"

#include <Arduino.h>
#include <RelayMap.h>
#include <driver/gpio.h>
#include <esp_rom_sys.h>
#include <esp_system.h>

#include "config.h"

namespace relays {

static_assert(kStages == relaymap::kStages, "ступени в реле и в таблице должны совпадать");

namespace {

constexpr uint8_t kRelayPins[] = {cfg::kPinRelayPower, cfg::kPinRelayTap2, cfg::kPinRelayTap3,
                                  cfg::kPinRelayTap4, cfg::kPinRelaySoft};

int currentStage = 0;
int currentCombo = 0;         // что включено на самом деле; 0 — всё выключено
uint32_t lastSwitchedAt = 0;  // 0 — реле ещё не переключались
uint8_t stageToCombo[kStages] = {1, 2, 3, 4, 5, 6, 7, 8};

int comboFor(int stage) { return stage == 0 ? 0 : stageToCombo[stage - 1]; }

// Не короче ms: «<=», потому что первая миллисекунда могла быть почти прожита.
void pause(uint32_t ms, void (*whileWaiting)()) {
  const uint32_t start = millis();
  while (millis() - start <= ms) {
    if (whileWaiting) whileWaiting();
    delay(5);
  }
}

void allOff() {
  for (uint8_t pin : kRelayPins) digitalWrite(pin, LOW);
}

// Перед программным перезапуском (обновление, ESP.restart): сначала снять ток R1,
// потом отпустить реле выбора — не все сразу под током. На падение и просадку
// питания это не действует: там реле отпускает железо.
void shutdownSafely() {
  gpio_set_level(static_cast<gpio_num_t>(cfg::kPinRelayPower), 0);
  esp_rom_delay_us(cfg::kRelaySwitchPauseMs * 1000);
  for (uint8_t pin : kRelayPins) gpio_set_level(static_cast<gpio_num_t>(pin), 0);
}

}  // namespace

void begin() {
  for (uint8_t pin : kRelayPins) {
    // Сначала 0 в регистр, потом режим выхода: иначе на выводе мог бы мелькнуть высокий
    // уровень. digitalWrite до pinMode в ядре 3.x не работает.
    gpio_set_level(static_cast<gpio_num_t>(pin), 0);
    gpio_set_direction(static_cast<gpio_num_t>(pin), GPIO_MODE_OUTPUT);
    pinMode(pin, OUTPUT);  // зарегистрировать вывод в ядре Arduino для digitalWrite
    digitalWrite(pin, LOW);
  }
  currentStage = 0;
  esp_register_shutdown_handler(shutdownSafely);
}

void setStage(int stage, void (*whileWaiting)()) {
  if (stage < 0 || stage > kStages) return;
  const int combo = comboFor(stage);
  if (combo == currentCombo) {  // те же реле — R1 не дёргаем, меняется только номер ступени
    currentStage = stage;
    return;
  }

  lastSwitchedAt = millis() | 1;           // 0 занят: «не переключались»; | 1 — погрешность 1 мс
  digitalWrite(cfg::kPinRelayPower, LOW);  // снять ток
  pause(cfg::kRelaySwitchPauseMs, whileWaiting);

  if (stage == 0) {
    allOff();
    currentStage = currentCombo = 0;
    return;
  }

  const relaymap::Selectors on = relaymap::selectors(combo);
  digitalWrite(cfg::kPinRelayTap2, on.r2 ? HIGH : LOW);
  digitalWrite(cfg::kPinRelayTap3, on.r3 ? HIGH : LOW);
  digitalWrite(cfg::kPinRelayTap4, on.r4 ? HIGH : LOW);
  digitalWrite(cfg::kPinRelaySoft, on.r5 ? HIGH : LOW);
  pause(cfg::kRelaySettleMs, whileWaiting);
  digitalWrite(cfg::kPinRelayPower, HIGH);  // подать ток
  currentStage = stage;
  currentCombo = combo;
}

int stage() { return currentStage; }
bool needsSwitch(int stage) { return comboFor(stage) != currentCombo; }
uint32_t switchedAt() { return lastSwitchedAt; }

bool isValidMap(const uint8_t combo[kStages]) { return relaymap::valid(combo); }

bool setMap(const uint8_t combo[kStages]) {
  if (!isValidMap(combo)) return false;
  memcpy(stageToCombo, combo, kStages);
  return true;
}

const uint8_t* map() { return stageToCombo; }

}  // namespace relays
