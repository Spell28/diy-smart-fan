// Память моста об устройствах (src/bridge/devices.cpp) на заглушках Arduino, без платы:
// pio test -e native. Bluetooth здесь нет — его проверяют на железе.

#include <unity.h>

#include "../../src/bridge/devices.cpp"

using bridge::Kind;
using bridge::devices::Advert;
namespace devices = bridge::devices;

namespace {

const Advert kTrainer{"Think X222-1234", "aa:aa:aa:aa:aa:01", true};
const Advert kHr{"HRM-Pro:123", "bb:bb:bb:bb:bb:01", true};

// Состояние devices.cpp живёт между тестами, поэтому у каждого теста свои адреса и время.
uint32_t testClock = 1000000;
void tick(uint32_t ms) { fakeNow = testClock += ms; }

void see(Kind kind, const Advert& device, int rssi = -60) {
  tick(1);
  devices::onSeen(kind, device, rssi);
}

void choose(Kind kind, const Advert& device) {
  see(kind, device);
  Advert chosen;
  TEST_ASSERT_TRUE(devices::select(kind, device.address, chosen));
}

}  // namespace

void setUp() {
  devices::forget(Kind::Trainer);
  devices::forget(Kind::Hr);
  devices::forgiveFailures();
  logging::events.text.clear();
}
void tearDown() {}

void test_nothing_selected_connects_nowhere() {
  fakeFlash.clear();
  devices::begin();
  TEST_ASSERT_NOT_EQUAL(std::string::npos, logging::events.text.find("Свой станок не выбран"));
  see(Kind::Trainer, kTrainer);
  see(Kind::Hr, kHr);
  TEST_ASSERT_FALSE(devices::hasOwn(Kind::Trainer));
  TEST_ASSERT_FALSE(devices::hasOwn(Kind::Hr));
  TEST_ASSERT_FALSE(devices::canConnect(Kind::Trainer, kTrainer));
  TEST_ASSERT_FALSE(devices::canConnect(Kind::Hr, kHr));
}

void test_select_only_seen_of_same_kind() {
  const Advert unseen{"Think X222-0000", "aa:aa:aa:aa:aa:99", true};
  Advert chosen;
  TEST_ASSERT_FALSE(devices::select(Kind::Trainer, unseen.address, chosen));
  see(Kind::Trainer, kTrainer);
  TEST_ASSERT_FALSE(devices::select(Kind::Hr, kTrainer.address, chosen));  // не того вида
  TEST_ASSERT_FALSE(devices::hasOwn(Kind::Hr));

  TEST_ASSERT_TRUE(devices::select(Kind::Trainer, kTrainer.address, chosen));
  TEST_ASSERT_EQUAL_STRING(kTrainer.name.c_str(), chosen.name.c_str());
  TEST_ASSERT_TRUE(devices::canConnect(Kind::Trainer, kTrainer));
  TEST_ASSERT_FALSE(devices::canConnect(Kind::Hr, kTrainer));
  const Advert other{"Think X222-5678", "aa:aa:aa:aa:aa:02", true};
  TEST_ASSERT_FALSE(devices::canConnect(Kind::Trainer, other));
}

void test_selection_survives_restart() {
  choose(Kind::Trainer, kTrainer);
  TEST_ASSERT_EQUAL_STRING(kTrainer.address.c_str(), fakeFlash["trainer"].c_str());
  devices::begin();  // как после перезапуска: читает из «флеша»
  TEST_ASSERT_TRUE(devices::isOwn(Kind::Trainer, kTrainer));
}

void test_own_retries_quickly() {
  choose(Kind::Trainer, kTrainer);
  const std::string& address = kTrainer.address;
  devices::onFailed(address);
  TEST_ASSERT_TRUE(devices::failedBefore(address));
  TEST_ASSERT_TRUE(devices::canConnect(Kind::Trainer, kTrainer));  // первый повтор — сразу

  const uint32_t pauses[] = {2000, 5000, 10000, 10000, 10000};  // дальше не больше 10 с
  for (uint32_t pause : pauses) {
    devices::onFailed(address);
    tick(pause - 1);
    TEST_ASSERT_FALSE(devices::canConnect(Kind::Trainer, kTrainer));
    tick(1);
    TEST_ASSERT_TRUE(devices::canConnect(Kind::Trainer, kTrainer));
  }

  devices::onFailed(address);
  devices::forgiveFailures();  // «Искать», «Выбрать», «Переподключить»
  TEST_ASSERT_TRUE(devices::canConnect(Kind::Trainer, kTrainer));
  TEST_ASSERT_FALSE(devices::failedBefore(address));
}

