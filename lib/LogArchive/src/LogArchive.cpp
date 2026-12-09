#include "LogArchive.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>

void LogArchive::File::add(uint32_t epoch, size_t len) {
  bytes += len;
  if (epoch == 0) return;
  if (firstEpoch == 0) firstEpoch = epoch;
  lastEpoch = epoch;
}

std::string LogArchive::path(uint32_t number) const {
  return dir_ + "/log-" + std::to_string(number) + ".txt";
}

void LogArchive::load(const std::function<void(const LogRecord&)>& fn) {
  files_.clear();
  DIR* dir = opendir(dir_.c_str());
  if (!dir) return;
  while (const dirent* entry = readdir(dir)) {
    unsigned number = 0;
    if (sscanf(entry->d_name, "log-%u.txt", &number) != 1) continue;
    File file;
    file.number = number;
    files_.push_back(file);
  }
  closedir(dir);
  std::sort(files_.begin(), files_.end(),
            [](const File& a, const File& b) { return a.number < b.number; });
  if (!files_.empty()) nextNumber_ = files_.back().number + 1;

  char line[256];  // строка журнала — до 160 байт, плюс два числа
  for (File& file : files_) {
    FILE* f = fopen(path(file.number).c_str(), "r");
    if (!f) continue;
    while (fgets(line, sizeof(line), f)) {
      const size_t len = strlen(line);
      unsigned epoch = 0, ms = 0;
      int textAt = 0;
      const bool ok = sscanf(line, "%u %u%n", &epoch, &ms, &textAt) == 2 && line[textAt] == ' ';
      file.add(ok ? epoch : 0, len);
      if (!ok) continue;  // испорченная строка не мешает остальным
      line[strcspn(line, "\n")] = 0;
      fn({epoch, ms, line + textAt + 1});
    }
    fclose(f);
  }
}

bool LogArchive::append(const std::vector<LogRecord>& records, uint32_t now) {
  if (records.empty()) return true;
  const bool full = files_.empty() || files_.back().bytes >= kFileBytes ||
                    (clockSet(now) && files_.back().firstEpoch != 0 &&
                     now > files_.back().firstEpoch && now - files_.back().firstEpoch > kFileSpanS);
  if (full) {
    File file;
    file.number = nextNumber_++;
    files_.push_back(file);
  }
  File& file = files_.back();
  FILE* f = fopen(path(file.number).c_str(), "a");
  if (!f) return false;
  for (const LogRecord& r : records) {
    const int len = fprintf(f, "%u %u %s\n", static_cast<unsigned>(r.epoch),
                            static_cast<unsigned>(r.ms), r.text.c_str());
    if (len > 0) file.add(r.epoch, len);
  }
  const bool written = !ferror(f);
  return fclose(f) == 0 && written;
}

void LogArchive::prune(uint32_t now) {
  size_t drop = files_.size() > kMaxFiles ? files_.size() - kMaxFiles : 0;
  // Файл без единой записи со временем уходит вместе со следующим устаревшим.
  for (size_t i = drop; i < files_.size(); i++) {
    if (expired(files_[i].lastEpoch, now)) drop = i + 1;
  }
  removeOldest(drop);
}

bool LogArchive::wipe() {
  // Неудалённый файл остаётся в списке: следующая очистка попробует снова, а не забудет о нём.
  files_.erase(std::remove_if(files_.begin(), files_.end(),
                              [this](const File& file) {
                                return remove(path(file.number).c_str()) == 0 || errno == ENOENT;
                              }),
               files_.end());
  return files_.empty();
}

void LogArchive::removeOldest(size_t count) {
  for (size_t i = 0; i < count; i++) remove(path(files_[i].number).c_str());
  files_.erase(files_.begin(), files_.begin() + count);
}
