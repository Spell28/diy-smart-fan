export type ScreenName = 'main' | 'ride' | 'tv';

export const SCREENS: {name: ScreenName; label: string}[] = [
  {name: 'main', label: 'Обычный'},
  {name: 'ride', label: 'Для руля'},
  {name: 'tv', label: 'Для телевизора'},
];

const findScreen = (value: string | null) => SCREENS.find(({name}) => name === value)?.name;

// Адрес (?screen=tv) важнее памяти браузера. Незнакомое значение пропускаем.
export function parseScreen(search: string, stored: string | null): ScreenName {
  const requested = new URLSearchParams(search).get('screen');
  return findScreen(requested) ?? findScreen(stored) ?? 'main';
}
