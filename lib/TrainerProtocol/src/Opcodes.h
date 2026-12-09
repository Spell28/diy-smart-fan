#pragma once
// Коды команд станку: FTMS Control Point, Cycling Power Control Point, страницы FE-C.

#include <cstdint>

namespace protocol {

// FTMS Control Point 0x2AD9 (Bluetooth FTMS 1.0, раздел 4.16). Ответ: 80 <команда> <результат>.
namespace ftms {
constexpr uint8_t kRequestControl = 0x00;
constexpr uint8_t kReset = 0x01;
constexpr uint8_t kSetResistance = 0x04;
constexpr uint8_t kSetPower = 0x05;  // ERG
constexpr uint8_t kStart = 0x07;
constexpr uint8_t kStop = 0x08;
constexpr uint8_t kSetSimulation = 0x11;  // уклон, ветер
constexpr uint8_t kResponse = 0x80;
}  // namespace ftms

// Cycling Power Control Point 0x2A66. Ответ: 20 <команда> <результат> [данные].
namespace cyclingPower {
constexpr uint8_t kResponse = 0x20;
}  // namespace cyclingPower

// У обоих Control Point одинаковы место команды в ответе и код «операция не удалась».
constexpr uint8_t kResponseOpcodeIndex = 1;
constexpr uint8_t kOperationFailed = 0x04;

// FE-C поверх Bluetooth: ANT-сообщение A4 длина id канал страница …
namespace fec {
constexpr uint8_t kPageIndex = 4;
constexpr uint8_t kBasicResistance = 0x30;
constexpr uint8_t kTargetPower = 0x31;      // ERG
constexpr uint8_t kTrackResistance = 0x33;  // уклон
}  // namespace fec

}  // namespace protocol
