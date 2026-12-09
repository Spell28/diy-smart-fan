#include "CommandReplay.h"

#include <algorithm>

#include "Opcodes.h"

namespace protocol {
namespace {

SavedCommand save(CommandChannel channel, const uint8_t* data, size_t len) {
  SavedCommand command;
  command.channel = channel;
  command.len = static_cast<uint8_t>(len);
  std::copy(data, data + len, command.data);
  return command;
}

bool isFecTarget(const uint8_t* data, size_t len) {
  if (len <= fec::kPageIndex) return false;
  const uint8_t page = data[fec::kPageIndex];
  return page == fec::kBasicResistance || page == fec::kTargetPower ||
         page == fec::kTrackResistance;
}

}  // namespace

void CommandReplay::remember(CommandChannel channel, const uint8_t* data, size_t len) {
  if (len == 0 || len > kMaxCommandLen) return;
  if (channel == CommandChannel::Ftms) {
    rememberFtms(data, len);
  } else if (isFecTarget(data, len)) {
    target_ = save(channel, data, len);
  }
}

void CommandReplay::rememberFtms(const uint8_t* data, size_t len) {
  switch (data[0]) {
    case ftms::kRequestControl: requestControl_ = true; break;
    case ftms::kStart: started_ = true; break;
    case ftms::kStop: started_ = false; break;
    case ftms::kReset:  // станок забыл всё, что задано по FTMS, — забываем и мы
      requestControl_ = false;
      started_ = false;
      if (target_.channel == CommandChannel::Ftms) target_ = {};
      break;
    case ftms::kSetResistance:
    case ftms::kSetPower:
    case ftms::kSetSimulation: target_ = save(CommandChannel::Ftms, data, len); break;
    default: break;
  }
}

void CommandReplay::clear() { *this = {}; }

std::vector<SavedCommand> CommandReplay::commands() const {
  std::vector<SavedCommand> out;
  if (requestControl_) out.push_back(save(CommandChannel::Ftms, &ftms::kRequestControl, 1));
  if (started_) out.push_back(save(CommandChannel::Ftms, &ftms::kStart, 1));
  if (target_.len > 0) out.push_back(target_);
  return out;
}

}  // namespace protocol
