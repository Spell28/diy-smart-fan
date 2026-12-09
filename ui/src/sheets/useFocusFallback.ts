import {useLayoutEffect, useRef, type FocusEvent, type RefObject} from 'react';

// Кнопка с фокусом может пропасть или погаснуть: устройство выбрали, выбор забыли.
// Тогда фокус клавиатуры переходит на fallbackRef, а не теряется.
export function useFocusFallback(fallbackRef: RefObject<HTMLElement | null>) {
  const focusedRef = useRef<HTMLElement>(null);

  // Без списка зависимостей: проверяем после каждой перерисовки.
  useLayoutEffect(() => {
    const focused = focusedRef.current;
    if (!focused || (focused.isConnected && !focused.matches(':disabled'))) return;
    focusedRef.current = null;
    fallbackRef.current?.focus({preventScroll: true});
  });

  return {
    onFocus: (event: FocusEvent<HTMLElement>) => {
      focusedRef.current = event.target;
    },
    onBlur: () => {
      focusedRef.current = null;
    },
  };
}
