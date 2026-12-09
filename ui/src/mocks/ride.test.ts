import {expect, test} from 'vitest';

import {rideAt} from './ride';

test.each([
  [0, 110, 115, 2],
  [59.9, 110, 115, 2],
  [60, 230, 155, 8],
  [120, 120, 135, 3],
  [180, 230, 160, 8],
  [299, 120, 130, 3],
  [300, 110, 115, 2],
  [3665, 230, 155, 8],
])('%d с: %i Вт, пульс %i, ступень %i', (seconds, power, hr, stage) => {
  expect(rideAt(seconds)).toEqual({power, hr, stage});
});
