#pragma once
// Память моста об устройствах: какие станок и пульсометр свои (выбраны в пульте, хранятся в
// памяти ESP32), кого видел поиск и кто подключался последним. Сам мост подключается только
// к своим. Bluetooth здесь нет, подключает и отключает central.cpp. Функции можно звать из
// любой задачи.

#include <string>
#include <vector>

#include "peer.h"

namespace bridge::devices {

// Устройство в эфире, как его видно из рекламы.
struct Advert {
  std::string name;
  std::string address;
  bool publicAddress = true;  // false — случайный адрес: устройство может его сменить
};

void begin();  // прочитать свои устройства из памяти

// События от central
void onSeen(Kind kind, const Advert& device, int rssi);
// Подключились к своему. Если свой пришёл с новым случайным адресом — запоминает новый и
// возвращает прежний, иначе "".
std::string onLinked(Kind kind, const Advert& device, const std::string& model);
void onFailed(const std::string& address);  // подключиться не получилось

bool canConnect(Kind kind, const Advert& device);  // свой, и не на паузе после неудачи
bool failedBefore(const std::string& address);     // прошлая попытка не удалась
void forgiveFailures();                            // человек просит попробовать сейчас
bool isOwn(Kind kind, const Advert& device);       // это и есть свой
bool hasOwn(Kind kind);
std::string ownName(Kind kind);  // имя своего из памяти; "" — неизвестно // свой выбран

void describe(Kind kind, PeerView& out);  // всё, кроме connected
std::vector<Nearby> nearby();             // сильный сигнал первым

// false — поиск такого не видел. В chosen — каким его видел поиск.
bool select(Kind kind, const std::string& address, Advert& chosen);
void forget(Kind kind);  // сам мост к нему больше не подключится

}  // namespace bridge::devices
