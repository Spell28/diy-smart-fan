#include "console.h"

#include <Arduino.h>

#include <algorithm>
#include <charconv>
#include <iterator>

#include "bridge/central.h"
#include "config.h"
#include "fan/fan_controller.h"
#include "system/logging.h"

namespace console {
namespace {

constexpr size_t kMaxLine = 48;

using Handler = void (*)(const String& args);

struct Command {
  const char* name;
  const char* args;
  const char* help;
  Handler run;
};

void cmdHelp(const String&);

void cmdStatus(const String&) { fan::printStatus(); }

void cmdAuto(const String&) { fan::requestMode(FanMode::Auto); }

void cmdOff(const String&) { fan::requestMode(FanMode::Off); }

// Строго: вся строка — одно целое в пределах. toInt() не годится: из пустой строки и
// мусора он делает 0, и опечатка выключала бы вентилятор или порог пульса.
bool parseNumber(const String& text, int lo, int hi, int& out) {
  const char* end = text.c_str() + text.length();
  int value = 0;
  auto [stop, error] = std::from_chars(text.c_str(), end, value);
  if (error != std::errc() || stop != end || value < lo || value > hi) return false;
  out = value;
  return true;
}

void cmdStage(const String& args) {
  int stage = 0;
  if (!parseNumber(args, 0, relays::kStages, stage)) {
    logging::events.printf("stage: нужна ступень 0..%d\n", relays::kStages);
    return;
  }
  fan::requestMode(FanMode::Manual, stage);
}

// Одна настройка: без числа — показать, с числом — снимок → правка → в ящик (сохранит loop()).
void numberSetting(const char* name, const String& args, int FanSettings::* field, int lo, int hi) {
  FanSettings s = fan::snapshot().settings;
  if (args.isEmpty()) {
    logging::events.printf("%s: сейчас %d\n", name, s.*field);
    return;
  }
  if (!parseNumber(args, lo, hi, s.*field) || !fan::requestSettings(s)) {
    logging::events.printf("%s: нужно целое %d..%d, осталось прежнее\n", name, lo, hi);
  }
}

void cmdFtp(const String& args) {
  numberSetting("ftp", args, &FanSettings::ftp, FanSettings::kFtpMin, FanSettings::kFtpMax);
}

void cmdHr(const String& args) {
  numberSetting("hr", args, &FanSettings::hrMax, 0, FanSettings::kHrMaxLimit);
}

// Ровно kStages чисел через пробел; лишнее число — тоже ошибка.
bool parseMap(String rest, fan::RelayMap& out) {
  for (uint8_t& combo : out) {
    int space = rest.indexOf(' ');
    int value = 0;
    if (!parseNumber(space < 0 ? rest : rest.substring(0, space), 1, relays::kStages, value)) {
      return false;
    }
    combo = static_cast<uint8_t>(value);
    rest = space < 0 ? "" : rest.substring(space + 1);
    rest.trim();
  }
  return rest.isEmpty();
}

void cmdMap(const String& args) {
  fan::RelayMap map{};
  if (!parseMap(args, map) || !fan::requestRelayMap(map)) {
    logging::events.printf("map: нужно %d чисел 1..%d через пробел (можно с повторами)\n",
                           relays::kStages, relays::kStages);
  }
}

void cmdForgetHr(const String&) { bridge::central::forget(bridge::Kind::Hr); }

void cmdVerbose(const String& args) {
  if (args == "on" || args == "off") logging::verbose = args == "on";
  logging::events.printf("Подробный лог (команды телефона и ответы станка): %s\n",
                         logging::verbose ? "включён" : "выключен");
}

void cmdHang(const String&) {
  logging::events.printf("Повисаю — сторожевой таймер должен перезапустить плату через %lu с\n",
                         cfg::kWatchdogTimeoutS);
  for (;;) delay(1000);
}

constexpr Command kCommands[] = {
    {"help", "", "этот список", cmdHelp},
    {"status", "", "режим, ступень и настройки", cmdStatus},
    {"auto", "", "режим Авто", cmdAuto},
    {"off", "", "вентилятор выключен", cmdOff},
    {"stage", "<0..8>", "ручной режим, эта ступень", cmdStage},
    {"ftp", "<Вт>", "FTP (сохраняется); без числа — показать", cmdFtp},
    {"hr", "<уд/мин>", "порог пульса для ступени 8, 0 — выкл (сохраняется); без числа — показать",
     cmdHr},
    {"map", "<8 чисел>", "ступени 1..8 → комбо реле 1..8, можно с повторами: map 2 2 3 4 5 6 7 8",
     cmdMap},
    {"forget-hr", "", "забыть свой пульсометр и отключить его", cmdForgetHr},
    {"verbose", "on|off", "подробный лог команд телефона и ответов станка", cmdVerbose},
    {"hang", "", "проверка сторожевого таймера: повиснуть", cmdHang},
};

// Ширина строки в символах, а не байтах: русская буква в UTF-8 — 2 байта.
size_t visibleLength(const String& s) {
  size_t n = 0;
  for (size_t i = 0; i < s.length(); i++) {
    if ((static_cast<uint8_t>(s[i]) & 0xC0) != 0x80) n++;  // не байт-продолжение
  }
  return n;
}

void cmdHelp(const String&) {
  constexpr size_t kColumn = 18;
  logging::events.println("Команды:");
  for (const Command& c : kCommands) {
    String usage = String(c.name) + (*c.args ? " " : "") + c.args;
    for (size_t n = visibleLength(usage); n < kColumn; n++) usage += ' ';
    logging::events.printf("  %s %s\n", usage.c_str(), c.help);
  }
}

void execute(String line) {
  line.trim();
  if (line.isEmpty()) return;
  int space = line.indexOf(' ');
  String name = space < 0 ? line : line.substring(0, space);
  String args = space < 0 ? "" : line.substring(space + 1);
  args.trim();

  // Короткая форма stage: m0..m8.
  if (name.length() == 2 && name[0] == 'm' && isDigit(name[1])) return cmdStage(name.substring(1));

  const Command* cmd = std::find_if(std::begin(kCommands), std::end(kCommands),
                                    [&](const Command& c) { return name == c.name; });
  if (cmd == std::end(kCommands)) {
    logging::events.printf("Нет такой команды: %s (список — help)\n", name.c_str());
    return;
  }
  cmd->run(args);
}

}  // namespace

void loop() {
  static String line;
  while (Serial.available()) {
    char c = static_cast<char>(Serial.read());
    if (c == '\n' || c == '\r') {
      execute(line);
      line = "";
    } else if (line.length() < kMaxLine) {
      line += c;
    }
  }
}

}  // namespace console
