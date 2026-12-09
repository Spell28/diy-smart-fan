#pragma once
// Разбор настроек: каждое присланное поле — целое в пределах, массивы — нужной длины.
// Поля нет — true, а значение остаётся прежним: прислать можно любую часть настроек.
// Ошибка в любом поле — ничего не сохраняем и возвращаем, что не так.

#include <Arduino.h>
#include <ArduinoJson.h>

namespace web {

class SettingsParser {
 public:
  explicit SettingsParser(JsonObjectConst in) : in_(in) {}

  bool integer(const char* key, long lo, long hi, int& out) {
    if (!has(key)) return true;
    long value = 0;
    if (!read(key, lo, hi, value)) return false;
    out = static_cast<int>(value);
    return true;
  }

  // В JSON — секунды, в настройках и пределах — миллисекунды.
  bool seconds(const char* key, uint32_t loMs, uint32_t hiMs, uint32_t& outMs) {
    if (!has(key)) return true;
    long value = 0;
    if (!read(key, loMs / 1000, hiMs / 1000, value)) return false;
    outMs = static_cast<uint32_t>(value) * 1000;  // value ≤ hiMs / 1000 — переполнения нет
    return true;
  }

  bool bytes(const char* key, long lo, long hi, uint8_t* out, size_t count) {
    if (!has(key)) return true;
    JsonArrayConst items = in_[key].as<JsonArrayConst>();
    if (items.isNull() || items.size() != count) {
      return fail(String(key) + ": нужно " + count + " чисел");
    }
    for (size_t i = 0; i < count; i++) {
      if (!items[i].is<long>() || items[i].as<long>() < lo || items[i].as<long>() > hi) {
        return fail(String(key) + ": числа от " + lo + " до " + hi);
      }
      out[i] = static_cast<uint8_t>(items[i].as<long>());
    }
    return true;
  }

  bool has(const char* key) const { return !in_[key].isNull(); }
  const String& error() const { return error_; }

 private:
  JsonObjectConst in_;
  String error_;

  bool fail(const String& message) {
    error_ = message;
    return false;
  }

  bool read(const char* key, long lo, long hi, long& out) {
    JsonVariantConst value = in_[key];
    if (!value.is<long>() || value.as<long>() < lo || value.as<long>() > hi) {
      return fail(String(key) + ": целое от " + lo + " до " + hi);
    }
    out = value.as<long>();
    return true;
  }
};

}  // namespace web
