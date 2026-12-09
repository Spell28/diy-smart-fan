#pragma once
// Идентификаторы Bluetooth (GATT), общие для обеих сторон моста:
// central — ESP32 как приложение для станка и пульсометра,
// peripheral — ESP32 как станок и пульсометр для телефона.

#include <stdint.h>

namespace bridge {

namespace uuid {
// Сервисы
constexpr const char* kCyclingPower = "1818";
constexpr const char* kFitnessMachine = "1826";  // FTMS
constexpr const char* kHeartRate = "180D";
constexpr const char* kDeviceInfo = "180A";
constexpr const char* kThinkRider = "FD00";  // фирменный сервис ThinkRider
constexpr const char* kTacxFec = "6e40fec1-b5a3-f393-e0a9-e50e24dcca9e";

// Fitness Machine
constexpr const char* kFtmsFeature = "2ACC";
constexpr const char* kIndoorBikeData = "2AD2";
constexpr const char* kFtmsStatus = "2ADA";
constexpr const char* kFtmsControlPoint = "2AD9";
constexpr const char* kResistanceRange = "2AD6";
constexpr const char* kPowerRange = "2AD8";

// Cycling Power
constexpr const char* kCpMeasurement = "2A63";
constexpr const char* kCpFeature = "2A65";
constexpr const char* kSensorLocation = "2A5D";
constexpr const char* kCpControlPoint = "2A66";

// Heart Rate
constexpr const char* kHrMeasurement = "2A37";
constexpr const char* kBodySensorLocation = "2A38";

// Device Information
constexpr const char* kManufacturer = "2A29";
constexpr const char* kModel = "2A24";
constexpr const char* kHardwareRev = "2A27";
constexpr const char* kFirmwareRev = "2A26";
constexpr const char* kSoftwareRev = "2A28";

// Tacx FE-C и ThinkRider
constexpr const char* kFecData = "6e40fec2-b5a3-f393-e0a9-e50e24dcca9e";
constexpr const char* kFecWrite = "6e40fec3-b5a3-f393-e0a9-e50e24dcca9e";
constexpr const char* kTr09 = "FD09";
constexpr const char* kTr0A = "FD0A";
constexpr const char* kTr19 = "FD19";
constexpr const char* kTr1A = "FD1A";
}  // namespace uuid

// Канал, который мост передаёт без изменений. Данные идут станок/пульсометр → телефон,
// команды (*Control, *Write, Tr0A, Tr1A) — телефон → станок.
enum class Feed : uint8_t {
  IndoorBike,     // 2AD2
  CpMeasurement,  // 2A63
  FtmsStatus,     // 2ADA
  FtmsControl,    // 2AD9 — команды и ответы
  CpControl,      // 2A66 — команды и ответы
  HeartRate,      // 2A37
  FecData,        // FE-C: данные станка
  FecWrite,       // FE-C: команды
  Tr09,           // 0xFD00: уведомления
  Tr0A,           // 0xFD00: запись
  Tr19,
  Tr1A,
  Count
};

constexpr int kFeedCount = static_cast<int>(Feed::Count);
constexpr int feedIndex(Feed feed) { return static_cast<int>(feed); }

// Control Point с обязательным ответом (FTMS, Cycling Power) — пишем с подтверждением,
// и если станка нет, мост отвечает ошибкой сам.
constexpr bool isControlPoint(Feed feed) {
  return feed == Feed::FtmsControl || feed == Feed::CpControl;
}

}  // namespace bridge
