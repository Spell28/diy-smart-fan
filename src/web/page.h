#pragma once
// Страницы пульта: http://fan.local и запасная http://fan.local/update.
// Живые данные — WebSocket /ws раз в секунду; всё остальное — /api (см. api.h).
// Без внешних ресурсов: в своей сети вентилятора (192.168.4.1) интернета нет.
//
// Исходники — в ui/: пульт на React и update.html, простая страница без сборки. Перед сборкой
// прошивки scripts/embed_ui.py кладёт их в web_ui_pages.h: web::kIndexHtmlGz (пульт, сжатый
// gzip) и web::kUpdateHtml.

#include <web_ui_pages.h>
