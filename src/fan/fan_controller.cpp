#include "fan_controller.h"

#include <Arduino.h>
#include <Preferences.h>
#include <esp_attr.h>

#include <atomic>
#include <mutex>
#include <optional>

#include "bridge/central.h"
#include "config.h"
#include "system/logging.h"
#include "system/status.h"

namespace fan {

static_assert(relays::kStages == FanSettings::kStages,
              "ступени в реле и в логике должны совпадать");

namespace {

FanLogic logic;  // только из loop()
Preferences prefs;

// Падения подряд: RTC_NOINIT переживает перезапуск после падения, но не выключение питания.
// Метка отличает сохранённый счётчик от мусора после включения.
RTC_NOINIT_ATTR uint32_t crashMark;
RTC_NOINIT_ATTR uint32_t crashesInRow;
constexpr uint32_t kCrashMark = 0x46414e31;
constexpr uint32_t kCrashWindowMs = 10UL * 60 * 1000;  // проработали дольше — падения не подряд

bool savedOff = false;     // что в памяти: последний выбор человека — «Выкл»
bool buttonChose = false;  // кнопка сменила режим — запомнить в loop(), не в паузе реле

// ---------- Почтовый ящик и снимок ------------------------------------------------
// Под мьютексом только копирование, без реле, флеша и Serial.

struct ModeRequest {
  FanMode mode;
  int stage;
  int boost;
};

std::mutex mailboxMutex;
std::optional<ModeRequest> pendingMode;
std::optional<ModeRequest> pendingAdjust;
std::optional<FanSettings> pendingSettings;
std::optional<RelayMap> pendingMap;
Snapshot published;  // копия для других задач, обновляется сразу в request*

std::atomic<bool> isSuspended{false};  // см. setSuspended()

RelayMap currentMap() {
  RelayMap map;
  std::copy(relays::map(), relays::map() + relays::kStages, map.begin());
  return map;
}

void publish() {
  Snapshot current{logic.settings, currentMap()};
  std::lock_guard<std::mutex> lock(mailboxMutex);
  published = current;
}

// ---------- Память ESP32 ---------------------------------------------------------

void save() {
  const FanSettings& s = logic.settings;
  prefs.putInt("ftp", s.ftp);
  prefs.putInt("hrmax", s.hrMax);
  prefs.putInt("hrhyst", s.hrHyst);
  prefs.putInt("coolhr", s.coolHr);
  prefs.putInt("warmhr", s.warmHr);
  prefs.putInt("hyst", s.hystW);
  prefs.putUInt("up", s.upDelayMs);
  prefs.putUInt("down", s.downDelayMs);
  prefs.putUInt("stop", s.stopMs);
  prefs.putBytes("zones", s.zonePct, sizeof(s.zonePct));
  prefs.putBytes("map", relays::map(), relays::kStages);
}

void load() {
  FanSettings& s = logic.settings;
  const FanSettings defaults;
  s.ftp = prefs.getInt("ftp", defaults.ftp);
  s.hrMax = prefs.getInt("hrmax", defaults.hrMax);
  s.hrHyst = prefs.getInt("hrhyst", defaults.hrHyst);
  s.coolHr = prefs.getInt("coolhr", defaults.coolHr);
  s.warmHr = prefs.getInt("warmhr", defaults.warmHr);
  s.hystW = prefs.getInt("hyst", defaults.hystW);
  s.upDelayMs = prefs.getUInt("up", defaults.upDelayMs);
  s.downDelayMs = prefs.getUInt("down", defaults.downDelayMs);
  s.stopMs = prefs.getUInt("stop", defaults.stopMs);
  if (prefs.isKey("zones") && prefs.getBytesLength("zones") == sizeof(s.zonePct)) {
    prefs.getBytes("zones", s.zonePct, sizeof(s.zonePct));
  }
  const FanSettings loaded = s;
  s.raiseToMinimums();  // сохранены прошлой версией, где нижние пределы были 0
  if (s.hystW != loaded.hystW || s.upDelayMs != loaded.upDelayMs ||
      s.downDelayMs != loaded.downDelayMs) {
    logging::events.printf(
        "Настройки подняты до новых пределов: запас %d Вт, вверх %lu с, вниз %lu с\n", s.hystW,
        s.upDelayMs / 1000, s.downDelayMs / 1000);
  }
  if (!s.valid()) {
    logging::events.println("Настройки в памяти не прошли проверку — беру значения по умолчанию");
    s = defaults;
  }
  uint8_t map[relays::kStages];
  if (prefs.isKey("map") && prefs.getBytes("map", map, sizeof(map)) == sizeof(map)) {
    relays::setMap(map);
  }
}

// В памяти — только «Выкл», выбранное человеком: ручную ступень после перезапуска не
// включаем, а «Выкл» не должно само превратиться в «Авто».
void rememberChoice(FanMode mode) {
  const bool off = mode == FanMode::Off;
  if (off == savedOff) return;  // не тратим флеш на каждое нажатие
  prefs.putBool("off", off);
  savedOff = off;
}

// ---------- Режим после запуска -----------------------------------------------------

// Почему стартуем в «Выкл»; nullptr — в «Авто». После просадки питания включённый мотор
// может просадить его снова, а частые падения — признак, что плата не в порядке: пусть
// режим выберет человек.
const char* startOffReason() {
  const status::ResetKind kind = status::resetKind();
  if (crashMark != kCrashMark || kind != status::ResetKind::Crash) crashesInRow = 0;
  crashMark = kCrashMark;
  if (kind == status::ResetKind::Crash) crashesInRow++;
  if (kind == status::ResetKind::Brownout) return "перезапуск из-за просадки питания";
  if (crashesInRow >= 2) return "второе падение программы за 10 минут";
  if (savedOff) return "так выбрано до перезапуска";
  return nullptr;
}

// ---------- Команды ---------------------------------------------------------------

const char* modeName(FanMode mode) {
  switch (mode) {
    case FanMode::Auto: return "Авто";
    case FanMode::Manual: return "Ручной";
    case FanMode::Off: return "Выкл";
  }
  return "?";
}

void applyMode(const ModeRequest& request) {
  const char* name = modeName(request.mode);
  logic.setMode(request.mode, request.stage, request.boost);
  rememberChoice(request.mode);
  if (request.mode == FanMode::Manual) {
    logging::events.printf("Режим: %s, ступень %d\n", name, request.stage);
  } else if (request.boost != 0) {
    logging::events.printf("Режим: %s, поправка %+d\n", name, request.boost);
  } else {
    logging::events.printf("Режим: %s\n", name);
  }
}

void applyPending() {
  std::optional<ModeRequest> mode;
  std::optional<ModeRequest> adjust;
  std::optional<FanSettings> settings;
  std::optional<RelayMap> map;
  {
    std::lock_guard<std::mutex> lock(mailboxMutex);
    mode.swap(pendingMode);
    adjust.swap(pendingAdjust);
    settings.swap(pendingSettings);
    map.swap(pendingMap);
  }
  if (mode) applyMode(*mode);
  if (adjust && logic.canAdjust(adjust->mode)) applyMode(*adjust);
  if (settings || map) {
    if (settings) logic.settings = *settings;
    if (map) relays::setMap(map->data());
    save();  // снимок уже обновлён в request*; publish() здесь затёр бы более новый запрос
    logging::events.println("Настройки сохранены:");
    printStatus();
  }
}

// Кнопка: короткое нажатие — следующая ступень (ручной режим), долгое — Авто.
// Меняет только режим в логике, реле не трогает: её зовут и в паузах переключения реле.
void pollButton() {
  const uint32_t now = millis();
  static bool level = false, down = false;  // что на выводе и что засчитано
  static uint32_t levelSince = 0, downAt = 0;
  bool read = digitalRead(cfg::kPinButton) == LOW;
  if (read != level) {
    level = read;
    levelSince = now;
  }
  // Одиночный фронт — ещё не нажатие: наводка от реле и мотора не должна менять режим.
  if (level == down || now - levelSince < cfg::kButtonDebounceMs) return;
  down = level;
  if (down) {
    downAt = levelSince;
    return;
  }
  if (levelSince - downAt >= cfg::kButtonLongPressMs) {
    logic.setMode(FanMode::Auto);
    logging::events.println("Кнопка: долгое — Авто");
  } else {
    logic.nextManual();
    logging::events.println("Кнопка: короткое — следующая ступень");
  }
  buttonChose = true;
}

}  // namespace

void begin() {
  pinMode(cfg::kPinButton, INPUT_PULLUP);
  prefs.begin("fan", /*readOnly=*/false);
  load();
  savedOff = prefs.getBool("off", false);
  if (const char* why = startOffReason()) {
    logic.setMode(FanMode::Off);
    logging::events.printf("Старт в «Выкл»: %s. Включить — в пульте или кнопкой\n", why);
  }
  publish();
  printStatus();
}

void loop() {
  applyPending();
  uint32_t now = millis();
  pollButton();
  if (buttonChose) {
    buttonChose = false;
    rememberChoice(logic.mode());
  }
  if (crashesInRow && now >= kCrashWindowMs) crashesInRow = 0;

  static uint32_t lastTick = 0;
  if (now - lastTick < cfg::kFanTickMs) return;
  lastTick = now;

  FanInput in{};
  in.now = now;
  in.powerFresh = bridge::central::powerFresh();
  in.power = bridge::live.powerW;
  in.hrFresh = bridge::central::hrFresh();
  in.hr = bridge::live.heartRate;

  int before = relays::stage();
  const FanMode modeBefore = logic.mode();
  int stage = logic.update(in);      // и под setSuspended: среднее и таймеры должны идти дальше
  if (logic.mode() != modeBefore) {  // ручной режим выключился сам
    logging::events.printf("Режим: %s — %s\n", modeName(logic.mode()), logic.reason());
  }
  const bool suspendedNow = suspended();
  if (suspendedNow) stage = 0;
  // Та же ступень, но другое комбо — сменили таблицу реле.
  const bool switching = relays::needsSwitch(stage);
  if (stage == before && !switching) return;
  // Каждая смена ступени — разрыв тока мотора контактом R1. Не чаще раза в
  // kMinRelaySwitchMs (быстрое листание кнопкой, частые команды пульта, смена таблицы);
  // выключение — всегда сразу. Логика своё решение не меняет — догоним на следующем шаге.
  const uint32_t last = relays::switchedAt();
  if (stage != 0 && switching && last && now - last < cfg::kMinRelaySwitchMs) return;
  logging::events.printf(">> Ступень %d → %d (%s, среднее %d Вт%s)\n", before, stage,
                         suspendedNow ? "обновление прошивки" : logic.reason(), logic.avgPower(),
                         in.hrFresh ? "" : ", пульса нет");
  relays::setStage(stage, pollButton);  // быстрые нажатия в паузах не теряются
}

State state() {
  // Идёт обновление — реле выключены, что бы ни решила логика.
  return {logic.mode(), suspended() ? 0 : logic.stage(), logic.boost(), logic.avgPower(),
          logic.reason()};
}

void printStatus() {
  const FanSettings& s = logic.settings;
  const State current = state();
  logging::events.printf(
      "Вентилятор: режим %s, ступень %d, среднее %d Вт, FTP %d, порог пульса %d\n",
      modeName(current.mode), current.stage, current.avgPower, s.ftp, s.hrMax);
  logging::events.print("  границы зон, Вт:");
  for (int z = 1; z <= FanSettings::kZones; z++) logging::events.printf(" %d", s.zoneBound(z));
  logging::events.print("\n  ступени → комбо реле:");
  for (int i = 0; i < relays::kStages; i++) logging::events.printf(" %d", relays::map()[i]);
  logging::events.println();
}

Snapshot snapshot() {
  std::lock_guard<std::mutex> lock(mailboxMutex);
  return published;
}

void setSuspended(bool on) { isSuspended = on; }
bool suspended() { return isSuspended; }

void requestMode(FanMode mode, int manualStage, int boost) {
  std::lock_guard<std::mutex> lock(mailboxMutex);
  pendingMode = ModeRequest{mode, manualStage, boost};
  pendingAdjust.reset();  // «сильнее» относилось к прежнему выбору
}

void requestAdjust(FanMode mode, int manualStage, int boost) {
  std::lock_guard<std::mutex> lock(mailboxMutex);
  pendingAdjust = ModeRequest{mode, manualStage, boost};
}

// Снимок обновляем сразу: следующий запрос (консоль, второй пульт) строится уже
// от принятых значений и не затрёт их старыми.
bool requestSettings(const FanSettings& settings) {
  if (!settings.valid()) return false;
  std::lock_guard<std::mutex> lock(mailboxMutex);
  pendingSettings = settings;
  published.settings = settings;
  return true;
}

bool requestRelayMap(const RelayMap& map) {
  if (!relays::isValidMap(map.data())) return false;
  std::lock_guard<std::mutex> lock(mailboxMutex);
  pendingMap = map;
  published.map = map;
  return true;
}

}  // namespace fan
