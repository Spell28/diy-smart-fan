#pragma once
// Заглушка Arduino для теста devices.cpp: время задаёт сам тест.

#include <cstdint>
#include <string>

inline uint32_t fakeNow = 0;
inline uint32_t millis() { return fakeNow; }

class String {
 public:
  String(const char* text = "") : text_(text) {}
  const char* c_str() const { return text_.c_str(); }

 private:
  std::string text_;
};
