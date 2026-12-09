#include "devices.h"

#include <Arduino.h>
#include <Preferences.h>

#include <algorithm>
#include <iterator>
#include <mutex>

#include "system/logging.h"

namespace bridge::devices {
namespace {

// ---------- Свои устройства --------------------------------------------------
// Сам мост подключается только к своим: станку и пульсометру, которые человек выбрал в пульте
// (адреса — в памяти ESP32). Незнакомые только показываются в списке «Рядом»: иначе мост
// подцепил бы станок или часы соседа. Ничего не выбрано — мост ни к кому не подключается.
// Адреса читает колбэк поиска (задача NimBLE), пишут задача подключения, консоль и
// пульт — поэтому под мьютексом. Под ним — только строки, без Bluetooth, флеша и журнала.
//
// Случайный адрес устройство может сменить (после перезапуска или по таймеру). Такого своего
// узнаём ещё и по полному имени из рекламы: у ThinkRider в нём номер, «Think X222-…», поэтому
// чужой станок той же модели не совпадёт. Публичный адрес не меняется — его сверяем только так.

struct OwnDevice {
  // Ключи в памяти ESP32 — не менять: там уже сохранены устройства. Имени и вида адреса у
  // выбранных до 0.17 нет: их допишет первое подключение.
  const char* key;
  const char* nameKey;
  const char* randomKey;
  const char* forgotten;  // что написать в журнал, когда забыли
  std::string address;    // "" — не выбран
  std::string name;
  bool randomAddress = false;
};

Preferences prefs;
std::mutex ownMutex;
OwnDevice ownDevices[kKinds] = {
    {"trainer", "trainerName", "trainerRandom",
     "Станок забыт и отключён. Чтобы снова подключаться, выберите его в пульте", "", "", false},
    {"hr", "hrName", "hrRandom",
     "Пульсометр забыт и отключён. Чтобы снова подключаться, выберите его в пульте", "", "", false},
};

// Под ownMutex.
bool matchesOwn(const OwnDevice& own, const Advert& device) {
  if (own.address.empty()) return false;
  if (device.address == own.address) return true;
  return own.randomAddress && !device.publicAddress && !own.name.empty() && device.name == own.name;
}

void saveOwn(const OwnDevice& own, const Advert& device) {
  prefs.putString(own.key, device.address.c_str());
  prefs.putString(own.nameKey, device.name.c_str());
  prefs.putBool(own.randomKey, !device.publicAddress);
}

// ---------- Неудачные подключения --------------------------------------------
// Подключаемся только к своим, поэтому неудача — это свой станок или ремень: занят телефоном,
// выключился в момент подключения или далеко. Повторяем быстро — после обрыва посреди тренировки
// он должен вернуться за секунды, — но не подряд без конца: сразу, потом через 2, 5 и по 10 с.

constexpr size_t kMaxFailures = 8;
constexpr uint32_t kRetryPauseMs[] = {0, 2000, 5000, 10000};

struct Failure {
  std::string address;
  size_t count;
  uint32_t ms;  // последняя попытка
};

std::mutex failuresMutex;  // с остальными вместе не берётся
std::vector<Failure> failures;

auto findFailure(const std::string& address) {
  return std::find_if(failures.begin(), failures.end(),
                      [&](const Failure& failure) { return failure.address == address; });
}

bool isInRetryPause(const std::string& address) {
  std::lock_guard<std::mutex> lock(failuresMutex);
  auto it = findFailure(address);
  if (it == failures.end()) return false;
  size_t step = std::min(it->count, std::size(kRetryPauseMs)) - 1;
  return millis() - it->ms < kRetryPauseMs[step];
}

// ---------- Кто рядом --------------------------------------------------------
// Станки и пульсометры, замеченные поиском, — для окна «Устройства» в пульте.

constexpr size_t kMaxNearby = 12;

struct Seen {
  Kind kind;
  Advert device;
  int rssi;
  uint32_t ms;
};
struct Linked {
  std::string name, address, model;
};

std::mutex nearbyMutex;
std::vector<Seen> seen;
Linked linked[kKinds];  // последнее подключение

void rememberSeen(Kind kind, const Advert& device, int rssi) {
  std::lock_guard<std::mutex> lock(nearbyMutex);
  auto it = std::find_if(seen.begin(), seen.end(),
                         [&](const Seen& known) { return known.device.address == device.address; });
  if (it == seen.end()) {
    if (seen.size() < kMaxNearby) {
      it = seen.insert(seen.end(), Seen{});
    } else {
      it = std::min_element(seen.begin(), seen.end(),
                            [](const Seen& a, const Seen& b) { return a.ms < b.ms; });
    }
  }
  // Имя приходит не в каждом пакете рекламы: прежнее того же адреса не стираем.
  const bool keepName = device.name.empty() && it->device.address == device.address;
  std::string name = keepName ? it->device.name : device.name;
  it->kind = kind;
  it->device = device;
  it->device.name = name;
  it->rssi = rssi;
  it->ms = millis();
}

}  // namespace

// ---------- Публичное ---------------------------------------------------------

void begin() {
  prefs.begin("smartfan", /*readOnly=*/false);
  OwnDevice stored[kKinds];
  for (size_t i = 0; i < kKinds; i++) {
    const OwnDevice& own = ownDevices[i];
    stored[i].address = prefs.getString(own.key, "").c_str();
    stored[i].name = prefs.getString(own.nameKey, "").c_str();
    stored[i].randomAddress = prefs.getBool(own.randomKey, false);
  }
  {
    std::lock_guard<std::mutex> lock(ownMutex);
    for (size_t i = 0; i < kKinds; i++) {
      ownDevices[i].address = stored[i].address;
      ownDevices[i].name = stored[i].name;
      ownDevices[i].randomAddress = stored[i].randomAddress;
    }
  }
  const char* labels[kKinds] = {"станок", "пульсометр"};
  for (size_t i = 0; i < kKinds; i++) {
    if (stored[i].address.empty()) {
      logging::events.printf("Свой %s не выбран — выберите его в пульте, в «Устройствах»\n",
                             labels[i]);
    } else {
      logging::events.printf("Свой %s: «%s» (%s)\n", labels[i], stored[i].name.c_str(),
                             stored[i].address.c_str());
    }
  }
}

void onSeen(Kind kind, const Advert& device, int rssi) { rememberSeen(kind, device, rssi); }

std::string onLinked(Kind kind, const Advert& device, const std::string& model) {
  {
    std::lock_guard<std::mutex> lock(nearbyMutex);
    linked[kindIndex(kind)] = {device.name, device.address, model};
  }
  {
    std::lock_guard<std::mutex> lock(failuresMutex);
    auto it = findFailure(device.address);
    if (it != failures.end()) failures.erase(it);
  }
  // Свой подключился: запоминаем, каким он пришёл, — имя и вид адреса нужны, чтобы узнать его
  // и после смены случайного адреса. Флеш пишем, только если что-то изменилось.
  OwnDevice& own = ownDevices[kindIndex(kind)];
  std::string previous;
  Advert stored = device;
  {
    std::lock_guard<std::mutex> lock(ownMutex);
    if (!matchesOwn(own, device)) return "";
    // Без ответа на скан пакет приходит без имени. Пустым известное имя не затираем: по нему
    // свой узнаётся после смены случайного адреса.
    if (stored.name.empty()) stored.name = own.name;
    const bool changed = own.address != stored.address || own.name != stored.name ||
                         own.randomAddress == stored.publicAddress;
    if (!changed) return "";
    if (own.address != stored.address) previous = own.address;
    own.address = stored.address;
    own.name = stored.name;
    own.randomAddress = !stored.publicAddress;
  }
  saveOwn(own, stored);
  return previous;
}

void onFailed(const std::string& address) {
  std::lock_guard<std::mutex> lock(failuresMutex);
  auto it = findFailure(address);
  if (it == failures.end()) {
    if (failures.size() >= kMaxFailures) {
      failures.erase(
          std::min_element(failures.begin(), failures.end(),
                           [](const Failure& a, const Failure& b) { return a.ms < b.ms; }));
    }
    it = failures.insert(failures.end(), Failure{address, 0, 0});
  }
  it->count++;
  it->ms = millis();
}

bool failedBefore(const std::string& address) {
  std::lock_guard<std::mutex> lock(failuresMutex);
  return findFailure(address) != failures.end();
}

void forgiveFailures() {
  std::lock_guard<std::mutex> lock(failuresMutex);
  failures.clear();
}

bool canConnect(Kind kind, const Advert& device) {
  return isOwn(kind, device) && !isInRetryPause(device.address);
}

bool isOwn(Kind kind, const Advert& device) {
  std::lock_guard<std::mutex> lock(ownMutex);
  return matchesOwn(ownDevices[kindIndex(kind)], device);
}

std::string ownName(Kind kind) {
  std::lock_guard<std::mutex> lock(ownMutex);
  return ownDevices[kindIndex(kind)].name;
}

bool hasOwn(Kind kind) {
  std::lock_guard<std::mutex> lock(ownMutex);
  return !ownDevices[kindIndex(kind)].address.empty();
}

void describe(Kind kind, PeerView& out) {
  {
    std::lock_guard<std::mutex> lock(nearbyMutex);
    const Linked& last = linked[kindIndex(kind)];
    out.name = last.name;
    out.address = last.address;
    out.model = last.model;
  }
  std::lock_guard<std::mutex> lock(ownMutex);
  out.saved = ownDevices[kindIndex(kind)].address;
}

std::vector<Nearby> nearby() {
  std::vector<Nearby> out;
  std::lock_guard<std::mutex> lock(nearbyMutex);
  uint32_t now = millis();  // под мьютексом: иначе метка могла оказаться новее now
  for (const Seen& known : seen) {
    out.push_back(
        {known.kind, known.device.name, known.device.address, known.rssi, now - known.ms});
  }
  std::sort(out.begin(), out.end(),
            [](const Nearby& a, const Nearby& b) { return a.rssi > b.rssi; });
  return out;
}

bool select(Kind kind, const std::string& address, Advert& chosen) {
  {
    std::lock_guard<std::mutex> lock(nearbyMutex);
    auto it = std::find_if(seen.begin(), seen.end(), [&](const Seen& known) {
      return known.kind == kind && known.device.address == address;
    });
    if (it == seen.end()) return false;  // выбрать можно только то, что поиск видел
    chosen = it->device;
  }
  OwnDevice& own = ownDevices[kindIndex(kind)];
  {
    std::lock_guard<std::mutex> lock(ownMutex);
    own.address = chosen.address;
    own.name = chosen.name;
    own.randomAddress = !chosen.publicAddress;
  }
  saveOwn(own, chosen);
  return true;
}

void forget(Kind kind) {
  OwnDevice& own = ownDevices[kindIndex(kind)];
  {
    std::lock_guard<std::mutex> lock(ownMutex);
    own.address.clear();
    own.name.clear();
    own.randomAddress = false;
  }
  for (const char* key : {own.key, own.nameKey, own.randomKey}) {
    if (prefs.isKey(key)) prefs.remove(key);  // нет ключа — remove() пишет ошибку в консоль
  }
  logging::events.println(own.forgotten);
}

}  // namespace bridge::devices