void test_link_clears_failures() {
  choose(Kind::Trainer, kTrainer);
  devices::onFailed(kTrainer.address);
  devices::onFailed(kTrainer.address);
  devices::onLinked(Kind::Trainer, kTrainer, "20251201");
  TEST_ASSERT_FALSE(devices::failedBefore(kTrainer.address));
  TEST_ASSERT_TRUE(devices::canConnect(Kind::Trainer, kTrainer));
}

void test_retry_pause_survives_millis_overflow() {
  choose(Kind::Trainer, kTrainer);
  fakeNow = 0xFFFFFF00u;  // millis() переполняется через 49 дней
  devices::onFailed(kTrainer.address);
  devices::onFailed(kTrainer.address);  // пауза 2 с
  fakeNow = 0x100;                      // прошло 512 мс
  TEST_ASSERT_FALSE(devices::canConnect(Kind::Trainer, kTrainer));
  fakeNow = 0xFFFFFF00u + 2000;
  TEST_ASSERT_TRUE(devices::canConnect(Kind::Trainer, kTrainer));
  devices::forgiveFailures();
}

void test_forget_erases_and_blocks() {
  choose(Kind::Trainer, kTrainer);
  choose(Kind::Hr, kHr);
  logging::events.text.clear();
  devices::forget(Kind::Trainer);
  TEST_ASSERT_FALSE(devices::hasOwn(Kind::Trainer));
  TEST_ASSERT_FALSE(devices::canConnect(Kind::Trainer, kTrainer));
  TEST_ASSERT_FALSE(devices::isOwn(Kind::Trainer, kTrainer));
  TEST_ASSERT_EQUAL(0, fakeFlash.count("trainer"));
  TEST_ASSERT_EQUAL(0, fakeFlash.count("trainerName"));
  TEST_ASSERT_EQUAL(0, fakeFlash.count("trainerRandom"));
  TEST_ASSERT_EQUAL_STRING(
      "Станок забыт и отключён. Чтобы снова подключаться, выберите его в пульте\n",
      logging::events.text.c_str());
  TEST_ASSERT_TRUE(devices::isOwn(Kind::Hr, kHr));  // пульсометр не тронут

  devices::begin();  // и после перезапуска не вернётся
  TEST_ASSERT_FALSE(devices::hasOwn(Kind::Trainer));
}

// Случайный адрес свой станок может сменить: узнаём его по полному имени.
void test_random_address_followed_by_full_name() {
  const Advert own{"Think X222-1234", "c1:00:00:00:00:01", false};
  choose(Kind::Trainer, own);
  TEST_ASSERT_EQUAL_STRING("1", fakeFlash["trainerRandom"].c_str());

  const Advert moved{own.name, "c1:00:00:00:00:02", false};
  TEST_ASSERT_TRUE(devices::canConnect(Kind::Trainer, moved));

  // Чужие: другой номер, имя длиннее (общий префикс), без имени, с публичным адресом.
  TEST_ASSERT_FALSE(devices::isOwn(Kind::Trainer, {"Think X222-9999", "c1:00:00:00:00:03", false}));
  TEST_ASSERT_FALSE(
      devices::isOwn(Kind::Trainer, {"Think X222-12345", "c1:00:00:00:00:04", false}));
  TEST_ASSERT_FALSE(devices::isOwn(Kind::Trainer, {"Think X222-123", "c1:00:00:00:00:05", false}));
  TEST_ASSERT_FALSE(devices::isOwn(Kind::Trainer, {"", "c1:00:00:00:00:06", false}));
  TEST_ASSERT_FALSE(devices::isOwn(Kind::Trainer, {own.name, "c1:00:00:00:00:07", true}));
  TEST_ASSERT_FALSE(devices::isOwn(Kind::Hr, moved));

  // Подключились по новому адресу — он запоминается.
  TEST_ASSERT_EQUAL_STRING(own.address.c_str(),
                           devices::onLinked(Kind::Trainer, moved, "20251201").c_str());
  TEST_ASSERT_EQUAL_STRING(moved.address.c_str(), fakeFlash["trainer"].c_str());
  TEST_ASSERT_EQUAL_STRING("", devices::onLinked(Kind::Trainer, moved, "20251201").c_str());
  bridge::PeerView view;
  devices::describe(Kind::Trainer, view);
  TEST_ASSERT_EQUAL_STRING(moved.address.c_str(), view.saved.c_str());
}

