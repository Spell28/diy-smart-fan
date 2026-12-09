import {expect, test} from 'vitest';

import {createLatestRequest} from './latestRequest';

test('последним остаётся только самый новый запрос', () => {
  const requests = createLatestRequest();
  const isFirstLatest = requests.start();
  expect(isFirstLatest()).toBe(true);
  const isSecondLatest = requests.start();
  expect(isFirstLatest()).toBe(false);
  expect(isSecondLatest()).toBe(true);
});
