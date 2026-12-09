#pragma once
// Обновление прошивки по Wi-Fi — двумя способами, оба под паролем пульта:
//   • страница http://fan.local/update — выбрать firmware.bin с телефона или компьютера;
//   • с компьютера: pio run -e ota -t upload (ArduinoOTA, порт cfg::kOtaPort).
// На время обновления вентилятор выключается. После удачного плата перезапускается,
// после неудачного вентилятор возвращается к прежнему режиму и ручной ступени.

#include <cstdint>

class AsyncWebServer;

namespace web::ota {

// Ответ 409 на перезапуск и новую загрузку, пока новая прошивка на пробном сроке.
inline constexpr const char* kBusyMessage = "Новая прошивка проверяется, подождите полторы минуты";

void attach(AsyncWebServer& server);  // страница /update; с паролем из образца отвечает 403
void onWifiUp();                      // запустить ArduinoOTA, когда есть домашняя сеть
void loop();                          // ArduinoOTA и отложенный перезапуск
void restartSoon(uint32_t delayMs);   // перезапуск чуть позже — чтобы ответ успел уйти

}  // namespace web::ota
