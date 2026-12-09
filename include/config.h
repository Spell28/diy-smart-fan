#pragma once
// Пины и тайминги. Настройки вентилятора (FTP, зоны, порог пульса) хранятся в памяти
// ESP32 и меняются из консоли и пульта, см. lib/FanLogic/src/FanLogic.h.

#include <stdint.h>

namespace cfg {

constexpr const char* kFirmwareVersion = "0.16.1";

// --- Пины ESP32-S3 -----------------------------------------------------------
// На S3 не трогаем: 26–32 (флеш), 35–37 (PSRAM), 19–20 (USB).
constexpr uint8_t kPinRelayPower = 4;  // R1 — подача фазы на отводы
constexpr uint8_t kPinRelayTap2 = 5;   // R2 — отвод 1 или дальше
constexpr uint8_t kPinRelayTap3 = 6;   // R3 — отвод 2 или дальше
constexpr uint8_t kPinRelayTap4 = 7;   // R4 — отвод 3 или 4
constexpr uint8_t kPinRelaySoft = 15;  // R5 — выкл «сильно», вкл «мягко»
constexpr uint8_t kPinButton = 16;     // кнопка на GND, внутренняя подтяжка
constexpr uint8_t kPinRgbLed = 48;     // встроенный светодиод платы

// --- Реле и кнопка -----------------------------------------------------------
constexpr uint32_t kRelaySwitchPauseMs = 200;  // R1 выкл → пауза → реле выбора без тока
constexpr uint32_t kRelaySettleMs = 80;        // реле выбора успокоились → можно R1
constexpr uint32_t kMinRelaySwitchMs = 2000;   // смена ступени под нагрузкой — не чаще
constexpr uint32_t kButtonDebounceMs = 30;
constexpr uint32_t kButtonLongPressMs = 1000;
constexpr uint32_t kFanTickMs = 250;  // как часто считать ступень

// --- Bluetooth ---------------------------------------------------------------
constexpr const char* kBleDeviceName = "SmartFan";   // имя до копирования имени станка
constexpr const char* kTrainerNamePrefix = "Think";  // ThinkRider X2 Max: «Think X222-…»
constexpr uint32_t kDataFreshMs = 3000;              // данные старше — считаем пропавшими
constexpr uint32_t kConnectTimeoutMs = 5000;
constexpr uint32_t kScanMs = 5000;
constexpr uint32_t kHrScanPeriodMs = 30000;         // станок есть, нет только пульса: 5 с из 30
constexpr uint32_t kTrainerSilentMs = 30000;        // станок на связи, но молчит — переподключить
constexpr uint32_t kTrainerSilentRetryMs = 600000;  // …но не чаще раза в 10 минут
constexpr int kBleTxPowerDbm = 9;
constexpr int kCommandQueueSize = 8;       // команды телефона → станок
constexpr uint32_t kWriteRejectMs = 3000;  // запись не прошла быстрее — станок ответил ошибкой
constexpr uint32_t kControlReplyTimeoutMs = 3000;  // ждём ответ станка на Control Point

// --- Wi-Fi -------------------------------------------------------------------
constexpr const char* kHostname = "fan";     // http://fan.local
constexpr const char* kApSsid = "SmartFan";  // своя сеть, если домашней нет
constexpr uint32_t kWifiFallbackMs = 20000;  // домашняя не ответила — поднимаем свою
constexpr uint32_t kWifiRetryMs = 60000;     // и раз в минуту пробуем домашнюю снова
constexpr uint16_t kMaxWebClients = 4;       // открытых пультов одновременно
constexpr uint32_t kWebPushMs = 1000;        // живые данные в пульт
constexpr const char* kAuthRealm = "SmartFan";
constexpr uint16_t kOtaPort = 3232;  // ArduinoOTA: pio run -e ota -t upload

// --- Система -----------------------------------------------------------------
constexpr uint32_t kWatchdogTimeoutS = 45;    // одна операция Bluetooth может ждать до 30 с
constexpr uint32_t kFirmwareCheckMs = 90000;  // новая прошивка проработала столько — она годная
constexpr uint32_t kStatusPeriodMs = 1000;
constexpr uint32_t kSummaryPeriodMs = 60000;

}  // namespace cfg
