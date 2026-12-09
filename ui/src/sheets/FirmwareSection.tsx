import {useRef, useState} from 'react';
import {flushSync} from 'react-dom';

import {boardApi} from '../board/boardApi';
import type {SystemInfo} from '../board/types';
import {Icon} from '../components/Icon';
import {Skeleton} from '../components/Skeleton';
import {classNames} from '../lib/classNames';
import {useMotion} from '../motion/motionContext';
import {useNotifications} from '../notifications/notificationsContext';

// Причина запуска бывает длинной и переносится: место под две строки.
const RESET_REASON_SKELETON = (
  <>
    <Skeleton chars={20} /> <Skeleton chars={22} />
  </>
);

const RESTART_QUESTION =
  'Перезапустить вентилятор? Станок и телефон переподключатся за ~20 секунд.';

interface Props {
  system: SystemInfo | null;
  isUploading: boolean;
  percent: number | null;
  onUpload: (file: File) => void;
  onRestart: () => void;
}

export function FirmwareSection({system, isUploading, percent, onUpload, onRestart}: Props) {
  const {attempt, notify, notifyError} = useNotifications();
  const {isReduced} = useMotion();
  const [isUploadOpen, setIsUploadOpen] = useState(false);
  const isLocked = system?.locked ?? false;
  const isVerifying = system?.verifying ?? false;
  const uploadRef = useRef<HTMLDivElement>(null);
  const fileRef = useRef<HTMLInputElement>(null);

  // Блок загрузки внизу окна. Прокрутить к нему можно, только когда он уже показан.
  const showUpload = () => {
    flushSync(() => setIsUploadOpen(true));
    uploadRef.current?.scrollIntoView({behavior: isReduced ? 'auto' : 'smooth', block: 'end'});
  };

  const pickFile = () => {
    showUpload();
    fileRef.current?.click();
  };

  const sendFile = () => {
    const file = fileRef.current?.files?.[0];
    if (file) onUpload(file);
    else notifyError('Сначала выберите файл firmware.bin');
  };

  const restart = () => {
    if (!confirm(RESTART_QUESTION)) return;
    // Окно закрывается сразу: ответ платы ничего не добавит. Откажет — скажет подсказка.
    onRestart();
    notify('Перезапускаю…');
    void attempt(boardApi.restart);
  };

  return (
    <section className="firmware">
      <h3 className="sheet__subtitle">Прошивка</h3>
      <div className="firmware__summary">
        <div className="firmware__info">
          <b className="firmware__version">
            {system ? `Версия ${system.version}` : <Skeleton chars={12} />}
          </b>{' '}
          <small className="firmware__details">
            последний запуск: {system ? system.resetReason : RESET_REASON_SKELETON}
          </small>
        </div>
        <button
          className="button button--small"
          disabled={isLocked || isVerifying}
          onClick={pickFile}
          title="Загрузить новую прошивку (файл firmware.bin)"
        >
          <Icon name="upload" /> Обновить
        </button>
        <button
          className="button button--small button--icon button--danger"
          disabled={isVerifying}
          onClick={restart}
          aria-label="Перезапустить"
          title="Перезапустить вентилятор"
        >
          <Icon name="restart" />
        </button>
      </div>
      {isVerifying && (
        <p className="note">
          Новая прошивка проверяется. Не выключайте плату полторы минуты, иначе вернётся прошлая.
        </p>
      )}
      {system?.rolledBackFrom && (
        <p className="note">
          Обновление {system.rolledBackFrom} не проработало полторы минуты, вернулась прошлая
          версия.
        </p>
      )}
      {isLocked && (
        <p className="note">
          Управление и обновление закрыты: в include/secrets.h нужны kAdminUser и свой kAdminPass от
          8 символов. Впишите их и прошейте плату по USB, вынув вилку вентилятора из розетки.
        </p>
      )}
      <div
        className={classNames('firmware__upload', isUploadOpen && 'firmware__upload--open')}
        ref={uploadRef}
      >
        <input
          className="firmware__file"
          type="file"
          id="firmwareFile"
          ref={fileRef}
          accept=".bin"
          onChange={showUpload}
          aria-label="Файл прошивки firmware.bin"
        />
        <p className="note">
          Файл <b>firmware.bin</b> из .pio/build/s3. Папка .pio скрытая: на маке в окне выбора
          нажмите Cmd+Shift+. (точка). На время обновления вентилятор выключится, потом плата
          перезапустится.
        </p>
        <button
          className="button button--primary button--full"
          disabled={isUploading || isVerifying}
          onClick={sendFile}
          title="Отправить выбранный файл в вентилятор"
        >
          <Icon name="upload" /> Загрузить
        </button>
        <progress
          className="firmware__progress"
          max={100}
          value={percent ?? 0}
          hidden={percent === null}
          aria-label="Загрузка прошивки"
        />
      </div>
    </section>
  );
}