// Пакет без ответа на скан приходит без имени: запомненное имя не стирается.
void test_nameless_link_keeps_name() {
  const Advert own{"Think X222-5555", "c3:00:00:00:00:01", false};
  choose(Kind::Trainer, own);
  devices::onLinked(Kind::Trainer, {"", own.address, false}, "");
  TEST_ASSERT_EQUAL_STRING(own.name.c_str(), devices::ownName(Kind::Trainer).c_str());
  TEST_ASSERT_EQUAL_STRING(own.name.c_str(), fakeFlash["trainerName"].c_str());
}

// С публичным адресом имя не помогает: такой адрес не меняется, тёзка — чужой.
void test_public_address_matched_by_address_only() {
  choose(Kind::Trainer, kTrainer);
  const Advert namesake{kTrainer.name, "c2:00:00:00:00:01", false};
  TEST_ASSERT_FALSE(devices::isOwn(Kind::Trainer, namesake));
  TEST_ASSERT_EQUAL_STRING("", devices::onLinked(Kind::Trainer, namesake, "").c_str());
  TEST_ASSERT_EQUAL_STRING(kTrainer.address.c_str(), fakeFlash["trainer"].c_str());
}

// Выбранные до 0.17: в памяти только адрес. Имя и вид адреса допишет первое подключение.
void test_old_save_gets_name_on_link() {
  fakeFlash.clear();
  fakeFlash["trainer"] = "c3:00:00:00:00:01";
  devices::begin();
  const Advert own{"Think X222-4321", "c3:00:00:00:00:01", false};
  const Advert moved{own.name, "c3:00:00:00:00:02", false};
  TEST_ASSERT_TRUE(devices::isOwn(Kind::Trainer, own));
  TEST_ASSERT_FALSE(devices::isOwn(Kind::Trainer, moved));  // имени ещё не знаем

  TEST_ASSERT_EQUAL_STRING("", devices::onLinked(Kind::Trainer, own, "").c_str());
  TEST_ASSERT_EQUAL_STRING(own.name.c_str(), fakeFlash["trainerName"].c_str());
  TEST_ASSERT_TRUE(devices::isOwn(Kind::Trainer, moved));
}

void test_nearby_keeps_twelve_strongest_first() {
  see(Kind::Trainer, {"Think X222-7777", "dd:00:00:00:00:99", true}, -40);
  for (int i = 0; i < 12; i++) {
    see(Kind::Hr, {"HR " + std::to_string(i), "dd:00:00:00:00:" + std::to_string(10 + i), true},
        -90 + i);
  }
  auto list = devices::nearby();
  TEST_ASSERT_EQUAL(12, list.size());
  for (size_t i = 1; i < list.size(); i++) TEST_ASSERT_TRUE(list[i - 1].rssi >= list[i].rssi);
  TEST_ASSERT_EQUAL_STRING("dd:00:00:00:00:21", list.front().address.c_str());  // -79 дБм
  for (const auto& found : list) {
    // Самый давний вытеснен, хоть и самый сильный, — и выбрать его, пока не увидим снова, нельзя.
    TEST_ASSERT_NOT_EQUAL(0, found.address.compare("dd:00:00:00:00:99"));
  }
  Advert chosen;
  TEST_ASSERT_FALSE(devices::select(Kind::Trainer, "dd:00:00:00:00:99", chosen));
}

void test_nearby_keeps_name_from_earlier_packet() {
  see(Kind::Hr, {"Polar H10", "ee:00:00:00:00:01", true});
  see(Kind::Hr, {"", "ee:00:00:00:00:01", true}, -50);  // пакет без имени
  for (const auto& found : devices::nearby()) {
    if (found.address == "ee:00:00:00:00:01") {
      TEST_ASSERT_EQUAL_STRING("Polar H10", found.name.c_str());
      TEST_ASSERT_EQUAL(-50, found.rssi);
      return;
    }
  }
  TEST_FAIL_MESSAGE("пульсометра нет в списке");
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_nothing_selected_connects_nowhere);
  RUN_TEST(test_select_only_seen_of_same_kind);
  RUN_TEST(test_selection_survives_restart);
  RUN_TEST(test_own_retries_quickly);
  RUN_TEST(test_link_clears_failures);
  RUN_TEST(test_retry_pause_survives_millis_overflow);
  RUN_TEST(test_forget_erases_and_blocks);
  RUN_TEST(test_random_address_followed_by_full_name);
  RUN_TEST(test_nameless_link_keeps_name);
  RUN_TEST(test_public_address_matched_by_address_only);
  RUN_TEST(test_old_save_gets_name_on_link);
  RUN_TEST(test_nearby_keeps_twelve_strongest_first);
  RUN_TEST(test_nearby_keeps_name_from_earlier_packet);
  return UNITY_END();
}
