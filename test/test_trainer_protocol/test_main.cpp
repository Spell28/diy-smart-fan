// Разбор данных датчиков на реальных байтах и память команд:  pio test -e native

#include <CommandReplay.h>
#include <TrainerProtocol.h>
#include <unity.h>

#include <initializer_list>
#include <vector>

using protocol::CommandChannel;
using protocol::CommandReplay;
using protocol::IndoorBike;

void setUp() {}
void tearDown() {}

template <size_t Size>
IndoorBike parseBike(const uint8_t (&packet)[Size]) {
  IndoorBike bike;
  TEST_ASSERT_TRUE(protocol::parseIndoorBike(packet, Size, bike));
  return bike;
}

// Записано с ThinkRider X2 Max 27.11.2026: флаги 0x0044 — скорость, каденс, мощность.
void test_indoor_bike_thinkrider() {
  const uint8_t packet[] = {0x44, 0x00, 0x30, 0x09, 0xAA, 0x00, 0x73, 0x00};
  IndoorBike b = parseBike(packet);
  TEST_ASSERT_TRUE(b.hasSpeed && b.hasCadence && b.hasPower);
  TEST_ASSERT_EQUAL_FLOAT(23.52f, b.speedKmh);
  TEST_ASSERT_EQUAL_FLOAT(85.0f, b.cadenceRpm);
  TEST_ASSERT_EQUAL(115, b.powerW);
}

// Все необязательные поля до мощности: средняя скорость, средний каденс, дистанция, сопротивление.
void test_indoor_bike_skips_optional_fields() {
  const uint8_t packet[] = {0x7E, 0x00,        // флаги: биты 1–6, бит 0 = 0
                            0x10, 0x27,        // скорость 100,00 км/ч
                            0x00, 0x00,        // средняя скорость
                            0xB4, 0x00,        // каденс 90
                            0x00, 0x00,        // средний каденс
                            0x01, 0x02, 0x03,  // дистанция
                            0x05, 0x00,        // сопротивление
                            0x2C, 0x01};       // мощность 300
  IndoorBike b = parseBike(packet);
  TEST_ASSERT_EQUAL_FLOAT(100.0f, b.speedKmh);
  TEST_ASSERT_EQUAL_FLOAT(90.0f, b.cadenceRpm);
  TEST_ASSERT_EQUAL(300, b.powerW);
}

void test_indoor_bike_no_speed_when_more_data() {
  const uint8_t packet[] = {0x41, 0x00, 0xC8, 0x00};  // бит 0 = 1: скорости нет, мощность 200
  IndoorBike b = parseBike(packet);
  TEST_ASSERT_FALSE(b.hasSpeed);
  TEST_ASSERT_TRUE(b.hasPower);
  TEST_ASSERT_EQUAL(200, b.powerW);
}

void test_indoor_bike_truncated() {
  const uint8_t packet[] = {0x44, 0x00, 0x30};  // флаги обещают поля, а байтов нет
  IndoorBike b = parseBike(packet);
  TEST_ASSERT_FALSE(b.hasSpeed || b.hasCadence || b.hasPower);
  TEST_ASSERT_FALSE(protocol::parseIndoorBike(packet, 1, b));
}

void test_heart_rate() {
  const uint8_t narrow[] = {0x00, 76};
  const uint8_t wide[] = {0x01, 0x4C, 0x00};
  const uint8_t noContact[] = {0x00, 0};
  const uint8_t shortWide[] = {0x01, 0x4C};
  TEST_ASSERT_EQUAL(76, protocol::parseHeartRate(narrow, sizeof(narrow)));
  TEST_ASSERT_EQUAL(76, protocol::parseHeartRate(wide, sizeof(wide)));
  TEST_ASSERT_EQUAL(0, protocol::parseHeartRate(noContact, sizeof(noContact)));
  TEST_ASSERT_EQUAL(-1, protocol::parseHeartRate(shortWide, sizeof(shortWide)));
  TEST_ASSERT_EQUAL(-1, protocol::parseHeartRate(narrow, 1));
}

void test_negative_power() {
  const uint8_t packet[] = {0x41, 0x00, 0xF6, 0xFF};  // мощность −10 Вт (int16)
  IndoorBike b = parseBike(packet);
  TEST_ASSERT_EQUAL(-10, b.powerW);
}

