import {useCallback, useMemo, useRef, useState, type ReactNode} from 'react';

import {
  NotificationActionsContext,
  NotificationStateContext,
  type NotificationActions,
  type NotifyOptions,
} from './notificationsContext';
import {useSpeech} from './useSpeech';

const TOAST_MS = 2600;
const ERROR_TOAST_MS = 6000; // ошибку дольше читать: в ней ещё и что делать

export function NotificationsProvider({children}: {children: ReactNode}) {
  const [politeSpeech, announce] = useSpeech();
  const [urgentSpeech, announceUrgently] = useSpeech();
  const [toast, setToast] = useState({text: '', isError: false, isVisible: false});
  const toastTimerRef = useRef(0);

  const showToast = useCallback((text: string, isError: boolean, isSticky = false) => {
    setToast({text, isError, isVisible: true});
    clearTimeout(toastTimerRef.current);
    if (isSticky) return;
    toastTimerRef.current = window.setTimeout(
      () => setToast(shown => ({...shown, isError: false, isVisible: false})),
      isError ? ERROR_TOAST_MS : TOAST_MS,
    );
  }, []);

  // Действия не меняются, поэтому подсказка не перерисовывает тех, кто их вызывает.
  const actions = useMemo<NotificationActions>(() => {
    const notify = (text: string, {isSticky}: NotifyOptions = {}) => {
      showToast(text, false, isSticky);
      announce(text);
    };
    const notifyError = (error: unknown) => {
      const text = error instanceof Error ? error.message : String(error);
      showToast(text, true);
      announceUrgently(text);
    };
    const attempt = async (action: () => Promise<unknown>) => {
      try {
        await action();
        return true;
      } catch (error) {
        notifyError(error);
        return false;
      }
    };
    return {announce, announceUrgently, notify, notifyError, attempt};
  }, [announce, announceUrgently, showToast]);

  const state = useMemo(
    () => ({toast, politeSpeech, urgentSpeech}),
    [toast, politeSpeech, urgentSpeech],
  );

  return (
    <NotificationActionsContext value={actions}>
      <NotificationStateContext value={state}>{children}</NotificationStateContext>
    </NotificationActionsContext>
  );
}
