// Режимы просмотра по адресу страницы: #calm — как при «меньше движения» в системе;
// #fast — кадры таймером (для проверки потока в фоновой вкладке, где браузер их почти не даёт);
// #slow — плата отвечает на команды через 3 с; #fail — через 2 с отказывает (проверка отката);
// #loading — данные приходят через 3 с (проверка заглушек на время загрузки);
// #fresh — как у новой платы: ничего не выбрано, «Рядом» пусто до поиска, телефон не подключён.

if (location.hash === '#calm') {
  const matchMedia = window.matchMedia.bind(window);
  const reducedMotion = Object.assign(new EventTarget(), {matches: true}) as MediaQueryList;
  window.matchMedia = query => (query.includes('reduce') ? reducedMotion : matchMedia(query));
}

if (location.hash === '#fast') {
  window.requestAnimationFrame = callback =>
    window.setTimeout(() => callback(performance.now()), 34);
  Object.defineProperty(document, 'hidden', {get: () => false});
}

export const commandDelayMs = {'#slow': 3000, '#fail': 2000}[location.hash] ?? 0;
export const isFailing = location.hash === '#fail';
export const loadDelayMs = location.hash === '#loading' ? 3000 : 0;
export const isFresh = location.hash === '#fresh';
