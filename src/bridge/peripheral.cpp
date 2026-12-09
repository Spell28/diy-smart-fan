#include "peripheral.h"

#include <Arduino.h>
#include <CommandReplay.h>
#include <NimBLEDevice.h>
#include <Opcodes.h>
#include <esp_task_wdt.h>
#include <freertos/queue.h>

#include <array>
#include <atomic>
#include <cassert>
#include <cstring>

#include "central.h"
#include "config.h"
#include "live_data.h"
#include "system/counters.h"
#include "system/logging.h"

namespace bridge::peripheral {
namespace {

using Property = NIMBLE_PROPERTY;
constexpr uint16_t kNoConn = BLE_HS_CONN_HANDLE_NONE;
constexpr uint32_t kAdvertisingCheckMs = 2000;

NimBLEServer* server = nullptr;
NimBLECharacteristic* channel[kFeedCount] = {};  // характеристика телефона по каналу

// Кто из телефонов подписан на канал: бит на номер соединения (их не больше ~6).
// Вид подписки не храним: у каждого канала он один (notify или indicate), другой
// NimBLE телефону не даст включить.
std::atomic<uint32_t> subscribers[kFeedCount] = {};
constexpr uint16_t kConnectionBits = 32;

// 0 — номер соединения в маску не помещается.
uint32_t connectionBit(uint16_t conn) { return conn < kConnectionBits ? 1u << conn : 0; }

bool subscribed(Feed feed, uint16_t conn) {
  return (subscribers[feedIndex(feed)].load() & connectionBit(conn)) != 0;
}

// Неизменные характеристики — значения копируются со станка.
struct StaticValue {
  NimBLECharacteristic* characteristic;
  const std::string TrainerInfo::* field;
};
constexpr int kMaxStaticValues = 10;
std::array<StaticValue, kMaxStaticValues> staticValues;
int staticCount = 0;

std::atomic<int> phones{0};
// Растёт, когда уходит последний телефон. Номер в каждой команде отличает команды
// ушедшего телефона, ещё лежащие в очереди, от команд того, кто подключился следом.
std::atomic<uint32_t> phoneSession{0};

void printHex(const char* label, const char* channelName, const uint8_t* data, size_t len) {
  if (!logging::verbose) return;  // команды идут каждые 2 с всю тренировку
  logging::temporary.printf("  %s %s:", label, channelName);
  for (size_t i = 0; i < len; i++) logging::temporary.printf(" %02X", data[i]);
  logging::temporary.println();
}

const char* feedName(Feed feed) {
  switch (feed) {
    case Feed::FtmsControl: return "2AD9";
    case Feed::CpControl: return "2A66";
    case Feed::FecWrite: return "FE-C";
    case Feed::Tr0A: return "FD0A";
    case Feed::Tr1A: return "FD1A";
    case Feed::Tr09: return "FD09";
    case Feed::Tr19: return "FD19";
    default: return "?";
  }
}

// ---------- Ответы Control Point ---------------------------------------------------
// FTMS и Cycling Power: на каждую команду — один ответ (indication), и только тому
// телефону, который её прислал и подписан на ответы.

// Ждём ответа станка на команду (на каждый Control Point — одна команда за раз).
struct Pending {
  std::atomic<bool> waiting{false};
  std::atomic<uint8_t> opcode{0};         // на какую команду ждём ответ
  std::atomic<uint16_t> writer{kNoConn};  // кому переслать; kNoConn — никому (наш повтор)
};
Pending pending[kFeedCount];

void indicateTo(Feed feed, const uint8_t* data, size_t len, uint16_t conn) {
  if (conn == kNoConn || !subscribed(feed, conn)) return;  // некому или не подписан
  channel[feedIndex(feed)]->indicate(data, len, conn);
}

// Станок не принял команду — отвечаем телефону сами: «операция не удалась» (0x04).
void replyError(Feed target, uint8_t opcode, uint16_t conn) {
  if (!isControlPoint(target)) return;  // FE-C и 0xFD00 ответа не предусматривают
  const uint8_t response =
      target == Feed::FtmsControl ? protocol::ftms::kResponse : protocol::cyclingPower::kResponse;
  const uint8_t reply[] = {response, opcode, protocol::kOperationFailed};
  indicateTo(target, reply, sizeof(reply), conn);
  // В постоянный журнал — один раз, пока станок не подключится заново: приложение может слать
  // команды каждую секунду и вытеснило бы из него всё остальное.
  static std::atomic<uint32_t> reportedSession{UINT32_MAX};
  const uint32_t currentSession = central::trainerSession();
  logging::Sink& log = reportedSession.exchange(currentSession) == currentSession
                           ? logging::temporary
                           : logging::events;
  log.printf("  станок не принял команду 0x%02X — телефону ошибка\n", opcode);
}

// ---------- Команды телефона → станок ----------------------------------------------
// Запись в станок блокирует, а ни колбэк NimBLE, ни loop() (реле, пульт) ждать не
// должны. Поэтому команды идут через очередь в отдельную задачу.

struct Command {
  Feed target;
  uint8_t len;
  uint16_t conn;
  uint32_t phoneSession;
  uint8_t data[protocol::kMaxCommandLen];
};
QueueHandle_t commands = nullptr;

// Память команд для повтора станку. Трогает её только задача команд.
protocol::CommandReplay replay;
uint32_t replaySession = 0;  // чьи команды в памяти (phoneSession)

// Телефон ушёл — его ERG и уклон больше не повторяем: иначе станок, включённый
// назавтра без телефона, получил бы вчерашнюю нагрузку.
void forgetIfPhoneLeft() {
  uint32_t currentSession = phoneSession;
  if (currentSession == replaySession) return;
  replaySession = currentSession;
  replay.clear();
}

void remember(const Command& command) {
  if (command.target == Feed::FtmsControl) {
    replay.remember(protocol::CommandChannel::Ftms, command.data, command.len);
  } else if (command.target == Feed::FecWrite) {
    replay.remember(protocol::CommandChannel::Fec, command.data, command.len);
  }
}

// Одна незавершённая команда на Control Point: ждём ответ станка или тайм-аут.
void waitForReply(Feed feed) {
  Pending& request = pending[feedIndex(feed)];
  uint32_t started = millis();
  while (request.waiting && millis() - started < cfg::kControlReplyTimeoutMs) {
    esp_task_wdt_reset();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
  request.waiting = false;
}

void send(const Command& command, bool fromPhone) {
  if (isControlPoint(command.target)) waitForReply(command.target);
  if (fromPhone) printHex("телефон → станок", feedName(command.target), command.data, command.len);

  Pending& request = pending[feedIndex(command.target)];
  if (isControlPoint(command.target)) {
    request.opcode = command.data[0];
    request.writer = command.conn;
    request.waiting = true;  // последним: forward() читает остальные поля только после него
  }
  esp_task_wdt_reset();
  switch (central::write(command.target, command.data, command.len)) {
    case central::WriteResult::Ok: return;
    case central::WriteResult::NoChannel:
    case central::WriteResult::Rejected:  // станок команду точно не выполнил
      request.waiting = false;
      // Адрес — из writer: за время записи телефон мог уйти, а его номер — достаться другому.
      if (fromPhone) replyError(command.target, command.data[0], request.writer);
      return;
    case central::WriteResult::Timeout:  // выполнил ли — неизвестно, второй ответ не шлём
      request.waiting = false;
      logging::events.println("  станок не ответил на запись");
      return;
  }
}

void replayAfterReconnect() {
  const auto saved = replay.commands();
  for (const protocol::SavedCommand& savedCommand : saved) {
    const bool isFtms = savedCommand.channel == protocol::CommandChannel::Ftms;
    Command command{
        isFtms ? Feed::FtmsControl : Feed::FecWrite, savedCommand.len, kNoConn, replaySession, {}};
    memcpy(command.data, savedCommand.data, savedCommand.len);
    send(command, /*fromPhone=*/false);
  }
  if (!saved.empty()) {
    logging::events.printf("Станок вернулся — повторил ему последние команды (%u)\n",
                           static_cast<unsigned>(saved.size()));
  }
}

void commandTask(void*) {
  esp_task_wdt_add(nullptr);
  uint32_t replayedSession = 0;
  for (;;) {
    esp_task_wdt_reset();
    uint32_t trainerSession = central::trainerSession();
    forgetIfPhoneLeft();
    if (trainerSession != replayedSession && central::trainerConnected()) {
      replayedSession = trainerSession;
      replayAfterReconnect();
    }
    Command command;
    if (xQueueReceive(commands, &command, pdMS_TO_TICKS(200)) != pdTRUE) continue;
    forgetIfPhoneLeft();  // телефон мог смениться, пока ждали очередь
    if (command.phoneSession == replaySession) {
      remember(command);
    } else {
      command.conn = kNoConn;  // телефон ушёл: прощальный Stop станку нужен, а отвечать некому
    }
    send(command, /*fromPhone=*/true);
  }
}

// ---------- Колбэки ------------------------------------------------------------

class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer*, NimBLEConnInfo& info) override {
    phones++;
    logging::events.printf("Телефон подключился: %s\n", info.getAddress().toString().c_str());
  }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo& info, int reason) override {
    if (phones > 0) phones--;
    if (phones == 0) phoneSession++;  // задача команд забудет, что он задавал станку
    for (Pending& request : pending) {
      uint16_t gone = info.getConnHandle();
      request.writer.compare_exchange_strong(gone, kNoConn);
    }
    const uint32_t bit = connectionBit(info.getConnHandle());
    // cppcheck-suppress useStlAlgorithm ; атомарное &= — алгоритм тут не нужен
    for (auto& mask : subscribers) mask &= ~bit;
    counters::onPhoneDisconnected();
    logging::events.printf("Телефон отключился (причина 0x%X), снова реклама\n", reason);
  }
};

