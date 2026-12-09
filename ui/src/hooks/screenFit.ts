// Раскладка широкого экрана рассчитана на 1280×720 и растягивается от планшета до телевизора.
const BASE_WIDTH = 1280;
const BASE_HEIGHT = 720;
const MIN_SCALE = 0.75;
const MAX_SCALE = 3;
const MIN_LAYOUT_WIDTH = 1024; // уже двум колонкам тесно
const MIN_NARROW_WIDTH = 360; // одна колонка, как на телефоне

const getFitScale = (width: number, height: number) =>
  Math.min(MAX_SCALE, Math.max(MIN_SCALE, Math.min(width / BASE_WIDTH, height / BASE_HEIGHT)));

// Масштаб широкой раскладки. width и height — окно в точках страницы, browserZoom — во сколько
// раз его увеличили Ctrl и «+». Увеличение не должно уменьшать масштаб: иначе раскладка сожмётся
// под окно, ставшее меньше, и текст не вырастет. Двум колонкам тесно — одна колонка (isNarrow)
// с тем же масштабом, и текст растёт вместе с увеличением, хоть до 200 % и больше.
export function getScreenFit(width: number, height: number, browserZoom: number) {
  const zoom = Math.max(1, browserZoom);
  const scale = Math.max(getFitScale(width, height), getFitScale(width * zoom, height * zoom));
  if (width / scale >= MIN_LAYOUT_WIDTH) return {scale, isNarrow: false};
  return {scale: Math.max(1, Math.min(scale, width / MIN_NARROW_WIDTH)), isNarrow: true};
}
