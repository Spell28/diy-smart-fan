// Придуманные данные для просмотра пульта без платы (npm run dev и демо по ссылке).
// Подменяет fetch, XMLHttpRequest и WebSocket. В npm run dev станок крутит ~200 Вт, пульс 148,
// ступень 7 (99 % от FTP 201), в демо идёт тренировка из ride.ts.
// Журнал — в journal.ts, режимы просмотра (#calm, #fast, #slow, #fail, #loading, #fresh) —
// в viewModes.ts.

import type {
  BoardStatus,
  DeviceKind,
  Devices,
  FanMode,
  ModeRequest,
  Settings,
  SystemInfo,
} from '../board/types';
import {addLogLine, clearLog, readLog} from './journal';
import {rideAt} from './ride';
import {commandDelayMs, isFailing, isFresh, loadDelayMs} from './viewModes';

const IS_DEMO = import.meta.env.MODE === 'demo';
const AUTO_STAGE = 7;
const RELAY_DELAY_MS = 2500;
const RESPONSE_DELAY_MS = 120;
const SCAN_MS = 5000;
const UPLOAD_STEP_MS = 100;

const TRAINER = {name: 'Think X222-0001', address: '02:00:00:00:00:01'};
const HEART_STRAP = {name: 'HR-1', address: '02:00:00:00:00:02'};
const WATCH = {name: 'Forerunner 255', address: '02:00:00:00:00:03'};

let settings: Settings = {
  ftp: 201,
  hrMax: 165,
  hrHyst: 5,
  coolHr: 110,
  warmHr: 120,
  hyst: 10,
  upDelay: 5,
  downDelay: 35,
  stopDelay: 90,
  zones: [45, 55, 65, 75, 85, 95, 105],
  map: [1, 2, 3, 4, 5, 6, 7, 8],
};

const SYSTEM: Omit<SystemInfo, 'verbose'> = {
  version: 'просмотр',
  resetReason: 'включение питания',
  uptime: 3725,
  heap: 171000,
  minHeap: 148000,
  wifi: 'Home',
  ap: false,
  ip: '192.168.1.50',
  rssi: -61,
  packets: 14800,
  trainerDrops: 0,
  hrDrops: 1,
  phoneDrops: 2,
  maxGap: 310,
  locked: false,
  verifying: false,
  rolledBackFrom: '',
};

const fan = {mode: 'auto' as FanMode, stage: AUTO_STAGE, boost: 0};
// Плата подключается только к выбранным: обычно оба выбраны и на связи, в #fresh — ничего.
const savedDevices: Record<DeviceKind, string> = {
  trainer: isFresh ? '' : TRAINER.address,
  hr: isFresh ? '' : HEART_STRAP.address,
};
let isVerbose = false;
let isScanning = false;
let hasScanned = !isFresh; // новая плата ещё никого не искала

// На связи — только выбранный станок или пульсометр из придуманных.
const isTrainerLinked = () => savedDevices.trainer === TRAINER.address;
const isHeartLinked = () => savedDevices.hr === HEART_STRAP.address;
// MyWhoosh видит мост, только когда подключён станок.
const isPhoneLinked = () => !isFresh && isTrainerLinked();

// ---------- ответы платы ----------

function changeMode({mode, stage, boost, adjust}: ModeRequest) {
  const stages = {auto: Math.min(8, AUTO_STAGE + boost), manual: stage, off: 0};
  setTimeout(() => {
    if (adjust && (fan.mode !== mode || fan.stage === 0)) return;
    fan.mode = mode;
    fan.stage = stages[mode];
    fan.boost = boost;
    addLogLine(`Режим: ${mode}`);
  }, RELAY_DELAY_MS);
}

function startScan() {
  isScanning = true;
  setTimeout(() => {
    isScanning = false;
    hasScanned = true;
  }, SCAN_MS);
}

const NEARBY = [
  {kind: 'trainer', ...TRAINER, rssi: -58, age: 2},
  {kind: 'hr', ...HEART_STRAP, rssi: -66, age: 4},
  {kind: 'hr', ...WATCH, rssi: -84, age: 41},
] as const;

const readDevices = (): Devices => ({
  scanning: isScanning,
  phone: isPhoneLinked(),
  trainer: {
    connected: isTrainerLinked(),
    ...(isTrainerLinked() ? TRAINER : {name: '', address: ''}),
    saved: savedDevices.trainer,
  },
  hr: {
    connected: isHeartLinked(),
    ...(isHeartLinked() ? HEART_STRAP : {name: '', address: ''}),
    saved: savedDevices.hr,
    fresh: true,
  },
  nearby: hasScanned ? [...NEARBY] : [],
});

// Ответ по умолчанию — {ok: true}.
type Route = (body: any, query: URLSearchParams) => unknown; // eslint-disable-line @typescript-eslint/no-explicit-any

