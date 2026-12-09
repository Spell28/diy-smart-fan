// Тесты журнала в файлах на компьютере, без платы:  pio test -e native

#include <LogArchive.h>
#include <dirent.h>
#include <stdio.h>
#include <time.h>
#include <unity.h>

#include <filesystem>

namespace {

constexpr uint32_t kNow = 1800000000;
constexpr uint32_t kDay = LogArchive::kDayS;
std::string dir;

// Как после перезапуска платы: новый объект читает те же файлы.
std::vector<LogRecord> reload() {
  std::vector<LogRecord> out;
  LogArchive(dir).load([&](const LogRecord& r) { out.push_back(r); });
  return out;
}

int fileCount() {
  int n = 0;
  DIR* d = opendir(dir.c_str());
  while (const dirent* e = readdir(d)) n += e->d_name[0] != '.';
  closedir(d);
  return n;
}

LogArchive opened() {
  LogArchive a(dir);
  a.load([](const LogRecord&) {});
  return a;
}

}  // namespace

void setUp() {
  static int number = 0;
  const std::string name =
      "log_archive_" + std::to_string(time(nullptr)) + "_" + std::to_string(++number);
  const auto path = std::filesystem::temp_directory_path() / name;
  std::filesystem::create_directory(path);
  dir = path.string();
}

void tearDown() { std::filesystem::remove_all(dir); }

void test_records_survive_reload_in_order() {
  opened().append({{kNow, 1500, "Подключён станок"}, {0, 7, "  отступ и  пробелы"}}, kNow);
  opened().append({{kNow + 5, 6500, ">> Ступень 4 → 5"}}, kNow + 5);
  const auto got = reload();
  TEST_ASSERT_EQUAL(3, got.size());
  TEST_ASSERT_EQUAL_UINT32(kNow, got[0].epoch);
  TEST_ASSERT_EQUAL_UINT32(1500, got[0].ms);
  TEST_ASSERT_EQUAL_STRING("Подключён станок", got[0].text.c_str());
  TEST_ASSERT_EQUAL_STRING("  отступ и  пробелы", got[1].text.c_str());
  TEST_ASSERT_EQUAL_STRING(">> Ступень 4 → 5", got[2].text.c_str());
}

// Сроки и размеры должны восстанавливаться из файлов, поэтому архив открывается заново.
void test_files_older_than_30_days_are_removed() {
  opened().append({{0, 1, "без времени"}}, 0);
  opened().append({{kNow, 1, "старая"}}, kNow);
  opened().append({{kNow + 8 * kDay, 1, "новее"}}, kNow + 8 * kDay);
  TEST_ASSERT_EQUAL(2, fileCount());
  opened().prune(kNow + 30 * kDay);
  TEST_ASSERT_EQUAL(3, reload().size());
  opened().prune(kNow + 30 * kDay + 1);
  const auto got = reload();
  TEST_ASSERT_EQUAL(1, got.size());
  TEST_ASSERT_EQUAL_STRING("новее", got[0].text.c_str());
}

// Порядок файлов — по номеру, а не по имени: log-10 новее, чем log-9.
void test_files_are_ordered_by_number() {
  for (const char* number : {"10", "9"}) {
    FILE* f = fopen((dir + "/log-" + number + ".txt").c_str(), "w");
    fprintf(f, "%u 1 файл %s\n", static_cast<unsigned>(kNow), number);
    fclose(f);
  }
  opened().append({{kNow + 8 * kDay, 1, "новая"}}, kNow + 8 * kDay);
  TEST_ASSERT_EQUAL(3, fileCount());
  const auto got = reload();
  TEST_ASSERT_EQUAL(3, got.size());
  TEST_ASSERT_EQUAL_STRING("файл 9", got[0].text.c_str());
  TEST_ASSERT_EQUAL_STRING("файл 10", got[1].text.c_str());
  TEST_ASSERT_EQUAL_STRING("новая", got[2].text.c_str());
}

