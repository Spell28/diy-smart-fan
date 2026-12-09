// Журнал придуманной платы.

import type {LogLine, LogPage} from '../board/types';

const IS_DEMO = import.meta.env.MODE === 'demo';
const SUMMARY_MS = IS_DEMO ? 60000 : 4000; // в npm run dev чаще, чтобы видеть прокрутку журнала
const LOG_PAGE_SIZE = 5; // плата отдаёт по 160
const DAY_SECONDS = 86400;

const BOOT_LOG = [
  'Умный вентилятор (просмотр)',
  'Причина запуска: включение питания',
  'Wi-Fi: Home, http://fan.local (192.168.1.50)',
  'Найден станок: Think X222-0001 (-58 dBm)',
  'Подключаюсь: станок…',
  '  ThinkRider, модель 20251201, прошивка V3.3.1',
  'Подключён станок',
  'Найден пульсометр: HR-1 (-66 dBm)',
  'Подключён пульсометр',
  '>> Ступень 6 → 7 (по мощности, среднее 200 Вт)',
  'Потерян пульсометр (причина 0x208), ищу снова',
  'Подключён пульсометр',
];

const startedAt = Date.now();
const log = {id: 1, sequence: 0, lines: [] as LogLine[]};

const epochSeconds = () => Math.floor(Date.now() / 1000);

export function addLogLine(
  text: string,
  bootMs = Date.now() - startedAt + 3600000,
  epoch = epochSeconds(),
) {
  log.sequence++;
  log.lines.push([log.sequence, bootMs, text, epoch]);
}

function addMinuteSummary() {
  const minute = Math.floor((Date.now() - startedAt) / 60000);
  addLogLine(`== Минута ${minute}: пакетов станка 240 (4.0/с), макс. пауза 310 мс`);
}

export function readLog(afterSequence: number): LogPage {
  const rest = log.lines.filter(([sequence]) => sequence > afterSequence);
  return {id: log.id, lines: rest.slice(0, LOG_PAGE_SIZE), more: rest.length > LOG_PAGE_SIZE};
}

export function clearLog() {
  log.lines = [];
  log.id++;
  addLogLine('Журнал очищен из пульта');
}

// Вчерашний запуск и строка, записанная без часов.
addLogLine(
  '>> Ступень 5 → 0 (стоп: педали не крутят, среднее 0 Вт)',
  5400000,
  epochSeconds() - DAY_SECONDS,
);
addLogLine('Wi-Fi: домашняя сеть недоступна', 2100, 0);
// В демо ступень всё время меняется, и строка о ней спорила бы с экраном.
BOOT_LOG.filter(text => !IS_DEMO || !text.startsWith('>>')).forEach(text => addLogLine(text));
setInterval(addMinuteSummary, SUMMARY_MS);
