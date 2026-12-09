#include "FanLogic.h"

#include <algorithm>

namespace {
constexpr int kMaxStage = FanSettings::kStages;
// Со ступени 0 стартуем, только если педали крутят. 2 с прощают
// несколько нулевых пакетов при разгоне (станок шлёт их около четырёх в секунду), но не
// дают стартовать от случайно задетой педали.
constexpr uint32_t kStartPedalGapMs = 2000;
// Педали крутят, если пакеты от kPedalMinW идут kPedalConfirmMs подряд (с перерывами не
// дольше kStartPedalGapMs). Одиночный пакет — задетая педаль или сбой станка — не отменяет
// стоп: иначе один такой пакет раз в 90 с держал бы «Авто» включённым бесконечно.
// Тихое педалирование — от ~30 Вт, а 3 с меньше любой паузы в игре и не задерживают старт:
// повышение ждёт upDelayMs, по умолчанию 5 с.
constexpr int kPedalMinW = 10;
constexpr uint32_t kPedalConfirmMs = 3000;
// Повышаем ступень, только если мощность ещё держится и в последние 2 с: рывок остаётся
// в среднем на всё окно усреднения и без этого включал бы ступень 8.
constexpr uint32_t kRecentMs = 2000;
// Пульс пропал ненадолго (ремень сдвинулся, помеха) — ступень 8, остывание и разминка остаются.
constexpr uint32_t kHrGapMs = 15000;
// Остывание: слабая ступень и предел, чтобы не дуть долго, если из комнаты ушли в ремне.
constexpr int kCoolStage = 2;
constexpr uint32_t kCoolMaxMs = 300000;
// Станок пропал, а педали до этого стояли дольше — его выключили после финиша. Иначе это
// обрыв связи на ходу.
constexpr uint32_t kCoolPedalGapMs = 10000;
// Сколько сверх downDelayMs пульс должен быть ниже порога, чтобы «слабее» снова убавило
// ступень 8. На интервалах 30/30 он ходит через порог каждую минуту, и реле щёлкали бы зря.
constexpr uint32_t kHeartReleaseMs = 30000;
constexpr int kWarmupStage = 2;             // на разминке не сильнее
constexpr uint32_t kWarmupMaxMs = 300000;   // столько крутили — разогрелся при любом пульсе
constexpr uint32_t kNewWorkoutMs = 900000;  // педали стояли дольше — разминка заново
}  // namespace

bool FanSettings::valid() const {
  auto within = [](long value, long lo, long hi) { return value >= lo && value <= hi; };
  for (int z = 0; z < kZones; z++) {
    if (!within(zonePct[z], kZonePctMin, kZonePctMax)) return false;
    if (z > 0 && zonePct[z] <= zonePct[z - 1]) return false;
  }
  return within(ftp, kFtpMin, kFtpMax) && within(hystW, kHystMin, kHystMax) &&
         within(upDelayMs, kUpDelayMinMs, kUpDelayMaxMs) &&
         within(downDelayMs, kDownDelayMinMs, kDownDelayMaxMs) && within(hrMax, 0, kHrMaxLimit) &&
         within(hrHyst, 0, kHrHystMax) && within(coolHr, 0, kRestHrLimit) &&
         within(warmHr, 0, kRestHrLimit) && within(stopMs, kStopMinMs, kStopMaxMs) &&
         within(lostMs, kLostMinMs, kLostMaxMs) && within(avgWindowMs, kAvgMinMs, kAvgMaxMs);
}

void FanSettings::raiseToMinimums() {
  hystW = std::max(hystW, kHystMin);
  upDelayMs = std::max(upDelayMs, kUpDelayMinMs);
  downDelayMs = std::max(downDelayMs, kDownDelayMinMs);
}

int FanLogic::zoneFor(int watts, int current) const {
  const FanSettings& s = settings;
  if (current < 1) {  // с нуля — просто по зонам, без запаса
    int zone = 1;
    while (zone < kMaxStage && watts >= s.zoneBound(zone)) zone++;
    return zone;
  }
  int zone = current;
  while (zone < kMaxStage && watts >= s.zoneBound(zone) + s.hystW) zone++;  // вверх — с запасом
  while (zone > 1 && watts < s.zoneBound(zone - 1) - s.hystW) zone--;       // вниз — тоже
  return zone;
}

void PowerWindow::add(uint32_t now, int power) {
  sampleTime_[head_] = now;
  samplePower_[head_] = static_cast<int16_t>(power);
  head_ = (head_ + 1) % kSamples;
  if (count_ < kSamples) count_++;
}

