import {expect, test} from 'vitest';

import {parseScreen} from './screenChoice';

test.each([
  ['', null, 'main'],
  ['', 'tv', 'tv'],
  ['?screen=ride', 'tv', 'ride'],
  ['?screen=main', 'tv', 'main'],
  ['?screen=мусор', 'tv', 'tv'],
  ['?screen=мусор', 'мусор', 'main'],
])('адрес «%s» и память «%s» → %s', (search, stored, screen) =>
  expect(parseScreen(search, stored)).toBe(screen),
);
