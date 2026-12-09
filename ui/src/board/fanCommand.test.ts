import {expect, test} from 'vitest';

import type {FanState} from './boardReducer';
import {nudgeBoost, nudgeFan} from './fanCommand';

const fan: FanState = {
  isKnown: true,
  isOffline: false,
  mode: 'auto',
  stage: 6,
  reason: '',
  boost: 0,
  pending: null,
};
const manual: FanState = {...fan, mode: 'manual', stage: 3};

test('в «Авто» меняет поправку, на пределе выключена', () => {
  expect(nudgeFan(fan, 1)).toEqual({mode: 'auto', boost: 1, adjust: true});
  expect(nudgeFan({...fan, boost: -2}, -1)).toBeNull();
  expect(nudgeFan({...fan, boost: 2}, 1)).toBeNull();
});

test('вручную меняет ступень в пределах 1–8', () => {
  expect(nudgeFan(manual, -1)).toEqual({mode: 'manual', stage: 2, adjust: true});
  expect(nudgeFan({...manual, stage: 1}, -1)).toBeNull();
  expect(nudgeFan({...manual, stage: 8}, 1)).toBeNull();
});

test('поправка есть только в «Авто»', () => {
  expect(nudgeBoost(manual, 1)).toBeNull();
});

test('считает от ещё не подтверждённого', () => {
  const pendingBoost = {mode: 'auto' as const, stage: 0, boost: 1, adjust: true};
  expect(nudgeFan({...fan, pending: pendingBoost}, 1)).toMatchObject({boost: 2, adjust: true});

  const pendingStage = {mode: 'manual' as const, stage: 5, boost: 0, adjust: true};
  expect(nudgeFan({...manual, pending: pendingStage}, 1)).toMatchObject({stage: 6, adjust: true});
});

test('«Авто» и сразу «Сильнее» включает вентилятор вместе с поправкой', () => {
  const pressedAuto = {mode: 'auto' as const, stage: 0, boost: 0, adjust: false};
  expect(nudgeFan({...fan, mode: 'off', stage: 0, pending: pressedAuto}, 1)).toEqual({
    mode: 'auto',
    boost: 1,
    adjust: false,
  });
});

test('выключенный вентилятор не включает', () => {
  expect(nudgeFan({...fan, mode: 'off', stage: 0}, 1)).toBeNull();
  expect(nudgeFan({...fan, isKnown: false, mode: null, stage: 0}, 1)).toBeNull();
  expect(nudgeFan({...manual, stage: 0}, 1)).toBeNull();
});
