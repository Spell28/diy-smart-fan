#include "guard.h"

#include <ESPAsyncWebServer.h>

#include "config.h"
#include "credentials.h"
#include "system/logging.h"

namespace web::guard {
namespace {

AsyncAuthenticationMiddleware authMiddleware;

// Host — только fan, fan.local, имя от роутера (fan.lan, fan.home…) или IP. При DNS
// rebinding (см. guard.h) Origin чужого сайта совпал бы с Host, и одной проверки
// Origin не хватило бы.
bool hostOk(String host) {
  int colon = host.indexOf(':');
  if (colon >= 0) host = host.substring(0, colon);
  host.toLowerCase();
  if (host.isEmpty()) return false;
  bool ip = true;
  for (char c : host) ip = ip && (isDigit(c) || c == '.');
  if (ip) return true;
  static const char* const kSuffixes[] = {"",      ".local",       ".lan",
                                          ".home", ".localdomain", ".home.arpa"};
  for (const char* suffix : kSuffixes) {
    if (host == String(cfg::kHostname) + suffix) return true;
  }
  return false;
}

bool matchesHost(const String& url, const String& host) {
  String prefix = "http://" + host;
  return url == prefix || url.startsWith(prefix + "/");
}

// Для всех запросов, и для GET: иначе чужой сайт через DNS rebinding прочитал бы страницы
// и ответы API (после входа браузер сам приложит пароль).
AsyncMiddlewareFunction knownHostMiddleware([](AsyncWebServerRequest* request,
                                               ArMiddlewareNext next) {
  if (!hostOk(request->host())) {
    request->send(403, "text/plain; charset=utf-8", "Заходите по адресу fan.local или по IP");
    return;
  }
  next();
});

AsyncMiddlewareFunction sameOriginMiddleware([](AsyncWebServerRequest* request,
                                                ArMiddlewareNext next) {
  if (request->method() != HTTP_GET && !isSameOrigin(request)) {
    request->send(403, "text/plain; charset=utf-8", "Запрос не со страницы пульта");
    return;
  }
  next();
});

AsyncMiddlewareFunction unlockedMiddleware([](AsyncWebServerRequest* request,
                                              ArMiddlewareNext next) {
  if (locked()) {
    request->send(403, "text/plain; charset=utf-8",
                  "Управление выключено: задайте имя и свой пароль пульта в include/secrets.h и "
                  "перепрошейте");
    return;
  }
  next();
});

}  // namespace

void begin() {
  // Digest: пароль не уходит в сеть открытым текстом. Браузер спросит его один раз.
  authMiddleware.setUsername(secrets::kAdminUser);
  authMiddleware.setPassword(secrets::kAdminPass);
  authMiddleware.setRealm(cfg::kAuthRealm);
  authMiddleware.setAuthType(AsyncAuthType::AUTH_DIGEST);
  authMiddleware.setAuthFailureMessage("Нужен вход в пульт");
  authMiddleware.generateHash();
  if (locked()) {
    logging::events.println(
        "ВНИМАНИЕ: управление и обновление по Wi-Fi выключены. В include/secrets.h");
    logging::events.println("  нужны kAdminUser и свой kAdminPass от 8 символов, не из образца");
  }
}

AsyncAuthenticationMiddleware& auth() { return authMiddleware; }
AsyncMiddleware& knownHost() { return knownHostMiddleware; }
AsyncMiddleware& sameOrigin() { return sameOriginMiddleware; }
AsyncMiddleware& unlocked() { return unlockedMiddleware; }

// Origin/Referer есть только у запросов из браузера. Если они есть — должны
// указывать на этот же адрес (fan.local или IP), иначе запрос прислал чужой сайт.
bool isSameOrigin(AsyncWebServerRequest* request) {
  const String host = request->host();
  if (!hostOk(host)) return false;
  if (const AsyncWebHeader* origin = request->getHeader("Origin")) {
    return matchesHost(origin->value(), host);
  }
  if (const AsyncWebHeader* referer = request->getHeader("Referer")) {
    return matchesHost(referer->value(), host);
  }
  return true;  // не из браузера (curl, скрипт) — решает пароль
}

bool locked() { return credentials::adminLocked(); }

bool allowed(AsyncWebServerRequest* request) {
  return !locked() && isSameOrigin(request) && authMiddleware.allowed(request);
}

}  // namespace web::guard