int PowerWindow::average(uint32_t now, uint32_t windowMs) const {
  long sum = 0;
  int count = 0;
  for (int i = 0; i < count_; i++) {
    int index = (head_ - 1 - i + kSamples) % kSamples;
    if (now - sampleTime_[index] > windowMs) break;
    sum += samplePower_[index];
    count++;
  }
  return count ? static_cast<int>(sum / count) : 0;
}

void FanLogic::setMode(FanMode mode, int manualStage, int boost) {
  if (mode == FanMode::Auto && mode_ != FanMode::Auto) justSwitchedToAuto_ = true;
  mode_ = mode;
  if (mode != FanMode::Auto) isHeartStage_ = cooling_ = false;
  boost_ = mode == FanMode::Auto ? std::clamp(boost, -kMaxBoost, kMaxBoost) : 0;
  if (mode == FanMode::Manual) {
    manualStage_ = std::clamp(manualStage, 0, kMaxStage);
    manualChosen_ = true;
  }
}

int FanLogic::stage() const {
  // Стоящий вентилятор поправка не включает.
  if (mode_ != FanMode::Auto || baseStage_ == 0 || isHeartStage_) return baseStage_;
  return std::clamp(baseStage_ + boost_, 1, kMaxStage);
}

void FanLogic::nextManual() {
  int from = mode_ == FanMode::Manual ? manualStage_ : stage();
  setMode(FanMode::Manual, (from + 1) % (kMaxStage + 1));
}

bool FanLogic::canAdjust(FanMode mode) const {
  return mode_ == mode && (mode == FanMode::Auto || manualStage() > 0);
}

bool FanLogic::hrRecent(uint32_t now) const { return now - lastHr_ <= kHrGapMs; }

// Есть ли ещё от чего остывать.
bool FanLogic::canCool(const FanInput& in) const {
  if (settings.coolHr <= 0 || in.now - lastPedalledAt_ >= kCoolMaxMs) return false;
  return in.hrFresh ? in.hr >= settings.coolHr : hrRecent(in.now);
}

// Педали стоят stopMs или выключили станок, но человек ещё горячий. Стоящий вентилятор не
// включаем.
bool FanLogic::coolingStarts(const FanInput& in) const {
  const uint32_t wait = in.powerFresh ? settings.stopMs : kCoolPedalGapMs;
  return !stopped_ && !justSwitchedToAuto_ && baseStage_ > 0 && in.now - idleSince_ > wait &&
         canCool(in);
}

// До stopMs мощность 0 увела бы на ступень 1, а остывание ступень уже не поднимет.
bool FanLogic::keepsCoolStage(const FanInput& in) const {
  return !justSwitchedToAuto_ && baseStage_ >= kCoolStage && in.power <= 0 && canCool(in);
}

// Педали не крутят: вентилятор стоит, пока не начнут снова.
FanLogic::Decision FanLogic::stop() {
  stopped_ = true;
  return {0, "стоп: педали не крутят"};
}

FanLogic::Decision FanLogic::coolingTarget(const FanInput& in) {
  cooling_ = canCool(in);
  if (cooling_) {
    // Без остывания здесь был бы стоп. Поэтому сильный ветер убираем сразу, не дожидаясь
    // downDelayMs, а «сильнее», нажатое на тренировке, уже не нужно.
    if (in.now - lastPedalledAt_ > settings.stopMs) {
      baseStage_ = std::min(baseStage_, kCoolStage);
      boost_ = std::min(boost_, 0);
    }
    return {std::min(baseStage_, kCoolStage), "остываете"};
  }
  // Именно стоп: иначе при выключенном станке сработало бы «станок пропал, держу».
  return stop();
}

// Пульс выше порога: включаем от hrMax, отпускаем ниже hrMax − hrHyst.
void FanLogic::trackHrLimit(const FanInput& in) {
  const FanSettings& s = settings;
  if (s.hrMax <= 0 || !hrRecent(in.now)) {
    hrHigh_ = false;
  } else if (in.hrFresh && in.hr >= s.hrMax) {
    hrHigh_ = true;
  } else if (in.hrFresh && in.hr < s.hrMax - s.hrHyst) {
    hrHigh_ = false;
  }
}

