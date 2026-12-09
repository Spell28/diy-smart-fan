import type {LogLine, LogPage} from '../board/types';

const MAX_LINES = 2000;

export interface JournalView {
  lines: LogLine[];
  isLoaded: boolean; // первая страница пришла
}

// Строки журнала платы без React, чтобы порядок ответов можно было проверить тестом.
export class JournalFeed {
  #getLog: (afterSequence: number) => Promise<LogPage>;
  #onChange: (view: JournalView) => void;
  #view: JournalView = {lines: [], isLoaded: false};
  #journalId = 0;
  #lastSequence = 0;
  // Растёт при очистке: страница, запрошенная раньше, несёт уже стёртые строки.
  #generation = 0;
  // Окно могли закрыть и открыть снова, пока запрос в пути: второй задвоил бы строки.
  #isLoading = false;

  constructor(
    getLog: (afterSequence: number) => Promise<LogPage>,
    onChange: (view: JournalView) => void,
  ) {
    this.#getLog = getLog;
    this.#onChange = onChange;
  }

  async loadNew() {
    if (this.#isLoading) return;
    this.#isLoading = true;
    const generation = this.#generation;
    try {
      while (generation === this.#generation && (await this.#loadPage(generation)));
    } finally {
      if (generation === this.#generation) this.#isLoading = false;
    }
  }

  // Строки пропадают сразу. Пока плата стирает, опрос их не вернёт; не вышло — следующий
  // опрос загрузит журнал с начала.
  async clear(request: () => Promise<unknown>) {
    this.#generation += 1;
    const generation = this.#generation;
    this.#isLoading = true;
    this.#lastSequence = 0;
    this.#update({lines: []});
    try {
      await request();
    } finally {
      if (generation === this.#generation) this.#isLoading = false;
    }
    await this.loadNew();
  }

  // Возвращает, нужно ли запросить ещё.
  async #loadPage(generation: number) {
    const requestedAfter = this.#lastSequence;
    const page = await this.#getLog(requestedAfter);
    if (generation !== this.#generation) return false;
    this.#update({isLoaded: true});

    // Плата перезапустилась, установила часы или журнал очистили: показываем его заново с начала.
    if (page.id !== this.#journalId) {
      this.#journalId = page.id;
      this.#lastSequence = 0;
      this.#update({lines: []});
      // Эти строки — из середины нового журнала.
      if (requestedAfter > 0) return true;
    }

    const lastLine = page.lines[page.lines.length - 1];
    if (lastLine) {
      [this.#lastSequence] = lastLine;
      this.#update({lines: [...this.#view.lines, ...page.lines].slice(-MAX_LINES)});
    }
    return page.more;
  }

  #update(changes: Partial<JournalView>) {
    this.#view = {...this.#view, ...changes};
    this.#onChange(this.#view);
  }
}
