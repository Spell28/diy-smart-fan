import type {BoardStatus, FanMode, ModeRequest} from './types';

// Выбор режима, который плата ещё не подтвердила своими данными.
export interface ModeChoice extends ModeRequest {
  id: number;
  settleBy: number | null; // до какого времени ждать совпадения; null — плата ещё не ответила
}

// Выбор не удался, и экран вернулся к правде. id растёт с каждым откатом: о нём надо сказать.
export interface Rollback {
  id: number;
  reason: string;
}

export interface BoardState {
  status: BoardStatus | null;
  isOffline: boolean;
  choice: ModeChoice | null;
  rollback: Rollback | null;
}

export type BoardAction =
  | {type: 'statusReceived'; status: BoardStatus; now: number}
  | {type: 'connectionLost'}
  | {type: 'modeSelected'; choice: ModeChoice}
  | {type: 'modeAccepted'; id: number; settleBy: number}
  | {type: 'modeRejected'; id: number; reason: string};

export interface FanState {
  isKnown: boolean; // false — плата ещё не прислала ни одного состояния
  isOffline: boolean;
  // Что вентилятор делает по данным платы.
  mode: FanMode | null;
  stage: number;
  reason: string;
  boost: number;
  // Что выбрал человек, а плата ещё не подтвердила.
  pending: ModeRequest | null;
}

export const initialBoardState: BoardState = {
  status: null,
  isOffline: false,
  choice: null,
  rollback: null,
};

// Сколько после ответа платы ждать, что её данные совпадут с выбором.
export const SETTLE_MS = 6000;
export const UNAPPLIED_REASON = `вентилятор не подтвердил выбор за ${SETTLE_MS / 1000} с`;

const rollBack = (state: BoardState, reason: string): BoardState => ({
  ...state,
  choice: null,
  rollback: {id: (state.rollback?.id ?? 0) + 1, reason},
});

function isApplied(choice: ModeChoice, status: BoardStatus) {
  if (status.modeKey !== choice.mode) return false;
  // В «Авто» ступень решает плата, поэтому сверяем только поправку.
  if (choice.mode === 'auto') return (status.boost ?? 0) === choice.boost;
  return status.stage === (choice.mode === 'off' ? 0 : choice.stage);
}

// Реле переключаются не сразу: между переключениями пауза 2 с. Поэтому выбор живёт отдельно
// от данных платы, пока они не совпадут с ним или не выйдет время.
export function boardReducer(state: BoardState, action: BoardAction): BoardState {
  const {choice} = state;
  switch (action.type) {
    case 'statusReceived': {
      const {status, now} = action;
      const next = {...state, status, isOffline: false};
      if (choice === null || choice.settleBy === null) return next;
      if (isApplied(choice, status)) return {...next, choice: null};
      if (now <= choice.settleBy) return next;
      // Первые данные после обрыва: срок вышел, пока их не было, и это ещё не отказ.
      // Экран молча вернётся к правде, а об обрыве уже сказано.
      if (state.isOffline) return {...next, choice: null};
      return rollBack(next, UNAPPLIED_REASON);
    }
    case 'connectionLost':
      return {...state, isOffline: true};
    case 'modeSelected':
      return {...state, choice: action.choice};
    // Ответ на прошлый запрос более новый выбор не трогает.
    case 'modeAccepted':
      if (choice?.id !== action.id) return state;
      return {...state, choice: {...choice, settleBy: action.settleBy}};
    case 'modeRejected':
      if (choice?.id !== action.id) return state;
      return rollBack(state, action.reason);
  }
}

export const selectFanState = ({status, isOffline, choice}: BoardState): FanState => ({
  isKnown: status !== null,
  isOffline,
  mode: status?.modeKey ?? null,
  stage: status?.stage ?? 0,
  reason: status?.reason ?? '',
  boost: status?.boost ?? 0,
  pending: choice,
});

const STAGE_BY_MODE = {off: () => 0, manual: (stage: number) => stage};

// Что показать на экране: выбор человека — сразу, не дожидаясь реле. Не выйдет — пульт вернёт
// то, что есть на самом деле. В «Авто» ступень решает плата, поэтому она остаётся прежней.
export function getShownFan(fan: FanState): FanState {
  const {pending} = fan;
  if (!pending) return fan;
  const stage = pending.mode === 'auto' ? fan.stage : STAGE_BY_MODE[pending.mode](pending.stage);
  return {...fan, mode: pending.mode, stage, boost: pending.boost};
}