void test_cadence_and_power_without_speed() {
  const uint8_t packet[] = {0x45, 0x00, 0xB4, 0x00, 0xFA, 0x00};  // каденс 90, мощность 250
  IndoorBike b = parseBike(packet);
  TEST_ASSERT_FALSE(b.hasSpeed);
  TEST_ASSERT_EQUAL_FLOAT(90.0f, b.cadenceRpm);
  TEST_ASSERT_EQUAL(250, b.powerW);
}

void test_field_cut_in_the_middle() {
  const uint8_t packet[] = {0x44, 0x00, 0x30, 0x09, 0xAA, 0x00, 0x73};  // мощность без 2-го байта
  IndoorBike b = parseBike(packet);
  TEST_ASSERT_TRUE(b.hasSpeed && b.hasCadence);
  TEST_ASSERT_FALSE(b.hasPower);
}

void test_heart_rate_above_255() {
  const uint8_t wide[] = {0x01, 0x2C, 0x01};  // 300 — проверяет порядок байт
  TEST_ASSERT_EQUAL(300, protocol::parseHeartRate(wide, sizeof(wide)));
}

// Данные прошлого пакета не остаются.
void test_indoor_bike_resets_previous_sample() {
  const uint8_t full[] = {0x44, 0x00, 0x30, 0x09, 0xAA, 0x00, 0x73, 0x00};
  const uint8_t empty[] = {0x01, 0x00};
  IndoorBike b;
  TEST_ASSERT_TRUE(protocol::parseIndoorBike(full, sizeof(full), b));
  TEST_ASSERT_TRUE(protocol::parseIndoorBike(empty, sizeof(empty), b));
  TEST_ASSERT_FALSE(b.hasSpeed);
  TEST_ASSERT_FALSE(b.hasCadence);
  TEST_ASSERT_FALSE(b.hasPower);
}

void test_indoor_bike_no_power_without_flag() {
  const uint8_t packet[] = {0x04, 0x00, 0x30, 0x09, 0xAA, 0x00, 0x73, 0x00};  // байты лишние
  IndoorBike b = parseBike(packet);
  TEST_ASSERT_FALSE(b.hasPower);
}

void test_indoor_bike_power_cut_after_distance() {
  const uint8_t packet[] = {0x51, 0x00, 1, 2, 3, 0x2C};  // дистанция и полмощности
  IndoorBike b = parseBike(packet);
  TEST_ASSERT_FALSE(b.hasPower);
}

// Биты 1–2: «контакт есть» и «датчик умеет сообщать о контакте».
void test_heart_rate_sensor_contact() {
  const uint8_t contact[] = {0x16, 72, 0x41, 0x03};
  const uint8_t wideContact[] = {0x17, 0x48, 0x00, 0x58, 0x03};
  const uint8_t noContact[] = {0x14, 72};
  TEST_ASSERT_EQUAL(72, protocol::parseHeartRate(contact, sizeof(contact)));
  TEST_ASSERT_EQUAL(72, protocol::parseHeartRate(wideContact, sizeof(wideContact)));
  TEST_ASSERT_EQUAL(0, protocol::parseHeartRate(noContact, sizeof(noContact)));
}

// ---------- Повтор команд станку ----------

void ftms(CommandReplay& r, std::initializer_list<uint8_t> d) {
  r.remember(CommandChannel::Ftms, d.begin(), d.size());
}

void fecPage(CommandReplay& r, uint8_t page) {
  const uint8_t d[] = {0xA4, 0x09, 0x4F, 0x05, page, 0xFF, 0xFF,
                       0xFF, 0xFF, 0xFF, 0x20, 0x4E, 0x00};
  r.remember(CommandChannel::Fec, d, sizeof(d));
}

void expectCommand(const protocol::SavedCommand& c, std::initializer_list<uint8_t> d) {
  TEST_ASSERT_TRUE(c.channel == CommandChannel::Ftms);
  TEST_ASSERT_EQUAL(d.size(), c.len);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(d.begin(), c.data, d.size());
}

