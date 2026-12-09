import {useEffect, useState} from 'react';

import {boardApi} from './boardApi';
import {SettingsSync, type SettingsSnapshot} from './settingsSync';
import type {Settings} from './types';

// isOnline: настройки нужны и главному экрану, поэтому загружаются, как только есть связь.
export function useSettings(isOnline: boolean) {
  const [snapshot, setSnapshot] = useState<SettingsSnapshot>({saved: null, saving: null});
  // Один на всё время страницы: функции не меняются и не перерисовывают окно настроек.
  const [{sync, loadSettings, saveSettings}] = useState(() => {
    const created = new SettingsSync(boardApi, setSnapshot);
    return {
      sync: created,
      loadSettings: () => created.load(),
      saveSettings: (settings: Settings) => created.save(settings),
    };
  });

  // Не ответит — повторим при следующем подключении, а пока хватит значений по умолчанию.
  const isNeeded = isOnline && snapshot.saved === null;
  useEffect(() => {
    if (isNeeded) sync.fetch().catch(() => {});
  }, [isNeeded, sync]);

  return {
    // Отправленные, но ещё не подтверждённые видно сразу: таблица реле на ступенях, поток.
    settings: snapshot.saving ?? snapshot.saved,
    loadSettings,
    saveSettings,
  };
}
