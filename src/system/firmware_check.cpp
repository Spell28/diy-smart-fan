#include "firmware_check.h"

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_ota_ops.h>

#include <atomic>

#include "config.h"
#include "log_store.h"
#include "logging.h"

// Arduino подтверждает новую прошивку сразу при старте, ещё до setup(), и откат никогда бы
// не сработал. Эта функция заменяет одноимённую из ядра: «не подтверждай, я сделаю это сам».
extern "C" bool verifyRollbackLater() { return true; }

namespace firmware_check {
namespace {

constexpr uint32_t kRetryMs = 10000;  // подтверждение не записалось — пробуем снова
// Не подтвердилась за это время — возвращаем прошлую. Новая прошивка пришла по Wi-Fi, и
// без Wi-Fi следующую уже не загрузить: осталась бы только прошивка по USB.
// 15 минут: роутер после отключения света поднимается не сразу, а в сеть SmartFan телефону
// ещё надо вернуться.
constexpr uint32_t kDeadlineMs = 15 * 60 * 1000;

// Пробная версия. Её записывает новая прошивка, а читает прошлая, если загрузчик её вернул.
constexpr const char* kPrefsName = "fwcheck";
constexpr const char* kTryingKey = "trying";

std::atomic<bool> isVerifying{false};
String failedVersion;  // меняется только в begin(), поэтому читать можно из любой задачи

esp_ota_img_states_t runningState() {
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK) {
    return ESP_OTA_IMG_UNDEFINED;  // прошивка по USB: состояния нет
  }
  return state;
}

// Wi-Fi работает: подключились к домашней сети или к своей сети SmartFan кто-то зашёл.
// Иначе следующую прошивку по Wi-Fi уже не загрузить.
bool wifiWorks() {
  return WiFi.status() == WL_CONNECTED ||
         ((WiFi.getMode() & WIFI_MODE_AP) && WiFi.softAPgetStationNum() > 0);
}

// Загрузчик помечает прошивку, от которой отказался. Прошивка по USB эту пометку стирает,
// а память Preferences — нет: без проверки пометки плата после USB сообщила бы о ложном откате.
bool bootloaderRejectedFirmware() { return esp_ota_get_last_invalid_partition() != nullptr; }

void forgetTrying() {
  Preferences prefs;
  prefs.begin(kPrefsName);
  prefs.remove(kTryingKey);
  prefs.end();
}

}  // namespace

void begin() {
  Preferences prefs;
  prefs.begin(kPrefsName);
  const esp_ota_img_states_t state = runningState();
  if (state == ESP_OTA_IMG_NEW) {
    // Загрузчик со старой платы не умеет откатывать и не перевёл прошивку в пробную.
    logging::events.println("Загрузчик без отката — прошейте один раз по USB");
  }
  if (state == ESP_OTA_IMG_PENDING_VERIFY) {
    prefs.putString(kTryingKey, cfg::kFirmwareVersion);
    isVerifying = true;
    logging::events.printf("Новая прошивка: проверяю %lu с и Wi-Fi, питание не выключайте\n",
                           cfg::kFirmwareCheckMs / 1000);
  } else if (prefs.isKey(kTryingKey)) {
    if (bootloaderRejectedFirmware()) {
      failedVersion = prefs.getString(kTryingKey);
      logging::events.printf("Прошивка %s не прижилась — вернулась прошлая версия\n",
                             failedVersion.c_str());
    }
    prefs.remove(kTryingKey);
  }
  prefs.end();
}

void loop() {
  static uint32_t nextTryAt = cfg::kFirmwareCheckMs;
  static bool errorLogged = false;
  static bool cannotRollBack = false;
  if (!isVerifying) return;
  if (!cannotRollBack && millis() >= kDeadlineMs) {
    logging::events.println("Новая прошивка: за 15 минут нет Wi-Fi — возвращаю прошлую");
    log_store::flush();
    esp_ota_mark_app_invalid_rollback_and_reboot();  // возвращается, только если не вышло
    // Прошлой годной нет. Подтверждаем эту: иначе загрузчик после перезапуска счёл бы её сбойной.
    cannotRollBack = true;
    logging::events.println("Новая прошивка: прошлой нет, оставляю эту");
  }
  if (millis() < nextTryAt || !(wifiWorks() || cannotRollBack)) return;

  // Подтверждается не «текущая» прошивка, а та, что записана последней. Поэтому флаг снимаем
  // только после подтверждения: до этого новую загрузку не пускает web/ota.cpp.
  const esp_err_t error = esp_ota_mark_app_valid_cancel_rollback();
  if (error != ESP_OK) {
    nextTryAt = millis() + kRetryMs;
    if (!errorLogged) {
      logging::events.printf("Новая прошивка: не удалось подтвердить (%s), пробую ещё\n",
                             esp_err_to_name(error));
    }
    errorLogged = true;
    return;
  }
  forgetTrying();
  isVerifying = false;
  logging::events.println("Новая прошивка проверена");
}

bool verifying() { return isVerifying; }

const char* rolledBackFrom() { return failedVersion.c_str(); }

}  // namespace firmware_check
