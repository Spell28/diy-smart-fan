#include "central.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <TrainerProtocol.h>
#include <esp_task_wdt.h>

#include <algorithm>
#include <array>

#include "config.h"
#include "devices.h"
#include "printable.h"
#include "system/counters.h"
#include "system/logging.h"

namespace bridge {
LiveData live;
TrainerInfo trainerInfo;
}  // namespace bridge

namespace bridge::central {
namespace {

DataSink dataSink = nullptr;

// ---------- Устройства ------------------------------------------------------

enum class Link : uint8_t { Idle, Found, Connected };

struct Peer {
  Kind kind;
  const char* label;
  NimBLEClient* client = nullptr;
  NimBLEAddress address;
  // Как его видел поиск: адрес строкой, имя, вид адреса. Пишет колбэк поиска, пока Idle.
  devices::Advert advert;
  // Копия advert на время подключения и связи — для задачи подключения: после обрыва колбэк
  // поиска может переписать advert, пока она его читает.
  devices::Advert linked;
  // К этому адресу уже не получилось подключиться: повторы — не в постоянный журнал, иначе
  // выключенный или занятый свой станок вытеснил бы из него всё остальное.
  bool retrying = false;
  // Отключает сам мост («Переподключить», «Забыть», нет данных): это не обрыв.
  std::atomic<bool> leaving{false};
  std::atomic<Link> state{Link::Idle};  // пишется последним: после него поля читает задача

