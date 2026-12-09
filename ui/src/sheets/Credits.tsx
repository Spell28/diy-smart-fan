const SOURCE_URL = 'https://github.com/Spell28/diy-smart-fan';

// Кто сделал и где исходники. Внизу окна «Система», тихо: на тренировке это не нужно.
export function Credits() {
  return (
    <p className="credits">
      © 2026 Spell ·{' '}
      <a className="credits__link" href={SOURCE_URL} target="_blank" rel="noreferrer">
        исходники на GitHub
      </a>{' '}
      · MIT
    </p>
  );
}
