// Умный вентилятор для велостанка.
//
// ESP32-S3 подключается к станку ThinkRider и пульсометру H303, а телефону с MyWhoosh
// показывается как этот же станок с пульсом. По мощности и пульсу плата переключает
// 5 реле напольного вентилятора (8 ступеней).
//
//   bridge/   мост: central (станок, пульсометр) ↔ peripheral (телефон)
//   fan/      логика ступеней (lib/FanLogic) → реле, кнопка, настройки
//   web/      Wi-Fi и пульт http://fan.local
//   system/   журнал, счётчики, статус и сторожевой таймер, проверка новой прошивки,
//             консоль (команда help)
//
// Подробно — docs/architecture.md.

#include <Arduino.h>

#include "bridge/central.h"
#include "bridge/peripheral.h"
#include "fan/fan_controller.h"
#include "fan/relays.h"
#include "system/console.h"
#include "system/firmware_check.h"
#include "system/log_store.h"
#include "system/status.h"
#include "web/web_ui.h"

void setup() {
  relays::begin();  // первым: до этого выводы реле не управляются
  // Раньше всего остального: если новая прошивка зависнет при запуске, без него не будет отката.
  status::startWatchdog();
  // Без буфера задача, пишущая в журнал, ждёт, пока строка уйдёт по 115200 бод.
  Serial.setTxBufferSize(2048);
  Serial.begin(115200);
  delay(1500);  // дать USB-консоли подняться, чтобы не потерять первые строки

  log_store::begin();  // прошлые строки журнала — раньше новых
  status::begin();
  firmware_check::begin();
  // После сбоя причину пишем во флеш сразу: плата может упасть снова через секунды.
  if (status::crashed()) log_store::flush();
  fan::begin();
  bridge::central::begin(bridge::peripheral::forward);  // данные станка → телефону
  bridge::peripheral::begin();
  bridge::central::start();  // поиск — только после регистрации сервисов peripheral
  web::begin();
}

void loop() {
  status::loop();  // первым: кормит сторожевой таймер
  firmware_check::loop();
  console::loop();
  bridge::peripheral::loop();
  web::loop();
  fan::loop();
  delay(10);
}