  logging::Sink& log() const { return retrying ? logging::temporary : logging::events; }
};

Peer peers[kKinds] = {{Kind::Trainer, "станок"}, {Kind::Hr, "пульсометр"}};
Peer& trainer = peers[kindIndex(Kind::Trainer)];
Peer& hr = peers[kindIndex(Kind::Hr)];
std::atomic<uint32_t> session{0};

// Куда писать команды телефона (по Feed). Публикует задача подключения — только
// после успешного подключения, читает задача команд, обнуляет колбэк обрыва.
// Объекты NimBLE удаляются лишь при следующем подключении (через секунды после
// обрыва), а запись без связи сразу возвращает ошибку. Обрыв может прийти и прямо перед
// публикацией — тогда старые указатели убирает tryConnect перед новым подключением.
std::atomic<NimBLERemoteCharacteristic*> writeTo[kFeedCount] = {};

void clearWriteTargets() { std::fill(std::begin(writeTo), std::end(writeTo), nullptr); }

// Каналы станка, которые мост зеркалит телефону: подписка и/или запись.
struct Channel {
  const char* service;
  const char* characteristic;
  Feed feed;
};
constexpr Channel kTrainerChannels[] = {
    {uuid::kFitnessMachine, uuid::kIndoorBikeData, Feed::IndoorBike},
    {uuid::kFitnessMachine, uuid::kFtmsStatus, Feed::FtmsStatus},
    {uuid::kFitnessMachine, uuid::kFtmsControlPoint, Feed::FtmsControl},
    {uuid::kCyclingPower, uuid::kCpMeasurement, Feed::CpMeasurement},
    {uuid::kCyclingPower, uuid::kCpControlPoint, Feed::CpControl},
    {uuid::kTacxFec, uuid::kFecData, Feed::FecData},
    {uuid::kTacxFec, uuid::kFecWrite, Feed::FecWrite},
    {uuid::kThinkRider, uuid::kTr09, Feed::Tr09},
    {uuid::kThinkRider, uuid::kTr0A, Feed::Tr0A},
    {uuid::kThinkRider, uuid::kTr19, Feed::Tr19},
    {uuid::kThinkRider, uuid::kTr1A, Feed::Tr1A},
};

// Просьбы пульта и колбэка поиска выполняет задача подключения: соединения рвёт
// и устанавливает только она.
std::atomic<bool> scanRequested{false};
std::atomic<uint8_t> reconnectMask{0};  // бит 0 — станок, бит 1 — пульсометр

constexpr uint8_t reconnectBit(Kind kind) { return 1 << kindIndex(kind); }

// Поиск закончен вместе с уборкой внутри NimBLE. isScanning() становится false раньше: задача
// NimBLE ещё обходит найденные устройства, а новый start() или подключение удалили бы их.
std::atomic<bool> scanDone{true};

uint32_t lastScan = 0;  // 0 — искать сразу; только для задачи подключения

// Станок на связи, но молчит: пропала подписка или он завис. Только для задачи подключения,
// кроме trainerSpoke — его ставит задача NimBLE на первый пакет после подключения.
std::atomic<bool> trainerSpoke{false};
uint32_t trainerLinkedMs = 0;
uint32_t silenceReconnectAt = 0;  // 0 — ещё не переподключали из-за тишины

// ---------- Данные ------------------------------------------------------------

void onIndoorBike(const uint8_t* data, size_t len) {
  protocol::IndoorBike sample;
  if (!protocol::parseIndoorBike(data, len, sample)) return;
  if (sample.hasSpeed) live.speedKmh = sample.speedKmh;
  if (sample.hasCadence) live.cadenceRpm = sample.cadenceRpm;
  uint32_t now = millis();
  if (sample.hasPower) {
    live.powerW = sample.powerW;
    live.powerMs = now;
  }
  live.trainerMs = now;
  trainerSpoke = true;
  counters::onTrainerPacket(now);
}

void onHeartRate(const uint8_t* data, size_t len) {
  int bpm = protocol::parseHeartRate(data, len);
  if (bpm <= 0) return;  // 0 — ремень без контакта с кожей: пульса нет
  live.heartRate = bpm;
  live.hrMs = millis();
}

// Всё, что пришло от станка или пульсометра, — дальше без изменений.
void onData(Feed feed, const uint8_t* data, size_t len) {
  if (feed == Feed::IndoorBike) onIndoorBike(data, len);
  if (feed == Feed::HeartRate) onHeartRate(data, len);
  if (dataSink) dataSink(feed, data, len);
}

// ---------- Подключение -------------------------------------------------------

bool isPublic(const NimBLEAddress& address) {
  return address.getType() == BLE_ADDR_PUBLIC || address.getType() == BLE_ADDR_PUBLIC_ID;
}

// Для журнала: если свой станок или ремень однажды не найдётся, по этому видно, мог ли он
// сменить адрес.
const char* addressKind(const NimBLEAddress& address) {
  if (isPublic(address)) return "публичный адрес";
  if (address.isStatic()) return "случайный постоянный адрес";
  return "случайный меняющийся адрес";
}

class ScanCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* device) override {
    std::string name = device->haveName() ? printable(device->getName()) : "";
    bool isTrainer = name.rfind(cfg::kTrainerNamePrefix, 0) == 0 ||
                     device->isAdvertisingService(NimBLEUUID(uuid::kFitnessMachine));
    bool isHr = !isTrainer && device->isAdvertisingService(NimBLEUUID(uuid::kHeartRate));
    if (!isTrainer && !isHr) return;
    const Kind kind = isTrainer ? Kind::Trainer : Kind::Hr;
    const NimBLEAddress& address = device->getAddress();
    const devices::Advert advert{name, address.toString(), isPublic(address)};
    devices::onSeen(kind, advert, device->getRSSI());

    // Незнакомые только попадают в список «Рядом»: подключаемся к своим.
    Peer& peer = peers[kindIndex(kind)];
    if (peer.state != Link::Idle || !devices::canConnect(kind, advert)) return;

