import {memo, useRef, useState} from 'react';

import {boardApi} from '../board/boardApi';
import {usePolledData} from '../hooks/usePolledData';
import {createLatestRequest} from '../lib/latestRequest';
import {useNotifications} from '../notifications/notificationsContext';
import {Credits} from './Credits';
import {FirmwareSection} from './FirmwareSection';
import {Journal} from './Journal';
import {Sheet} from './Sheet';
import {StaleWarning} from './StaleWarning';
import {SystemStats} from './SystemStats';
import {useFirmwareUpload} from './useFirmwareUpload';
import {useFocusFallback} from './useFocusFallback';

const POLL_MS = 3000;

interface Props {
  isOpen: boolean;
  onClose: () => void;
  isUploading: boolean;
  onUploadingChange: (isUploading: boolean) => void;
  onFirmwareInstalled: () => void;
}

export const SystemSheet = memo(function SystemSheet({
  isOpen,
  onClose,
  isUploading,
  onUploadingChange,
  onFirmwareInstalled,
}: Props) {
  const titleRef = useRef<HTMLHeadingElement>(null);
  const focusHandlers = useFocusFallback(titleRef);
  const {notify, notifyError} = useNotifications();
  // Пока галочка «подробно» сохраняется, опрос её не перебивает. Нажали дважды —
  // показываем ответ только на последнее нажатие.
  const [savingVerbose, setSavingVerbose] = useState<boolean | null>(null);
  const [verboseRequests] = useState(createLatestRequest);
  const {
    data: system,
    setData: setSystem,
    isStale,
  } = usePolledData(boardApi.getSystem, {
    intervalMs: POLL_MS,
    isActive: isOpen,
    isFailureExpected: isUploading, // во время загрузки прошивки плата отвечает медленно
  });
  const {percent, upload} = useFirmwareUpload({
    onUploadingChange,
    onInstalled: () => {
      onClose();
      onFirmwareInstalled();
    },
  });

  const saveVerbose = async (verbose: boolean) => {
    const isLatest = verboseRequests.start();
    setSavingVerbose(verbose);
    try {
      await boardApi.setVerboseLog(verbose);
      if (!isLatest()) return;
      setSystem(current => current && {...current, verbose});
      notify(`Подробный журнал ${verbose ? 'включён' : 'выключен'}`);
    } catch (error) {
      if (isLatest()) notifyError(error);
    } finally {
      if (isLatest()) setSavingVerbose(null);
    }
  };

  return (
    <Sheet title="Система" isOpen={isOpen} onClose={onClose} titleRef={titleRef}>
      <div className="sheet__body" {...focusHandlers}>
        {isStale && <StaleWarning />}
        <SystemStats system={system} />
        <Journal
          isActive={isOpen}
          isVerbose={savingVerbose ?? system?.verbose ?? null}
          onVerboseChange={saveVerbose}
        />
        <FirmwareSection
          system={system}
          isUploading={isUploading}
          percent={percent}
          onUpload={upload}
          onRestart={onClose}
        />
        <Credits />
      </div>
    </Sheet>
  );
});