class ChannelCallbacks : public NimBLECharacteristicCallbacks {
 public:
  explicit ChannelCallbacks(Feed feed) : feed_(feed) {}

  // Запись телефона — в очередь, станку её отправит задача команд.
  void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& info) override {
    NimBLEAttValue value = characteristic->getValue();
    if (value.size() == 0) return;
    Command command{
        feed_, static_cast<uint8_t>(value.size()), info.getConnHandle(), phoneSession, {}};
    bool fits = value.size() <= sizeof(command.data);
    if (fits) memcpy(command.data, value.data(), value.size());
    if (!fits || xQueueSend(commands, &command, 0) != pdTRUE) {
      // Команда слишком длинная или очередь полна.
      replyError(feed_, value.data()[0], info.getConnHandle());
    }
  }

  void onSubscribe(NimBLECharacteristic* characteristic, NimBLEConnInfo& info,
                   uint16_t subscription) override {
    const uint32_t bit = connectionBit(info.getConnHandle());
    if (subscription) {
      subscribers[feedIndex(feed_)] |= bit;
    } else {
      subscribers[feedIndex(feed_)] &= ~bit;
    }
    logging::temporary.printf("  телефон %s %s\n", subscription ? "подписался на" : "отписался от",
                              characteristic->getUUID().toString().c_str());
  }

 private:
  Feed feed_;
};

