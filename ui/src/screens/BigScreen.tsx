import {useEffect, useRef, type CSSProperties, type ReactNode} from 'react';

import type {FanState} from '../board/boardReducer';
import type {BoardStatus} from '../board/types';
import {Icon} from '../components/Icon';
import {OfflineBanner} from '../components/OfflineBanner';
import {Reading} from '../components/Reading';
import {getTrainerProblem, TRAINER_NOTE} from '../components/trainerText';
import {classNames} from '../lib/classNames';

export interface BigScreenProps {
  status: BoardStatus | null;
  fan: FanState;
  onExit: () => void;
}

interface Props extends BigScreenProps {
  className: string;
  isExitFocused?: boolean; // пульту телевизора нужно, с чего начать
  children: ReactNode;
}

// Обычно в мощности три цифры, под них и размер. Четыре (рывок) займут ту же ширину, но мельче.
const getPowerStyle = (power: number) =>
  ({'--digits': Math.max(3, String(power).length)}) as CSSProperties;

// Общее у видов «для руля» и «для телевизора»: выход, обрыв связи и ватты во всю ширину.
export function BigScreen({
  status,
  fan,
  onExit,
  className,
  isExitFocused = false,
  children,
}: Props) {
  const exitRef = useRef<HTMLButtonElement>(null);
  const power = status?.trainer ? status.power : null;
  const trainerProblem = getTrainerProblem(status, fan.isOffline);

  // Вид выбирают в окне настроек, а пока оно открыто, фокус на страницу не попадёт.
  // Закроется оно в этом же обновлении, поэтому ждём его конца.
  useEffect(() => {
    if (!isExitFocused) return;
    const timer = setTimeout(() => exitRef.current?.focus());
    return () => clearTimeout(timer);
  }, [isExitFocused]);

  return (
    <main className={classNames('big-screen', className, fan.isOffline && 'big-screen--offline')}>
      <h1 className="visually-hidden" tabIndex={-1}>
        Пульт вентилятора
      </h1>
      <div className="big-screen__head">
        <button
          className="icon-button big-screen__exit"
          ref={exitRef}
          onClick={onExit}
          aria-label="Обычный вид"
          title="Обычный вид"
        >
          <Icon name="close" />
        </button>
        <OfflineBanner />
        <span className="big-screen__unit" aria-hidden="true">
          Мощность, Вт
        </span>
      </div>
      <div className="big-screen__power" style={getPowerStyle(power ?? 0)}>
        <span className="visually-hidden">Мощность, ватт:</span>{' '}
        <Reading className="big-screen__watts" value={power} isLoading={!status} />
        {trainerProblem && <p className="big-screen__note">{TRAINER_NOTE[trainerProblem]}</p>}
      </div>
      {children}
    </main>
  );
}
