#include "status.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_task_wdt.h>

#include "bridge/central.h"
#include "bridge/peripheral.h"
#include "config.h"
#include "counters.h"
#include "fan/fan_controller.h"
#include "logging.h"

namespace status {
namespace {

// Наименьший запас стека задачи за всё время, байт; -1 — задачи нет. Задачи ищем по имени
// раз в минуту: так не нужны их хэндлы, а удалённая задача просто не найдётся.
long stackLeft(const char* task) {
  TaskHandle_t handle = xTaskGetHandle(task);
  return handle ? static_cast<long>(uxTaskGetStackHighWaterMark(handle)) : -1;
}

// Отдельной строкой: в журнал входит 160 байт. Крупный кусок внутренней памяти нужен
// Wi-Fi и Bluetooth: если он мельчает при большой свободной — память дробится.
void printMemory() {
  logging::temporary.printf(
      "   кусок памяти %u КБ; запас стека, Б: loop %ld, ble_connect %ld, ble_commands %ld, "
      "log_store %ld\n",
      static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
      stackLeft("loopTask"), stackLeft("ble_connect"), stackLeft("ble_commands"),
      stackLeft("log_store"));
}

void printSummary(uint32_t now) {
  static uint32_t lastPackets = 0;
  const counters::Counters& counts = counters::all;
  uint32_t packets = counts.trainerPackets;
  uint32_t perMinute = packets - lastPackets;
  logging::temporary.printf(
      "== Минута %lu: пакетов станка %lu (%.1f/с), макс. пауза %lu мс (за всё время %lu), "
      "обрывов: станок %lu, пульс %lu; отключений телефона %lu, память %lu КБ (минимум %lu), "
      "Wi-Fi %d dBm\n",
      now / 60000, perMinute, static_cast<float>(perMinute) / 60.0f, counts.minuteGapMs.load(),
      counts.maxGapMs.load(), counts.trainerDrops.load(), counts.hrDrops.load(),
      counts.phoneDisconnects.load(), ESP.getFreeHeap() / 1024, ESP.getMinFreeHeap() / 1024,
      WiFi.RSSI());
  counters::all.minuteGapMs = 0;
  lastPackets = packets;
  printMemory();
}

void printStatusLine(uint32_t now) {
  using namespace bridge;
  Serial.printf("[%5lu с] ", now / 1000);
  if (central::trainerFresh()) {
    Serial.printf("%4d Вт  %5.1f об/мин  %5.1f км/ч", live.powerW.load(), live.cadenceRpm.load(),
                  live.speedKmh.load());
  } else {
    Serial.print("  станок: нет данных           ");
  }
  if (central::hrFresh()) {
    Serial.printf("  пульс %3d", live.heartRate.load());
  } else {
    Serial.print("  пульс  —");
  }
  const fan::State fanState = fan::state();
  Serial.printf("  | ступень %d (%s, ср. %d Вт) | станок %s, пульс %s, телефон %s\n",
                fanState.stage, fanState.reason, fanState.avgPower,
                central::trainerConnected() ? "да" : "ищу", central::hrConnected() ? "да" : "ищу",
                peripheral::phoneConnected() ? "да" : "нет");
}

// Светодиод: красный — никого нет, жёлтый — только станок, голубой — только пульс,
// зелёный — оба на связи.
void updateLed() {
  bool hasTrainer = bridge::central::trainerConnected();
  bool hasHr = bridge::central::hrConnected();
  uint8_t r = 0, g = 0, b = 0;
  if (hasTrainer && hasHr) {
    g = 30;
  } else if (hasTrainer) {
    r = 30, g = 20;
  } else if (hasHr) {
    g = 20, b = 30;
  } else {
    r = 30;
  }
  rgbLedWrite(cfg::kPinRgbLed, r, g, b);
}

}  // namespace

const char* resetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "включение питания";
    case ESP_RST_SW: return "перезапуск программой (в т.ч. после прошивки)";
    case ESP_RST_PANIC: return "ПАДЕНИЕ программы";
    case ESP_RST_TASK_WDT: return "СТОРОЖЕВОЙ ТАЙМЕР: программа зависла";
    case ESP_RST_INT_WDT: return "СТОРОЖЕВОЙ ТАЙМЕР прерываний";
    case ESP_RST_WDT: return "сторожевой таймер";
    case ESP_RST_BROWNOUT: return "ПРОСАДКА ПИТАНИЯ — проверьте блок питания (нужно 5 В 2 А)";
    case ESP_RST_EXT: return "кнопка RST";
    case ESP_RST_USB: return "перезапуск по USB";
    default: return "другая";
  }
}

ResetKind resetKind() {
  switch (esp_reset_reason()) {
    case ESP_RST_BROWNOUT: return ResetKind::Brownout;
    case ESP_RST_PANIC:
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return ResetKind::Crash;
    default: return ResetKind::Normal;
  }
}

bool crashed() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:
    case ESP_RST_SW:
    case ESP_RST_EXT:
    case ESP_RST_USB: return false;
    default: return true;
  }
}

void startWatchdog() {
  // setup() и loop() обязаны отмечаться не реже, чем раз в kWatchdogTimeoutS — иначе перезапуск.
  esp_task_wdt_config_t wdt = {
      .timeout_ms = cfg::kWatchdogTimeoutS * 1000, .idle_core_mask = 1 << 0, .trigger_panic = true};
  esp_task_wdt_reconfigure(&wdt);
  esp_task_wdt_add(nullptr);
}

void begin() {
  logging::events.printf("\nУмный вентилятор %s\n", cfg::kFirmwareVersion);
  logging::events.printf("Причина запуска: %s\n", resetReason());
}

void loop() {
  esp_task_wdt_reset();

  static uint32_t lastStatus = 0, lastSummary = 0;
  uint32_t now = millis();
  if (now - lastStatus < cfg::kStatusPeriodMs) return;
  lastStatus = now;

  if (now - lastSummary >= cfg::kSummaryPeriodMs) {
    printSummary(now);
    lastSummary = now;
  }
  printStatusLine(now);
  updateLed();
}

}  // namespace status
