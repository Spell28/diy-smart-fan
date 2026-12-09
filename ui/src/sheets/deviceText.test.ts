import {expect, test} from 'vitest';

import type {Devices} from '../board/types';
import {getDeviceRollbackText, getForgetQuestion, getPhoneText, getStateText} from './deviceText';

const devices: Devices = {
  scanning: false,
  phone: false,
  trainer: {name: 'Think', address: 'aa', saved: 'aa', connected: true},
  hr: {name: 'HR', address: 'bb', saved: '', connected: false},
  nearby: [],
};

test('строка телефона говорит, чего он ждёт', () => {
  expect(getPhoneText({...devices, phone: true})).toBe('MyWhoosh подключён');
  const notChosen = {...devices, trainer: {...devices.trainer, saved: '', connected: false}};
  expect(getPhoneText(notChosen)).toBe('ждёт станок: сначала выберите его выше');
  const away = {...devices, trainer: {...devices.trainer, connected: false}};
  expect(getPhoneText(away)).toBe('MyWhoosh увидит вентилятор, когда подключится станок');
  expect(getPhoneText(devices)).toMatch(/^не подключён/);
});

test('невыбранное устройство подсказывает, что нажать', () => {
  expect(getStateText(devices.hr)).toBe('не выбран: нажмите «Искать» и «Выбрать»');
});

test('«Забыть» спрашивает с именем, откат говорит, что сейчас', () => {
  expect(getForgetQuestion(devices.trainer, 'trainer')).toBe(
    'Забыть станок «Think»? Он отключится, и вентилятор больше сам к нему не подключится.',
  );
  expect(getDeviceRollbackText('нет связи с вентилятором', devices, 'trainer')).toBe(
    'Не вышло: нет связи с вентилятором. Сейчас: станок «Think» — на связи',
  );
  expect(getDeviceRollbackText('Нет связи', devices)).toBe('Не вышло: Нет связи');
});
