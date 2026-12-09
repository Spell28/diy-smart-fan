#pragma once
// Версия и причина запуска, сторожевой таймер, строка статуса раз в секунду,
// сводка раз в минуту, светодиод платы.

namespace status {

void startWatchdog();  // сразу после relays::begin(): зависнуть может и сам запуск
void begin();
void loop();  // вызывать первым в loop(): кормит сторожевой таймер

const char* resetReason();
bool crashed();  // запуск после падения, зависания или просадки питания

enum class ResetKind { Normal, Brownout, Crash };  // Crash — падение или сторожевой таймер
ResetKind resetKind();

}  // namespace status
