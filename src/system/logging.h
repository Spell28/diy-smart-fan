#pragma once
// Журнал: USB-консоль + последние строки в памяти, их показывает пульт (окно «Система»).
// Пишут все задачи, поэтому строки под мьютексом. Во флеш их переносит log_store.
//
// Подробный лог (каждая команда телефона в станок и ответы в hex) выключен по
// умолчанию — за тренировку это ~1800 строк. Включается командой verbose on или в пульте.
//
// Пульт подсвечивает строки по словам («не удалось», «Потерян», «>>»…): меняя текст
// сообщения, сверьтесь с ui/src/sheets/JournalLines.tsx.

#include <LogArchive.h>
#include <Print.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <vector>

namespace logging {

inline std::atomic<bool> verbose{false};

class Sink : public Print {
 public:
  explicit Sink(bool saved) : saved_(saved) {}
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t* data, size_t len) override;

 private:
  bool saved_;
};

// Вместо Serial. Строка статуса раз в секунду идёт только в Serial — в журнале она бы
// вытеснила всё полезное за пару минут.
extern Sink events;     // события: переживают перезапуск
extern Sink temporary;  // частое и неважное (сводка раз в минуту, hex): только до перезапуска

// Строки с номером больше after, от старых к новым, не больше limit. true — есть ещё.
// epoch — время Unix или 0, если часы не были установлены. fn вызывается под мьютексом
// журнала: внутри только копирование, без вывода в журнал.
struct LineView {
  uint32_t seq, epoch, ms;
  const char* text;
};
bool forEachSince(uint32_t after, size_t limit, const std::function<void(const LineView&)>& fn);

// Меняется при запуске, очистке и установке часов: по нему пульт видит, что показанное устарело.
uint32_t journalId();
void clear();  // стереть строки в памяти; файлы удалит log_store

// --- Для log_store -------------------------------------------------------------

void restore(const LogRecord& record);  // строка прошлого запуска; до первого вывода
struct Unsaved {
  bool wipe = false;  // журнал очистили: сначала удалить файлы
  std::vector<LogRecord> records;
  uint32_t wipeTicket = 0, upToSeq = 0;  // для markSaved
};
// Ещё не записанные строки, не больше limit. Пока не вызван markSaved, отдаёт их снова.
Unsaved peekUnsaved(size_t limit);
void markSaved(const Unsaved& unsaved);  // всё из unsaved удачно записано во флеш

}  // namespace logging
