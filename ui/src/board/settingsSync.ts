import type {Settings} from './types';

// isLatest — после него ничего не ждёт отправки: только о нём есть смысл говорить подробно.
// skipped — не отправлено: пока ждало очереди, сохранили новее.
export type SaveResult =
  | {status: 'saved'; isLatest: boolean}
  | {status: 'failed'; error: unknown; isLatest: boolean}
  | {status: 'skipped'};

export interface SettingsApi {
  getSettings: () => Promise<Settings>;
  saveSettings: (settings: Settings) => Promise<unknown>;
}

// saved — что точно лежит в плате; saving — отправлено, но ещё не подтверждено.
export interface SettingsSnapshot {
  saved: Settings | null;
  saving: Settings | null;
}

interface QueuedSave {
  settings: Settings;
  resolve: (result: SaveResult) => void;
}

// Загрузка и сохранение настроек без React, чтобы порядок ответов можно было проверить тестом.
export class SettingsSync {
  #api: SettingsApi;
  #onChange: (snapshot: SettingsSnapshot) => void;
  #saved: Settings | null = null;
  #saving: Settings | null = null;
  // Растёт с каждым удачным сохранением. Загрузка, начатая раньше, принесёт старое.
  #generation = 0;
  #queued: QueuedSave | null = null;
  #isSending = false;

  constructor(api: SettingsApi, onChange: (snapshot: SettingsSnapshot) => void) {
    this.#api = api;
    this.#onChange = onChange;
  }

  // Загрузку обогнало сохранение — отдаём сохранённое, а не то, что было до него.
  async fetch() {
    const generation = this.#generation;
    const loaded = await this.#api.getSettings();
    if (generation !== this.#generation) return this.#saved ?? loaded;
    this.#saved = loaded;
    this.#notify();
    return loaded;
  }

  // Окно открыли, пока плата сохраняет: показываем то, что ей отправили, а не прежнее.
  load() {
    return this.#saving ? Promise.resolve(this.#saving) : this.fetch();
  }

  // Сохранения идут по одному, как выбор режима: иначе ответы могли бы прийти не по порядку.
  // Из ждущих важно только последнее: в каждом настройки целиком.
  save(settings: Settings) {
    return new Promise<SaveResult>(resolve => {
      this.#queued?.resolve({status: 'skipped'});
      this.#queued = {settings, resolve};
      this.#saving = settings;
      this.#notify();
      void this.#sendQueued();
    });
  }

  async #sendQueued() {
    if (this.#isSending) return;
    this.#isSending = true;
    while (this.#queued) {
      const {settings, resolve} = this.#queued;
      this.#queued = null;
      try {
        await this.#api.saveSettings(settings);
        this.#generation += 1;
        this.#saved = settings;
        resolve({status: 'saved', isLatest: !this.#queued});
      } catch (error) {
        resolve({status: 'failed', error, isLatest: !this.#queued});
      }
    }
    this.#isSending = false;
    this.#saving = null;
    this.#notify();
  }

  #notify() {
    this.#onChange({saved: this.#saved, saving: this.#saving});
  }
}
