# Крупный экран для руля и телевизора — план

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** два вида пульта с огромными цифрами; каждое устройство помнит свой.

**Architecture:** `App` выбирает один из трёх экранов по `useScreenChoice`; данные и команды у всех общие из `useBoard`. Что делают «Слабее» и «Сильнее», решает чистая функция `nudgeFan`.

**Tech Stack:** React 19 + TS, Vitest, CSS

**Spec:** [дизайн](../specs/2026-12-09-six-features-design.md), раздел 5

## Global Constraints

- Git-репозитория нет: вместо коммита в конце задачи — её проверка. Появится репозиторий — коммит после каждой задачи.
- Не открывать `include/secrets.h` и `platformio.local.ini`; плату прошивать только с разрешения владельца, по USB — с вынутой вилкой вентилятора.
- Комментарии и тексты по-русски. C++ — `tools/.venv/bin/clang-format -i`; имена в UI полные, классы по БЭМ.
- Только `ui/`; в `include/config.h` и `CHANGELOG.md` меняется версия: 0.19.0. Делать после плана 2.
- Кнопки «Слабее», «Авто», «Сильнее» не ниже 88 px, «Выкл» не ниже 56 px. Высоты — через `calc(N * var(--vh) / var(--z))`: на широком экране `body` масштабируется.
- Цель сборки — Chrome 85: без `:has()`, `@container` и `dvh` напрямую.

## Review Focus

- Телефон боком 844×390 и маленький 320×568: все кнопки видны без прокрутки (задача 2).
- Связь пропала: плашка видна в обоих видах, цифры погашены (задача 2).
- В `localStorage` мусор или он запрещён: обычный вид, без ошибки (задача 1).
- Ручная ступень 1 и «Слабее»: кнопка выключена, вентилятор не гаснет (задача 1).
- `?screen=tv` на чужом устройстве: есть выход в обычный вид пультом телевизора (задача 2).

---

### Task 1: Выбор экрана и шаг ступени

**Files:**
- Create: `ui/src/screens/screenChoice.ts`, `ui/src/screens/useScreenChoice.ts`, `ui/src/board/nudgeFan.ts`; Test: `ui/src/screens/screenChoice.test.ts`, `ui/src/board/nudgeFan.test.ts`

**Interfaces — Consumes:** `FanState`, `nextBoost` (план 2). **Produces:**

```ts
export type ScreenName = 'full' | 'ride' | 'tv';
export function parseScreen(search: string, stored: string | null): ScreenName; // адрес важнее памяти
export function useScreenChoice(): [ScreenName, (screen: ScreenName) => void];  // localStorage 'screen'

export interface FanCommand {mode: FanMode; stage?: number; boost?: number}
export function nudgeFan(fan: FanState, step: 1 | -1): FanCommand | null; // null — кнопка выключена
```

- [ ] **Step 1: Тесты**

```ts
test.each([
  ['', null, 'full'],
  ['', 'tv', 'tv'],
  ['?screen=ride', 'tv', 'ride'],
  ['?screen=мусор', 'мусор', 'full'],
])('%s и %s → %s', (search, stored, screen) => expect(parseScreen(search, stored)).toBe(screen));

const fan: FanState = {
  isKnown: true, isOffline: false, mode: 'auto', stage: 6, reason: '', boost: 0, pending: null,
};
test('в «Авто» меняет поправку', () =>
  expect(nudgeFan(fan, 1)).toEqual({mode: 'auto', boost: 1}));
test('вручную меняет ступень в пределах 1–8', () => {
  expect(nudgeFan({...fan, mode: 'manual', stage: 3}, -1)).toEqual({mode: 'manual', stage: 2});
  expect(nudgeFan({...fan, mode: 'manual', stage: 1}, -1)).toBeNull();
  expect(nudgeFan({...fan, mode: 'manual', stage: 8}, 1)).toBeNull();
});
test('вручную считает от ещё не подтверждённой ступени', () => {
  const pending = {mode: 'manual' as const, stage: 5, boost: 0};
  expect(nudgeFan({...fan, mode: 'manual', stage: 3, pending}, 1)).toEqual({mode: 'manual', stage: 6});
});
test('в «Выкл» ничего не включает', () =>
  expect(nudgeFan({...fan, mode: 'off', stage: 0}, 1)).toBeNull());
```

