import type {DeviceKind, Devices, LogPage, ModeRequest, Settings, SystemInfo} from './types';

const REQUEST_TIMEOUT_MS = 8000;

function parseJson(text: string) {
  try {
    return JSON.parse(text);
  } catch {
    return null;
  }
}

// Без тайм-аута запрос к пропавшей плате висел бы минутами, и кнопка молчала бы.
async function send(url: string, options?: RequestInit) {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), REQUEST_TIMEOUT_MS);
  try {
    const response = await fetch(url, {...options, signal: controller.signal});
    return {response, text: await response.text()};
  } catch {
    throw new Error('Нет связи с вентилятором');
  } finally {
    clearTimeout(timer);
  }
}

async function request<Payload>(url: string, options?: RequestInit): Promise<Payload> {
  const {response, text} = await send(url, options);
  const payload = parseJson(text);
  // Об ошибке плата сообщает и простым текстом.
  if (!response.ok) throw new Error(payload?.error || text || `ошибка ${response.status}`);
  if (payload === null) throw new Error('Вентилятор прислал непонятный ответ');
  return payload;
}

const post = (url: string, body: object = {}) =>
  request<unknown>(url, {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify(body),
  });

// unconfirmed — файл ушёл целиком, но ответ не дошёл: плата могла уже перезапуститься.
export type UploadResult = 'installed' | 'unconfirmed';

// XMLHttpRequest, потому что fetch не сообщает, сколько уже отправлено.
function uploadFirmware(file: File, onProgress: (percent: number) => void) {
  return new Promise<UploadResult>((resolve, reject) => {
    let isSent = false;
    const form = new FormData();
    form.append('firmware', file);

    const upload = new XMLHttpRequest();
    upload.upload.onprogress = ({loaded, total}) => onProgress((loaded * 100) / total);
    upload.upload.onload = () => {
      isSent = true;
    };
    upload.onload = () => {
      if (upload.status === 200) resolve('installed');
      else reject(new Error(upload.responseText || `Ошибка ${upload.status}`));
    };
    upload.onerror = () => {
      if (isSent) resolve('unconfirmed');
      else reject(new Error('Связь оборвалась — прошивка не обновлена'));
    };
    upload.open('POST', '/update');
    upload.send(form);
  });
}

export const boardApi = {
  setMode: ({mode, stage, boost, adjust}: ModeRequest) =>
    post('/api/mode', {mode, stage, boost, adjust}),

  getSettings: () => request<Settings>('/api/settings'),
  saveSettings: (settings: Settings) => post('/api/settings', settings),

  getDevices: () => request<Devices>('/api/devices'),
  scanDevices: () => post('/api/devices/scan'),
  selectDevice: (kind: DeviceKind, address: string) => post('/api/devices/select', {kind, address}),
  forgetDevice: (kind: DeviceKind) => post('/api/devices/forget', {kind}),
  reconnectDevice: (kind: DeviceKind) => post('/api/devices/reconnect', {kind}),

  getLog: (afterSequence: number) => request<LogPage>(`/api/log?after=${afterSequence}`),
  clearLog: () => post('/api/log/clear'),

  getSystem: () => request<SystemInfo>('/api/system'),
  setVerboseLog: (on: boolean) => post('/api/system/verbose', {on}),
  restart: () => post('/api/system/restart'),
  uploadFirmware,
};