// Куда должна идти ступень сейчас.
FanLogic::Decision FanLogic::target(const FanInput& in) {
  const FanSettings& s = settings;
  // Станок вернулся, а стоп ещё не подошёл: это был обрыв на спуске, а не финиш.
  if (in.powerFresh && in.now - lastPedalledAt_ <= s.stopMs) cooling_ = false;
  if (cooling_ || coolingStarts(in)) return coolingTarget(in);
  if (in.now - lastData_ > s.lostMs) return {0, "станка давно нет"};
  if (!in.powerFresh) {
    // Держим ступень, которую выбрала мощность. Ручную после возврата в Авто — не держим.
    if (justSwitchedToAuto_ || baseStage_ == 0) return {0, "нет данных станка"};
    // Педали стояли ещё до обрыва: станок выключили после финиша, ждать его незачем.
    if (in.now - idleSince_ > kCoolPedalGapMs && in.now - lastPedalledAt_ > s.stopMs) return stop();
    return {kHoldStage, "станок пропал, держу"};
  }
  // Стоим, пока не начнут крутить. Первые пакеты уже запускают задержку подъёма, а
  // включит вентилятор только подтверждённое педалирование (allowedRise).
  const bool powerNow = in.now - lastPowerAt_ <= kStartPedalGapMs;
  // Стоим и только что нажали «Авто»: включаемся, только если педали правда крутят, —
  // иначе случайный пакет перед нажатием дёрнул бы реле на секунду.
  const bool stillStopped = !powerNow || (justSwitchedToAuto_ && !pedalling(in.now));
  if (stopped_ ? stillStopped : in.now - idleSince_ > s.stopMs) return stop();
  // Кроме возврата в Авто: его нажал человек, и перестать крутить он мог ради этого.
  if (baseStage_ == 0 && !justSwitchedToAuto_ && !powerNow) return {0, "жду педали"};
  if (hrHigh_) return {kMaxStage, "пульс выше порога"};
  const int zone = zoneFor(averagePower_, justSwitchedToAuto_ ? 0 : baseStage_);
  if (zone < kCoolStage && keepsCoolStage(in)) return {kCoolStage, "по мощности"};
  if (zone > kWarmupStage && warmingUp(in.now)) return {kWarmupStage, "разминка"};
  return {zone, "по мощности"};
}

// Разогрелся ли человек. Считаем во всех режимах: разминаться можно и с ручной ступенью.
void FanLogic::trackWarmup(const FanInput& in) {
  if (in.powerFresh && in.power >= kPedalMinW) {
    pedalledMs_ += in.now - lastUpdate_;
  } else if (in.now - lastPedalledAt_ > kNewWorkoutMs) {
    warm_ = false;
    pedalledMs_ = 0;
  }
  // Ступень уже выше — тоже «разогрелся»: ремень, подключённый на ходу, не должен её сбросить.
  if ((in.hrFresh && in.hr >= settings.warmHr) || pedalledMs_ >= kWarmupMaxMs ||
      baseStage_ > kWarmupStage) {
    warm_ = true;
  }
}

// Без пульса не узнать, разогрелся ли человек, поэтому без ремня не ограничиваем.
bool FanLogic::warmingUp(uint32_t now) const {
  return settings.warmHr > 0 && !warm_ && hrRecent(now);
}

// До какой ступени можно подняться с текущей по мощности за последние секунды.
int FanLogic::allowedRise(uint32_t now) const {
  if (baseStage_ == 0) return pedalling(now) ? kMaxStage : 0;
  if (hrHigh_) return kMaxStage;  // пульс от мощности не зависит
  return zoneFor(powerWindow_.average(now, kRecentMs), baseStage_);
}

// Двигаемся к цели с задержкой: вверх upDelayMs, вниз downDelayMs, выключение — сразу.
void FanLogic::approach(int target, uint32_t now) {
  if (target == 0 || justSwitchedToAuto_) {
    wanted_ = baseStage_ = target;
    justSwitchedToAuto_ = false;
    return;
  }
  if (target != wanted_) {
    // Отсчёт начинается заново, только если сменилось направление (или ждать было нечего):
    // плавное сползание 6→5→4 его не сбрасывает.
    bool wasWaiting = wanted_ != baseStage_;
    bool sameDirection =
        wasWaiting && target != baseStage_ && ((wanted_ > baseStage_) == (target > baseStage_));
    wanted_ = target;
    if (!sameDirection) wantedSince_ = now;
  }
  if (wanted_ == baseStage_) return;
  uint32_t delay = wanted_ > baseStage_ ? settings.upDelayMs : settings.downDelayMs;
  if (now - wantedSince_ < delay) return;
  if (wanted_ < baseStage_) {
    baseStage_ = wanted_;
    return;
  }
  const int allowed = allowedRise(now);
  if (allowed <= baseStage_) return;  // рывок кончился: ждём, пока он уйдёт из среднего
  baseStage_ = wanted_ = std::min(allowed, wanted_);
}

