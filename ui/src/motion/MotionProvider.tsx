import {
  useCallback,
  useLayoutEffect,
  useMemo,
  useState,
  useSyncExternalStore,
  type ReactNode,
} from 'react';

import {readStored, writeStored} from '../lib/storage';
import {MotionContext} from './motionContext';

const STORAGE_KEY = 'motion';

const systemPreference = matchMedia('(prefers-reduced-motion: reduce)');

function subscribeToSystem(onChange: () => void) {
  systemPreference.addEventListener('change', onChange);
  return () => systemPreference.removeEventListener('change', onChange);
}

const loadChoice = () => readStored(STORAGE_KEY) !== 'off';

export function MotionProvider({children}: {children: ReactNode}) {
  const isReducedInSystem = useSyncExternalStore(subscribeToSystem, () => systemPreference.matches);
  const [isEnabled, setIsEnabled] = useState(loadChoice);

  const setEnabled = useCallback((isOn: boolean) => {
    setIsEnabled(isOn);
    writeStored(STORAGE_KEY, isOn ? 'on' : 'off');
  }, []);

  const isReduced = isReducedInSystem || !isEnabled;
  // Один класс на оба случая: стили «меньше движения» описаны один раз.
  useLayoutEffect(() => {
    document.documentElement.classList.toggle('page--still', isReduced);
  }, [isReduced]);

  const motion = useMemo(
    () => ({isEnabled, setEnabled, isReducedInSystem, isReduced}),
    [isEnabled, setEnabled, isReducedInSystem, isReduced],
  );
  return <MotionContext value={motion}>{children}</MotionContext>;
}
