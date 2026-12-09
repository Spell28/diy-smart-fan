import {expect, test} from 'vitest';

import type {FanState} from '../board/boardReducer';
import {getPendingNote, getReasonText, getRollbackText, getSpokenText} from './fanText';

const fan: FanState = {
  isKnown: true,
  isOffline: false,
  mode: 'auto',
  stage: 6,
  reason: 'по мощности',
  boost: 0,
  pending: null,
};

test('поправка видна в причине', () => {
  expect(getReasonText(fan)).toBe('Авто, по мощности');
  expect(getReasonText({...fan, boost: 1})).toBe('Авто +1, по мощности');
  expect(getReasonText({...fan, boost: -2})).toBe('Авто −2, по мощности');
});

test('вслух поправка словами: знак диктор может пропустить', () => {
  expect(getSpokenText(fan)).toBe('Ступень 6, авто');
  expect(getSpokenText({...fan, boost: 1})).toBe('Ступень 6, авто плюс 1');
  expect(getSpokenText({...fan, boost: -2})).toBe('Ступень 6, авто минус 2');
  expect(getSpokenText({...fan, mode: 'manual'})).toBe('Ступень 6, вручную');
});

test('вслух — только выполненное', () => {
  expect(
    getSpokenText({...fan, pending: {mode: 'off', stage: 0, boost: 0, adjust: false}}),
  ).toBeNull();
  expect(getSpokenText({...fan, stage: 0})).toBe('Выключен');
  expect(getSpokenText({...fan, stage: 0, boost: 1})).toBe('Выключен, авто плюс 1');
});

test('пока плата переключает, строка под ступенью говорит, что выбор в пути', () => {
  const pending = {mode: 'manual' as const, stage: 3, boost: 0, adjust: false};
  expect(getPendingNote({...fan, pending})).toBe('переключаю реле…');
  expect(getPendingNote({...fan, pending: {...pending, mode: 'auto', boost: 1}})).toBe(
    'Авто +1, переключаю реле…',
  );
  expect(getPendingNote({...fan, pending, isOffline: true})).toBe('нет связи, пробую отправить');
});

test('откат говорит причину и что сейчас на самом деле, а не выбранное', () => {
  const pending = {mode: 'off' as const, stage: 0, boost: 0, adjust: false};
  expect(getRollbackText('нет связи', {...fan, pending})).toBe(
    'Не переключилось: нет связи. Сейчас: Ступень 6, авто',
  );
  expect(getRollbackText('нет связи', {...fan, isKnown: false})).toBe(
    'Не переключилось: нет связи. Сейчас: нет данных',
  );
});
