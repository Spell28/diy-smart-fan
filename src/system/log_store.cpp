#include "log_store.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <LogArchive.h>
#include <esp_task_wdt.h>
#include <esp_timer.h>
#include <time.h>

#include <mutex>

#include "logging.h"

namespace log_store {
namespace {

constexpr const char* kMount = "/log";
constexpr const char* kPartition = "spiffs";
// Пачка раз в 5 с: при падении теряются только последние секунды, а износ мал —
// событий за тренировку около сотни, и LittleFS распределяет их по всему разделу.
constexpr uint32_t kWritePeriodMs = 5000;
// После включения ждём часы из сети, чтобы первые строки сохранились со временем.
constexpr uint32_t kClockWaitMs = 20000;
constexpr uint32_t kFlushWaitMs = 1000;
// По сроку удаляем, только когда часы столько идут ровно: один неверный ответ сервера
// времени стёр бы весь журнал.
constexpr int64_t kSteadyClockS = 10 * 60;
// Строк за один проход: копия в памяти мала, даже если флеш долго не принимал записи.
constexpr size_t kBatchLines = 100;

LogArchive archive(kMount);
std::mutex fileMutex;  // пишут и своя задача, и flush() из loop
bool mounted = false;
TaskHandle_t task = nullptr;

bool mount() {
  return LittleFS.begin(/*formatOnFail=*/false, kMount, /*maxOpenFiles=*/4, kPartition);
}

// Вызывать под fileMutex.
bool clockSteady(uint32_t now) {
  static int64_t bootEpoch = 0, steadySince = 0;
  const int64_t uptime = esp_timer_get_time() / 1000000;
  const int64_t boot = static_cast<int64_t>(now) - uptime;
  if (llabs(boot - bootEpoch) > 2) steadySince = uptime;  // часы перевели
  bootEpoch = boot;
  return uptime - steadySince >= kSteadyClockS;
}

// Вызывать под fileMutex. Строки считаются сохранёнными только после удачной записи: при
// ошибке они уйдут в следующий раз (может быть, часть — второй раз).
void writeNew() {
  if (!mounted) return;
  const uint32_t now = static_cast<uint32_t>(time(nullptr));
  for (;;) {
    const logging::Unsaved unsaved = logging::peekUnsaved(kBatchLines);
    // Не удалились старые файлы — новое не пишем: следующая очистка стёрла бы и его.
    const bool ok = (!unsaved.wipe || archive.wipe()) && archive.append(unsaved.records, now);
    if (!ok) {
      // В Serial, а не в журнал: иначе каждая неудача рождала бы новую запись.
      Serial.println("Журнал: ошибка записи во флеш");
      break;
    }
    logging::markSaved(unsaved);
    if (unsaved.records.size() < kBatchLines) break;
  }
  archive.prune(clockSteady(now) ? now : 0);  // 0 — только по размеру
}

void storeTask(void*) {
  if (!mounted) {
    // Первый запуск: раздел пуст. Размечаем здесь, чтобы не задерживать setup().
    std::lock_guard<std::mutex> lock(fileMutex);
    mounted = LittleFS.format() && mount();
  }
  if (!mounted) logging::events.println("Журнал: флеш недоступен, записи только до перезапуска");
  // Под сторожевым таймером с этого места: разметка выше может идти долго. Зависнет запись
  // во флеш — плата перезапустится, а не будет молча терять журнал.
  esp_task_wdt_add(nullptr);
  for (;;) {
    esp_task_wdt_reset();
    const bool asked = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(kWritePeriodMs)) > 0;
    const uint32_t now = static_cast<uint32_t>(time(nullptr));
    if (!asked && !LogArchive::clockSet(now) && millis() < kClockWaitMs) continue;
    std::lock_guard<std::mutex> lock(fileMutex);
    writeNew();
  }
}

}  // namespace

void begin() {
  mounted = mount();
  if (mounted) archive.load(logging::restore);
  xTaskCreatePinnedToCore(storeTask, "log_store", /*стек, байт=*/6144, nullptr,
                          /*приоритет=*/1, &task, /*ядро=*/1);
}

void wake() {
  if (task) xTaskNotifyGive(task);
}

void flush() {
  const uint32_t start = millis();
  std::unique_lock<std::mutex> lock(fileMutex, std::defer_lock);
  while (!lock.try_lock()) {
    if (millis() - start > kFlushWaitMs) return;
    delay(10);
  }
  writeNew();
}

}  // namespace log_store
