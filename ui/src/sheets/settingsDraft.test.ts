import {expect, test} from 'vitest';

import {getRelayMapError, parseRelayMap} from './settingsDraft';

test.each([
  ['1 2 3 4 5 6 7 8', [1, 2, 3, 4, 5, 6, 7, 8]],
  ['12345678', [1, 2, 3, 4, 5, 6, 7, 8]],
  ['1,2,3,4,5,6,7,8,', [1, 2, 3, 4, 5, 6, 7, 8]],
  [' 2, 2 ,3  4 5 6 7 8 , ', [2, 2, 3, 4, 5, 6, 7, 8]],
])('таблица реле «%s»', (text, relayMap) => {
  expect(parseRelayMap(text)).toEqual(relayMap);
  expect(getRelayMapError(text)).toBe('');
});

test('лишнее число или пустое место между запятыми — ошибка', () => {
  expect(getRelayMapError('1 2 3 4 5 6 7 8 1')).not.toBe('');
  expect(getRelayMapError('1,,2,3,4,5,6,7')).not.toBe('');
});
