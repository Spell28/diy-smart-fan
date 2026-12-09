#pragma once
// Счётчики обрывов и пауз в данных. От других модулей не зависят: мост сообщает сюда
// события и не знает о статусе, пульте и консоли.
// Пишет задача Bluetooth (минутную паузу обнуляет основной цикл), читают основной цикл и
// пульт — поля атомарные.

#include <atomic>
#include <cstdint>

namespace counters {

struct Counters {
  std::atomic<uint32_t> trainerDrops{0};      // сколько раз терялся станок
  std::atomic<uint32_t> hrDrops{0};           // …пульсометр
  std::atomic<uint32_t> phoneDisconnects{0};  // отключения телефона, в т.ч. обычные
  std::atomic<uint32_t> trainerPackets{0};    // пакетов Indoor Bike Data всего
  std::atomic<uint32_t> maxGapMs{0};          // самая длинная пауза в данных станка
  std::atomic<uint32_t> minuteGapMs{0};       // то же за текущую минуту
  std::atomic<uint32_t> lastPacketMs{0};
};

extern Counters all;

void onTrainerPacket(uint32_t nowMs);
void onTrainerLost();  // паузу без станка не считаем
void onPeerDropped(bool trainer);
void onPhoneDisconnected();

}  // namespace counters
