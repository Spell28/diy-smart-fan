#pragma once
// Разбор данных Bluetooth-датчиков: байты уведомления → числа.
//
// Без Arduino и Bluetooth, тесты на компьютере: test/test_trainer_protocol.

#include <cstddef>
#include <cstdint>

namespace protocol {

// Indoor Bike Data — FTMS 0x2AD2. Каждое поле есть или нет — по флагам.
struct IndoorBike {
  bool hasSpeed = false;
  bool hasCadence = false;
  bool hasPower = false;
  float speedKmh = 0;
  float cadenceRpm = 0;
  int powerW = 0;
};

// false — пакет короче двух байт флагов.
bool parseIndoorBike(const uint8_t* data, size_t len, IndoorBike& out);

// Heart Rate Measurement — 0x2A37. Возвращает пульс; 0 — ремень без контакта с кожей;
// −1 — пакет слишком короткий.
int parseHeartRate(const uint8_t* data, size_t len);

}  // namespace protocol
