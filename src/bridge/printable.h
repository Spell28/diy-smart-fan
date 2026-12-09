#pragma once
// Текст с чужого Bluetooth-устройства — для журнала и пульта.

#include <algorithm>
#include <string>

namespace bridge {

// Убирает управляющие символы: из-за них пульт не разобрал бы JSON, а перевод строки в имени
// подделал бы запись в журнале. Значения, которые мост копирует телефону, сюда не попадают.
inline std::string printable(std::string text) {
  auto isControl = [](unsigned char c) { return c < 0x20 || c == 0x7F; };
  text.erase(std::remove_if(text.begin(), text.end(), isControl), text.end());
  return text;
}

}  // namespace bridge
