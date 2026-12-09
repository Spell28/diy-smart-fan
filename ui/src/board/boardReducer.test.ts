import {expect, test} from 'vitest';

import {
  boardReducer,
  getShownFan,
  initialBoardState,
  selectFanState,
  UNAPPLIED_REASON,
  type BoardState,
} from './boardReducer';
import type {BoardStatus} from './types';

const status: BoardStatus = {
  trainer: true,
  power: 150,
  cadence: 90,
  speed: 30,
  hrLink: true,
  hrFresh: true,
  hr: 130,
  phone: true,
  stage: 5,
  modeKey: 'auto',
  reason: 'по мощности',
  avg: 150,
  boost: 0,
};

test('поправка ждёт, пока плата её не подтвердит', () => {
  const choice = {
    id: 1,
    mode: 'auto' as const,
    stage: 0,
    boost: 1,
    adjust: false,
    settleBy: 100,
  };
  const waiting: BoardState = {...initialBoardState, choice};
  const receive = (boost: number | undefined, now: number) =>
    boardReducer(waiting, {type: 'statusReceived', status: {...status, boost}, now}).choice;

  expect(receive(0, 50)).toBe(choice);
  expect(receive(1, 50)).toBeNull();
  expect(receive(undefined, 101)).toBeNull();
});

test('выбор виден сразу, а в «Авто» ступень остаётся за платой', () => {
  const fan = selectFanState({...initialBoardState, status});
  const choose = (mode: 'auto' | 'manual' | 'off', stage = 0, boost = 0) =>
    getShownFan({...fan, pending: {mode, stage, boost, adjust: false}});

  expect(getShownFan(fan)).toBe(fan);
  expect(choose('manual', 3)).toMatchObject({mode: 'manual', stage: 3});
  expect(choose('off')).toMatchObject({mode: 'off', stage: 0});
  expect(choose('auto', 0, 2)).toMatchObject({mode: 'auto', stage: 5, boost: 2});
});

test('плата приняла выбор, но вентилятор не переключился — экран возвращается и это видно', () => {
  const choice = {id: 1, mode: 'manual' as const, stage: 3, boost: 0, adjust: false, settleBy: 100};
  const waiting: BoardState = {...initialBoardState, choice};
  const receive = (now: number) => boardReducer(waiting, {type: 'statusReceived', status, now});

  expect(receive(50)).toMatchObject({choice, rollback: null});
  expect(receive(101)).toMatchObject({choice: null, rollback: {id: 1, reason: UNAPPLIED_REASON}});
  const applied = boardReducer(waiting, {
    type: 'statusReceived',
    status: {...status, modeKey: 'manual', stage: 3},
    now: 50,
  });
  expect(applied).toMatchObject({choice: null, rollback: null});
});

test('после обрыва вышедший срок — не отказ: экран молча возвращается к правде', () => {
  const choice = {id: 1, mode: 'manual' as const, stage: 3, boost: 0, adjust: false, settleBy: 100};
  const lost = boardReducer({...initialBoardState, choice}, {type: 'connectionLost'});
  const restored = boardReducer(lost, {type: 'statusReceived', status, now: 500});
  expect(restored).toMatchObject({isOffline: false, choice: null, rollback: null});
});

test('отказ платы откатывает выбор и говорит почему, а отказ прошлого выбора — нет', () => {
  const choice = {id: 2, mode: 'off' as const, stage: 0, boost: 0, adjust: false, settleBy: null};
  const waiting: BoardState = {...initialBoardState, choice};
  const stale = boardReducer(waiting, {type: 'modeRejected', id: 1, reason: 'нет связи'});
  expect(stale).toBe(waiting);
  const rejected = boardReducer(waiting, {type: 'modeRejected', id: 2, reason: 'нет связи'});
  expect(rejected).toMatchObject({choice: null, rollback: {id: 1, reason: 'нет связи'}});
  const again = boardReducer({...rejected, choice}, {type: 'modeRejected', id: 2, reason: 'х'});
  expect(again.rollback).toEqual({id: 2, reason: 'х'});
});
