# Откат неудачной прошивки — план

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** если новая прошивка не проработала 90 с, плата сама возвращается к прошлой.

**Architecture:** Откат уже есть в загрузчике ESP-IDF, но Arduino подтверждает прошивку сразу при старте. Новый модуль `system/firmware_check` откладывает подтверждение и помнит в NVS пробную версию, чтобы сообщить о возврате.

**Tech Stack:** C++ (Arduino 3.3, ESP-IDF `esp_ota_ops.h`, Preferences), React + TS

**Spec:** [дизайн](../specs/2026-12-09-six-features-design.md), раздел 1

## Global Constraints

- Git-репозитория нет: вместо коммита в конце задачи — её проверка. Появится репозиторий — коммит после каждой задачи.
- Не открывать `include/secrets.h` и `platformio.local.ini`; плату прошивать только с разрешения владельца, по USB — с вынутой вилкой вентилятора.
- Комментарии и тексты по-русски. C++ — `tools/.venv/bin/clang-format -i`; имена в UI полные, классы по БЭМ.
- Срок проверки ровно `90000` мс. Версия остаётся 0.15.0.

## Review Focus

- Загрузка второй прошивки во время проверки первой: 409, а не подтверждение чужого слота.
- «Перезапустить» во время проверки: 409, а не тихий откат.
- Плата прошита по USB: проверки нет, `verifying` = false.
- Вернулись к прошивке до 0.15.0, потом снова залили 0.15.0: ложного сообщения об откате нет.
- Старый загрузчик без отката: плата работает как раньше.

Автотестов у `src/` нет, эти случаи проверяет задача 3 на плате.

---

### Task 1: Модуль проверки прошивки

**Files:**
- Create: `src/system/firmware_check.h`, `src/system/firmware_check.cpp`
- Modify: `src/main.cpp`, `src/web/ota.cpp`, `src/web/api.cpp`

**Interfaces — Produces:**

```cpp
namespace firmware_check {
void begin();                 // в setup() сразу после status::begin()
void loop();                  // в loop() после status::loop()
bool verifying();             // идёт проверка; из любой задачи
const char* rolledBackFrom(); // версия, которая не прижилась, "" — возврата не было; до перезапуска
}
```

`GET /api/system` получает `verifying: bool` и `rolledBackFrom: string`.

- [ ] **Step 1:** В `firmware_check.cpp` определить `extern "C" bool verifyRollbackLater() { return true; }` — сильное определение вместо слабого из `esp32-hal-misc.c`.
- [ ] **Step 2:** `begin()`: состояние — `esp_ota_get_state_partition(esp_ota_get_running_partition(), &state)`. NVS: пространство `fwcheck`, ключ `trying`.

| Состояние | Действие |
| --- | --- |
| `ESP_OTA_IMG_PENDING_VERIFY` | `trying` = `cfg::kFirmwareVersion`, `verifying` = true, в `logging::out`: «Новая прошивка: проверяю 90 с, питание не выключайте» |
| другое, `trying` не пуст | запомнить в `rolledBackFrom`, ключ удалить, в `logging::out`: «Прошивка X не прижилась — вернулась прошлая версия» |
| другое, `trying` пуст | ничего |

- [ ] **Step 3:** `loop()`: при `verifying` и `millis() >= 90000` вызвать `esp_ota_mark_app_valid_cancel_rollback()`. `ESP_OK` — удалить `trying`, снять флаг (`std::atomic<bool>`), записать «Новая прошивка проверена». Ошибка — записать её один раз и повторять раз в 10 с.
- [ ] **Step 4:** Пока `verifying()`: `onUpload` в `ota.cpp` выходит до записи, `onUploadDone` отвечает 409; `postRestart` в `api.cpp` отвечает 409; `ota::loop()` не зовёт `ArduinoOTA.handle()`. Текст 409 один: «Новая прошивка проверяется, подождите полторы минуты».
- [ ] **Step 5:** Добавить оба поля в `getSystem`.
- [ ] **Step 6:** Run: `pio run -e s3 && pio test -e native`. Expected: SUCCESS, 79 тестов.
- [ ] **Step 7:** Убедиться, что взято наше определение: `nm -C .pio/build/s3/firmware.elf | grep verifyRollbackLater`. Expected: одна строка с `T`, не `W`.

### Task 2: Пульт

**Files:**
- Modify: `ui/src/board/types.ts` (`SystemInfo`: `verifying?: boolean; rolledBackFrom?: string`), `ui/src/sheets/FirmwareSection.tsx`, `ui/src/mocks/board.ts`

- [ ] **Step 1:** Под версией — строка `<p className="note">`:
  - `verifying`: «Новая прошивка проверяется. Не выключайте плату полторы минуты, иначе вернётся прошлая.»; кнопки «Обновить» и «Перезапустить» выключены.
  - `rolledBackFrom`: «Обновление X не запустилось, работает прошлая версия.»
- [ ] **Step 2:** В `useFirmwareUpload` текст успеха: «Прошивка загружена. Не выключайте плату полторы минуты».
- [ ] **Step 3:** Run: `cd ui && npm run check && npm run build`. Expected: без ошибок. Посмотреть оба состояния в `npm run dev`, временно задав поля в заглушке.

### Task 3: Документы и проверка на плате

**Files:** Modify: `CHANGELOG.md` (0.15.0), `docs/console.md` (обновление, API), `docs/roadmap.md`

- [ ] **Step 1:** Описать 90 с, откат и ручной возврат выключением питания. В roadmap добавить проверки ниже.
- [ ] **Step 2 (владелец + агент, вилка вентилятора вынута, USB подключён):** залить 0.15.0 через `/update`. Expected: «проверяю 90 с», потом «проверена».
- [ ] **Step 3:** Залить ту же сборку ещё раз и в первую минуту ввести в консоли `hang`. Expected: через 45 с перезапуск и строка «не прижилась — вернулась прошлая версия». Строки нет — загрузчик без отката: записать это в `docs/console.md` и обновить загрузчик прошивкой по USB.
- [ ] **Step 4:** Залить снова; за 90 с нажать «Перезапустить» и отправить файл. Expected: оба раза 409 с текстом, проверка завершается.
