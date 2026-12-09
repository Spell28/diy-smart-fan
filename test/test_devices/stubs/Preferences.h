#pragma once
// Заглушка памяти ESP32: «флеш» — словарь, его видит тест.

#include <map>
#include <string>

#include "Arduino.h"

inline std::map<std::string, std::string> fakeFlash;

class Preferences {
 public:
  bool begin(const char*, bool) { return true; }
  bool isKey(const char* key) { return fakeFlash.count(key) != 0; }
  String getString(const char* key, const char* fallback) {
    auto it = fakeFlash.find(key);
    return String(it == fakeFlash.end() ? fallback : it->second.c_str());
  }
  size_t putString(const char* key, const char* value) {
    fakeFlash[key] = value;
    return 1;
  }
  bool getBool(const char* key, bool fallback) {
    auto it = fakeFlash.find(key);
    return it == fakeFlash.end() ? fallback : it->second == "1";
  }
  size_t putBool(const char* key, bool value) {
    fakeFlash[key] = value ? "1" : "0";
    return 1;
  }
  bool remove(const char* key) { return fakeFlash.erase(key) > 0; }
};
