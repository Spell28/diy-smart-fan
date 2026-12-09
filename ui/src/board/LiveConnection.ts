import type {BoardStatus} from './types';

const RETRY_MS = 2000;
const CHECK_INTERVAL_MS = 1000;
// Плата шлёт данные раз в секунду (kWebPushMs), 5 с тишины — связи нет.
const SILENCE_LIMIT_MS = 5000;
const CONNECT_LIMIT_MS = 10000;
// Проверка опоздала на столько — значит, вкладка спала.
const SLEEP_GAP_MS = 3000;
// Плата уходит в перезапуск через 1 с; раньше 5 с ответила бы ещё старая прошивка.
const RESTART_MS = 5000;

interface Handlers {
  onStatus: (status: BoardStatus) => void;
  onLost: () => void;
}

// Сокет всегда один: новый открывает только #connect(), повторно его зовёт только #disconnect().
// «На связи» — когда пришли данные, а не когда сокет открылся: открытый, но молчащий
// сокет (идёт обновление из PlatformIO) для пульта — то же, что обрыв.
export class LiveConnection {
  #socket: WebSocket | null = null;
  #lastHeardAt = 0;
  #lastCheckAt = performance.now();
  #checkTimer: number;
  #retryTimer = 0;
  #isFirmwareUpdated = false;
  #handlers: Handlers;

  constructor(handlers: Handlers) {
    this.#handlers = handlers;
    this.#checkTimer = window.setInterval(() => this.#checkSilence(), CHECK_INTERVAL_MS);
    this.#connect();
  }

  close() {
    clearInterval(this.#checkTimer);
    clearTimeout(this.#retryTimer);
    this.#dropSocket();
  }

  // Прошивка загружена: когда плата вернётся, страница перезагрузится и возьмёт новую версию.
  waitForNewFirmware() {
    this.#isFirmwareUpdated = true;
    this.#disconnect(RESTART_MS);
  }

  #connect() {
    this.#lastHeardAt = performance.now();
    this.#socket = new WebSocket(`ws://${location.host}/ws`);
    this.#socket.onopen = () => {
      this.#lastHeardAt = performance.now();
      if (this.#isFirmwareUpdated) location.reload();
    };
    this.#socket.onmessage = ({data}) => {
      this.#lastHeardAt = performance.now();
      this.#handlers.onStatus(JSON.parse(data));
    };
    this.#socket.onclose = () => this.#disconnect();
  }

  #disconnect(retryDelay = RETRY_MS) {
    this.#dropSocket();
    this.#handlers.onLost();
    clearTimeout(this.#retryTimer);
    this.#retryTimer = window.setTimeout(() => this.#connect(), retryDelay);
  }

  #dropSocket() {
    if (!this.#socket) return;
    this.#socket.onopen = null;
    this.#socket.onmessage = null;
    this.#socket.onclose = null;
    this.#socket.close();
    this.#socket = null;
  }

  // Тихий обрыв: плату выключили или пропал Wi-Fi — onclose браузер пришлёт через минуты.
  #checkSilence() {
    const now = performance.now();
    const wasAsleep = now - this.#lastCheckAt > SLEEP_GAP_MS;
    this.#lastCheckAt = now;
    // Пока вкладка спала, данные могли ждать в очереди: отсчёт заново.
    if (wasAsleep) this.#lastHeardAt = now;
    if (!this.#socket) return;

    const isConnecting = this.#socket.readyState === WebSocket.CONNECTING;
    const limit = isConnecting ? CONNECT_LIMIT_MS : SILENCE_LIMIT_MS;
    if (now - this.#lastHeardAt > limit) this.#disconnect();
  }
}
