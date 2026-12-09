#pragma once
// Сторона моста к станку: ESP32, как приложение, находит станок и пульсометр,
// подписывается на данные и переподключается после обрыва. О peripheral не знает:
// всё полученное отдаёт приёмнику, заданному в begin().

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "gatt.h"
#include "live_data.h"
#include "peer.h"

namespace bridge::central {

using DataSink = void (*)(Feed feed, const uint8_t* data, size_t len);

void begin(DataSink sink);  // инициализация Bluetooth, без поиска
void start();               // поиск и подключение (своя задача) — после peripheral::begin()

bool trainerConnected();
bool hrConnected();
bool trainerFresh();  // на связи и присылал данные недавно (cfg::kDataFreshMs)
bool powerFresh();    // то же, но именно мощность: не каждый пакет станка её несёт
bool hrFresh();

// Растёт при каждом новом подключении станка — чтобы повторить ему последние команды.
uint32_t trainerSession();

// ---------- Устройства для пульта (окно «Устройства») ----------
// Можно звать из любой задачи: Bluetooth трогает только задача подключения.
PeerView peer(Kind kind);
std::vector<Nearby> nearby();  // замеченные поиском, сильный сигнал первым
bool scanning();
void requestScan();                                  // поиск 5 с, даже если все на связи
void reconnect(Kind kind);                           // разорвать — и найти заново
bool select(Kind kind, const std::string& address);  // только из nearby(); false — не видели
void forget(Kind kind);                              // отключить; сам мост к нему не вернётся

// Команда телефона → станок. Блокирует до ответа станка (до ~30 с) —
// вызывать только из задачи команд peripheral, не из loop().
enum class WriteResult : uint8_t {
  Ok,
  NoChannel,  // станка нет или у него нет такого канала
  Rejected,   // станок быстро ответил ошибкой — команду точно не выполнил
  Timeout,    // станок не ответил — выполнил ли, неизвестно
};
WriteResult write(Feed feed, const uint8_t* data, size_t len);

}  // namespace bridge::central
