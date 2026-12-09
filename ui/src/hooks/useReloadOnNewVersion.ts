import {useEffect, useRef} from 'react';

// Плату прошили с другого устройства: страница берёт новый пульт. isBlocked — сейчас нельзя,
// человек что-то вводит или загружает; перезагрузимся, когда закончит.
export function useReloadOnNewVersion(version: string | undefined, isBlocked: boolean) {
  const firstVersionRef = useRef<string>(undefined);

  useEffect(() => {
    firstVersionRef.current ??= version;
    // Версия пропала — плата откатилась к прошивке до 0.15.0, там своя страница.
    if (version !== firstVersionRef.current && !isBlocked) location.reload();
  }, [version, isBlocked]);
}
