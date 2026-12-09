import {useCallback, useEffect, useState} from 'react';

import {readStored, writeStored} from '../lib/storage';
import {parseScreen, type ScreenName} from './screenChoice';

const STORAGE_KEY = 'screen';

// Иначе после перезагрузки страницы адрес вернул бы прежний вид.
function removeScreenFromAddress() {
  const url = new URL(location.href);
  if (!url.searchParams.has('screen')) return;
  url.searchParams.delete('screen');
  history.replaceState(history.state, '', url);
}

// Кнопка, которой меняли вид, исчезла вместе с ним: фокус клавиатуры и диктора начинает
// новый вид с заголовка. У телевизора на кнопку выхода его ставит BigScreen.
function focusHeading() {
  setTimeout(() => document.querySelector<HTMLElement>('main h1')?.focus());
}

// Какой вид показывать на этом устройстве.
export function useScreenChoice(): [ScreenName, (screen: ScreenName) => void] {
  const [screen, setScreen] = useState(() => parseScreen(location.search, readStored(STORAGE_KEY)));

  // Запоминает и выбор в настройках, и вид, с которым страницу открыли по адресу.
  useEffect(() => writeStored(STORAGE_KEY, screen), [screen]);

  const chooseScreen = useCallback((chosen: ScreenName) => {
    setScreen(chosen);
    removeScreenFromAddress();
    if (chosen !== 'tv') focusHeading();
  }, []);

  return [screen, chooseScreen];
}