    peer.address = address;
    peer.advert = advert;
    peer.retrying = devices::failedBefore(advert.address);
    peer.log().printf("Найден %s: %s (%s, %s, %d dBm)\n", peer.label, name.c_str(),
                      advert.address.c_str(), addressKind(address), device->getRSSI());
    peer.state = Link::Found;
    // Подключаемся из задачи, не из колбэка. Ради пульсометра поиск станка не обрываем:
    // подключимся, когда найдётся станок или поиск закончится сам (до 5 с).
    if (isTrainer || trainer.state != Link::Idle) stopScan();
  }

  void onScanEnd(const NimBLEScanResults&, int) override { scanDone = true; }

  // После stop() к device обращаться нельзя: при setMaxResults(0) он удаляет все найденные
  // устройства, и это тоже. Сама NimBLE 2.5.2 после колбэка ещё читает у удалённого
  // объекта m_callbackSent. Это её ошибка, но безобидная: чтение одного байта, а erase()
  // потом ищет указатель в уже пустом списке и ничего не делает.
  static void stopScan() {
    auto* scan = NimBLEDevice::getScan();
    if (!scan->isScanning()) return;    // поиск уже заканчивается сам: дождёмся onScanEnd
    if (scan->stop()) scanDone = true;  // после stop() onScanEnd не приходит
  }
};

class ClientCallbacks : public NimBLEClientCallbacks {
 public:
  explicit ClientCallbacks(Peer& peer) : peer_(peer) {}

  void onDisconnect(NimBLEClient*, int reason) override {
    bool isTrainer = &peer_ == &trainer;
    if (isTrainer) {
      clearWriteTargets();
      counters::onTrainerLost();
    }
    const bool wasConnected = peer_.state == Link::Connected;
    const bool deliberate = peer_.leaving;
    if (wasConnected && !deliberate) counters::onPeerDropped(isTrainer);
    if (!devices::isOwn(peer_.kind, peer_.advert)) {
      // «Забыть» или выбрали другой: искать этот незачем.
      if (devices::hasOwn(peer_.kind)) {
        logging::events.printf("Отключён %s: выбран другой\n", peer_.label);
      } else {
        logging::events.printf("Отключён %s: он не выбран, сам не ищу\n", peer_.label);
      }
    } else if (!deliberate) {
      logging::Sink& log = wasConnected ? logging::events : peer_.log();
      log.printf("Потерян %s (причина 0x%X), ищу снова\n", peer_.label, reason);
    }
    peer_.state = Link::Idle;  // и во время подключения: tryConnect это заметит
  }

 private:
  Peer& peer_;
};

ScanCallbacks scanCallbacks;
ClientCallbacks trainerCallbacks(trainer), hrCallbacks(hr);

// Одна GATT-операция может ждать до 30 с — кормим сторожевой таймер перед обращением.
// Здесь операций две: поиск сервиса, потом характеристики.
NimBLERemoteCharacteristic* find(NimBLEClient* client, const char* service,
                                 const char* characteristic) {
  esp_task_wdt_reset();
  auto* remoteService = client->getService(NimBLEUUID(service));
  return remoteService ? remoteService->getCharacteristic(NimBLEUUID(characteristic)) : nullptr;
}

std::string readString(NimBLEClient* client, const char* service, const char* characteristic) {
  auto* remote = find(client, service, characteristic);
  if (!remote || !remote->canRead()) return "";
  esp_task_wdt_reset();
  NimBLEAttValue value = remote->readValue();
  return std::string(reinterpret_cast<const char*>(value.data()), value.size());
}

bool subscribe(NimBLERemoteCharacteristic* remote, Feed feed) {
  bool notify = remote->canNotify();  // indicate — у Control Point
  if (!notify && !remote->canIndicate()) return false;
  esp_task_wdt_reset();
  // Сигнатуру колбэка задаёт NimBLE: указатель не const, хотя мы данные только читаем.
  // cppcheck-suppress constParameterPointer
  return remote->subscribe(notify, [feed](NimBLERemoteCharacteristic*, uint8_t* data, size_t len,
                                          bool) { onData(feed, data, len); });
}

