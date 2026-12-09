import {useState} from 'react';

import {boardApi, type UploadResult} from '../board/boardApi';
import {useNotifications} from '../notifications/notificationsContext';

interface Options {
  onUploadingChange: (isUploading: boolean) => void;
  onInstalled: () => void;
}

export function useFirmwareUpload({onUploadingChange, onInstalled}: Options) {
  const {announce, notify, notifyError} = useNotifications();
  const [percent, setPercent] = useState<number | null>(null); // null — ещё не загружали

  const finish = (result: UploadResult) => {
    onInstalled();
    if (result === 'installed') {
      notify('Прошивка загружена. Не выключайте плату полторы минуты', {isSticky: true});
    } else {
      notifyError('Файл отправлен, но ответ не пришёл. Проверьте версию в «Системе»');
    }
  };

  const upload = async (file: File) => {
    announce('Загружаю прошивку');
    onUploadingChange(true);
    setPercent(0);
    try {
      finish(await boardApi.uploadFirmware(file, setPercent));
    } catch (error) {
      notifyError(error);
    } finally {
      onUploadingChange(false);
    }
  };

  return {percent, upload};
}
