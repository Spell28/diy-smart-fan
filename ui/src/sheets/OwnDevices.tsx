import type {ReactNode} from 'react';

import type {DeviceKind, Devices} from '../board/types';
import {Icon, type IconName} from '../components/Icon';
import {Skeleton} from '../components/Skeleton';
import {classNames} from '../lib/classNames';
import {DEVICE_KINDS} from './deviceKinds';
import {getPhoneText, getStateText, isSilent} from './deviceText';

interface RowProps {
  icon: IconName;
  name: ReactNode;
  details: ReactNode;
  isConnected: boolean;
  isWarning?: boolean;
  children?: ReactNode;
}

function DeviceRow({icon, name, details, isConnected, isWarning, children}: RowProps) {
  return (
    <li className="device">
      <Icon name={icon} className="device__icon" />
      <div className="device__info">
        <b className="device__name">{name}</b> <small className="device__details">{details}</small>
      </div>
      <span
        className={classNames(
          'device__status',
          isConnected && 'device__status--ok',
          isWarning && 'device__status--warn',
        )}
      />
      {children}
    </li>
  );
}

// Пока плата не ответила: те же три строки, вместо имён и состояния — заглушки. Высоту
// карточки держит min-height (devices.css): текст состояния бывает и в одну строку, и в две.
export function OwnDevicesSkeleton() {
  const name = <Skeleton chars={12} />;
  // У станка и пульсометра ещё адрес выбранного: обычно он переносится на вторую строку.
  const stateWithAddress = (
    <>
      <Skeleton chars={9} /> <Skeleton chars={17} />
    </>
  );
  // Кнопки те же, но пока неактивны: строка той же ширины, текст переносится так же.
  const buttons = (
    <>
      <button className="button button--small button--icon" disabled aria-hidden="true">
        <Icon name="refresh" className="device__icon" />
      </button>
      <button
        className="button button--small button--icon device__forget"
        disabled
        aria-hidden="true"
      >
        <Icon name="trash" className="device__icon" />
      </button>
    </>
  );
  return (
    <>
      <DeviceRow icon="bike" name={name} details={stateWithAddress} isConnected={false}>
        {buttons}
      </DeviceRow>
      <DeviceRow icon="heart" name={name} details={stateWithAddress} isConnected={false}>
        {buttons}
      </DeviceRow>
      <DeviceRow icon="phone" name={name} details={<Skeleton chars={26} />} isConnected={false} />
    </>
  );
}

interface Props {
  devices: Devices;
  onReconnect: (kind: DeviceKind) => void;
  onForget: (kind: DeviceKind) => void;
}

export function OwnDevices({devices, onReconnect, onForget}: Props) {
  const renderDevice = (kind: DeviceKind) => {
    const device = devices[kind];
    const {icon, name, accusative} = DEVICE_KINDS[kind];
    return (
      <DeviceRow
        icon={icon}
        name={device.name || name}
        details={[getStateText(device), device.saved].filter(Boolean).join(' · ')}
        isConnected={device.connected}
        isWarning={isSilent(device)}
      >
        <button
          className="button button--small button--icon"
          disabled={!device.connected}
          onClick={() => onReconnect(kind)}
          aria-label={`Переподключить ${accusative}`}
          title="Разорвать связь и подключиться заново"
        >
          <Icon name="refresh" className="device__icon" />
        </button>
        {/* Дальше от «Переподключить»: промах стоил бы выбора устройства */}
        <button
          className="button button--small button--icon device__forget"
          disabled={!device.saved}
          onClick={() => onForget(kind)}
          aria-label={`Забыть ${accusative}`}
          title="Забыть: отключится, и вентилятор сам к нему больше не подключится"
        >
          <Icon name="trash" className="device__icon" />
        </button>
      </DeviceRow>
    );
  };

  return (
    <>
      {renderDevice('trainer')}
      {renderDevice('hr')}
      <DeviceRow
        icon="phone"
        name="Телефон"
        details={getPhoneText(devices)}
        isConnected={devices.phone}
      />
    </>
  );
}