void printHex(logging::Sink& log, const char* label, const std::string& value) {
  log.printf("  %-24s", label);
  for (unsigned char byte : value) log.printf(" %02X", byte);
  log.println();
}

using WriteTargets = std::array<NimBLERemoteCharacteristic*, kFeedCount>;

void readTrainerInfo(NimBLEClient* client) {
  TrainerInfo& info = trainerInfo;
  // Пакет без ответа на скан приходит без имени — берём запомненное, иначе реклама для
  // телефона сменила бы имя на SmartFan.
  info.name = trainer.linked.name.empty() ? devices::ownName(Kind::Trainer) : trainer.linked.name;
  info.ftmsFeature = readString(client, uuid::kFitnessMachine, uuid::kFtmsFeature);
  info.resistanceRange = readString(client, uuid::kFitnessMachine, uuid::kResistanceRange);
  info.powerRange = readString(client, uuid::kFitnessMachine, uuid::kPowerRange);
  info.cpFeature = readString(client, uuid::kCyclingPower, uuid::kCpFeature);
  info.sensorLocation = readString(client, uuid::kCyclingPower, uuid::kSensorLocation);
  info.manufacturer = readString(client, uuid::kDeviceInfo, uuid::kManufacturer);
  info.model = readString(client, uuid::kDeviceInfo, uuid::kModel);
  info.hardwareRev = readString(client, uuid::kDeviceInfo, uuid::kHardwareRev);
  info.firmwareRev = readString(client, uuid::kDeviceInfo, uuid::kFirmwareRev);
  info.softwareRev = readString(client, uuid::kDeviceInfo, uuid::kSoftwareRev);

  logging::Sink& log = trainer.log();
  log.printf("  %s, модель %s, прошивка %s\n", printable(info.manufacturer).c_str(),
             printable(info.model).c_str(), printable(info.firmwareRev).c_str());
  printHex(log, "Fitness Machine Feature", info.ftmsFeature);
  printHex(log, "Power Range", info.powerRange);
}

bool setupTrainer(NimBLEClient* client, WriteTargets& targets) {
  if (!find(client, uuid::kFitnessMachine, uuid::kIndoorBikeData)) {
    trainer.log().println("  у станка нет FTMS Indoor Bike Data");
    return false;
  }

  readTrainerInfo(client);

  // Подписки оформляем сразу — до появления телефона (indications Control Point тоже).
  bool dataOk = false;
  for (const Channel& channel : kTrainerChannels) {
    auto* remote = find(client, channel.service, channel.characteristic);
    if (!remote) continue;
    bool subscribed = subscribe(remote, channel.feed);
    if (channel.feed == Feed::IndoorBike) dataOk = subscribed;
    if (remote->canWrite() || remote->canWriteNoResponse()) {
      targets[feedIndex(channel.feed)] = remote;
    }
  }
  trainer.log().printf("  подписка на данные станка: %s\n", dataOk ? "есть" : "НЕТ");
  return dataOk;
}

bool setupHr(NimBLEClient* client, WriteTargets&) {
  auto* remote = find(client, uuid::kHeartRate, uuid::kHrMeasurement);
  bool ok = remote && subscribe(remote, Feed::HeartRate);
  hr.log().printf("  подписка на пульс: %s\n", ok ? "есть" : "НЕТ");
  return ok;
}

// disconnect() только просит разорвать связь. Ждём, пока NimBLE вызовет onDisconnect (он
// приходит раньше, чем isConnected() станет false): иначе поздний колбэк перевёл бы в Idle уже
// следующую попытку.
void disconnectAndWait(Peer& peer) {
  constexpr int kWaitSteps = 20;  // по 50 мс — до 1 с
  peer.leaving = true;
  if (!peer.client || !peer.client->isConnected()) return;
  esp_task_wdt_reset();
  peer.client->disconnect();
  for (int i = 0; i < kWaitSteps && peer.client->isConnected(); i++) {
    esp_task_wdt_reset();
    vTaskDelay(pdMS_TO_TICKS(50));
  }
  // NimBLE так и не отключил: снимаем пометку, чтобы следующий проход попробовал снова, а не
  // оставил устройство «уходящим» навсегда.
  if (peer.client->isConnected()) peer.leaving = false;
}

