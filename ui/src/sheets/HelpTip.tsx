import {useEffect, useRef, useState, type FocusEvent, type PointerEvent} from 'react';

import {Icon} from '../components/Icon';
import {classNames} from '../lib/classNames';

const HIDE_DELAY_MS = 200; // успеть довести мышь от значка до подсказки

interface Props {
  topic: string;
  text: string;
}

// Значок «i» с пояснением: мышью — навести, на телефоне и с клавиатуры — нажать.
// Пояснение занимает всю ширину ближайшего предка с position: relative.
export function HelpTip({topic, text}: Props) {
  const rootRef = useRef<HTMLSpanElement>(null);
  const textRef = useRef<HTMLSpanElement>(null);
  const hideTimerRef = useRef<number>(undefined);
  const isHoveredRef = useRef(false);
  const [isOpen, setIsOpen] = useState(false);
  const [isAbove, setIsAbove] = useState(false);

  useEffect(() => () => clearTimeout(hideTimerRef.current), []);

  useEffect(() => {
    if (!isOpen) return;
    // На низком экране не влезло целиком. Под мышью страницу не двигаем.
    if (!isHoveredRef.current) textRef.current?.scrollIntoView({block: 'nearest'});
    const closeOnOutsidePress = (event: Event) => {
      if (!rootRef.current?.contains(event.target as Node)) setIsOpen(false);
    };
    // Esc закрывает только подсказку, окно настроек остаётся.
    const closeOnEscape = (event: KeyboardEvent) => {
      if (event.key !== 'Escape') return;
      event.preventDefault();
      setIsOpen(false);
    };
    document.addEventListener('pointerdown', closeOnOutsidePress);
    document.addEventListener('keydown', closeOnEscape);
    return () => {
      document.removeEventListener('pointerdown', closeOnOutsidePress);
      document.removeEventListener('keydown', closeOnEscape);
    };
  }, [isOpen]);

  // Значок в нижней половине окна — пояснение над ним, иначе его обрежет край.
  const open = () => {
    const icon = rootRef.current!.getBoundingClientRect();
    const area = rootRef.current!.closest('.sheet__body')!.getBoundingClientRect();
    setIsAbove(icon.top + icon.bottom > area.top + area.bottom);
    setIsOpen(true);
  };

  const handlePointerEnter = (event: PointerEvent) => {
    if (event.pointerType !== 'mouse') return;
    clearTimeout(hideTimerRef.current);
    isHoveredRef.current = true;
    if (!isOpen) open();
  };

  const handlePointerLeave = (event: PointerEvent) => {
    if (event.pointerType !== 'mouse') return;
    isHoveredRef.current = false;
    hideTimerRef.current = window.setTimeout(() => setIsOpen(false), HIDE_DELAY_MS);
  };

  // Мышь уже открыла подсказку наведением: нажатие не должно её тут же закрыть.
  const handleClick = () => {
    if (!isOpen) open();
    else if (!isHoveredRef.current) setIsOpen(false);
  };

  const handleBlur = (event: FocusEvent) => {
    if (event.relatedTarget && !isHoveredRef.current) setIsOpen(false);
  };

  return (
    <span
      className="help"
      ref={rootRef}
      onPointerEnter={handlePointerEnter}
      onPointerLeave={handlePointerLeave}
    >
      <button
        className="help__button"
        type="button"
        onClick={handleClick}
        onBlur={handleBlur}
        aria-label={`Подробнее: ${topic}`}
        aria-expanded={isOpen}
      >
        <Icon name="info" className="help__icon" />
      </button>
      <span role="status">
        {isOpen && (
          <span ref={textRef} className={classNames('help__text', isAbove && 'help__text--above')}>
            {text}
          </span>
        )}
      </span>
    </span>
  );
}
