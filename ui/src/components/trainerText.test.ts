import {expect, test} from 'vitest';

import type {BoardStatus} from '../board/types';
import {getTrainerProblem, isHeartSilent} from './trainerText';

const status: BoardStatus = {
  trainer: false,
  power: 0,
  cadence: 0,
  speed: 0,
  hrLink: true,
  hrFresh: false,
  hr: 0,
  phone: false,
  stage: 0,
  modeKey: 'auto',
  reason: '',
  avg: 0,
};

test('без мощности пульт говорит, чего не хватает', () => {
  expect(getTrainerProblem({...status, trainerChosen: false}, false)).toBe('notChosen');
  expect(getTrainerProblem({...status, trainerChosen: true}, false)).toBe('waiting');
  // Старая прошивка подключается к любому станку: просто ждём.
  expect(getTrainerProblem(status, false)).toBe('waiting');
  expect(getTrainerProblem({...status, trainer: true}, false)).toBeNull();
  expect(getTrainerProblem(status, true)).toBeNull();
  expect(getTrainerProblem(null, false)).toBeNull();
});

test('ремень без пульса', () => {
  expect(isHeartSilent(status)).toBe(true);
  expect(isHeartSilent({...status, hrFresh: true})).toBe(false);
  expect(isHeartSilent({...status, hrLink: false})).toBe(false);
});
