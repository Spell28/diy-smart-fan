#pragma once
// Веб-пульт: http://fan.local — цифры, режимы, настройки, обновление прошивки.
// Страница, API и обновление — под паролем (secrets::kAdminUser / kAdminPass).
// Wi-Fi для него поднимает wifi_link.

namespace web {

void begin();  // Wi-Fi и веб-сервер
void loop();   // Wi-Fi, обновление прошивки и рассылка живых данных по WebSocket

}  // namespace web
