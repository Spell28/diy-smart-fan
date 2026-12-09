import type {CSSProperties} from 'react';

import {classNames} from '../lib/classNames';

interface Props {
  chars?: number; // ширина в знаках шрифта вокруг: для текста
  text?: string; // невидимый образец, например «000»: ширина ровно как у цифр, с их кернингом
  className?: string; // форма под поле, кнопку или строку
}

// Место под данные, которых ещё нет. Того же размера, что и они сами, поэтому окно сразу
// открывается нужной высоты и ничего не прыгает, когда данные пришли.
export function Skeleton({chars, text, className}: Props) {
  const style = chars ? ({'--chars': chars} as CSSProperties) : undefined;
  return (
    <span
      className={classNames('skeleton', text && 'skeleton--text', className)}
      style={style}
      aria-hidden="true"
    >
      {text}
    </span>
  );
}
