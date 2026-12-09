#pragma once
// Заглушка журнала: строки копятся, тест их проверяет.

#include <cstdarg>
#include <cstdio>
#include <string>

namespace logging {

class Sink {
 public:
  std::string text;
  void printf(const char* format, ...) {
    char line[256];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    text += line;
  }
  void println(const char* line) {
    text += line;
    text += '\n';
  }
};

inline Sink events;

}  // namespace logging