ServerCallbacks serverCallbacks;

// ---------- Таблица сервисов -----------------------------------------------------

NimBLECharacteristic* addChannel(NimBLEService* service, const char* uuid, uint32_t properties,
                                 Feed feed) {
  auto* characteristic = service->createCharacteristic(uuid, properties);
  characteristic->setCallbacks(new ChannelCallbacks(feed));  // живёт всё время работы
  channel[feedIndex(feed)] = characteristic;
  return characteristic;
}

void addStatic(NimBLEService* service, const char* uuid, const std::string TrainerInfo::* field) {
  assert(staticCount < kMaxStaticValues && "увеличьте kMaxStaticValues");
  staticValues[staticCount++] = {service->createCharacteristic(uuid, Property::READ), field};
}

void fillStatic() {
  for (int i = 0; i < staticCount; i++) {
    const std::string& value = trainerInfo.*staticValues[i].field;
    staticValues[i].characteristic->setValue(reinterpret_cast<const uint8_t*>(value.data()),
                                             value.size());
  }
}

// Набор и порядок сервисов — как у самого станка (+ пульс, которого у станка нет).
void createServices() {
  auto* cyclingPower = server->createService(uuid::kCyclingPower);
  addChannel(cyclingPower, uuid::kCpMeasurement, Property::NOTIFY, Feed::CpMeasurement);
  addStatic(cyclingPower, uuid::kCpFeature, &TrainerInfo::cpFeature);
  addStatic(cyclingPower, uuid::kSensorLocation, &TrainerInfo::sensorLocation);
  addChannel(cyclingPower, uuid::kCpControlPoint, Property::WRITE | Property::INDICATE,
             Feed::CpControl);

  auto* fitnessMachine = server->createService(uuid::kFitnessMachine);
  addStatic(fitnessMachine, uuid::kFtmsFeature, &TrainerInfo::ftmsFeature);
  addChannel(fitnessMachine, uuid::kIndoorBikeData, Property::NOTIFY, Feed::IndoorBike);
  addChannel(fitnessMachine, uuid::kFtmsStatus, Property::NOTIFY, Feed::FtmsStatus);
  addChannel(fitnessMachine, uuid::kFtmsControlPoint, Property::WRITE | Property::INDICATE,
             Feed::FtmsControl);
  addStatic(fitnessMachine, uuid::kResistanceRange, &TrainerInfo::resistanceRange);
  addStatic(fitnessMachine, uuid::kPowerRange, &TrainerInfo::powerRange);

  auto* thinkRider = server->createService(uuid::kThinkRider);
  addChannel(thinkRider, uuid::kTr09, Property::NOTIFY, Feed::Tr09);
  addChannel(thinkRider, uuid::kTr0A, Property::WRITE_NR, Feed::Tr0A);
  addChannel(thinkRider, uuid::kTr19, Property::NOTIFY, Feed::Tr19);
  addChannel(thinkRider, uuid::kTr1A, Property::WRITE_NR, Feed::Tr1A);

  auto* tacxFec = server->createService(uuid::kTacxFec);
  addChannel(tacxFec, uuid::kFecData, Property::NOTIFY, Feed::FecData);
  addChannel(tacxFec, uuid::kFecWrite, Property::WRITE | Property::WRITE_NR, Feed::FecWrite);

  auto* deviceInfo = server->createService(uuid::kDeviceInfo);
  addStatic(deviceInfo, uuid::kManufacturer, &TrainerInfo::manufacturer);
  addStatic(deviceInfo, uuid::kModel, &TrainerInfo::model);
  addStatic(deviceInfo, uuid::kHardwareRev, &TrainerInfo::hardwareRev);
  addStatic(deviceInfo, uuid::kFirmwareRev, &TrainerInfo::firmwareRev);
  addStatic(deviceInfo, uuid::kSoftwareRev, &TrainerInfo::softwareRev);

  auto* heartRate = server->createService(uuid::kHeartRate);
  addChannel(heartRate, uuid::kHrMeasurement, Property::NOTIFY, Feed::HeartRate);
  const uint8_t chest = 0x01;
  heartRate->createCharacteristic(uuid::kBodySensorLocation, Property::READ)->setValue(&chest, 1);
}

