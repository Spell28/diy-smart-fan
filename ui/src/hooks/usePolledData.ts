import {useState} from 'react';

import {useNotifications} from '../notifications/notificationsContext';
import {usePolling} from './usePolling';

interface Options {
  intervalMs: number;
  isActive: boolean;
  isFailureExpected?: boolean; // плата занята, об ошибках молчим
}

// Данные платы, которые обновляются, пока открыто окно. О сбое подсказка говорит один раз,
// дальше его показывает isStale: иначе диктор повторял бы ошибку с каждым опросом.
export function usePolledData<Data>(
  load: () => Promise<Data>,
  {intervalMs, isActive, isFailureExpected = false}: Options,
) {
  const {notifyError} = useNotifications();
  const [data, setData] = useState<Data | null>(null);
  const [isStale, setIsStale] = useState(false);

  const refresh = async (signal: AbortSignal) => {
    try {
      const loaded = await load();
      if (signal.aborted) return;
      setData(loaded);
      setIsStale(false);
    } catch (error) {
      if (signal.aborted || isFailureExpected) return;
      if (!isStale) notifyError(error);
      setIsStale(true);
    }
  };
  usePolling(refresh, intervalMs, isActive);

  return {data, setData, isStale};
}
