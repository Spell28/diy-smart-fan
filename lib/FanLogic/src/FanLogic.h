#pragma once
// Логика вентилятора: по мощности и пульсу выбирает ступень 0..8.
//
// Без Arduino и железа, время передаётся снаружи. Тесты на компьютере:
// `pio test -e native` (test/test_fan_logic).

#include <stdint.h>

enum class FanMode : uint8_t { Auto, Manual, Off };

struct FanSettings {
  static constexpr int kStages = 8;           // ступени 1..8 (0 — выключено)
  static constexpr int kZones = kStages - 1;  // границ между ступенями

  // Пределы настроек: по ним проверяют valid() и API. У страницы пульта свои копии —
  // ui/src/sheets/settingsDraft.ts и ZoneInputs.tsx, меняйте вместе. Где нижнего нет — он 0.
  static constexpr int kFtpMin = 50, kFtpMax = 600;
  static constexpr int kZonePctMin = 1, kZonePctMax = 250;
  // Нижние пределы запаса и задержек: при 0 реле щёлкали до 20 раз в минуту у границы зоны.
  static constexpr int kHystMin = 3, kHystMax = 50;
  static constexpr int kHrMaxLimit = 230;
  static constexpr int kHrHystMax = 30;
  static constexpr int kRestHrLimit = 200;
  static constexpr uint32_t kUpDelayMinMs = 2000, kUpDelayMaxMs = 120000;
  static constexpr uint32_t kDownDelayMinMs = 5000, kDownDelayMaxMs = 300000;
  static constexpr uint32_t kStopMinMs = 10000, kStopMaxMs = 1800000;
  static constexpr uint32_t kLostMinMs = 10000, kLostMaxMs = 3600000;
  static constexpr uint32_t kAvgMinMs = 1000, kAvgMaxMs = 30000;

  int ftp = 201;  // Вт
  // Верхние границы зон 1..7 в процентах FTP; выше последней — ступень 8.
  uint8_t zonePct[kZones] = {45, 55, 65, 75, 85, 95, 105};
  int hystW = 10;                // запас на границах зон, Вт
  uint32_t upDelayMs = 5000;     // повышение ступени — через 5 с
  uint32_t downDelayMs = 35000;  // понижение — через 35 с: отдых в интервалах 30/30 короче
  int hrMax = 165;               // пульс от порога — всегда ступень 8 (0 — выключено)
  int hrHyst = 5;                // …и держим 8, пока пульс не опустится ниже hrMax − hrHyst
  int coolHr = 110;              // после финиша дуем, пока пульс не ниже (0 — выключено)
  int warmHr = 120;              // разминка: пульс ниже — не сильнее ступени 2 (0 — выключено)
  uint32_t stopMs = 90000;       // мощность 0 дольше (без обрывов) — вентилятор выключается
  uint32_t lostMs = 300000;      // станка нет дольше — вентилятор выключается
  uint32_t avgWindowMs = 5000;   // окно усреднения мощности (до 30 с — см. kSamples)

  // Верхняя граница зоны z (1..kZones), Вт.
  int zoneBound(int z) const { return (ftp * zonePct[z - 1] + 50) / 100; }

  // Значения в разумных пределах, зоны строго возрастают. Настройки из памяти,
  // не прошедшие проверку, заменяются значениями по умолчанию.
  bool valid() const;

  // Настройки из памяти, сохранённые прошивкой с нижними пределами 0: поднять до новых,
  // а не сбрасывать всё к умолчаниям.
  void raiseToMinimums();
};

struct FanInput {
  // мс, счётчик millis(). Через 49 дней он начинается с нуля, но разность без знака
  // (now − прошлая метка) и тогда верна, поэтому метки времени только вычитаем.
  uint32_t now;
  bool powerFresh;  // данные станка свежие
  int power;        // Вт
  bool hrFresh;
  int hr;  // уд/мин
};

// Замеры мощности за последние секунды — для среднего.
class PowerWindow {
 public:
  void add(uint32_t now, int power);
  int average(uint32_t now, uint32_t windowMs) const;  // 0 — замеров в окне нет

 private:
  // Кольцевой буфер: 128 замеров × 250 мс = 32 с — с запасом на окно до 30 с.
  static constexpr int kSamples = 128;
  uint32_t sampleTime_[kSamples] = {};
  int16_t samplePower_[kSamples] = {};
  int head_ = 0;
  int count_ = 0;
};

class FanLogic {
 public:
  static constexpr int kMaxBoost = 2;  // то же в ui/src/board/fanCommand.ts

