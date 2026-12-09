import {createContext, useContext} from 'react';

export interface Motion {
  isEnabled: boolean; // галочка «Анимация фона»
  setEnabled: (isEnabled: boolean) => void;
  isReducedInSystem: boolean; // «меньше движения» в системе: галочка не действует
  isReduced: boolean; // выключено галочкой или в системе
}

export const MotionContext = createContext<Motion>({
  isEnabled: true,
  setEnabled: () => {},
  isReducedInSystem: false,
  isReduced: false,
});

export const useMotion = () => useContext(MotionContext);
