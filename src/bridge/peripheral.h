#pragma once
// Сторона моста к телефону: те же сервисы, что у станка (FTMS, Cycling Power,
// Tacx FE-C, 0xFD00), плюс пульсометр.

#include <cstddef>
#include <cstdint>

#include "gatt.h"

namespace bridge::peripheral {

void begin();  // зарегистрировать сервисы — до любой активности Bluetooth; задача команд
void loop();   // реклама после подключения станка; пропала — запустить снова

// Данные станка/пульсометра → телефону (вызывается из задачи Bluetooth):
// данные — подписанным, ответы Control Point — тому телефону, что прислал команду.
void forward(Feed feed, const uint8_t* data, size_t len);

bool phoneConnected();

}  // namespace bridge::peripheral
