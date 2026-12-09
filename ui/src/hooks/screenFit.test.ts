import {expect, test} from 'vitest';

import {getScreenFit} from './screenFit';

test('без увеличения раскладка вписывается в окно', () => {
  expect(getScreenFit(1280, 720, 1)).toEqual({scale: 1, isNarrow: false});
  expect(getScreenFit(1920, 1080, 1)).toEqual({scale: 1.5, isNarrow: false});
  expect(getScreenFit(900, 600, 1)).toEqual({scale: 0.75, isNarrow: false});
});

test('увеличение браузера не уменьшает масштаб: текст растёт', () => {
  // 1920×1080 при 125 %: окно 1536×864 точек, масштаб прежний — 1,5.
  expect(getScreenFit(1536, 864, 1.25)).toEqual({scale: 1.5, isNarrow: false});
  // 200 %: двум колонкам тесно — одна колонка, масштаб тот же, текст вдвое крупнее.
  expect(getScreenFit(960, 540, 2)).toEqual({scale: 1.5, isNarrow: true});
  // 1280×720 при 125 %: две колонки ещё влезают.
  expect(getScreenFit(1024, 576, 1.25)).toEqual({scale: 1, isNarrow: false});
});
