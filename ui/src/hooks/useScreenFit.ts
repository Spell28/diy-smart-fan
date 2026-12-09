import {useLayoutEffect} from 'react';

import {getScreenFit} from './screenFit';

// То же условие, что у широкой раскладки в styles/screen-sizes.css.
const WIDE_SCREEN = '(min-width:900px) and (min-height:500px) and (min-aspect-ratio:5/4)';

// Где CSS zoom не работает (Firefox до 126, старые телевизоры), масштаб не трогаем:
// иначе высота раскладки поделится на него, а сама раскладка не увеличится.
const isZoomSupported = CSS.supports('zoom', '2');

const initialPixelRatio = devicePixelRatio;

function fitScreen() {
  const root = document.documentElement;
  const isWide = isZoomSupported && matchMedia(WIDE_SCREEN).matches;
  const {scale, isNarrow} = isWide
    ? getScreenFit(innerWidth, innerHeight, devicePixelRatio / initialPixelRatio)
    : {scale: 1, isNarrow: false};
  root.style.setProperty('--page-scale', scale.toFixed(3));
  root.classList.toggle('page--narrow', isNarrow);
}

// Отдаёт стилям масштаб страницы (--page-scale), а при сильном увеличении — page--narrow.
export function useScreenFit() {
  useLayoutEffect(() => {
    fitScreen();
    addEventListener('resize', fitScreen);
    return () => removeEventListener('resize', fitScreen);
  }, []);
}
