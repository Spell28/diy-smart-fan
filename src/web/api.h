#pragma once
// HTTP API пульта (всё под паролем; POST — только со страницы пульта, см. guard.h):
//   GET  /api/settings  → настройки и таблица реле
//   POST /api/settings  ← любые из полей ниже; проверяются целиком, сохраняются в памяти
//   POST /api/mode      ← {"mode":"auto"|"off"|"manual", "stage":0..8,
//                         "boost":-2..2, "adjust":true|false}; см. docs/console.md
//   GET  /api/devices   → станок и пульсометр: на связи ли, выбранные, кто рядом
//   POST /api/devices/scan       ← {}  поиск 5 с
//   POST /api/devices/reconnect  ← {"kind":"trainer"|"hr"}
//   POST /api/devices/select     ← {"kind":…, "address":"aa:bb:…"} — из списка «рядом»
//   POST /api/devices/forget     ← {"kind":…}
//   GET  /api/system    → версия, память, Wi-Fi, счётчики обрывов
//   GET  /api/log?after=N → строки журнала новее N
//   POST /api/log/clear      ← {}  стереть журнал, и во флеше тоже
//   POST /api/system/verbose ← {"on":true|false};  POST /api/system/restart ← {}
//
// Поля настроек: ftp, hrMax, hrHyst, coolHr, warmHr, hyst (Вт),
// upDelay, downDelay, stopDelay (секунды), zones (7 чисел, % FTP), map (8 чисел 1..8, можно с
// повторами: ступени 1..8 → комбо реле).

class AsyncWebServer;

namespace web::api {

void attach(AsyncWebServer& server);

}  // namespace web::api
