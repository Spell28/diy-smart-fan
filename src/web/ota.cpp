#include "ota.h"

#include <ArduinoOTA.h>
#include <ESPAsyncWebServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <esp_task_wdt.h>

#include <atomic>

#include "config.h"
#include "credentials.h"
#include "fan/fan_controller.h"
#include "fan/relays.h"
#include "guard.h"
#include "page.h"
#include "system/firmware_check.h"
#include "system/log_store.h"
#include "system/logging.h"

namespace web::ota {
namespace {

// ---------- Загрузка через страницу -------------------------------------------------
// Файл приходит кусками в задаче веб-сервера РАНЬШЕ, чем библиотека проверит пароль
// (middleware запускается после всего тела). Поэтому пароль и источник проверяем
// сами на первом же куске, а загрузку ведёт только один «владелец».

AsyncWebServerRequest* owner = nullptr;  // чья загрузка идёт сейчас
bool uploadOk = false;                   // последняя загрузка владельца завершилась успешно
// Первый файл владельца дошёл до конца. Остальные файлы того же запроса пропускаем: иначе
// второй получил бы ответ 500, хотя первый уже записан и загрузится после перезапуска.
bool fileDone = false;
std::atomic<uint32_t> restartAt{0};  // после успеха — перезапуск
bool arduinoOtaStarted = false;

// Пометка на запросе: файл пришёл во время проверки прошивки и не принят. Проверка может
// закончиться, пока он докачивается, поэтому к ответу помним причину, а не смотрим заново.
constexpr const char* kRefusedByCheck = "refusedByCheck";

void abortUpload(const char* why) {
  if (Update.isRunning()) Update.abort();
  if (owner) {
    logging::events.printf("Обновление: отменено (%s)\n", why);
    fan::setSuspended(false);
  }
  owner = nullptr;
}

// Первый кусок файла. false — не принимаем: даже второй файл в запросе самого владельца.
bool startUpload(AsyncWebServerRequest* request, const String& filename) {
  if (!guard::allowed(request)) return false;  // без пароля — ни байта во флеш
  if (firmware_check::verifying()) {
    request->setAttribute(kRefusedByCheck, true);
    return false;
  }
  if (owner) return false;      // уже идёт другая загрузка — этот ответ будет 409
  if (restartAt) return false;  // прошивка уже записана, ждём перезапуска
  // Владельца нет, а запись идёт — это ArduinoOTA в loop(). Прервать её отсюда нельзя:
  // она пишет в тот же Update. Ответ тоже будет 409.
  if (Update.isRunning()) return false;
  owner = request;
  uploadOk = false;
  fileDone = false;
  fan::setSuspended(true);  // снимаем при любой неудаче; после успеха — держим до перезапуска
  request->onDisconnect([request] {
    if (owner != request) return;
    if (uploadOk) {
      // Прошивка уже записана, не дошёл только ответ. Перезапускаемся, как после удачной:
      // вторая запись без перезапуска затёрла бы версию, к которой можно откатиться.
      owner = nullptr;
      restartSoon(1000);
    } else {
      abortUpload("связь оборвалась");
    }
  });
  logging::events.printf("Обновление: принимаю %s\n", filename.c_str());
  if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(logging::events);
  return true;
}

void onUpload(AsyncWebServerRequest* request, const String& filename, size_t index, uint8_t* data,
              size_t len, bool final) {
  if (request == owner && fileDone) return;
  if (index == 0 && !startUpload(request, filename)) return;
  if (request != owner) return;
  if (Update.isRunning() && Update.write(data, len) != len) Update.printError(logging::events);
  if (!final) return;
  fileDone = true;
  uploadOk = Update.end(/*evenIfRemaining=*/true);
  if (uploadOk) {
    logging::events.printf("Обновление: записано %u байт, перезапуск\n", index + len);
  } else {
    Update.printError(logging::events);
    if (Update.isRunning()) Update.abort();  // иначе следующая загрузка получит отказ
  }
}

void onUploadDone(AsyncWebServerRequest* request) {
  // Сюда попадает и запрос без файла, и чужой: перезапуск — только после своей удачной загрузки.
  if (request != owner) {
    if (request->hasAttribute(kRefusedByCheck)) {
      request->send(409, "text/plain; charset=utf-8", kBusyMessage);
      return;
    }
    const bool busy = owner || Update.isRunning() || restartAt;
    request->send(busy ? 409 : 400, "text/plain; charset=utf-8",
                  busy ? "Уже идёт другая загрузка" : "Нет файла прошивки или нет доступа");
    return;
  }
  owner = nullptr;
  if (!uploadOk) {
    fan::setSuspended(false);
    request->send(500, "text/plain; charset=utf-8", Update.errorString());
    return;
  }
  request->send(200, "text/plain; charset=utf-8",
                "Готово, вентилятор перезапускается. Не выключайте плату полторы минуты");
  restartSoon(1000);
}

// Файл прошивки шлют только формой (update.html и пульт — FormData). Остальное отсекаем
// до разбора тела: оно разбирается раньше проверки пароля.
bool isFileForm(AsyncWebServerRequest* request) {
  return request->multipart() && !request->hasHeader("Transfer-Encoding");
}

}  // namespace

void attach(AsyncWebServer& server) {
  server
      .on("/update", HTTP_GET,
          [](AsyncWebServerRequest* request) { request->send(200, "text/html", kUpdateHtml); })
      .addMiddlewares({&guard::auth(), &guard::unlocked()});
  server.on("/update", HTTP_POST, onUploadDone, onUpload)
      .setFilter(isFileForm)
      .addMiddlewares({&guard::sameOrigin(), &guard::auth(), &guard::unlocked()});
  // Не форма с файлом: тело не разбираем (у обработчика нет onUpload), сразу отказ.
  server.on("/update", HTTP_POST, [](AsyncWebServerRequest* request) {
    request->send(415, "text/plain; charset=utf-8", "Прошивку отправляют формой с файлом");
  });
}

void onWifiUp() {
  if (arduinoOtaStarted || guard::locked()) return;
  ArduinoOTA.setHostname(cfg::kHostname);
  ArduinoOTA.setPort(cfg::kOtaPort);
  ArduinoOTA.setPassword(secrets::kAdminPass);
  ArduinoOTA.setMdnsEnabled(false);  // mDNS уже поднят веб-модулем
  ArduinoOTA.setRebootOnSuccess(true);
  // ArduinoOTA работает внутри loop() и держит его, пока идёт загрузка:
  // выключаем вентилятор сразу и кормим сторожевой таймер по ходу. Режим не трогаем:
  // после ошибки ступень вернёт fan::loop().
  ArduinoOTA.onStart([] {
    relays::setStage(0);
    logging::events.println("Обновление по Wi-Fi: начато, вентилятор выключен");
  });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    esp_task_wdt_reset();
    static unsigned int lastPercent = 0;
    unsigned int percent = total ? done * 100 / total : 0;
    if (percent / 10 != lastPercent / 10) logging::temporary.printf("  %u%%\n", percent);
    lastPercent = percent;
  });
  ArduinoOTA.onEnd([] {
    logging::events.println("Обновление по Wi-Fi: готово, перезапуск");
    log_store::flush();
  });
  // Сюда попадает и неверный пароль, ещё до onStart, — поэтому только запись в журнал:
  // ни режим, ни setSuspended загрузки через страницу отсюда менять нельзя.
  ArduinoOTA.onError(
      [](ota_error_t e) { logging::events.printf("Обновление по Wi-Fi: ошибка %u\n", e); });
  ArduinoOTA.begin();
  MDNS.enableArduino(cfg::kOtaPort, /*auth=*/true);
  arduinoOtaStarted = true;
}

// 0 в restartAt — «перезапуск не нужен», а сумма может случайно дать ровно 0. «| 1» делает её
// нечётной, то есть сдвигает срок не больше чем на 1 мс.
void restartSoon(uint32_t delayMs) { restartAt = (millis() + delayMs) | 1; }

void loop() {
  uint32_t at = restartAt;
  // Пока прошивка проверяется или ждёт перезапуска, pio подождёт: вторая загрузка затёрла бы
  // прошлую версию.
  if (arduinoOtaStarted && !at && !firmware_check::verifying()) ArduinoOTA.handle();
  // Разность со знаком: до срока она отрицательная, и переход millis() через ноль не мешает.
  if (at && static_cast<int32_t>(millis() - at) >= 0) {
    log_store::flush();
    ESP.restart();
  }
}

}  // namespace web::ota
