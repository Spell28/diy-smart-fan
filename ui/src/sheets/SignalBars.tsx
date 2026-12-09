import {classNames} from '../lib/classNames';

const BARS = [1, 2, 3, 4];

// От сильного к слабому: подходит первый уровень, порог которого ниже сигнала.
const LEVELS = [
  {above: -60, bars: 4, name: 'сильный'},
  {above: -70, bars: 3, name: 'хороший'},
  {above: -82, bars: 2, name: 'слабый'},
];
const WEAKEST_LEVEL = {bars: 1, name: 'очень слабый'};

export function SignalBars({rssi}: {rssi: number}) {
  const level = LEVELS.find(({above}) => rssi > above) ?? WEAKEST_LEVEL;
  return (
    <span
      className="signal"
      role="img"
      aria-label={`Сигнал ${level.name}`}
      title={`около ${Math.round(rssi / 10) * 10} dBm`}
    >
      {BARS.map(bar => (
        <i
          key={bar}
          className={classNames('signal__bar', bar <= level.bars && 'signal__bar--on')}
        />
      ))}
    </span>
  );
}
