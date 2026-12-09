import {Icon} from './Icon';

// Есть на странице всегда, а показывают её стили экрана без связи (--offline).
export function OfflineBanner() {
  return (
    <div className="offline-banner">
      <Icon name="wifi" /> Нет связи с вентилятором, переподключаюсь
    </div>
  );
}