// Только для задачи подключения.
bool isOwn(const Peer& peer) { return devices::isOwn(peer.kind, peer.linked); }

void connectFailed(Peer& peer) {
  devices::onFailed(peer.linked.address);
  peer.state = Link::Idle;
}

void tryConnect(Peer& peer, ClientCallbacks& callbacks,
                bool (*setup)(NimBLEClient*, WriteTargets&)) {
  if (peer.state != Link::Found) return;
  peer.linked = peer.advert;
  // Пока ждали своей очереди, его могли забыть или выбрать другой.
  if (!isOwn(peer)) {
    peer.state = Link::Idle;
    return;
  }
  peer.leaving = false;
  if (!peer.client) {
    peer.client = NimBLEDevice::createClient();
    peer.client->setClientCallbacks(&callbacks, /*deleteCallbacks=*/false);
    peer.client->setConnectTimeout(cfg::kConnectTimeoutMs);
  }
  peer.log().printf("Подключаюсь: %s…\n", peer.label);
  if (&peer == &trainer) clearWriteTargets();  // connect() удалит объекты прошлого подключения
  esp_task_wdt_reset();
  // MTU не согласуем: остаётся 23 байта, и станок сам режет пакеты так же,
  // как для телефона, — их можно пересылать как есть.
  if (!peer.client->connect(peer.address, /*deleteAttributes=*/true, /*asyncConnect=*/false,
                            /*exchangeMTU=*/false)) {
    peer.log().printf("  не получилось подключиться: %s\n", peer.label);
    connectFailed(peer);
    return;
  }

  WriteTargets targets{};
  bool ok = setup(peer.client, targets);
  if (ok && !isOwn(peer)) {  // забыли, пока шли подписки
    logging::events.printf("Отключаю %s\n", peer.label);
    disconnectAndWait(peer);
    peer.state = Link::Idle;
    return;
  }
  // «Подключён» — только если связь не оборвалась, пока шли подписки: обрыв уже
  // перевёл состояние в Idle, и тогда начинаем поиск заново.
  if (&peer == &trainer) {
    trainerSpoke = false;
    trainerLinkedMs = millis();
  }
  Link expected = Link::Found;
  if (!ok || !peer.state.compare_exchange_strong(expected, Link::Connected)) {
    peer.log().printf("  %s: подключение не завершено, ищу снова\n", peer.label);
    disconnectAndWait(peer);
    connectFailed(peer);
    return;
  }
  if (&peer == &trainer) {
    for (int i = 0; i < kFeedCount; i++) writeTo[i] = targets[i];
    session++;
    lastScan = 0;  // нет пульсометра — искать сразу, а не через 30 с после прошлого поиска
  }
  logging::events.printf("Подключён %s\n", peer.label);
  std::string oldAddress = devices::onLinked(peer.kind, peer.linked,
                                             &peer == &trainer ? printable(trainerInfo.model) : "");
  if (!oldAddress.empty()) {
    logging::events.printf("  %s сменил адрес: %s → %s, запомнил новый\n", peer.label,
                           oldAddress.c_str(), peer.linked.address.c_str());
  }
}

// «Переподключить», «Забыть» и «Выбрать» другой. Свой отключённый найдёт поиск.
void disconnectIfAsked() {
  uint8_t mask = reconnectMask.exchange(0);
  for (Peer& peer : peers) {
    if (peer.state != Link::Connected || peer.leaving) continue;
    const bool own = isOwn(peer);
    if (own && !(mask & reconnectBit(peer.kind))) continue;
    logging::events.printf("%s %s\n", own ? "Переподключаю" : "Отключаю", peer.label);
    disconnectAndWait(peer);  // дальше как при обрыве: onDisconnect → Idle
  }
}

