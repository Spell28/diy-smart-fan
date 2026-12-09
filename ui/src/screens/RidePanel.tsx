import type {ReactNode} from 'react';

import type {BoardStatus} from '../board/types';
import {Icon, type IconName} from '../components/Icon';
import {OfflineBanner} from '../components/OfflineBanner';
import {Reading} from '../components/Reading';
import {getTrainerProblem, isHeartSilent, TRAINER_PROMPT} from '../components/trainerText';
import {classNames} from '../lib/classNames';

interface MetricProps {
  kind: 'heart' | 'cadence' | 'speed';
  name: string;
  icon: IconName;
  value: number | string | null;
  isStale: boolean;
  isLoading: boolean;
  sample?: string; // ширина заглушки
  children: ReactNode;
}

function Metric({kind, name, icon, value, isStale, isLoading, sample, children}: MetricProps) {
  return (
    <div className={classNames('metric', `metric--${kind}`, isStale && 'metric--stale')}>
      <span className="visually-hidden">{name}:</span>{' '}
      <Reading className="metric__value" value={value} isLoading={isLoading} sample={sample} />{' '}
      <small className="metric__label">
        <Icon name={icon} className="metric__icon" /> {children}
      </small>
    </div>
  );
}

interface Props {
  status: BoardStatus | null;
  isOffline: boolean;
  onOpenDevices: () => void;
}

// Под мощностью: средняя в «Авто» или, если мощности нет, почему и что сделать.
function PowerNote({status, isOffline, onOpenDevices}: Props) {
  const problem = getTrainerProblem(status, isOffline);
  if (problem) {
    return (
      <button className="ride__prompt" onClick={onOpenDevices}>
        <Icon name="bike" className="ride__prompt-icon" />
        {TRAINER_PROMPT[problem]}
      </button>
    );
  }
  return status?.trainer && status.modeKey === 'auto' && `в среднем ${status.avg} Вт`;
}

export function RidePanel(props: Props) {
  const {status} = props;
  const trainer = status?.trainer ? status : null;
  const heartRate = status?.hrFresh ? status.hr : null;
  // Пока плата ничего не прислала, прочерки не гасим.
  const isKnown = status !== null;

  return (
    <section className="ride" aria-label="Тренировка">
      <OfflineBanner />
      <div className="power">
        <span className="visually-hidden">Мощность:</span>{' '}
        <Reading className="power__value" value={trainer && trainer.power} isLoading={!isKnown} />{' '}
        <span className="power__unit">Вт</span>
      </div>
      <div className="ride__average">
        <PowerNote {...props} />
      </div>
      <div className="metrics">
        <Metric
          kind="heart"
          name="Пульс"
          icon="heart"
          value={heartRate}
          isStale={isKnown && heartRate === null}
          isLoading={!isKnown}
        >
          {isHeartSilent(status) ? (
            <span className="metric__note">пульс · смочите ремень</span>
          ) : (
            <>
              <span aria-hidden="true">пульс</span>
              <span className="visually-hidden">ударов в минуту</span>
            </>
          )}
        </Metric>
        <Metric
          kind="cadence"
          name="Каденс"
          icon="cadence"
          value={trainer && Math.round(trainer.cadence)}
          isStale={isKnown && !trainer}
          isLoading={!isKnown}
        >
          об/мин
        </Metric>
        <Metric
          kind="speed"
          name="Скорость"
          icon="speed"
          value={trainer && trainer.speed.toFixed(1)}
          isStale={isKnown && !trainer}
          isLoading={!isKnown}
          sample="00.0"
        >
          км/ч
        </Metric>
      </div>
    </section>
  );
}
