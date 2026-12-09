#pragma once
// Что мост знает о станке и пульсометре прямо сейчас.

#include <atomic>
#include <cstdint>
#include <string>

namespace bridge {

// Пишет задача NimBLE, читает loop() — поэтому поля атомарные.
struct LiveData {
  std::atomic<int> powerW{0};
  std::atomic<float> cadenceRpm{0};
  std::atomic<float> speedKmh{0};
  std::atomic<int> heartRate{0};
  std::atomic<uint32_t> trainerMs{0};  // millis() последних данных станка
  std::atomic<uint32_t> powerMs{0};    // millis() последнего пакета с мощностью
  std::atomic<uint32_t> hrMs{0};       // millis() последнего ненулевого пульса
};

// Неизменные характеристики станка: копируются при каждом подключении и
// отдаются телефону как есть. Пишет задача подключения до того, как станок станет
// «подключён», а loop() читает после — поэтому без мьютекса.
struct TrainerInfo {
  std::string name;  // имя из рекламы, «Think X222-…»
  std::string ftmsFeature, resistanceRange, powerRange;
  std::string cpFeature, sensorLocation;
  std::string manufacturer, model, hardwareRev, firmwareRev, softwareRev;
};

extern LiveData live;
extern TrainerInfo trainerInfo;

}  // namespace bridge