std::string advertisedName;  // с каким именем задана реклама; только для loop()

// Имя и данные рекламы. false — NimBLE их не принял, надо повторить.
bool setupAdvertising() {
  std::string name = trainerInfo.name.empty() ? cfg::kBleDeviceName : trainerInfo.name;
  NimBLEDevice::setDeviceName(name);

  // Как у станка: 0x1826, 0x1818 и Tacx FE-C. Плюс 0x180D — мы ещё и пульсометр.
  // В 31 байт всё не влезает, поэтому имя и служебные данные FTMS — в ответе на скан.
  NimBLEAdvertisementData advertisement;
  advertisement.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  advertisement.setCompleteServices16({NimBLEUUID(uuid::kFitnessMachine),
                                       NimBLEUUID(uuid::kCyclingPower),
                                       NimBLEUUID(uuid::kHeartRate)});
  advertisement.setCompleteServices(NimBLEUUID(uuid::kTacxFec));

  // Ответ на скан: 31 байт = имя (2 + n) + служебные данные FTMS (7) → имя не длиннее 22.
  constexpr size_t kMaxName = 22;
  NimBLEAdvertisementData scanResponse;
  if (name.size() > kMaxName) {
    scanResponse.setShortName(name.substr(0, kMaxName));
  } else {
    scanResponse.setName(name);
  }
  const uint8_t ftmsData[] = {0x01, 0x20, 0x00};  // как у станка: доступен, Indoor Bike
  scanResponse.setServiceData(NimBLEUUID(uuid::kFitnessMachine), ftmsData, sizeof(ftmsData));

  auto* advertising = NimBLEDevice::getAdvertising();
  advertising->enableScanResponse(true);
  if (!advertising->setAdvertisementData(advertisement) ||
      !advertising->setScanResponseData(scanResponse)) {
    return false;
  }
  advertisedName = trainerInfo.name;
  logging::events.printf("Реклама для телефона: «%s»\n", name.c_str());
  return true;
}