// Станок на связи, но пакетов Indoor Bike нет: подписка могла пропасть без обрыва.
// Переподключаем один раз. Если и после этого тишина — станок, видимо, просто молчит без
// педалей (у какой-то модели), и дёргать его каждые 30 с незачем: ждём первого пакета.
void watchTrainerSilence() {
  if (trainer.state != Link::Connected || trainer.leaving) return;
  const bool spoke = trainerSpoke;
  uint32_t last = spoke ? live.trainerMs.load() : trainerLinkedMs;  // метка раньше millis()
  uint32_t now = millis();
  uint32_t silentMs = now - last;
  if (silentMs < cfg::kTrainerSilentMs) return;
  // Не чаще раза в 10 минут: станок, который молчит, пока педали стоят, иначе переподключался
  // бы на каждой паузе.
  if (silenceReconnectAt != 0 && now - silenceReconnectAt < cfg::kTrainerSilentRetryMs) return;
  silenceReconnectAt = now | 1;
  logging::events.printf("Станок на связи, но данных нет %u с — переподключаю\n",
                         static_cast<unsigned>(silentMs / 1000));
  reconnect(Kind::Trainer);
}

// Запас на случай, если NimBLE остановит поиск сам и не сообщит (сброс хоста, connect()).
bool scanFinished() {
  constexpr uint32_t kScanCleanupMs = 2000;
  static uint32_t activeMs = 0;
  if (scanDone) return true;
  uint32_t now = millis();
  if (NimBLEDevice::getScan()->isScanning()) {
    activeMs = now;
  } else if (now - activeMs > kScanCleanupMs && now - lastScan > kScanCleanupMs) {
    scanDone = true;
  }
  return scanDone;
}

void connectStep() {
  watchTrainerSilence();
  disconnectIfAsked();
  if (!scanFinished()) return;
  // Порядок старта из спецификации: сначала станок, потом пульсометр.
  tryConnect(trainer, trainerCallbacks, setupTrainer);
  esp_task_wdt_reset();
  tryConnect(hr, hrCallbacks, setupHr);

  uint32_t now = millis();
  // Сами ищем только выбранные. Станка нет — непрерывно; не хватает только пульсометра —
  // 5 с из каждых 30, чтобы радио не было занято поиском всю тренировку. Ничего не выбрано —
  // поиск только по кнопке в пульте.
  bool needTrainer = trainer.state == Link::Idle && devices::hasOwn(Kind::Trainer);
  bool needHr = hr.state == Link::Idle && devices::hasOwn(Kind::Hr);
  bool due = needTrainer || (needHr && (lastScan == 0 || now - lastScan >= cfg::kHrScanPeriodMs));
  if (scanRequested.exchange(false)) due = true;  // «Искать» в пульте или переподключение
  if (!due) return;
  lastScan = now;
  scanDone = false;  // до start(): короткий поиск может закончиться раньше, чем он вернётся
  if (!NimBLEDevice::getScan()->start(cfg::kScanMs, /*isContinue=*/false, /*restart=*/true)) {
    scanDone = true;
  }
}

// Поиск и подключение живут в отдельной задаче: подключение блокирует на 2–15 с,
// а основной цикл в это время ведёт реле и пульт.
void connectTask(void*) {
  esp_task_wdt_add(nullptr);  // зависнет — сторожевой таймер перезапустит плату
  for (;;) {
    esp_task_wdt_reset();
    connectStep();
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

}  // namespace

// ---------- Публичное ---------------------------------------------------------

void begin(DataSink sink) {
  dataSink = sink;
  devices::begin();

  NimBLEDevice::init(cfg::kBleDeviceName);
  NimBLEDevice::setPower(cfg::kBleTxPowerDbm);
  auto* scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&scanCallbacks, /*wantDuplicates=*/false);
  scan->setActiveScan(true);  // нужен ответ на скан — в нём имя
  scan->setInterval(100);
  scan->setWindow(80);
  // Результаты не храним: библиотека удаляет каждое устройство сразу после колбэка, и
  // ручная очистка из нашей задачи не нужна. Остатки чистит и start(), уже из задачи
  // подключения, поэтому он ждёт scanDone. См. также stopScan().
  scan->setMaxResults(0);
}

