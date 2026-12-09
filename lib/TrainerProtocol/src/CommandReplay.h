#pragma once
// Последние команды телефона — повторить станку, если он переподключился посреди
// тренировки: иначе ERG или уклон пропадут до следующей команды приложения.
//
// Не потокобезопасен: им пользуется только задача команд.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace protocol {

enum class CommandChannel : uint8_t { Ftms, Fec };

constexpr size_t kMaxCommandLen = 24;

struct SavedCommand {
  CommandChannel channel = CommandChannel::Ftms;
  uint8_t len = 0;  // 0 — команды нет
  uint8_t data[kMaxCommandLen] = {};
};

class CommandReplay {
 public:
  void remember(CommandChannel channel, const uint8_t* data, size_t len);
  void clear();  // телефон ушёл — его команды больше не нужны

  // Что повторить, по порядку: Request Control → Start → цель.
  std::vector<SavedCommand> commands() const;

 private:
  void rememberFtms(const uint8_t* data, size_t len);

  bool requestControl_ = false;
  bool started_ = false;
  // Цель одна на оба канала: действует последняя, и старая из другого канала
  // при повторе её бы перебила.
  SavedCommand target_;
};

}  // namespace protocol
