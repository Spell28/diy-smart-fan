#include "counters.h"

namespace counters {

Counters all;

namespace {
void raiseMax(std::atomic<uint32_t>& value, uint32_t candidate) {
  uint32_t current = value;
  while (candidate > current && !value.compare_exchange_weak(current, candidate)) {
  }
}
}  // namespace

void onTrainerPacket(uint32_t nowMs) {
  uint32_t last = all.lastPacketMs;
  if (last) {
    raiseMax(all.maxGapMs, nowMs - last);
    raiseMax(all.minuteGapMs, nowMs - last);
  }
  all.lastPacketMs = nowMs;
  all.trainerPackets++;
}

void onTrainerLost() { all.lastPacketMs = 0; }

void onPeerDropped(bool trainer) { (trainer ? all.trainerDrops : all.hrDrops)++; }

void onPhoneDisconnected() { all.phoneDisconnects++; }

}  // namespace counters
