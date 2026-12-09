#include "TrainerProtocol.h"

namespace protocol {
namespace {

uint16_t le16(const uint8_t* bytes) { return static_cast<uint16_t>(bytes[0] | (bytes[1] << 8)); }

// Флаги Indoor Bike Data (Bluetooth FTMS 1.0, раздел 4.9.1).
enum IndoorBikeFlag : uint16_t {
  kMoreData = 1 << 0,  // 0 — скорость ЕСТЬ (поле инвертировано)
  kAvgSpeed = 1 << 1,
  kCadence = 1 << 2,
  kAvgCadence = 1 << 3,
  kDistance = 1 << 4,
  kResistance = 1 << 5,
  kPower = 1 << 6,
};

}  // namespace

bool parseIndoorBike(const uint8_t* data, size_t len, IndoorBike& out) {
  out = IndoorBike{};
  if (len < 2) return false;
  const uint16_t flags = le16(data);
  size_t offset = 2;
  auto has = [&](size_t bytes) { return offset + bytes <= len; };

  if (!(flags & kMoreData) && has(2)) {
    out.hasSpeed = true;
    out.speedKmh = le16(data + offset) / 100.0f;  // 0,01 км/ч
    offset += 2;
  }
  if (flags & kAvgSpeed) offset += 2;
  if ((flags & kCadence) && has(2)) {
    out.hasCadence = true;
    out.cadenceRpm = le16(data + offset) / 2.0f;  // 0,5 об/мин
    offset += 2;
  }
  if (flags & kAvgCadence) offset += 2;
  if (flags & kDistance) offset += 3;
  if (flags & kResistance) offset += 2;
  if ((flags & kPower) && has(2)) {
    out.hasPower = true;
    out.powerW = static_cast<int16_t>(le16(data + offset));  // знаковое, Вт
  }
  return true;
}

int parseHeartRate(const uint8_t* data, size_t len) {
  if (len < 2) return -1;
  const bool isWide = data[0] & 0x01;  // пульс в двух байтах
  if (isWide && len < 3) return -1;
  // Бит 2 — датчик умеет сообщать о контакте с кожей, бит 1 — контакт есть. Без контакта
  // ремень ещё долго повторяет последнее число — это уже не пульс.
  if ((data[0] & 0x06) == 0x04) return 0;
  if (isWide) return le16(data + 1);
  return data[1];
}

}  // namespace protocol
