#include "web_ui.h"

#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>

#include "api.h"
#include "bridge/central.h"
#include "bridge/devices.h"
#include "bridge/peripheral.h"
#include "config.h"
#include "fan/fan_controller.h"
#include "guard.h"
#include "ota.h"
#include "page.h"
#include "system/logging.h"
#include "wifi_link.h"

namespace web {
namespace {

AsyncWebServer http(80);
AsyncWebSocket ws("/ws");  // живые данные: без пароля, только чтение, только со страницы пульта

const char* modeKey(FanMode mode) {
  switch (mode) {
    case FanMode::Auto: return "auto";
    case FanMode::Manual: return "manual";
    case FanMode::Off: return "off";
  }
  return "off";
}

void pushLiveData() {
  using namespace bridge;
  JsonDocument doc;
  doc["version"] = cfg::kFirmwareVersion;  // сменилась — открытый пульт перезагрузит страницу
  doc["trainer"] = central::trainerFresh();
  // false — свой станок (пульсометр) не выбран: пульт подскажет выбрать, а не «ищу».
  doc["trainerChosen"] = devices::hasOwn(Kind::Trainer);
  doc["hrChosen"] = devices::hasOwn(Kind::Hr);
  doc["power"] = live.powerW.load();
  doc["cadence"] = live.cadenceRpm.load();
  doc["speed"] = live.speedKmh.load();
  doc["hrLink"] = central::hrConnected();
  doc["hrFresh"] = central::hrFresh();
  doc["hr"] = live.heartRate.load();
  doc["phone"] = peripheral::phoneConnected();
  const fan::State state = fan::state();
  doc["stage"] = state.stage;
  doc["modeKey"] = modeKey(state.mode);
  doc["boost"] = state.boost;
  doc["reason"] = state.reason;
  doc["avg"] = state.avgPower;
  String out;
  serializeJson(doc, out);
  ws.textAll(out);
}

// Страница сжата ещё при сборке и уходит прямо из флеша, не занимая память.
void sendIndex(AsyncWebServerRequest* request) {
  AsyncWebServerResponse* response =
      request->beginResponse(200, "text/html", kIndexHtmlGz, sizeof(kIndexHtmlGz));
  response->addHeader("Content-Encoding", "gzip");
  response->addHeader("Cache-Control", "no-store");  // после прошивки — сразу новая страница
  request->send(response);
}

}  // namespace

void begin() {
  wifi_link::begin();
  guard::begin();

  // Ни одну страницу нельзя встроить в чужую: иначе сайт подложил бы пульт невидимкой
  // под свои кнопки, и нажатия шли бы «со страницы пульта» (clickjacking).
  DefaultHeaders::Instance().addHeader("X-Frame-Options", "DENY");
  http.addMiddleware(&guard::knownHost());
  http.on("/", HTTP_GET, sendIndex).addMiddleware(&guard::auth());
  api::attach(http);
  ota::attach(http);
  // Живые данные читает только страница пульта: чужой сайт в браузере их не получит.
  ws.setFilter([](AsyncWebServerRequest* request) { return guard::isSameOrigin(request); });
  ws.onEvent([](AsyncWebSocket*, AsyncWebSocketClient* client, AwsEventType type, void*, uint8_t*,
                size_t) {
    if (type != WS_EVT_CONNECT) return;
    logging::temporary.printf("Пульт открыт (клиент %lu)\n",
                              static_cast<unsigned long>(client->id()));
  });
  http.addHandler(&ws);
  http.begin();
}

void loop() {
  wifi_link::loop();
  ota::loop();

  static uint32_t lastPush = 0;
  if (millis() - lastPush < cfg::kWebPushMs) return;
  lastPush = millis();
  ws.cleanupClients(cfg::kMaxWebClients);
  if (ws.count() > 0) pushLiveData();
}

}  // namespace web