// Рекламу после отключения телефона возвращает NimBLE, но не всегда: если связь
// оборвалась в первые мгновения, об обрыве он не сообщает. Тогда телефон не нашёл бы
// мост до перезагрузки — поэтому проверяем сами.
void keepAdvertising(bool trainerConnected) {
  static bool isConfigured = false;   // данные рекламы заданы
  static bool isSilent = false;       // в прошлую проверку рекламы не было
  static bool failureLogged = false;  // о неудаче уже написали — не забиваем журнал
  static uint32_t lastCheckMs = 0;
  if (!isConfigured && !trainerConnected) return;  // порядок старта: сначала станок
  uint32_t now = millis();
  if (now - lastCheckMs < kAdvertisingCheckMs) return;
  lastCheckMs = now;

  bool isFirstStart = !isConfigured;
  if (isFirstStart) {
    isConfigured = setupAdvertising();
  } else if (trainerConnected && !trainerInfo.name.empty() && trainerInfo.name != advertisedName) {
    // Выбрали другой станок — и телефон должен видеть его имя. Данные рекламы NimBLE меняет
    // на ходу; не принял — повторим через 2 с. Пропавшую рекламу вернёт следующая проверка.
    setupAdvertising();
    return;
  } else {
    // Две проверки подряд: пока телефон подключается, рекламы уже нет, а onConnect ещё не было.
    bool wasSilent = isSilent;
    isSilent = phones == 0 && !NimBLEDevice::getAdvertising()->isAdvertising();
    if (!isSilent || !wasSilent) return;
  }
  bool ok = isConfigured && NimBLEDevice::getAdvertising()->start();
  isSilent = !ok;
  if (ok && !isFirstStart) {
    logging::events.println("Реклама для телефона пропадала — запустил снова");
  }
  if (!ok && !failureLogged) {
    logging::events.println("Реклама для телефона не запустилась, пробую ещё");
  }
  failureLogged = !ok;
}

}  // namespace

void begin() {
  commands = xQueueCreate(cfg::kCommandQueueSize, sizeof(Command));
  server = NimBLEDevice::createServer();
  server->setCallbacks(&serverCallbacks, /*deleteCallbacks=*/false);
  server->advertiseOnDisconnect(true);
  createServices();

  // Регистрируем сразу, до любых подключений: при живом подключении к станку NimBLE
  // таблицу уже не перестроит (assert в ble_svc_gap_init).
  server->start();
  xTaskCreatePinnedToCore(commandTask, "ble_commands", /*стек, байт=*/6144, nullptr,
                          /*приоритет=*/1, nullptr, /*ядро=*/1);
}

void loop() {
  static bool wasConnected = false;
  bool connected = central::trainerConnected();
  if (connected && !wasConnected) fillStatic();  // кэш обновляется при каждом подключении
  wasConnected = connected;
  keepAdvertising(connected);
}

void forward(Feed feed, const uint8_t* data, size_t len) {
  NimBLECharacteristic* characteristic = channel[feedIndex(feed)];
  if (!characteristic) return;
  if (isControlPoint(feed)) {
    // Ответ станка на команду: тому, кто её прислал. Опоздавший ответ на прежнюю команду
    // отсекает opcode, ответ на наш повтор — writer.
    Pending& request = pending[feedIndex(feed)];
    if (!request.waiting || len <= protocol::kResponseOpcodeIndex) return;
    if (data[protocol::kResponseOpcodeIndex] != request.opcode) return;
    uint16_t writer = request.writer;
    if (writer != kNoConn) {
      printHex("станок → телефон", feedName(feed), data, len);
      indicateTo(feed, data, len, writer);
    }
    request.waiting = false;  // последним: после него задача команд готовит следующую команду
    return;
  }
  // Данные — каждому подписанному адресно. Общий notify() без адреса рассылает значение
  // позже: два пакета подряд слились бы в один, а неподписанным ушли бы лишние indication.
  // В саму характеристику не кладём: каналы данных не читаются, только уведомляют.
  if (len == 0) return;
  const uint32_t mask = subscribers[feedIndex(feed)];
  for (uint16_t conn = 0; conn < kConnectionBits; conn++) {
    if (mask & connectionBit(conn)) characteristic->notify(data, len, conn);
  }
  if (feed == Feed::Tr09 || feed == Feed::Tr19) {
    printHex("станок → телефон", feedName(feed), data, len);
  }
}

bool phoneConnected() { return phones > 0; }

}  // namespace bridge::peripheral