void start() {
  // Только после peripheral::begin(): пока идёт поиск или подключение, NimBLE не даст
  // зарегистрировать сервисы сервера (assert в ble_svc_gap_init).
  xTaskCreatePinnedToCore(connectTask, "ble_connect", /*стек, байт=*/8192, nullptr,
                          /*приоритет=*/1, nullptr, /*ядро=*/1);
}

// Сначала метка, потом millis(): наоборот свежий пакет между ними дал бы «будущую» метку,
// и разность без знака стала бы огромной — данные на миг казались бы пропавшими.
static bool isFresh(const std::atomic<uint32_t>& stampMs) {
  uint32_t last = stampMs;
  return millis() - last < cfg::kDataFreshMs;
}

bool trainerConnected() { return trainer.state == Link::Connected; }
bool hrConnected() { return hr.state == Link::Connected; }
bool trainerFresh() { return trainerConnected() && isFresh(live.trainerMs); }
bool powerFresh() { return trainerConnected() && isFresh(live.powerMs); }
bool hrFresh() { return hrConnected() && isFresh(live.hrMs); }
uint32_t trainerSession() { return session; }

PeerView peer(Kind kind) {
  PeerView view;
  view.connected = peers[kindIndex(kind)].state == Link::Connected;
  devices::describe(kind, view);
  return view;
}

std::vector<Nearby> nearby() { return devices::nearby(); }

bool scanning() { return scanRequested || NimBLEDevice::getScan()->isScanning(); }

void requestScan() {
  devices::forgiveFailures();
  scanRequested = true;
}

void reconnect(Kind kind) {
  devices::forgiveFailures();
  reconnectMask |= reconnectBit(kind);
  scanRequested = true;  // искать сразу, а не ждать очередного окна поиска пульсометра
}

// Прежний, если он на связи, отключит задача подключения: он больше не свой.
bool select(Kind kind, const std::string& address) {
  devices::Advert chosen;
  if (!devices::select(kind, address, chosen)) return false;
  devices::forgiveFailures();
  logging::events.printf("Выбран %s «%s» (%s, %s)\n", peers[kindIndex(kind)].label,
                         chosen.name.c_str(), chosen.address.c_str(),
                         chosen.publicAddress ? "публичный адрес" : "случайный адрес");
  scanRequested = true;  // искать сразу, а не ждать очередного окна поиска пульсометра
  return true;
}

// Забытое задача подключения отключит сразу: оно больше не своё.
void forget(Kind kind) { devices::forget(kind); }

WriteResult write(Feed feed, const uint8_t* data, size_t len) {
  NimBLERemoteCharacteristic* remote = writeTo[feedIndex(feed)];
  if (!remote || !trainerConnected()) return WriteResult::NoChannel;
  // Control Point — с подтверждением; FE-C и 0xFD00 — как пишет телефон, без него.
  bool withResponse = isControlPoint(feed) || !remote->canWriteNoResponse();
  uint32_t started = millis();
  if (remote->writeValue(data, len, withResponse)) return WriteResult::Ok;
  // NimBLE не отдаёт код ошибки записи. Ошибку станка (ATT) отличаем по времени:
  // она приходит сразу, а тайм-аут длится секунды.
  return millis() - started < cfg::kWriteRejectMs ? WriteResult::Rejected : WriteResult::Timeout;
}

}  // namespace bridge::central
