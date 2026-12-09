import {useState} from 'react';

import {useMotion} from '../motion/motionContext';
import {SCREENS, type ScreenName} from '../screens/screenChoice';
import {Field, getHintId} from './Field';

// Системное «меньше движения» важнее галочки: включить анимацию ею нельзя, и это видно.
function MotionField() {
  const {isEnabled, setEnabled, isReducedInSystem} = useMotion();
  return (
    <Field
      id="motion"
      label="Анимация фона"
      hint={
        isReducedInSystem
          ? 'выключена: в системе включено «меньше движения»'
          : 'действует сразу, только в этом браузере'
      }
      help="Выключает всё движение в пульте: поток на фоне, вращение значка вентилятора, выезд окон и подсказок. Окна и подсказки тогда просто проявляются. Выключите, если движение отвлекает или страница притормаживает. На сам вентилятор не влияет. Если в системе включено «меньше движения», движения нет и без галочки."
    >
      <input
        className="checkbox"
        type="checkbox"
        id="motion"
        checked={isEnabled && !isReducedInSystem}
        disabled={isReducedInSystem}
        onChange={event => setEnabled(event.target.checked)}
        aria-describedby={getHintId('motion')}
      />
    </Field>
  );
}

interface ScreenFieldProps {
  screen: ScreenName;
  onChange: (screen: ScreenName) => void;
}

// Вид открывает кнопка, а не сам список: с клавиатуры он перебирает пункты по одному.
function ScreenField({screen, onChange}: ScreenFieldProps) {
  const [selected, setSelected] = useState(screen);
  return (
    <Field
      id="screen"
      label="Вид пульта"
      hint="только в этом браузере"
      help="«Для руля» и «Для телевизора» показывают главное крупно, чтобы было видно издалека. Вернуться к обычному виду можно крестиком вверху экрана."
    >
      <span className="field__controls">
        <select
          className="input input--select"
          id="screen"
          value={selected}
          onChange={event => setSelected(event.target.value as ScreenName)}
          aria-describedby={getHintId('screen')}
        >
          {SCREENS.map(({name, label}) => (
            <option key={name} value={name}>
              {label}
            </option>
          ))}
        </select>
        <button
          className="button button--small"
          type="button"
          disabled={selected === screen}
          onClick={() => onChange(selected)}
          aria-label="Открыть вид"
        >
          Открыть
        </button>
      </span>
    </Field>
  );
}

interface Props {
  screen: ScreenName;
  onScreenChange: (screen: ScreenName) => void;
}

export function ScreenSettings({screen, onScreenChange}: Props) {
  return (
    <>
      <ScreenField screen={screen} onChange={onScreenChange} />
      <MotionField />
    </>
  );
}
