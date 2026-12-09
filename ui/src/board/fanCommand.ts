import type {FanState} from './boardReducer';
import type {FanMode, ModeRequest} from './types';

// Что человек выбрал. Чего нет, то 0 или false.
export type FanCommand = Partial<ModeRequest> & {mode: FanMode};
export type SelectMode = (command: FanCommand) => void;

// Предел поправки — как FanLogic::kMaxBoost.
const MAX_BOOST = 2;
const MIN_STAGE = 1; // «Слабее» не выключает вентилятор, для этого есть «Выкл»
const MAX_STAGE = 8;

// «Слабее» и «Сильнее» считаем от ещё не подтверждённого: два быстрых нажатия — два шага.
// «Авто» или ступень могли нажать только что. Тогда шаг — часть этого выбора, и плата должна
// применить его, даже если до неё выбор ещё не дошёл.
const isAdjustment = ({pending}: FanState) => pending?.adjust ?? true;

// Поправка к «Авто». null — кнопка выключена: предел или другой режим.
export function nudgeBoost(fan: FanState, step: 1 | -1): FanCommand | null {
  const {mode, boost} = fan.pending ?? fan;
  const next = boost + step;
  if (mode !== 'auto' || Math.abs(next) > MAX_BOOST) return null;
  return {mode, boost: next, adjust: isAdjustment(fan)};
}

// То же, но вручную меняет ступень.
export function nudgeFan(fan: FanState, step: 1 | -1): FanCommand | null {
  const {mode, stage} = fan.pending ?? fan;
  if (mode !== 'manual') return nudgeBoost(fan, step);
  // Ступень 0 вручную — идёт прошивка или вентилятор остановили кнопкой на коробке.
  // Какую ступень выбрали раньше, мы не знаем, и менять её вслепую нельзя.
  const next = stage + step;
  if (stage === 0 || next < MIN_STAGE || next > MAX_STAGE) return null;
  return {mode, stage: next, adjust: isAdjustment(fan)};
}