- [ ] **Step 2:** Run: `npm test`. Expected: FAIL, модулей нет.
- [ ] **Step 3:** Реализовать. Хранилище — в `try/catch`, как в `MotionProvider`. Вид из адреса сразу запоминается. При выборе вида параметр `screen` убирается из адреса через `history.replaceState`, остальные остаются.
- [ ] **Step 4:** Run: `npm test`. Expected: PASS.

### Task 2: Экраны

**Files:**
- Create: `ui/src/components/fanText.ts` (перенести из `FanPanel` функции текста ступени, причины, ожидания и речи), `ui/src/components/OfflineBanner.tsx` (вынести из `RidePanel`), `ui/src/screens/{FullScreen,RideScreen,TvScreen}.tsx`, `ui/src/styles/big-screens.css`
- Modify: `ui/src/App.tsx`, `ui/src/components/{FanPanel,RidePanel}.tsx`, `ui/src/sheets/{SettingsForm,SettingsSheet}.tsx`, `ui/src/styles/index.css` (импорт перед `accessibility.css`)

**Interfaces — Produces:**

```ts
interface BigScreenProps {status: BoardStatus | null; fan: FanState; onExit: () => void}
export function TvScreen(props: BigScreenProps): ReactNode;
export function RideScreen(props: BigScreenProps & {onCommand: (command: FanCommand) => void}): ReactNode;
```

- [ ] **Step 1:** Вынести `fanText` и `OfflineBanner`, главный экран — в `FullScreen`. Вид не меняется: снимки 390×844 и 1280×720 до и после совпадают.
- [ ] **Step 2:** `RideScreen`, сверху вниз: «Обычный вид» (значок 44 px, угол), ватты на всю ширину, пульс и ступень с причиной, ряд «Слабее | Авто | Сильнее», «Выкл». Боком — цифры слева, кнопки справа. Блоки `ride-screen__*`.
- [ ] **Step 3:** `TvScreen`: ватты, под ними пульс, каденс, ступень; кнопка «Обычный вид» при открытии в фокусе. Блоки `tv-screen__*`.
- [ ] **Step 4:** В обоих `useAnnounceChange` с текстом из `fanText`, `OfflineBanner` и класс, который гасит цифры без связи. Фон-поток и область подсказок остаются в `App`.
- [ ] **Step 5:** В «Этот экран» — `<select id="screen">` с пунктами «Обычный», «Для руля», «Для телевизора» и подсказкой «действует сразу, только в этом браузере». После выбора окно закрывается; при несохранённых правках сначала прежний вопрос, отказ оставляет вид без изменений.
- [ ] **Step 6:** Run: `npm run check && npm run build`. Снимки обоих видов на 320×568, 390×844, 844×390, 1024×768, 1920×1080: без прокрутки, кнопки нужной высоты, `axe` без нарушений. Отдельно — вид без связи.

### Task 3: Документы

**Files:** Modify: `include/config.h`, `CHANGELOG.md`, `docs/console.md`, `docs/roadmap.md`, `README.md`; Create: `docs/images/ride-screen.png`, `docs/images/tv-screen.png`

- [ ] **Step 1:** Описать виды, адреса `?screen=ride` и `?screen=tv`, совет отключить автоблокировку экрана на время тренировки.
- [ ] **Step 2:** Run: `pio run -e s3`. Expected: SUCCESS.
- [ ] **Step 3 (владелец):** открыть на руле и на телевизоре, понажимать мокрой рукой. Expected: промахов нет, цифры читаются с седла.
