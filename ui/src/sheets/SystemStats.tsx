import type {ReactNode} from 'react';

import type {SystemInfo} from '../board/types';
import {Skeleton} from '../components/Skeleton';
import {formatKilobytes, formatUptime} from '../lib/format';

const getStats = (system: SystemInfo): {label: ReactNode; value: ReactNode}[] => [
  {label: 'работает', value: formatUptime(system.uptime)},
  {
    label: `свободно, минимум ${formatKilobytes(system.minHeap)}`,
    value: formatKilobytes(system.heap),
  },
  {label: `Wi-Fi ${system.wifi}`, value: system.ap ? 'своя сеть' : `${system.rssi} dBm`},
  {label: 'адрес', value: system.ip},
  {label: 'обрывы: станок / пульс', value: `${system.trainerDrops} / ${system.hrDrops}`},
  {label: 'отключений телефона', value: system.phoneDrops},
  {label: 'самая долгая пауза станка', value: `${system.maxGap} мс`},
  {label: 'пакетов от станка', value: system.packets},
];

// Пока плата не ответила: те же плитки и постоянные слова подписей, вместо чисел — заглушки.
// Подписи переносятся так же, поэтому плитки сразу нужной высоты.
const SKELETON_STATS: {label: ReactNode; value: ReactNode}[] = [
  'работает',
  <>
    свободно, минимум <Skeleton chars={6} />
  </>,
  <>
    Wi-Fi <Skeleton chars={8} />
  </>,
  'адрес',
  'обрывы: станок / пульс',
  'отключений телефона',
  'самая долгая пауза станка',
  'пакетов от станка',
].map(label => ({label, value: <Skeleton chars={7} />}));

export function SystemStats({system}: {system: SystemInfo | null}) {
  const stats = system ? getStats(system) : SKELETON_STATS;
  return (
    <ul className="stats" aria-label="Состояние платы" aria-busy={!system}>
      {/* Порядок строк постоянный, а подписи меняются, поэтому ключ — номер. */}
      {stats.map(({label, value}, index) => (
        <li className="stats__item" key={index}>
          <b className="stats__value">{value}</b> <small className="stats__label">{label}</small>
        </li>
      ))}
    </ul>
  );
}
