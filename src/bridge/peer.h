#pragma once
// Станок и пульсометр, как их видит пульт (окно «Устройства»).

#include <cstddef>
#include <cstdint>
#include <string>

namespace bridge {

enum class Kind : uint8_t { Trainer, Hr };

constexpr size_t kKinds = 2;
constexpr size_t kindIndex(Kind kind) { return static_cast<size_t>(kind); }

struct PeerView {
  bool connected = false;
  std::string name, address;  // последнее подключение
  std::string saved;          // выбранный адрес, "" — не выбран: сам мост не подключается
  std::string model;          // модель станка (только у станка)
};
struct Nearby {
  Kind kind;
  std::string name, address;
  int rssi;
  uint32_t ageMs;  // сколько назад видели
};

}  // namespace bridge