  FanSettings settings;

  // Вызывать часто (каждые 100–250 мс). Возвращает ступень, которую нужно включить.
  int update(const FanInput& in);

  // boost — поправка человека к «Авто», −2..+2 ступени. Другие режимы её сбрасывают.
  void setMode(FanMode mode, int manualStage = 0, int boost = 0);
  void nextManual();  // короткое нажатие кнопки: следующая ступень по кругу

  // Ручной режим выключается сам: через kManualMaxMs после последнего выбора, если педали
  // не крутили последние kManualIdleMs. Ушли и забыли — вентилятор не дует сутками.
  static constexpr uint32_t kManualMaxMs = 3UL * 60 * 60 * 1000;
  static constexpr uint32_t kManualIdleMs = 10UL * 60 * 1000;

  // Подействует ли «слабее» и «сильнее», нажатое в режиме mode: он ещё включён и ступень
  // не выключена вручную. «Авто» при ступени 0 — включён.
  bool canAdjust(FanMode mode) const;

  FanMode mode() const { return mode_; }
  int stage() const;  // итоговая, с поправкой
  int boost() const { return boost_; }
  int manualStage() const { return mode_ == FanMode::Manual ? manualStage_ : 0; }
  int avgPower() const { return averagePower_; }
  const char* reason() const { return reason_; }

  // Ступень по мощности без задержек, с запасом ±hyst относительно текущей.
  int zoneFor(int watts, int current) const;

 private:
  // Что решила автоматика: куда идти ступени и почему.
  struct Decision {
    int stage;
    const char* reason;
  };
  static constexpr int kHoldStage = -1;  // вместо ступени: держать текущую

  PowerWindow powerWindow_;

  FanMode mode_ = FanMode::Auto;
  int manualStage_ = 0;
  // Ступень без поправки. Она отдельно от итоговой, чтобы запас ±hyst и задержки
  // считались от того, что решила автоматика, а не от того, что добавил человек.
  int baseStage_ = 0;
  int wanted_ = 0;  // куда хочет логика
  uint32_t wantedSince_ = 0;
  int boost_ = 0;
  bool isHeartStage_ = false;  // ступень 8 из-за пульса: поправка её не ослабляет
  uint32_t lastHrHigh_ = 0;    // когда пульс последний раз был выше порога
  int averagePower_ = 0;
  uint32_t lastPedalledAt_ = 0;  // последний раз педали крутили (см. trackPedals)
  uint32_t lastPowerAt_ = 0;     // последний пакет с мощностью от kPedalMinW
  uint32_t pedalRunSince_ = 0;   // с какого времени такие пакеты идут без перерыва
  // С какого времени педали стоят, без обрывов станка: по нему считается стоп.
  uint32_t idleSince_ = 0;
  uint32_t lastData_ = 0;  // последние свежие данные станка
  uint32_t lastHr_ = 0;    // последний свежий пульс
  uint32_t lastUpdate_ = 0;
  bool started_ = false;
  bool hrHigh_ = false;  // пульс выше порога (с запасом)
  bool stopped_ = true;  // педали не крутят: после старта и после стопа
  // Финишировали, но пульс ещё высокий: дуем слабо.
  bool cooling_ = false;
  // Только что включили Авто из ручного или «Выкл»: ступень — сразу по мощности,
  // без задержек и без запаса от ступени, выбранной вручную.
  bool justSwitchedToAuto_ = false;
  // Разминка, см. trackWarmup().
  bool warm_ = false;        // разогрелся, ограничения больше нет
  uint32_t pedalledMs_ = 0;  // сколько крутили с начала тренировки
  const char* reason_ = "";
  // Ручной режим: когда выбран (или продлён). Время ставит update(): у setMode его нет.
  uint32_t manualSince_ = 0;
  bool manualChosen_ = false;

  int allowedRise(uint32_t now) const;
  bool hrRecent(uint32_t now) const;
  bool canCool(const FanInput& in) const;
  bool coolingStarts(const FanInput& in) const;
  bool keepsCoolStage(const FanInput& in) const;
  Decision stop();
  Decision coolingTarget(const FanInput& in);
  void start(uint32_t now);
  void trackPedals(const FanInput& in);
  bool pedalling(uint32_t now) const;
  bool manualExpired(uint32_t now) const;
  void trackHeartStage(uint32_t now);
  void trackWarmup(const FanInput& in);
  bool warmingUp(uint32_t now) const;
  void trackHrLimit(const FanInput& in);
  Decision target(const FanInput& in);
  void approach(int target, uint32_t now);
};
