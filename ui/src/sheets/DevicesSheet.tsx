import {memo, startTransition, useEffect, useOptimistic, useRef, useState} from 'react';

import {boardApi} from '../board/boardApi';
import type {DeviceKind, Devices, NearbyDevice} from '../board/types';
import {Icon} from '../components/Icon';
import {usePolledData} from '../hooks/usePolledData';
import {getErrorText} from '../lib/format';
import {useNotifications} from '../notifications/notificationsContext';
import {applyDeviceChange, type DeviceChange} from './deviceChange';
import {DEVICE_KINDS} from './deviceKinds';
import {getDeviceRollbackText, getForgetQuestion, getForgottenText} from './deviceText';
import {NearbyDevices} from './NearbyDevices';
import {OwnDevices, OwnDevicesSkeleton} from './OwnDevices';
import {Sheet} from './Sheet';
import {StaleWarning} from './StaleWarning';
import {useFocusFallback} from './useFocusFallback';

const POLL_MS = 1500;

// Говорит вслух, когда плата закончила поиск.
function useScanAnnouncement(devices: Devices | null) {
  const {announce} = useNotifications();
  const wasScanningRef = useRef(false);

  useEffect(() => {
    if (!devices) return;
    if (wasScanningRef.current && !devices.scanning) {
      announce(`Поиск закончен, устройств рядом: ${devices.nearby.length}`);
    }
    wasScanningRef.current = devices.scanning;
  }, [announce, devices]);
}

// Какого устройства касается команда; у поиска — никакого.
function getKind(change: DeviceChange) {
  if (change.type === 'select') return change.device.kind;
  return change.type === 'scan' ? undefined : change.kind;
}

interface Props {
  isOpen: boolean;
  onClose: () => void;
}

export const DevicesSheet = memo(function DevicesSheet({isOpen, onClose}: Props) {
  const {notify, notifyError} = useNotifications();
  const titleRef = useRef<HTMLHeadingElement>(null);
  const focusHandlers = useFocusFallback(titleRef);
  // Искали ли с тех пор, как открыли пульт: пустой список значит разное.
  const [hasScanned, setHasScanned] = useState(false);

  const {
    data: devices,
    setData: setDevices,
    isStale,
  } = usePolledData(boardApi.getDevices, {intervalMs: POLL_MS, isActive: isOpen});
  useScanAnnouncement(devices);
  // Нажатое видно сразу. Пока плата отвечает, опрос его не перебивает; не вышло — список вернётся.
  const [shownDevices, showChange] = useOptimistic(
    devices,
    (current: Devices | null, change: DeviceChange) =>
      current && applyDeviceChange(current, change),
  );

  // Список ещё не пришёл, а поиск уже нажали: крутим значок и без списка.
  const [isScanShown, showScan] = useOptimistic(false);

  const run = (change: DeviceChange, request: () => Promise<unknown>, doneText: string) =>
    startTransition(async () => {
      showChange(change);
      if (change.type === 'scan') showScan(true);
      try {
        await request();
      } catch (error) {
        // Список вернётся к тому, что было: говорим, что не вышло и что сейчас на самом деле.
        notifyError(getDeviceRollbackText(getErrorText(error), devices, getKind(change)));
        return;
      }
      notify(doneText);
      // Свежий список — до конца перехода, иначе на миг показался бы старый. Плата команду
      // уже приняла: не ответит на опрос — нажатое остаётся, а не откатывается.
      try {
        const fresh = await boardApi.getDevices();
        startTransition(() => setDevices(fresh));
      } catch {
        startTransition(() => setDevices(current => current && applyDeviceChange(current, change)));
      }
    });

  const startScan = () => {
    setHasScanned(true);
    run({type: 'scan'}, boardApi.scanDevices, 'Ищу 5 секунд…');
  };
  const reconnect = (kind: DeviceKind) =>
    run(
      {type: 'reconnect', kind},
      () => boardApi.reconnectDevice(kind),
      `${DEVICE_KINDS[kind].name}: переподключаю`,
    );
  const forget = (kind: DeviceKind) => {
    if (shownDevices && !confirm(getForgetQuestion(shownDevices[kind], kind))) return;
    run({type: 'forget', kind}, () => boardApi.forgetDevice(kind), getForgottenText(kind));
  };
  const select = (device: NearbyDevice) =>
    run(
      {type: 'select', device},
      () => boardApi.selectDevice(device.kind, device.address),
      `${DEVICE_KINDS[device.kind].name} выбран, подключаюсь`,
    );

  const isScanning = isScanShown || Boolean(shownDevices?.scanning);
  // Подпись видна: по ней кнопку называют подсказки, а значок поиска не всем понятен.
  const scanButton = (
    <button
      className="button button--small sheet__action"
      onClick={startScan}
      title="Искать станки и пульсометры рядом (5 с)"
    >
      <Icon name={isScanning ? 'refresh' : 'search'} className={isScanning ? 'icon--spin' : ''} />
      Искать
    </button>
  );

  return (
    <Sheet
      title="Устройства"
      isOpen={isOpen}
      onClose={onClose}
      titleRef={titleRef}
      headerAction={scanButton}
    >
      <div className="sheet__body" {...focusHandlers}>
        {isStale && <StaleWarning />}
        <ul className="devices" aria-label="Свои устройства" aria-busy={!shownDevices}>
          {shownDevices ? (
            <OwnDevices devices={shownDevices} onReconnect={reconnect} onForget={forget} />
          ) : (
            <OwnDevicesSkeleton />
          )}
        </ul>
        <h3 className="sheet__subtitle" id="nearbyTitle">
          Рядом
        </h3>
        <ul className="nearby" aria-labelledby="nearbyTitle" aria-busy={!shownDevices}>
          <NearbyDevices devices={shownDevices} hasScanned={hasScanned} onSelect={select} />
        </ul>
        <p className="note">
          Сам вентилятор подключается только к выбранным станку и пульсометру. Новое устройство
          найдите кнопкой «Искать» и нажмите «Выбрать».
        </p>
      </div>
    </Sheet>
  );
});
