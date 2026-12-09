import type {DeviceKind, Devices, OwnDevice} from '../board/types';
import {DEVICE_KINDS} from './deviceKinds';

// У станка fresh нет, а прошивка до 0.15.0 не присылает его и для пульсометра.
export const isSilent = ({connected, fresh}: OwnDevice) => connected && fresh === false;

export function getStateText(device: OwnDevice) {
  const {connected, saved} = device;
  if (isSilent(device)) return 'на связи, пульса нет: поправьте или смочите ремень';
  if (connected) return 'на связи';
  return saved ? 'ищу выбранный' : 'не выбран: нажмите «Искать» и «Выбрать»';
}

// Мост виден телефону, только когда подключён станок: MyWhoosh ждёт от него мощность.
export function getPhoneText({phone, trainer}: Devices) {
  if (phone) return 'MyWhoosh подключён';
  if (!trainer.saved) return 'ждёт станок: сначала выберите его выше';
  if (!trainer.connected) return 'MyWhoosh увидит вентилятор, когда подключится станок';
  return 'не подключён: в MyWhoosh выберите устройство с именем станка';
}

// «станок «Think X222»»; без имени — по адресу.
function getNamed(device: OwnDevice, kind: DeviceKind) {
  const name = device.name || device.saved;
  return `${DEVICE_KINDS[kind].accusative}${name ? ` «${name}»` : ''}`;
}

export const getForgetQuestion = (device: OwnDevice, kind: DeviceKind) =>
  `Забыть ${getNamed(device, kind)}? ` +
  'Он отключится, и вентилятор больше сам к нему не подключится.';

export const getForgottenText = (kind: DeviceKind) =>
  `${DEVICE_KINDS[kind].name} забыт. Чтобы выбрать снова, нажмите «Искать», потом «Выбрать»`;

// Команда не прошла, а список уже вернулся к правде: что не так и что на самом деле сейчас.
export function getDeviceRollbackText(error: string, devices: Devices | null, kind?: DeviceKind) {
  if (!devices || !kind) return `Не вышло: ${error}`;
  const device = devices[kind];
  return `Не вышло: ${error}. Сейчас: ${getNamed(device, kind)} — ${getStateText(device)}`;
}