void test_nothing_expires_while_clock_is_not_set() {
  LogArchive a = opened();
  a.append({{kNow, 1, "запись"}}, kNow);
  a.prune(12);  // 1970 год
  TEST_ASSERT_EQUAL(1, reload().size());
  TEST_ASSERT_FALSE(LogArchive::expired(0, kNow));
}

void test_only_old_file_expires_and_writing_goes_on() {
  LogArchive a = opened();
  a.append({{kNow, 1, "старая"}}, kNow);
  a.prune(kNow + 40 * kDay);
  TEST_ASSERT_EQUAL(0, fileCount());
  TEST_ASSERT_TRUE(a.append({{kNow + 40 * kDay, 1, "новая"}}, kNow + 40 * kDay));
  TEST_ASSERT_EQUAL(1, reload().size());
}

void test_size_is_limited_and_newest_is_kept() {
  const std::string text(150, 'x');
  for (int i = 0; i < 400; i++) {  // ~650 КБ
    LogArchive a = opened();       // каждый раз — как после перезапуска
    a.append(std::vector<LogRecord>(10, {0, static_cast<uint32_t>(i), text}), 0);
    a.prune(0);
  }
  TEST_ASSERT_EQUAL(LogArchive::kMaxFiles, fileCount());
  const auto got = reload();
  TEST_ASSERT_EQUAL_UINT32(399, got.back().ms);
  TEST_ASSERT_LESS_THAN(LogArchive::kMaxFiles * (LogArchive::kFileBytes + 2000) / 150, got.size());
}

void test_wipe_removes_everything() {
  LogArchive a = opened();
  a.append({{kNow, 1, "a"}}, kNow);
  a.append({{kNow + 8 * kDay, 1, "b"}}, kNow + 8 * kDay);
  TEST_ASSERT_EQUAL(2, fileCount());
  TEST_ASSERT_TRUE(a.wipe());
  TEST_ASSERT_EQUAL(0, fileCount());
  a.append({{kNow, 1, "после очистки"}}, kNow);
  TEST_ASSERT_EQUAL(1, reload().size());
}

// Файл, который не удалился, не теряется из виду: следующая очистка удаляет и его.
void test_failed_wipe_keeps_files_for_next_try() {
  LogArchive a = opened();
  a.append({{kNow, 1, "a"}}, kNow);
  a.append({{kNow + 8 * kDay, 1, "b"}}, kNow + 8 * kDay);
  std::filesystem::permissions(dir, std::filesystem::perms::owner_write,
                               std::filesystem::perm_options::remove);
  const bool wiped = a.wipe();
  std::filesystem::permissions(dir, std::filesystem::perms::owner_write,
                               std::filesystem::perm_options::add);
  TEST_ASSERT_FALSE(wiped);
  TEST_ASSERT_EQUAL(2, fileCount());
  TEST_ASSERT_TRUE(a.wipe());
  TEST_ASSERT_EQUAL(0, fileCount());
}

void test_broken_line_is_skipped() {
  opened().append({{kNow, 1, "a"}}, kNow);
  FILE* f = fopen((dir + "/log-1.txt").c_str(), "a");
  fputs("мусор\n\n5\n", f);
  fclose(f);
  opened().append({{kNow, 2, "b"}}, kNow);
  const auto got = reload();
  TEST_ASSERT_EQUAL(2, got.size());
  TEST_ASSERT_EQUAL_STRING("b", got[1].text.c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_records_survive_reload_in_order);
  RUN_TEST(test_files_older_than_30_days_are_removed);
  RUN_TEST(test_files_are_ordered_by_number);
  RUN_TEST(test_nothing_expires_while_clock_is_not_set);
  RUN_TEST(test_only_old_file_expires_and_writing_goes_on);
  RUN_TEST(test_size_is_limited_and_newest_is_kept);
  RUN_TEST(test_wipe_removes_everything);
  RUN_TEST(test_failed_wipe_keeps_files_for_next_try);
  RUN_TEST(test_broken_line_is_skipped);
  return UNITY_END();
}
