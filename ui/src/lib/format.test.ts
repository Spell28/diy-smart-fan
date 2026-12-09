import {expect, test} from 'vitest';

import {getErrorText} from './format';

test.each([
  [new Error('Нет связи с вентилятором'), 'нет связи с вентилятором'],
  [new Error('FTP: от 50 до 600.'), 'FTP: от 50 до 600'],
  ['ошибка 400', 'ошибка 400'],
])('ошибка внутри фразы: %s', (error, text) => expect(getErrorText(error)).toBe(text));