// Порядок — как в tools/ble/dumps/trainer_erg_20261127_185107.jsonl, даже если пришло иначе.
void test_replay_order() {
  CommandReplay r;
  TEST_ASSERT_EQUAL(0, r.commands().size());
  ftms(r, {0x05, 0x96, 0x00});
  ftms(r, {0x07});
  ftms(r, {0x00});
  ftms(r, {0x05, 0xC8, 0x00});  // новая цель вместо прежней
  const auto c = r.commands();
  TEST_ASSERT_EQUAL(3, c.size());
  expectCommand(c[0], {0x00});
  expectCommand(c[1], {0x07});
  expectCommand(c[2], {0x05, 0xC8, 0x00});
}

void test_replay_clear() {
  CommandReplay r;
  ftms(r, {0x00});
  ftms(r, {0x07});
  fecPage(r, 0x33);
  r.clear();
  TEST_ASSERT_EQUAL(0, r.commands().size());
}

void test_replay_stop_keeps_target() {
  CommandReplay r;
  ftms(r, {0x07});
  ftms(r, {0x05, 0x96, 0x00});
  ftms(r, {0x08, 0x02});  // пауза
  const auto c = r.commands();
  TEST_ASSERT_EQUAL(1, c.size());
  expectCommand(c[0], {0x05, 0x96, 0x00});
}

void test_replay_reset_clears_ftms_only() {
  CommandReplay r;
  ftms(r, {0x00});
  ftms(r, {0x07});
  ftms(r, {0x11, 0, 0, 0x64, 0, 0x28, 0x33});
  ftms(r, {0x01});
  TEST_ASSERT_EQUAL(0, r.commands().size());

  ftms(r, {0x00});
  fecPage(r, 0x31);
  ftms(r, {0x01});
  const auto c = r.commands();
  TEST_ASSERT_EQUAL(1, c.size());
  TEST_ASSERT_TRUE(c[0].channel == CommandChannel::Fec);
}

// Действует последняя цель, по какому бы каналу она ни пришла.
void test_replay_last_target_wins() {
  CommandReplay r;
  ftms(r, {0x05, 0x96, 0x00});
  fecPage(r, 0x33);
  auto c = r.commands();
  TEST_ASSERT_EQUAL(1, c.size());
  TEST_ASSERT_TRUE(c[0].channel == CommandChannel::Fec);
  TEST_ASSERT_EQUAL(13, c[0].len);
  TEST_ASSERT_EQUAL_HEX8(0x33, c[0].data[4]);

  ftms(r, {0x04, 0x0A});
  c = r.commands();
  TEST_ASSERT_EQUAL(1, c.size());
  expectCommand(c[0], {0x04, 0x0A});
}

void test_replay_ignores_other_commands() {
  CommandReplay r;
  ftms(r, {0x05, 0x96, 0x00});
  fecPage(r, 0x46);  // запрос страницы — не цель, прежнюю не вытесняет
  const uint8_t shortFec[] = {0xA4, 0x09, 0x4F, 0x05};
  r.remember(CommandChannel::Fec, shortFec, sizeof(shortFec));
  const std::vector<uint8_t> tooLong(protocol::kMaxCommandLen + 1, 0x05);
  r.remember(CommandChannel::Ftms, tooLong.data(), tooLong.size());
  r.remember(CommandChannel::Ftms, nullptr, 0);
  const auto c = r.commands();
  TEST_ASSERT_EQUAL(1, c.size());
  expectCommand(c[0], {0x05, 0x96, 0x00});
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_indoor_bike_thinkrider);
  RUN_TEST(test_indoor_bike_skips_optional_fields);
  RUN_TEST(test_indoor_bike_no_speed_when_more_data);
  RUN_TEST(test_indoor_bike_truncated);
  RUN_TEST(test_heart_rate);
  RUN_TEST(test_negative_power);
  RUN_TEST(test_cadence_and_power_without_speed);
  RUN_TEST(test_field_cut_in_the_middle);
  RUN_TEST(test_heart_rate_above_255);
  RUN_TEST(test_indoor_bike_resets_previous_sample);
  RUN_TEST(test_indoor_bike_no_power_without_flag);
  RUN_TEST(test_indoor_bike_power_cut_after_distance);
  RUN_TEST(test_heart_rate_sensor_contact);
  RUN_TEST(test_replay_order);
  RUN_TEST(test_replay_clear);
  RUN_TEST(test_replay_stop_keeps_target);
  RUN_TEST(test_replay_reset_clears_ftms_only);
  RUN_TEST(test_replay_last_target_wins);
  RUN_TEST(test_replay_ignores_other_commands);
  return UNITY_END();
}
