import {useEffect, useRef} from 'react';

import {useNotifications} from './notificationsContext';

// Говорит вслух только о переменах. null — значение ещё неизвестно, первое известное молчим.
export function useAnnounceChange(text: string | null) {
  const {announce} = useNotifications();
  const previousRef = useRef<string>(null);

  useEffect(() => {
    if (text === null) return;
    if (previousRef.current !== null && previousRef.current !== text) announce(text);
    previousRef.current = text;
  }, [announce, text]);
}
