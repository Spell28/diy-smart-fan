import {useEffect, useRef} from 'react';

import type {FanState} from './board/boardReducer';
import type {BoardStatus} from './board/types';
import {getDeviceLinks} from './components/deviceLinkText';
import {getSpokenText} from './components/fanText';
import {useNotifications} from './notifications/notificationsContext';
import {useAnnounceChange} from './notifications/useAnnounceChange';

function useConnectionAnnouncements(isOffline: boolean) {
  const {announce, announceUrgently} = useNotifications();
  const wasOfflineRef = useRef(false);

  useEffect(() => {
    if (wasOfflineRef.current === isOffline) return;
    wasOfflineRef.current = isOffline;
    if (isOffline) announceUrgently('Нет связи с вентилятором, переподключаюсь');
    else announce('Связь с вентилятором есть');
  }, [announce, announceUrgently, isOffline]);
}

// Всё, о чём диктор говорит сам. На уровне App, чтобы не зависело от выбранного вида пульта.
export function useBoardAnnouncements(status: BoardStatus | null, fan: FanState) {
  const [trainer, heart, phone] = getDeviceLinks(status);
  useConnectionAnnouncements(fan.isOffline);
  useAnnounceChange(status && trainer.text);
  useAnnounceChange(status && heart.text);
  useAnnounceChange(status && phone.text);
  useAnnounceChange(getSpokenText(fan));
}
