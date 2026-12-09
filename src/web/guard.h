#pragma once
// Защита пульта.
//   • Пароль (Digest): страница, API и обновление.
//   • Только «свои» запросы: POST с чужого сайта (Origin/Referer не fan.local) — 403.
//     Иначе любой сайт, открытый в браузере с запомненным паролем, мог бы
//     отправить форму на пульт (CSRF).
//   • Имя в Host — только своё (fan.local, IP…), у всех запросов: защита от DNS
//     rebinding, когда чужое имя временно указывает на плату.
//   • Замок: если пароль пульта из образца, короче 8 символов или имя пустое —
//     управление и обновление по Wi-Fi выключены, пульт только показывает цифры.
//
// Предел этой защиты. Digest скрывает сам пароль, но не мешает повторить вход:
// ESPAsyncWebServer не сверяет ни nonce, ни uri, а тело запроса не подписано вовсе.
// Кто подслушал один POST внутри Wi-Fi, может с его заголовком Authorization слать
// любые POST на любой адрес пульта, в том числе свою прошивку на /update, — пока
// не сменят пароль. Поэтому от посторонних защищает пароль Wi-Fi (WPA2), а не пульта.

class AsyncWebServerRequest;
class AsyncAuthenticationMiddleware;
class AsyncMiddleware;

namespace web::guard {

void begin();

AsyncAuthenticationMiddleware& auth();  // пароль
AsyncMiddleware& knownHost();           // 403, если в Host чужое имя; на весь сервер
AsyncMiddleware& sameOrigin();          // 403 на POST с чужого сайта
AsyncMiddleware& unlocked();            // 403, если замок закрыт

// Для обработчиков, которые работают до проверок middleware (загрузка файла):
bool allowed(AsyncWebServerRequest* request);  // пароль + свой источник + не заперто
bool isSameOrigin(AsyncWebServerRequest* request);
bool locked();

}  // namespace web::guard