void FanLogic::start(uint32_t now) {
  started_ = true;
  idleSince_ = lastData_ = lastUpdate_ = now;
  // Метки «очень давно». Сразу после включения now меньше вычитаемого, и метка уходит через
  // ноль: это не ошибка, разность без знака остаётся верной.
  lastHr_ = now - kHrGapMs - 1;  // пульса ещё не было
  // Плату включили — тренировки ещё не было: пульс до первых педалей разминку не отменяет.
  lastPedalledAt_ = now - kNewWorkoutMs - 1;
  lastPowerAt_ = pedalRunSince_ = now - kStartPedalGapMs - 1;
}

bool FanLogic::pedalling(uint32_t now) const {
  return now - lastPowerAt_ <= kStartPedalGapMs && now - pedalRunSince_ >= kPedalConfirmMs;
}

bool FanLogic::manualExpired(uint32_t now) const {
  return manualStage_ > 0 && now - manualSince_ >= kManualMaxMs &&
         now - lastPedalledAt_ >= kManualIdleMs;
}

void FanLogic::trackPedals(const FanInput& in) {
  if (in.powerFresh) {
    lastData_ = in.now;
    powerWindow_.add(in.now, in.power);
    if (in.power >= kPedalMinW) {
      if (in.now - lastPowerAt_ > kStartPedalGapMs) pedalRunSince_ = in.now;
      lastPowerAt_ = in.now;
    }
    if (pedalling(in.now) && lastPowerAt_ == in.now) {
      idleSince_ = lastPedalledAt_ = in.now;
      stopped_ = cooling_ = false;
    }
  } else {
    idleSince_ += in.now - lastUpdate_;  // крутят ли педали, не видно: отсчёт стопа стоит
    if (in.now - lastData_ > settings.lostMs) stopped_ = true;  // давно: снова ждём педали
  }
}

// Ступень 8 держит пульс, а не мощность: «слабее» её не убавит.
void FanLogic::trackHeartStage(uint32_t now) {
  if (hrHigh_) lastHrHigh_ = now;
  // Пульс скачет у порога: без этой задержки «слабее» щёлкало бы реле туда и обратно.
  const bool released = !hrHigh_ && now - lastHrHigh_ >= settings.downDelayMs + kHeartReleaseMs;
  isHeartStage_ = baseStage_ == kMaxStage && (hrHigh_ || (isHeartStage_ && !released));
}

int FanLogic::update(const FanInput& in) {
  if (!started_) start(in.now);
  trackPedals(in);
  if (in.hrFresh) lastHr_ = in.now;
  trackWarmup(in);  // до lastUpdate_: нужно время с прошлого вызова
  lastUpdate_ = in.now;
  averagePower_ = powerWindow_.average(in.now, settings.avgWindowMs);
  if (manualChosen_) {
    manualSince_ = in.now;
    manualChosen_ = false;
  }
  if (mode_ == FanMode::Manual && manualExpired(in.now)) {
    setMode(FanMode::Off);
    reason_ = "ручной выключен сам: 3 ч без выбора, педали стоят 10 мин";
    return baseStage_ = wanted_ = 0;
  }

  switch (mode_) {
    case FanMode::Off: reason_ = "выключен"; return baseStage_ = wanted_ = 0;
    case FanMode::Manual: reason_ = "ручной"; return baseStage_ = wanted_ = manualStage_;
    case FanMode::Auto: break;
  }

  // После возврата в Авто baseStage_ ещё ручная: её выключение — не остановка автоматики.
  const bool wasBlowing = baseStage_ > 0 && !justSwitchedToAuto_;
  trackHrLimit(in);
  const Decision decision = target(in);
  reason_ = decision.reason;
  if (decision.stage != kHoldStage) {
    approach(decision.stage, in.now);
    trackHeartStage(in.now);
  } else {
    wanted_ = baseStage_;  // решения нет — задержка не идёт, после обрыва отсчёт начнётся заново
  }
  if (wasBlowing && baseStage_ == 0) boost_ = 0;  // поправка — на одну тренировку
  return stage();
}
