# Демо пульта по ссылке — план

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** пульт с придуманной тренировкой на GitHub Pages.

**Architecture:** Тот же код собирается в режиме `demo`, где `src/mocks/board.ts` попадает в страницу первым скриптом. Ход тренировки считает чистая функция `rideAt`.

**Tech Stack:** Vite 8, Vitest, GitHub Actions (configure-pages v6, upload-pages-artifact v5, deploy-pages v5)

**Spec:** [дизайн](../specs/2026-12-09-six-features-design.md), раздел 6

## Global Constraints

- Git-репозитория нет: вместо коммита в конце задачи — её проверка. Появится репозиторий — коммит после каждой задачи.
- Не открывать `include/secrets.h` и `platformio.local.ini`; плату прошивать только с разрешения владельца, по USB — с вынутой вилкой вентилятора.
- Комментарии и тексты по-русски. C++ — `tools/.venv/bin/clang-format -i`; имена в UI полные, классы по БЭМ.
- Прошивка не меняется, версия не растёт. Обычная сборка не содержит заглушек.
- Публикация (задача 3) — только с разрешения владельца, после создания репозитория и выбора лицензии.

## Review Focus

- Человек выбрал в демо свой `firmware.bin` с паролями: файл не покидает браузер (задача 1).
- Демо открыто по адресу с подпапкой `/smart_fan/`: ни одного запроса к серверу, кроме самой страницы (задача 2).
- Заглушка выполняется раньше пульта: нет попытки открыть настоящий WebSocket (задача 2).
- Посетитель переключил ступень вручную: тренировка её не перебивает (задача 1).
- Вкладка час в фоне: тренировка продолжается с нужного места (задача 1, время берётся из часов).

---

### Task 1: Тренировка и безопасная загрузка

**Files:**
- Create: `ui/src/mocks/ride.ts`; Test: `ui/src/mocks/ride.test.ts`
- Modify: `ui/src/mocks/board.ts`, `ui/package.json` (Vitest, если его ещё нет: `npm i -D vitest`, `"test": "vitest run"`, в конец `check` — `&& npm test`)

**Interfaces — Produces:** `export function rideAt(seconds: number): {power: number; hr: number; stage: number}` — цикл 300 с.

| Секунды | power | hr | stage |
| --- | --- | --- | --- |
| 0–59 | 110 | 115 | 2 |
| 60–119 | 230 | 155 | 8 |
| 120–179 | 120 | 135 | 3 |
| 180–239 | 230 | 160 | 8 |
| 240–299 | 130 | 130 | 3 |

- [ ] **Step 1: Тесты**

```ts
test.each([[0, 110, 2], [60, 230, 8], [299, 130, 3], [300, 110, 2], [3665, 230, 8]])(
  '%i с', (seconds, power, stage) => expect(rideAt(seconds)).toMatchObject({power, stage}),
);
```

- [ ] **Step 2:** Run: `npm test`. Expected: FAIL, нет `ride.ts`. Реализовать таблицей, повторить. Expected: PASS.
- [ ] **Step 3:** В `board.ts` при `import.meta.env.MODE === 'demo'` брать мощность (±8 Вт), пульс и ступень «Авто» из `rideAt` по `Date.now()`; поправка из плана 2, если есть, прибавляется. В `npm run dev` остаются прежние 200 Вт и ступень 7: на них сделаны снимки.
- [ ] **Step 4:** В `board.ts` заменить `window.XMLHttpRequest` классом `FakeUpload` для обоих режимов: `send()` ничего не отправляет, за 1 с доводит `upload.onprogress` до 100 % и зовёт `onload` со `status = 400`, `responseText = 'Это просмотр: файл никуда не отправлен'`.

### Task 2: Сборка demo

**Files:**
- Modify: `ui/vite.config.ts`, `ui/package.json`, `ui/src/App.tsx`, `ui/eslint.config.js`, `ui/.prettierignore`, `.gitignore` (`ui/dist-demo/`)
- Create: `ui/src/demo/DemoBanner.tsx`, `ui/src/styles/demo-banner.css`

- [ ] **Step 1:** Плагин `mockBoard` включать при `command === 'serve' || mode === 'demo'`; `transformIndexHtml: {order: 'pre', handler}`, тег в начало `head` (`head-prepend`), иначе Vite не соберёт добавленный скрипт.
- [ ] **Step 2:** `"build:demo": "vite build --mode demo --outDir dist-demo"`.
- [ ] **Step 3:** `DemoBanner` сверху при `MODE === 'demo'`: «Демо: данные придуманы, вентилятор не подключён». В потоке страницы; высота главного экрана уменьшается на высоту плашки, прокрутки нет на 390×844 и 1280×720.
- [ ] **Step 4:** Run: `npm run check && npm run build && npm run build:demo && grep -c "Forerunner 255" dist/index.html dist-demo/index.html`. Expected: `dist/index.html:0`, `dist-demo/index.html:1`.
- [ ] **Step 5:** Раздать `dist-demo` из подпапки `/smart_fan/` и открыть в headless Chrome. Expected: во вкладке Network только страница (и `favicon.ico`), ошибок в консоли нет, через 2 с видны ватты. Отправить файл в «Системе». Expected: новых запросов нет, подсказка «файл никуда не отправлен».

### Task 3: Публикация

**Files:** Create: `.github/workflows/demo.yml`; Modify: `README.md`, `docs/development.md`, `CHANGELOG.md`

- [ ] **Step 1:** Workflow: `push` в `main` с путями `ui/**` и `.github/workflows/demo.yml`, плюс `workflow_dispatch`; `permissions: contents: read, pages: write, id-token: write`; `environment: github-pages`; `concurrency: pages`. Шаги: `actions/checkout@v7`, `actions/setup-node@v7` (Node 24, кэш npm), `npm ci`, `npm run build:demo` в `ui/`, `actions/configure-pages@v6`, `actions/upload-pages-artifact@v5` с `path: ui/dist-demo`, `actions/deploy-pages@v5`.
- [ ] **Step 2 (владелец):** создать репозиторий, выбрать лицензию, в Settings → Pages поставить источник GitHub Actions, разрешить публикацию.
- [ ] **Step 3:** После первого запуска открыть адрес из `deploy-pages` и только потом вставить ссылку «Попробовать пульт» в начало README.
