import {expect, test} from 'vitest';

import type {Devices} from '../board/types';
import {applyDeviceChange} from './deviceChange';

const trainer = {name: 'Think', address: 'aa', saved: '', connected: true};
const devices: Devices = {
  scanning: false,
  phone: true,
  trainer,
  hr: {name: 'HR', address: 'bb', saved: 'bb', connected: true, fresh: true},
  nearby: [],
};
const other = {kind: 'trainer' as const, name: 'Other', address: 'cc', rssi: -60, age: 1};

test('выбранный станок отмечен сразу', () => {
  const selectedSame = applyDeviceChange(devices, {
    type: 'select',
    device: {...other, address: 'aa'},
  });
  expect(selectedSame.trainer).toEqual({...trainer, saved: 'aa'});

  // Другой станок: прежний сейчас отключится.
  const selectedOther = applyDeviceChange(devices, {type: 'select', device: other});
  expect(selectedOther.trainer).toEqual({
    name: 'Other',
    address: 'cc',
    saved: 'cc',
    connected: false,
  });
});

test('сброс, переподключение и поиск видны сразу, остальное не трогают', () => {
  expect(applyDeviceChange(devices, {type: 'forget', kind: 'hr'}).hr).toMatchObject({
    saved: '',
    connected: false,
  });
  const reconnecting = applyDeviceChange(devices, {type: 'reconnect', kind: 'trainer'});
  expect(reconnecting.trainer.connected).toBe(false);
  expect(reconnecting.hr).toBe(devices.hr);
  expect(applyDeviceChange(devices, {type: 'scan'}).scanning).toBe(true);
});
