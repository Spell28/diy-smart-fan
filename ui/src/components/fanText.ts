import type {FanState} from '../board/boardReducer';

// Слова о вентиляторе, общие для всех видов пульта.

export function getStageText({isKnown, stage}: FanState) {
  if (stage) return `Ступень ${stage}`;
  return isKnown ? 'Выключен' : '—';
}

// «Авто», «Авто +1», «Авто −2»
export function getAutoText(boost: number) {
  if (!boost) return 'Авто';
  return `Авто ${boost > 0 ? '+' : '−'}${Math.abs(boost)}`;
}

export function getReasonText({isKnown, mode, reason, boost}: FanState) {
  if (!isKnown) return 'подключаюсь…';
  if (mode === 'auto') return `${getAutoText(boost)}, ${reason}`;
  return mode === 'manual' ? 'Вручную' : 'Вентилятор не дует';
}

// Пока плата не подтвердила выбор: он уже на экране, а строка под ним говорит, что он в пути.
export function getPendingNote(fan: FanState) {
  if (fan.isOffline || !fan.isKnown) return 'нет связи, пробую отправить';
  const mode = fan.pending?.mode === 'auto' ? `${getAutoText(fan.pending.boost)}, ` : '';
  return `${mode}переключаю реле…`;
}

// Знак диктор может пропустить, поэтому «плюс» и «минус» — словами.
function getSpokenBoost(boost: number) {
  if (!boost) return '';
  return ` ${boost > 0 ? 'плюс' : 'минус'} ${Math.abs(boost)}`;
}

// Вслух — только выполненное.
export function getSpokenText(fan: FanState) {
  if (!fan.isKnown || fan.pending) return null;
  // Поправку можно задать и до старта, пока вентилятор стоит.
  if (!fan.stage && !fan.boost) return getStageText(fan);
  const mode = fan.mode === 'auto' ? `авто${getSpokenBoost(fan.boost)}` : 'вручную';
  return `${getStageText(fan)}, ${mode}`;
}

// Выбор не удался: что пошло не так и что на самом деле сейчас.
export function getRollbackText(reason: string, fan: FanState) {
  const current = fan.isKnown ? getSpokenText({...fan, pending: null}) : 'нет данных';
  return `Не переключилось: ${reason}. Сейчас: ${current}`;
}
