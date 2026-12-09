import type {ReactNode} from 'react';

import {getShownFan, type FanState} from '../board/boardReducer';
import type {BoardStatus} from '../board/types';
import {getPendingNote, getReasonText} from '../components/fanText';
import {Icon, type IconName} from '../components/Icon';
import {Reading} from '../components/Reading';
import {isHeartSilent} from '../components/trainerText';
import {classNames} from '../lib/classNames';

interface BigReadingProps {
  kind: 'heart' | 'cadence' | 'stage';
  name: string;
  value: number | string | null;
  isLoading: boolean;
  sample?: string; // ширина заглушки
  children: ReactNode;
}

function BigReading({kind, name, value, isLoading, sample, children}: BigReadingProps) {
  return (
    <div className={classNames('big-reading', `big-reading--${kind}`)}>
      <span className="visually-hidden">{name}:</span>{' '}
      <Reading
        className={classNames('big-reading__value', value === null && 'big-reading__value--stale')}
        value={value}
        isLoading={isLoading}
        sample={sample}
      />{' '}
      <span className="big-reading__label">{children}</span>
    </div>
  );
}

function IconLabel({icon, children}: {icon: IconName; children: string}) {
  return (
    <span className="big-reading__name" aria-hidden="true">
      <Icon name={icon} className="big-reading__icon" /> {children}
    </span>
  );
}

export function HeartReading({status}: {status: BoardStatus | null}) {
  return (
    <BigReading
      kind="heart"
      name="Пульс"
      value={status?.hrFresh ? status.hr : null}
      isLoading={!status}
    >
      <IconLabel icon="heart">{isHeartSilent(status) ? 'смочите ремень' : 'пульс'}</IconLabel>
    </BigReading>
  );
}

export function CadenceReading({status}: {status: BoardStatus | null}) {
  const cadence = status?.trainer ? Math.round(status.cadence) : null;
  return (
    <BigReading kind="cadence" name="Каденс" value={cadence} isLoading={!status}>
      <IconLabel icon="cadence">об/мин</IconLabel>
    </BigReading>
  );
}

// Цифра — выбранная ступень, сразу после нажатия: «0» читалось бы как поломка, поэтому «выкл».
// Строка под ней — почему или что ещё в пути.
export function StageReading({fan}: {fan: FanState}) {
  const {isKnown, pending} = fan;
  const stage = getShownFan(fan).stage;
  return (
    <BigReading
      kind="stage"
      name="Ступень"
      value={isKnown ? stage || 'выкл' : null}
      isLoading={!isKnown}
      sample="0"
    >
      <span className="big-reading__name" aria-hidden="true">
        ступень
      </span>
      <span className={classNames('big-reading__note', pending && 'big-reading__note--pending')}>
        {pending ? getPendingNote(fan) : getReasonText(fan)}
      </span>
    </BigReading>
  );
}
