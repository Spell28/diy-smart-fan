#pragma once
// Журнал в файлах, чтобы он переживал перезапуск. Обычные fopen и opendir: на плате
// папка лежит в LittleFS, в тестах (test/test_log_archive) — на диске компьютера.
//
// Записи делятся на файлы log-1.txt, log-2.txt… Старое удаляется целыми файлами, поэтому
// новый файл начинается и по размеру, и раз в неделю.
// Не потокобезопасен.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct LogRecord {
  uint32_t epoch = 0;  // время Unix, с; 0 — часы ещё не были установлены
  uint32_t ms = 0;     // от запуска платы
  std::string text;
};

class LogArchive {
 public:
  static constexpr uint32_t kDayS = 24 * 3600;
  static constexpr uint32_t kKeepS = 30 * kDayS;
  static constexpr uint32_t kFileSpanS = 7 * kDayS;
  static constexpr size_t kFileBytes = 32 * 1024;
  static constexpr size_t kMaxFiles = 4;

  // До первой синхронизации часы платы показывают 1970 год.
  static bool clockSet(uint32_t now) { return now > 1767225600; }  // 01.01.2026
  // Запись без времени не устаревает: её вытеснит лимит размера.
  static bool expired(uint32_t epoch, uint32_t now) {
    return epoch != 0 && clockSet(now) && now > epoch && now - epoch > kKeepS;
  }

  explicit LogArchive(std::string dir) : dir_(std::move(dir)) {}

  // Находит файлы и отдаёт записи от старых к новым. Вызывать первым.
  void load(const std::function<void(const LogRecord&)>& fn);
  bool append(const std::vector<LogRecord>& records, uint32_t now);
  void prune(uint32_t now);  // удалить файлы старше срока и лишние
  bool wipe();               // удалить всё; false — что-то не удалилось, осталось в списке

 private:
  struct File {
    uint32_t number = 0;
    size_t bytes = 0;
    uint32_t firstEpoch = 0, lastEpoch = 0;  // 0 — записей со временем нет
    void add(uint32_t epoch, size_t len);
  };
  std::string dir_;
  std::vector<File> files_;  // от старых к новым
  uint32_t nextNumber_ = 1;

  std::string path(uint32_t number) const;
  void removeOldest(size_t count);
};
