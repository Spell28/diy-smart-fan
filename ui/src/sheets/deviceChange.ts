import type {DeviceKind, Devices, NearbyDevice} from '../board/types';

// Что человек нажал в «Устройствах». Список меняется сразу, а плата догоняет:
// не вышло — опрос вернёт то, что есть на самом деле.
export type DeviceChange =
  | {type: 'scan'}
  | {type: 'select'; device: NearbyDevice}
  | {type: 'forget'; kind: DeviceKind}
  | {type: 'reconnect'; kind: DeviceKind};

export function applyDeviceChange(devices: Devices, change: DeviceChange): Devices {
  switch (change.type) {
    case 'scan':
      return {...devices, scanning: true};
    case 'select': {
      const {kind, name, address} = change.device;
      const own = devices[kind];
      if (own.connected && own.address === address)
        return {...devices, [kind]: {...own, saved: address}};
      // На связи другое устройство — плата разорвёт связь и найдёт выбранное. В строке
      // уже новое имя: старое выглядело бы так, будто выбор не сработал.
      return {...devices, [kind]: {...own, name, address, saved: address, connected: false}};
    }
    // Забытое плата отключает: сама она подключается только к выбранным.
    case 'forget':
      return {...devices, [change.kind]: {...devices[change.kind], saved: '', connected: false}};
    case 'reconnect':
      return {...devices, [change.kind]: {...devices[change.kind], connected: false}};
  }
}
