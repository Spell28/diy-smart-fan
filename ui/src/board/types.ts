// Данные платы. Имена полей — как в её ответах (src/web/api.cpp, src/web/web_ui.cpp).

export type FanMode = 'auto' | 'manual' | 'off';

export interface ModeRequest {
  mode: FanMode;
  stage: number; // для ручного режима
  boost: number; // для «Авто»
  // «Слабее» и «сильнее»: плата применит, только если вентилятор ещё работает в этом режиме.
  // Экран мог отстать, и «сильнее» не должно включать выключенное.
  adjust: boolean;
}

// Приходит по WebSocket раз в секунду.
export interface BoardStatus {
  trainer: boolean;
  power: number;
  cadence: number;
  speed: number;
  hrLink: boolean;
  hrFresh: boolean; // false при hrLink — ремень подключён, но пульса нет
  hr: number;
  phone: boolean;
  // Выбраны ли свои станок и пульсометр. Старые прошивки не присылают: считаем, что выбраны.
  trainerChosen?: boolean;
  hrChosen?: boolean;
  stage: number;
  modeKey: FanMode;
  reason: string;
  avg: number;
  boost?: number; // поправка к «Авто», −2…+2; нет у прошивок до 0.16.0
  version?: string; // нет у прошивок до 0.15.0
}

export interface Settings {
  ftp: number;
  hrMax: number;
  hrHyst: number;
  coolHr: number; // после финиша дуть, пока пульс не ниже; 0 — не дуть
  warmHr: number;
  hyst: number;
  upDelay: number;
  downDelay: number;
  stopDelay: number;
  zones: number[]; // границы ступеней 2–8, % FTP
  map: number[]; // комбинации реле для ступеней 1–8
}

export type DeviceKind = 'trainer' | 'hr';

export interface OwnDevice {
  connected: boolean;
  name: string;
  address: string;
  saved: string; // адрес выбранного устройства; пусто — не выбрано, сам не подключается
  fresh?: boolean; // только у пульсометра: false — подключён, но пульса нет
}

export interface NearbyDevice {
  kind: DeviceKind;
  name: string;
  address: string;
  rssi: number;
  age: number;
}

export interface Devices {
  scanning: boolean;
  phone: boolean;
  trainer: OwnDevice;
  hr: OwnDevice;
  nearby: NearbyDevice[];
}

export interface SystemInfo {
  version: string;
  resetReason: string;
  uptime: number;
  heap: number;
  minHeap: number;
  wifi: string;
  ap: boolean;
  ip: string;
  rssi: number;
  packets: number;
  trainerDrops: number;
  hrDrops: number;
  phoneDrops: number;
  maxGap: number;
  verbose: boolean;
  locked: boolean; // пароль из образца: управление и обновление закрыты
  verifying?: boolean; // новая прошивка проверяется: перезапуск вернёт прошлую
  rolledBackFrom?: string; // версия, которая не запустилась; пусто — возврата не было
}

export type LogLine = [
  sequence: number,
  bootMilliseconds: number,
  text: string,
  epochSeconds: number,
];

export interface LogPage {
  id: number; // меняется при запуске платы, очистке журнала и установке часов
  lines: LogLine[];
  more: boolean;
}
