import {boardApi} from '../board/boardApi';
import {Icon} from '../components/Icon';
import {useNotifications} from '../notifications/notificationsContext';
import {JournalLines} from './JournalLines';
import {useJournal} from './useJournal';

const CLEAR_QUESTION =
  'Очистить журнал? Записи сотрутся и из памяти вентилятора, вернуть их нельзя.';

const PAUSE_BUTTON = {
  running: {icon: 'pause', label: 'Пауза журнала', title: 'Остановить прокрутку журнала'},
  paused: {icon: 'play', label: 'Продолжить журнал', title: 'Продолжить прокрутку журнала'},
} as const;

interface Props {
  isActive: boolean;
  isVerbose: boolean | null; // null — плата ещё не сказала
  onVerboseChange: (isVerbose: boolean) => void;
}

export function Journal({isActive, isVerbose, onVerboseChange}: Props) {
  const {attempt, notify} = useNotifications();
  const {lines, isLoaded, isPaused, setIsPaused, clear} = useJournal(isActive);
  const pauseButton = isPaused ? PAUSE_BUTTON.paused : PAUSE_BUTTON.running;

  const clearJournal = () => {
    if (!confirm(CLEAR_QUESTION)) return;
    setIsPaused(false);
    void attempt(async () => {
      await clear(boardApi.clearLog);
      notify('Журнал очищен');
    });
  };

  return (
    <section className="journal">
      <div className="journal__head">
        <h3 className="sheet__subtitle journal__title">Журнал</h3>
        <label className="journal__toggle" title="Писать в журнал каждую команду приложения станку">
          <input
            className="checkbox"
            type="checkbox"
            id="verbose"
            checked={isVerbose ?? false}
            disabled={isVerbose === null}
            onChange={event => onVerboseChange(event.target.checked)}
          />{' '}
          подробно
        </label>
        <button
          className="button button--small button--icon"
          onClick={() => setIsPaused(!isPaused)}
          aria-label={pauseButton.label}
          title={pauseButton.title}
        >
          <Icon name={pauseButton.icon} />
        </button>
        <button
          className="button button--small button--icon button--danger"
          onClick={clearJournal}
          aria-label="Очистить журнал"
          title="Очистить журнал"
        >
          <Icon name="trash" />
        </button>
      </div>
      <JournalLines lines={lines} isLoaded={isLoaded} />
    </section>
  );
}
