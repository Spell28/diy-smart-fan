import {useState} from 'react';

import {boardApi} from '../board/boardApi';
import {usePolling} from '../hooks/usePolling';
import {JournalFeed, type JournalView} from './journalFeed';

const POLL_MS = 1000;

// Строки журнала платы. Новые подгружаются, пока isActive и нет паузы.
export function useJournal(isActive: boolean) {
  const [view, setView] = useState<JournalView>({lines: [], isLoaded: false});
  const [isPaused, setIsPaused] = useState(false);
  // Один на всё время страницы: журнал не теряется, когда окно закрыли.
  const [{feed, clear}] = useState(() => {
    const created = new JournalFeed(boardApi.getLog, setView);
    return {feed: created, clear: (request: () => Promise<unknown>) => created.clear(request)};
  });

  // Об обрыве сообщает опрос состояния платы, вторая подсказка не нужна.
  usePolling(() => feed.loadNew().catch(() => {}), POLL_MS, isActive && !isPaused);

  return {...view, isPaused, setIsPaused, clear};
}
