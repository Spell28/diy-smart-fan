import {createContext, useContext} from 'react';

export interface NotifyOptions {
  isSticky?: boolean; // не гаснет сама, только от следующей подсказки
}

export interface NotificationActions {
  // Только вслух, через экранный диктор. Urgently перебивает текущую речь.
  announce: (text: string) => void;
  announceUrgently: (text: string) => void;
  // Подсказка на экране и вслух.
  notify: (text: string, options?: NotifyOptions) => void;
  notifyError: (error: unknown) => void;
  // Выполняет действие, а его ошибку показывает подсказкой. Возвращает, удалось ли оно.
  attempt: (action: () => Promise<unknown>) => Promise<boolean>;
}

export interface NotificationState {
  toast: {text: string; isError: boolean; isVisible: boolean};
  politeSpeech: string;
  urgentSpeech: string;
}

export const NotificationActionsContext = createContext<NotificationActions | null>(null);
export const NotificationStateContext = createContext<NotificationState | null>(null);

function useRequired<Value>(value: Value | null): Value {
  if (value === null) throw new Error('Нужен NotificationsProvider');
  return value;
}

export const useNotifications = () => useRequired(useContext(NotificationActionsContext));
export const useNotificationState = () => useRequired(useContext(NotificationStateContext));
