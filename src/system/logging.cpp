#include "logging.h"

#include <Arduino.h>
#include <esp_random.h>
#include <time.h>

#include <algorithm>
#include <mutex>

namespace logging {

Sink events(true);
Sink temporary(false);

namespace {

constexpr size_t kLineBytes = 160;  // длиннее — обрезается (по границе символа UTF-8)

struct Line {
  uint32_t seq;
  uint32_t epoch;
  uint32_t ms;
  char text[kLineBytes];
};

// Кольцо последних строк во внешней PSRAM: внутренняя память нужнее Wi-Fi и Bluetooth.
struct Ring {
  size_t capacity;
  Line* lines = nullptr;
  size_t total = 0;  // записано всего; в кольце — последние capacity

  Line* push() {
    if (!lines) lines = static_cast<Line*>(ps_calloc(capacity, sizeof(Line)));
    return lines ? &lines[total++ % capacity] : nullptr;
  }
  size_t first() const { return total > capacity ? total - capacity : 0; }
  Line& at(size_t i) const { return lines[i % capacity]; }
};

std::mutex mutex;
// Два кольца, чтобы ежеминутные сводки не вытесняли события прошлых дней.
Ring savedRing{1500};  // примерно столько вмещают файлы LogArchive
Ring temporaryRing{160};
uint32_t nextSeq = 1;     // нумерация общая для обоих колец
uint32_t sessionSeq = 1;  // первая строка этого запуска; раньше — из файлов
uint32_t storedSeq = 0;   // до этого номера события уже записаны во флеш
uint32_t wipesAsked = 0;  // сколько раз очищали журнал
uint32_t wipesDone = 0;   // после скольких из них файлы уже удалены
bool clockWasSet = false;
uint32_t currentJournalId = esp_random();

uint32_t clockNow() {
  const uint32_t now = static_cast<uint32_t>(time(nullptr));
  return LogArchive::clockSet(now) ? now : 0;
}

void push(Ring& ring, uint32_t epoch, uint32_t ms, const char* text, size_t len) {
  Line* line = ring.push();
  if (!line) return;  // памяти нет — строка только в Serial
  len = std::min(len, kLineBytes - 1);
  line->seq = nextSeq++;
  line->epoch = epoch;
  line->ms = ms;
  // Управляющие символы (из имени чужого устройства или битого файла) сломали бы JSON пульта.
  std::replace_copy_if(
      text, text + len, line->text, [](unsigned char c) { return c < 0x20 || c == 0x7F; }, ' ');
  line->text[len] = 0;
}

// Часы установились через несколько секунд после запуска: вписываем время в строки до этого.
void stampEarlyLines() {
  const uint32_t now = clockNow();
  if (clockWasSet || now == 0) return;
  clockWasSet = true;
  bool stamped = false;
  for (Ring* ring : {&savedRing, &temporaryRing}) {
    for (size_t i = ring->first(); i < ring->total; i++) {
      Line& line = ring->at(i);
      if (line.seq < sessionSeq || line.epoch != 0) continue;
      line.epoch = now - (millis() - line.ms) / 1000;
      stamped = true;
    }
  }
  if (stamped) currentJournalId++;  // открытый пульт перечитает эти строки уже с датой
}

// Недописанная строка — своя у каждой задачи: println пишет текст и перевод строки
// двумя вызовами, и без этого строка Bluetooth могла влезть в середину чужой.
struct Partial {
  TaskHandle_t task;
  bool saved;
  size_t len;
  char text[kLineBytes];
};
// Пишут: loop, ble_connect, ble_commands, хост NimBLE, веб-сервер (async_tcp), log_store,
// события Wi-Fi — и запас на будущие задачи.
constexpr size_t kWriters = 10;
Partial partials[kWriters];

Partial& partialOfThisTask() {
  TaskHandle_t thisTask = xTaskGetCurrentTaskHandle();
  Partial* freeSlot = nullptr;
  for (Partial& partial : partials) {
    if (partial.task == thisTask) return partial;
    if (!freeSlot && partial.len == 0) freeSlot = &partial;
  }
  Partial& partial = freeSlot ? *freeSlot : partials[0];  // задач больше, чем мест: делим первое
  partial.task = thisTask;
  return partial;
}

void commit(Partial& partial) {
  if (partial.len == 0) return;  // пустые строки журналу не нужны
  push(partial.saved ? savedRing : temporaryRing, clockNow(), millis(), partial.text, partial.len);
  partial.len = 0;
}

// Сколько байт занимает символ UTF-8, судя по первому.
size_t utf8Length(uint8_t leadByte) {
  if (leadByte >= 0xF0) return 4;
  if (leadByte >= 0xE0) return 3;
  if (leadByte >= 0xC0) return 2;
  return 1;
}

void append(Partial& partial, uint8_t byte) {
  if (byte == '\r') return;
  if (byte == '\n') return commit(partial);
  if (partial.len >= kLineBytes - 1) return;  // хвост длинной строки отбрасываем
  partial.text[partial.len++] = static_cast<char>(byte);
  // Не оставлять половину русской буквы: если места больше нет, а символ не закончен,
  // отрезаем его целиком.
  if (partial.len == kLineBytes - 1) {
    size_t lead = partial.len - 1;
    while (lead > 0 && (static_cast<uint8_t>(partial.text[lead]) & 0xC0) == 0x80) lead--;
    uint8_t leadByte = static_cast<uint8_t>(partial.text[lead]);
    if (partial.len - lead < utf8Length(leadByte)) partial.len = lead;
  }
}

}  // namespace

size_t Sink::write(const uint8_t* data, size_t len) {
  Serial.write(data, len);
  std::lock_guard<std::mutex> lock(mutex);
  Partial& partial = partialOfThisTask();
  partial.saved = saved_;
  for (size_t i = 0; i < len; i++) append(partial, data[i]);
  return len;
}

bool forEachSince(uint32_t after, size_t limit, const std::function<void(const LineView&)>& fn) {
  std::lock_guard<std::mutex> lock(mutex);
  stampEarlyLines();
  const uint32_t now = clockNow();
  size_t savedIndex = savedRing.first(), temporaryIndex = temporaryRing.first();
  while (savedIndex < savedRing.total || temporaryIndex < temporaryRing.total) {
    const bool takeSaved = temporaryIndex == temporaryRing.total ||
                           (savedIndex < savedRing.total &&
                            savedRing.at(savedIndex).seq < temporaryRing.at(temporaryIndex).seq);
    const Line& line = takeSaved ? savedRing.at(savedIndex++) : temporaryRing.at(temporaryIndex++);
    if (line.seq <= after || LogArchive::expired(line.epoch, now)) continue;
    if (limit-- == 0) return true;
    fn({line.seq, line.epoch, line.ms, line.text});
  }
  return false;
}

uint32_t journalId() {
  std::lock_guard<std::mutex> lock(mutex);
  return currentJournalId;
}

void clear() {
  std::lock_guard<std::mutex> lock(mutex);
  savedRing.total = temporaryRing.total = 0;
  wipesAsked++;
  currentJournalId++;
}

void restore(const LogRecord& record) {
  std::lock_guard<std::mutex> lock(mutex);
  push(savedRing, record.epoch, record.ms, record.text.c_str(), record.text.size());
  sessionSeq = nextSeq;
  storedSeq = nextSeq - 1;
}

Unsaved peekUnsaved(size_t limit) {
  std::lock_guard<std::mutex> lock(mutex);
  stampEarlyLines();
  Unsaved unsaved;
  unsaved.wipe = wipesAsked != wipesDone;
  unsaved.wipeTicket = wipesAsked;
  unsaved.upToSeq = nextSeq - 1;  // все строки до сих пор, если хватит limit
  for (size_t i = savedRing.first(); i < savedRing.total; i++) {
    const Line& line = savedRing.at(i);
    if (line.seq <= storedSeq) continue;
    if (unsaved.records.size() == limit) {
      unsaved.upToSeq = line.seq - 1;
      break;
    }
    unsaved.records.push_back({line.epoch, line.ms, line.text});
  }
  return unsaved;
}

void markSaved(const Unsaved& unsaved) {
  std::lock_guard<std::mutex> lock(mutex);
  wipesDone = unsaved.wipeTicket;
  storedSeq = std::max(storedSeq, unsaved.upToSeq);
}

}  // namespace logging
