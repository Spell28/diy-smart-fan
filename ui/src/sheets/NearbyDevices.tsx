import type {Devices, NearbyDevice, OwnDevice} from '../board/types';
import {Icon} from '../components/Icon';
import {Skeleton} from '../components/Skeleton';
import {formatLastSeen} from '../lib/format';
import {DEVICE_KINDS} from './deviceKinds';
import {SignalBars} from './SignalBars';

interface RowProps {
  device: NearbyDevice;
  ownDevice: OwnDevice; // своё устройство того же вида
  onSelect: (device: NearbyDevice) => void;
}

function NearbyRow({device, ownDevice, onSelect}: RowProps) {
  const isConnected = ownDevice.connected && ownDevice.address === device.address;
  const isChosen = ownDevice.saved === device.address;
  return (
    <li className="nearby__item">
      <Icon name={DEVICE_KINDS[device.kind].icon} />
      <div className="nearby__info">
        <b className="nearby__name">{device.name || 'без имени'}</b>
        <br />
        <small className="nearby__details">
          {device.address} · {isConnected ? 'на связи' : formatLastSeen(device.age)}
        </small>
      </div>
      <SignalBars rssi={device.rssi} />
      {isChosen ? (
        <span
          className="button button--small button--chosen"
          role="img"
          aria-label="Выбрано"
          title="Это устройство выбрано"
        >
          <Icon name="check" />
        </span>
      ) : (
        <button
          className="button button--small"
          onClick={() => onSelect(device)}
          aria-label={`Выбрать ${device.name || device.address}`}
          title="Подключаться к этому устройству"
        >
          Выбрать
        </button>
      )}
    </li>
  );
}

// Первый ответ платы ещё не пришёл: место под свои станок и пульсометр и ещё одно устройство.
const SKELETON_ROWS = 3;

function SkeletonRows() {
  return Array.from({length: SKELETON_ROWS}, (_item, index) => (
    <li className="nearby__item" key={index} aria-hidden="true">
      <Icon name="bike" className="nearby__placeholder-icon" />
      <div className="nearby__info">
        <b className="nearby__name">
          <Skeleton chars={14} />
        </b>
        <br />
        <small className="nearby__details">
          <Skeleton chars={22} />
        </small>
      </div>
      <Skeleton className="skeleton--button" />
    </li>
  ));
}

function EmptyRow({devices, hasScanned}: {devices: Devices; hasScanned: boolean}) {
  if (devices.scanning) return <li className="nearby__empty">Ищу…</li>;
  return (
    <li className="nearby__empty">
      {hasScanned
        ? 'Никого не нашлось. Включите станок, наденьте ремень и нажмите «Искать» ещё раз'
        : 'Поиск ещё не запускали — нажмите «Искать»'}
    </li>
  );
}

interface Props {
  devices: Devices | null;
  hasScanned: boolean; // искали с тех пор, как открыли пульт
  onSelect: (device: NearbyDevice) => void;
}

export function NearbyDevices({devices, hasScanned, onSelect}: Props) {
  if (!devices) return <SkeletonRows />;
  if (!devices.nearby.length) return <EmptyRow devices={devices} hasScanned={hasScanned} />;
  return devices.nearby.map(device => (
    <NearbyRow
      key={`${device.kind} ${device.address}`}
      device={device}
      ownDevice={devices[device.kind]}
      onSelect={onSelect}
    />
  ));
}
