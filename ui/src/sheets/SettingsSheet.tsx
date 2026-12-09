import {memo, useEffect, useLayoutEffect, useRef, useState, type RefObject} from 'react';

import type {SaveResult} from '../board/settingsSync';
import type {Settings} from '../board/types';
import {getErrorText} from '../lib/format';
import {useNotifications} from '../notifications/notificationsContext';
import type {ScreenName} from '../screens/screenChoice';
import {confirmDiscard} from './confirmDiscard';
import {SettingsForm} from './SettingsForm';
import {SettingsSkeleton} from './SettingsSkeleton';
import {Sheet} from './Sheet';
import {useFocusFallback} from './useFocusFallback';

interface Props {
  isOpen: boolean;
  onClose: () => void;
  onReopen: () => void; // плата не приняла сохранённое — вернуть окно с правками
  hasUnsavedChanges: boolean;
  onUnsavedChange: (hasUnsavedChanges: boolean) => void;
  loadSettings: () => Promise<Settings>;
  saveSettings: (settings: Settings) => Promise<SaveResult>;
  screen: ScreenName;
  onScreenChange: (screen: ScreenName) => void;
}

// Правки, которые плата не приняла. id растёт с каждым отказом: форма создаётся заново.
interface Rejection {
  id: number;
  settings: Settings;
  error: string;
}

interface ContentProps {
  rejection: Rejection | null;
  onDiscardRejection: () => void;
  onUnsavedChange: (hasUnsavedChanges: boolean) => void;
  loadSettings: () => Promise<Settings>;
  onSave: (settings: Settings) => void;
  screen: ScreenName;
  onScreenChange: (screen: ScreenName) => void;
  titleRef: RefObject<HTMLHeadingElement | null>;
}

// Окно могли открыть и через час после отказа: видно, что в полях не настройки вентилятора.
function RejectionNotice({rejection, onDiscard}: {rejection: Rejection; onDiscard: () => void}) {
  return (
    <div className="sheet__notice">
      <p className="sheet__notice-text">
        Не сохранено: {rejection.error}. В полях ваши правки, а не настройки вентилятора.
      </p>
      <button className="button button--small" type="button" onClick={onDiscard}>
        Показать настройки вентилятора
      </button>
    </div>
  );
}

// Живёт, пока окно открыто: каждый раз начинает с настроек платы, брошенные правки пропадают.
// Исключение — правки, которые плата не приняла: окно открывается с ними и с пометкой.
function SettingsContent({
  rejection,
  onDiscardRejection,
  onUnsavedChange,
  loadSettings,
  onSave,
  screen,
  onScreenChange,
  titleRef,
}: ContentProps) {
  const focusHandlers = useFocusFallback(titleRef); // «Повторить» после нажатия пропадает
  const [settings, setSettings] = useState(rejection?.settings ?? null);
  const [error, setError] = useState<string | null>(null);
  const [attemptNumber, setAttemptNumber] = useState(1);

  useEffect(() => {
    if (rejection) {
      onUnsavedChange(true);
      return;
    }
    let isCancelled = false;
    loadSettings().then(
      loaded => !isCancelled && setSettings(loaded),
      (reason: Error) => !isCancelled && setError(reason.message),
    );
    return () => {
      isCancelled = true;
    };
  }, [attemptNumber, loadSettings, onUnsavedChange, rejection]);

  const retry = () => {
    setError(null);
    setAttemptNumber(attemptNumber + 1);
  };

  return (
    <div className="sheet__content" {...focusHandlers}>
      {settings ? (
        <SettingsForm
          initialSettings={settings}
          notice={
            rejection && <RejectionNotice rejection={rejection} onDiscard={onDiscardRejection} />
          }
          screen={screen}
          onScreenChange={onScreenChange}
          onEdit={() => onUnsavedChange(true)}
          onSave={onSave}
        />
      ) : (
        <SettingsSkeleton
          error={error}
          onRetry={retry}
          screen={screen}
          onScreenChange={onScreenChange}
        />
      )}
    </div>
  );
}

export const SettingsSheet = memo(function SettingsSheet({
  isOpen,
  onClose,
  onReopen,
  hasUnsavedChanges,
  saveSettings,
  onScreenChange,
  onUnsavedChange,
  ...contentProps
}: Props) {
  const titleRef = useRef<HTMLHeadingElement>(null);
  const {notify, notifyError} = useNotifications();
  const [rejection, setRejection] = useState<Rejection | null>(null);
  // Ответ платы приходит позже: смотреть надо на то, что открыто сейчас, а не при нажатии.
  const currentRef = useRef({isOpen, hasUnsavedChanges});
  useLayoutEffect(() => {
    currentRef.current = {isOpen, hasUnsavedChanges};
  });

  // Форму создали заново, пока окно открыто: фокус был в старой и не должен потеряться.
  useLayoutEffect(() => {
    const dialog = titleRef.current?.closest('dialog');
    if (currentRef.current.isOpen && dialog && !dialog.contains(document.activeElement)) {
      titleRef.current?.focus();
    }
  }, [rejection]);

  const close = () => {
    setRejection(null);
    onClose();
  };

  const discardRejection = () => {
    setRejection(null);
    onUnsavedChange(false);
  };

  // Плата отказала. Отказ раннего сохранения не важен: после него ушло новое.
  // Окно с правками человек уже открыл и меняет — их не трогаем, хватит подсказки.
  // Открыто другое окно — пометка дождётся, когда откроют «Настройки».
  const handleSaveResult = (settings: Settings, result: SaveResult) => {
    if (result.status === 'skipped') return;
    if (result.status === 'saved') {
      if (result.isLatest) notify('Настройки сохранены');
      return;
    }
    notifyError(result.error);
    const current = currentRef.current;
    if (!result.isLatest || (current.isOpen && current.hasUnsavedChanges)) return;
    setRejection(previous => ({
      id: (previous?.id ?? 0) + 1,
      settings,
      error: getErrorText(result.error),
    }));
    onReopen();
  };

  // Окно закрывается сразу, новые настройки уже действуют на экране. Плата откажет — окно
  // откроется снова с теми же правками, а подсказка скажет, что не так.
  const save = (settings: Settings) => {
    close();
    void saveSettings(settings).then(result => handleSaveResult(settings, result));
  };

  // Новый вид открывается сразу, поэтому окно закрывается, а с ним пропадают и правки.
  const changeScreen = (screen: ScreenName) => {
    if (!confirmDiscard(hasUnsavedChanges)) return;
    close();
    onScreenChange(screen);
  };

  return (
    <Sheet
      title="Настройки"
      isOpen={isOpen}
      onClose={close}
      hasUnsavedChanges={hasUnsavedChanges}
      titleRef={titleRef}
    >
      {isOpen && (
        <SettingsContent
          {...contentProps}
          key={rejection?.id ?? 0}
          rejection={rejection}
          onDiscardRejection={discardRejection}
          onUnsavedChange={onUnsavedChange}
          onSave={save}
          onScreenChange={changeScreen}
          titleRef={titleRef}
        />
      )}
    </Sheet>
  );
});