const ROUTES: Record<string, Route> = {
  'GET /api/settings': () => settings,
  'POST /api/settings': (changes: Partial<Settings>) => {
    settings = {...settings, ...changes};
  },
  'GET /api/devices': readDevices,
  'GET /api/system': () => ({...SYSTEM, verbose: isVerbose}),
  'GET /api/log': (_body, query) => readLog(Number(query.get('after'))),
  'POST /api/log/clear': clearLog,
  'POST /api/mode': changeMode,
  'POST /api/devices/scan': startScan,
  'POST /api/devices/select': ({kind, address}: {kind: DeviceKind; address: string}) => {
    savedDevices[kind] = address;
  },
  'POST /api/devices/forget': ({kind}: {kind: DeviceKind}) => {
    savedDevices[kind] = '';
  },
  'POST /api/system/verbose': ({on}) => {
    isVerbose = on;
  },
};

window.fetch = async (url, {method = 'GET', body} = {}) => {
  const isCommand = method === 'POST';
  await new Promise(resolve =>
    setTimeout(resolve, RESPONSE_DELAY_MS + (isCommand ? commandDelayMs : loadDelayMs)),
  );
  if (isCommand && isFailing) {
    const error = {error: 'Это проверка: плата отказала'};
    return new Response(JSON.stringify(error), {status: 400});
  }
  const {pathname, searchParams} = new URL(String(url), location.href);
  const handle = ROUTES[`${method} ${pathname}`];
  const answer = handle?.(body && JSON.parse(String(body)), searchParams) ?? {ok: true};
  return new Response(JSON.stringify(answer), {headers: {'Content-Type': 'application/json'}});
};

// Файл прошивки не должен покинуть браузер: в firmware.bin лежат пароли Wi-Fi и пульта.
class FakeUpload {
  status = 0;
  responseText = '';
  upload: {onprogress?: (event: {loaded: number; total: number}) => void} = {};
  onload?: () => void;

  open() {}

  send() {
    let percent = 0;
    const timer = setInterval(() => {
      percent += 10;
      this.upload.onprogress?.({loaded: percent, total: 100});
      if (percent < 100) return;
      clearInterval(timer);
      this.status = 400;
      this.responseText = 'Это просмотр: файл никуда не отправлен';
      this.onload?.();
    }, UPLOAD_STEP_MS);
  }
}

window.XMLHttpRequest = FakeUpload as unknown as typeof XMLHttpRequest;

// ---------- живые данные ----------

const readStatus = (): BoardStatus => ({
  trainer: isTrainerLinked(),
  trainerChosen: savedDevices.trainer !== '',
  power: 185 + Math.round(Math.random() * 30),
  cadence: 88 + Math.random() * 4,
  speed: 32.4,
  hrLink: isHeartLinked(),
  hrFresh: isHeartLinked(),
  hrChosen: savedDevices.hr !== '',
  hr: 148,
  phone: isPhoneLinked(),
  stage: fan.stage,
  modeKey: fan.mode,
  boost: fan.boost,
  reason: 'по мощности',
  avg: 200,
  version: SYSTEM.version,
  ...(IS_DEMO && readRide()),
});

// Место в тренировке — по часам: вкладка могла час провести в фоне.
function readRide(): Partial<BoardStatus> {
  const {power, hr, stage} = rideAt(Date.now() / 1000);
  return {
    power: power - 8 + Math.round(Math.random() * 16),
    hr,
    avg: power,
    // Выбранное вручную тренировка не перебивает.
    stage: fan.mode === 'auto' ? Math.min(8, Math.max(1, stage + fan.boost)) : fan.stage,
  };
}

class FakeWebSocket {
  static CONNECTING = 0;
  static OPEN = 1;
  static CLOSED = 3;

  readyState = FakeWebSocket.CONNECTING;
  onopen?: () => void;
  onmessage?: (event: {data: string}) => void;
  onclose?: () => void;
  openTimer: number;
  statusTimer: number;

  constructor() {
    this.openTimer = window.setTimeout(() => {
      this.readyState = FakeWebSocket.OPEN;
      this.onopen?.();
    }, 50 + loadDelayMs);
    this.statusTimer = window.setInterval(() => {
      if (this.readyState === FakeWebSocket.OPEN)
        this.onmessage?.({data: JSON.stringify(readStatus())});
    }, 1000);
  }

  close() {
    if (this.readyState === FakeWebSocket.CLOSED) return;
    clearTimeout(this.openTimer);
    clearInterval(this.statusTimer);
    this.readyState = FakeWebSocket.CLOSED;
    setTimeout(() => this.onclose?.(), 0);
  }
}

window.WebSocket = FakeWebSocket as unknown as typeof WebSocket;
