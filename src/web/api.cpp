#include "api.h"

#include <ArduinoJson.h>
#include <AsyncJson.h>
#include <ESPAsyncWebServer.h>
#include <WiFi.h>

#include <iterator>

#include "bridge/central.h"
#include "bridge/peripheral.h"
#include "config.h"
#include "fan/fan_controller.h"
#include "guard.h"
#include "ota.h"
#include "settings_parser.h"
#include "system/counters.h"
#include "system/firmware_check.h"
#include "system/log_store.h"
#include "system/logging.h"
#include "system/status.h"

namespace web::api {
namespace {

// Обработчики выполняются в задаче веб-сервера: логику не трогаем,
// только снимок настроек и запросы в почтовый ящик вентилятора.

void sendJson(AsyncWebServerRequest* request, const JsonDocument& doc, int code = 200) {
  String out;
  serializeJson(doc, out);
  request->send(code, "application/json", out);
}

void sendError(AsyncWebServerRequest* request, int code, const String& message) {
  JsonDocument doc;
  doc["error"] = message;
  sendJson(request, doc, code);
}

void sendOk(AsyncWebServerRequest* request) {
  request->send(200, "application/json", "{\"ok\":true}");
}

void getSettings(AsyncWebServerRequest* request) {
  const fan::Snapshot snap = fan::snapshot();
  const FanSettings& s = snap.settings;
  JsonDocument doc;
  doc["ftp"] = s.ftp;
  doc["hrMax"] = s.hrMax;
  doc["hrHyst"] = s.hrHyst;
  doc["coolHr"] = s.coolHr;
  doc["warmHr"] = s.warmHr;
  doc["hyst"] = s.hystW;
  doc["upDelay"] = s.upDelayMs / 1000;
  doc["downDelay"] = s.downDelayMs / 1000;
  doc["stopDelay"] = s.stopMs / 1000;
  JsonArray zones = doc["zones"].to<JsonArray>();
  for (uint8_t pct : s.zonePct) zones.add(pct);
  JsonArray map = doc["map"].to<JsonArray>();
  for (uint8_t combo : snap.map) map.add(combo);
  sendJson(request, doc);
}

void postSettings(AsyncWebServerRequest* request, JsonVariant& json) {
  JsonObjectConst body = json.as<JsonObjectConst>();
  if (body.isNull()) return sendError(request, 400, "нужен JSON-объект");

  fan::Snapshot snap = fan::snapshot();
  FanSettings& settings = snap.settings;
  using Limits = FanSettings;

  SettingsParser parser(body);
  bool ok =
      parser.integer("ftp", Limits::kFtpMin, Limits::kFtpMax, settings.ftp) &&
      parser.integer("hrMax", 0, Limits::kHrMaxLimit, settings.hrMax) &&
      parser.integer("hrHyst", 0, Limits::kHrHystMax, settings.hrHyst) &&
      parser.integer("coolHr", 0, Limits::kRestHrLimit, settings.coolHr) &&
      parser.integer("warmHr", 0, Limits::kRestHrLimit, settings.warmHr) &&
      parser.integer("hyst", Limits::kHystMin, Limits::kHystMax, settings.hystW) &&
      parser.seconds("upDelay", Limits::kUpDelayMinMs, Limits::kUpDelayMaxMs, settings.upDelayMs) &&
      parser.seconds("downDelay", Limits::kDownDelayMinMs, Limits::kDownDelayMaxMs,
                     settings.downDelayMs) &&
      parser.seconds("stopDelay", Limits::kStopMinMs, Limits::kStopMaxMs, settings.stopMs) &&
      parser.bytes("zones", Limits::kZonePctMin, Limits::kZonePctMax, settings.zonePct,
                   std::size(settings.zonePct)) &&
      parser.bytes("map", 1, relays::kStages, snap.map.data(), snap.map.size());
  if (!ok) return sendError(request, 400, parser.error());

  // Сначала проверяем всё, потом применяем — чтобы не сохранить половину. Пределы уже
  // проверены, у настроек остался только порядок зон; таблицу проверяет requestRelayMap.
  if (!settings.valid()) return sendError(request, 400, "zones: границы должны строго возрастать");
  if (parser.has("map") && !fan::requestRelayMap(snap.map)) {
    return sendError(request, 400, "map: нужно 8 чисел 1..8");
  }
  fan::requestSettings(settings);
  sendOk(request);
}

void postMode(AsyncWebServerRequest* request, JsonVariant& json) {
  const char* name = json["mode"] | "";
  JsonVariantConst stageVar = json["stage"];
  const long stage = stageVar.is<long>() ? stageVar.as<long>() : -1;
  JsonVariantConst adjust = json["adjust"];
  if (!adjust.isNull() && !adjust.is<bool>()) {
    return sendError(request, 400, "adjust: true или false");
  }

  FanMode mode;
  int boost = 0;
  if (!strcmp(name, "auto")) {
    mode = FanMode::Auto;
    SettingsParser parser(json.as<JsonObjectConst>());
    if (!parser.integer("boost", -FanLogic::kMaxBoost, FanLogic::kMaxBoost, boost)) {
      return sendError(request, 400, parser.error());
    }
  } else if (!strcmp(name, "off")) {
    mode = FanMode::Off;
  } else if (!strcmp(name, "manual") && stage >= 0 && stage <= relays::kStages) {
    mode = FanMode::Manual;
  } else {
    return sendError(request, 400, "mode: auto, off или manual со stage 0..8");
  }

  const int manualStage = mode == FanMode::Manual ? static_cast<int>(stage) : 0;
  if (adjust.as<bool>() && mode != FanMode::Off) {
    fan::requestAdjust(mode, manualStage, boost);
  } else {
    fan::requestMode(mode, manualStage, boost);
  }
  sendOk(request);
}

// ---------- Устройства ----------------------------------------------------------

using bridge::Kind;

const char* kindName(Kind kind) { return kind == Kind::Trainer ? "trainer" : "hr"; }

bool parseKind(const char* name, Kind& out) {
  for (Kind kind : {Kind::Trainer, Kind::Hr}) {
    if (strcmp(name, kindName(kind)) != 0) continue;
    out = kind;
    return true;
  }
  return false;
}

void getDevices(AsyncWebServerRequest* request) {
  namespace central = bridge::central;
  JsonDocument doc;
  doc["scanning"] = central::scanning();
  doc["phone"] = bridge::peripheral::phoneConnected();
  for (Kind kind : {Kind::Trainer, Kind::Hr}) {
    bridge::PeerView view = central::peer(kind);
    JsonObject device = doc[kindName(kind)].to<JsonObject>();
    device["connected"] = view.connected;
    device["name"] = view.name;
    device["address"] = view.address;
    device["saved"] = view.saved;
    if (kind == Kind::Trainer && view.connected) device["model"] = view.model;
    if (kind == Kind::Hr) {
      device["fresh"] = central::hrFresh();  // ремень бывает на связи, но без пульса
    }
  }
  JsonArray list = doc["nearby"].to<JsonArray>();
  for (const bridge::Nearby& found : central::nearby()) {
    JsonObject device = list.add<JsonObject>();
    device["kind"] = kindName(found.kind);
    device["name"] = found.name;
    device["address"] = found.address;
    device["rssi"] = found.rssi;
    device["age"] = found.ageMs / 1000;
  }
  sendJson(request, doc);
}

void postScan(AsyncWebServerRequest* request, JsonVariant&) {
  bridge::central::requestScan();
  sendOk(request);
}

// {"kind":"trainer"|"hr"} — и для «переподключить», и для «забыть».
template <void (*Action)(Kind)>
void postKind(AsyncWebServerRequest* request, JsonVariant& json) {
  Kind kind;
  if (!parseKind(json["kind"] | "", kind)) return sendError(request, 400, "kind: trainer или hr");
  Action(kind);
  sendOk(request);
}

void postSelect(AsyncWebServerRequest* request, JsonVariant& json) {
  Kind kind;
  if (!parseKind(json["kind"] | "", kind)) return sendError(request, 400, "kind: trainer или hr");
  std::string address = json["address"] | "";
  if (!bridge::central::select(kind, address)) {
    return sendError(request, 400, "устройство не найдено поиском — нажмите «Искать»");
  }
  sendOk(request);
}

// ---------- Система и журнал ------------------------------------------------------

void getSystem(AsyncWebServerRequest* request) {
  const counters::Counters& counts = counters::all;
  JsonDocument doc;
  doc["version"] = cfg::kFirmwareVersion;
  doc["resetReason"] = status::resetReason();
  doc["uptime"] = millis() / 1000;
  doc["heap"] = ESP.getFreeHeap();
  doc["minHeap"] = ESP.getMinFreeHeap();
  doc["psram"] = ESP.getFreePsram();
  doc["sketch"] = ESP.getSketchSize();
  doc["sketchFree"] = ESP.getFreeSketchSpace();
  bool isHome = WiFi.status() == WL_CONNECTED;
  doc["wifi"] = isHome ? WiFi.SSID() : String(cfg::kApSsid);
  doc["ap"] = !isHome;
  doc["ip"] = isHome ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
  doc["rssi"] = isHome ? WiFi.RSSI() : 0;
  doc["packets"] = counts.trainerPackets.load();
  doc["trainerDrops"] = counts.trainerDrops.load();
  doc["hrDrops"] = counts.hrDrops.load();
  doc["phoneDrops"] = counts.phoneDisconnects.load();
  doc["maxGap"] = counts.maxGapMs.load();
  doc["verbose"] = logging::verbose.load();
  doc["locked"] = guard::locked();
  doc["verifying"] = firmware_check::verifying();
  doc["rolledBackFrom"] = firmware_check::rolledBackFrom();
  sendJson(request, doc);
}

// ?after=N — строки журнала с номером больше N, не больше kLogPage за раз: ответ собирается
// во внутренней памяти. more — есть ещё, id — см. logging::journalId().
constexpr size_t kLogPage = 160;
void getLog(AsyncWebServerRequest* request) {
  uint32_t after = 0;
  if (const AsyncWebParameter* afterParam = request->getParam("after")) {
    after = afterParam->value().toInt();
  }
  JsonDocument doc;
  doc["id"] = logging::journalId();
  JsonArray lines = doc["lines"].to<JsonArray>();
  doc["more"] = logging::forEachSince(after, kLogPage, [&](const logging::LineView& line) {
    JsonArray fields = lines.add<JsonArray>();
    fields.add(line.seq);
    fields.add(line.ms);
    fields.add(line.text);
    fields.add(line.epoch);
  });
  sendJson(request, doc);
}

void postClearLog(AsyncWebServerRequest* request, JsonVariant&) {
  logging::clear();
  logging::events.println("Журнал очищен из пульта");
  log_store::wake();
  sendOk(request);
}

void postVerbose(AsyncWebServerRequest* request, JsonVariant& json) {
  if (!json["on"].is<bool>()) return sendError(request, 400, "on: true или false");
  logging::verbose = json["on"].as<bool>();
  logging::events.printf("Подробный лог: %s (из пульта)\n",
                         logging::verbose ? "включён" : "выключен");
  sendOk(request);
}

void postRestart(AsyncWebServerRequest* request, JsonVariant&) {
  // Перезапуск во время проверки вернул бы прошлую прошивку.
  if (firmware_check::verifying()) return sendError(request, 409, ota::kBusyMessage);
  logging::events.println("Перезапуск по просьбе пульта");
  ota::restartSoon(800);
  sendOk(request);
}

// Тело «кусками» (Transfer-Encoding: chunked) не принимаем — ответ будет 404. Библиотека
// выделяет буфер по заявленной длине, а куски копирует в него без проверки: длинное тело
// переписало бы чужую память, причём ещё до проверки пароля (middleware — после тела).
// Фильтр вызывается, когда все заголовки уже разобраны, но тело ещё не читалось.
bool hasPlainBody(AsyncWebServerRequest* request) {
  return !request->hasHeader("Transfer-Encoding");
}

AsyncCallbackJsonWebHandler* jsonPost(const char* uri, ArJsonRequestHandlerFunction callback) {
  auto* handler = new AsyncCallbackJsonWebHandler(uri, callback);  // живёт всё время работы
  handler->setMethod(HTTP_POST);
  handler->setFilter(hasPlainBody);
  return handler;
}

}  // namespace

void attach(AsyncWebServer& server) {
  server.on("/api/settings", HTTP_GET, getSettings).addMiddleware(&guard::auth());
  server.on("/api/devices", HTTP_GET, getDevices).addMiddleware(&guard::auth());
  server.on("/api/system", HTTP_GET, getSystem).addMiddleware(&guard::auth());
  server.on("/api/log", HTTP_GET, getLog).addMiddleware(&guard::auth());
  // Порядок: сначала «свой ли источник», потом пароль, потом «не заперто ли».
  for (auto* handler : {
           jsonPost("/api/settings", postSettings),
           jsonPost("/api/mode", postMode),
           jsonPost("/api/devices/scan", postScan),
           jsonPost("/api/devices/reconnect", postKind<bridge::central::reconnect>),
           jsonPost("/api/devices/forget", postKind<bridge::central::forget>),
           jsonPost("/api/devices/select", postSelect),
           jsonPost("/api/log/clear", postClearLog),
           jsonPost("/api/system/verbose", postVerbose),
           jsonPost("/api/system/restart", postRestart),
       }) {
    server.addHandler(handler).addMiddlewares(
        {&guard::sameOrigin(), &guard::auth(), &guard::unlocked()});
  }
}

}  // namespace web::api
