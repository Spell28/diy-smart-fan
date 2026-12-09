#include "wifi_link.h"

#include <ESPmDNS.h>
#include <WiFi.h>

#include "config.h"
#include "credentials.h"
#include "ota.h"
#include "system/logging.h"

namespace web::wifi_link {
namespace {

bool apMode = false;
// Домашняя сеть уже была с момента включения. Своя сеть поднимается, только если её
// не было ни разу: при обрыве посреди работы плата переподключается к роутеру.
bool homeSeen = false;
bool homeMissing = false;  // не ответила за kWifiFallbackMs — дальше пробуем раз в минуту

// Переподключение ведём сами. Автоматическое у Arduino после AUTH_FAIL или ASSOC_LEAVE
// сдаётся навсегда, а при NO_AP_FOUND (роутер перезагружается) пробует без паузы.
// Первая пауза 15 с: роутер с WPA3 или медленным DHCP подключается дольше 5 с, и ранний
// повтор сорвал бы подключение, которое ещё идёт.
constexpr uint32_t kRetryPausesMs[] = {15000, 30000, 60000};  // дальше — раз в минуту
bool linkLost = false;                                        // была связь с домашней и пропала
uint32_t lostAt = 0;
size_t retries = 0;
uint32_t lastTry = 0;
uint32_t startedAt = 0;

void tryHomeNetwork() {
  lastTry = millis();
  WiFi.begin(secrets::kWifiSsid, secrets::kWifiPass);
}

uint32_t retryPause() {
  constexpr size_t kCount = sizeof(kRetryPausesMs) / sizeof(kRetryPausesMs[0]);
  return kRetryPausesMs[retries < kCount ? retries : kCount - 1];
}

// Домашняя сеть уже была. Своя сеть здесь не поднимается: роутер просто перезагружается.
void keepHomeNetwork(bool home) {
  if (home) {
    if (linkLost) {
      logging::events.printf("Wi-Fi: снова на связи через %lu с\n",
                             static_cast<unsigned long>((millis() - lostAt) / 1000));
    }
    linkLost = false;
    return;
  }
  if (!linkLost) {
    linkLost = true;
    lostAt = lastTry = millis();
    retries = 0;
    logging::events.println("Wi-Fi: связь с роутером пропала, переподключаюсь");
    return;
  }
  if (millis() - lastTry < retryPause()) return;
  retries++;
  logging::temporary.printf("Wi-Fi: попытка %u\n", static_cast<unsigned>(retries));
  tryHomeNetwork();
}

// Своя сеть поднимается рядом с попытками подключиться к домашней (AP+STA).
void startAccessPoint() {
  WiFi.mode(WIFI_AP_STA);
  if (!WiFi.softAP(cfg::kApSsid, secrets::kApPass)) {
    logging::events.println("Wi-Fi: своя сеть не поднялась");
  }
  apMode = true;
  // mDNS в своей сети не работает — заходить по IP.
  logging::events.printf("Wi-Fi: своя сеть %s, пульт http://%s; домашнюю пробую раз в минуту\n",
                         cfg::kApSsid, WiFi.softAPIP().toString().c_str());
}

void stopAccessPoint() {
  WiFi.softAPdisconnect(/*wifioff=*/true);
  WiFi.mode(WIFI_STA);
  apMode = false;
  logging::events.printf("Wi-Fi: домашняя сеть появилась — сеть %s выключена\n", cfg::kApSsid);
}

}  // namespace

void begin() {
  WiFi.setHostname(cfg::kHostname);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);  // переподключает keepHomeNetwork()
  logging::events.printf("Wi-Fi: подключаюсь к «%s»…\n", secrets::kWifiSsid);
  tryHomeNetwork();
  startedAt = lastTry;
}

void loop() {
  bool home = WiFi.status() == WL_CONNECTED;
  if (apMode && home) stopAccessPoint();
  if (home && !homeSeen) {
    MDNS.begin(cfg::kHostname);
    MDNS.addService("http", "tcp", 80);
    logging::events.printf("Wi-Fi: %s, http://%s.local (%s)\n", secrets::kWifiSsid, cfg::kHostname,
                           WiFi.localIP().toString().c_str());
    ota::onWifiUp();
    // Часы нужны журналу: время событий и удаление через 30 дней. Храним UTC, местное
    // время считает браузер.
    configTime(/*gmtOffset_sec=*/0, /*daylightOffset_sec=*/0, "pool.ntp.org", "time.google.com");
    homeSeen = true;
  }
  if (homeSeen) return keepHomeNetwork(home);
  if (!homeMissing && millis() - startedAt > cfg::kWifiFallbackMs) {
    homeMissing = true;
    logging::events.println("Wi-Fi: домашняя сеть недоступна");
    if (credentials::apPassPublic() || credentials::apPassShort()) {
      // Короткими строками: в журнал пульта входит ~80 русских букв.
      logging::events.printf("Wi-Fi: сеть %s не поднимаю — её пароль %s\n", cfg::kApSsid,
                             credentials::apPassShort() ? "короче 8 символов" : "из образца");
      logging::events.println(
          "  смените kApPass в include/secrets.h; домашнюю пробую раз в минуту");
    } else {
      startAccessPoint();
    }
    tryHomeNetwork();
  } else if (millis() - lastTry > (homeMissing ? cfg::kWifiRetryMs : retryPause())) {
    retries++;
    tryHomeNetwork();
  }
}

}  // namespace web::wifi_link
