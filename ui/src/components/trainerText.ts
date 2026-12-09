import type {BoardStatus} from '../board/types';

// Почему нет мощности: станок не выбран или выбран, но молчит. null — всё хорошо или
// пульт ещё не знает (данных нет, связь с вентилятором пропала: об этом скажет плашка).
export type TrainerProblem = 'notChosen' | 'waiting';

export function getTrainerProblem(
  status: BoardStatus | null,
  isOffline: boolean,
): TrainerProblem | null {
  if (!status || isOffline || status.trainer) return null;
  // Старая прошивка не присылает trainerChosen и подключается к любому станку.
  return status.trainerChosen === false ? 'notChosen' : 'waiting';
}

// На главном экране это кнопка, она открывает «Устройства».
export const TRAINER_PROMPT: Record<TrainerProblem, string> = {
  notChosen: 'Станок не выбран — нажмите, чтобы выбрать',
  waiting: 'Жду станок — включите его',
};

// В видах для руля и телевизора «Устройств» нет.
export const TRAINER_NOTE: Record<TrainerProblem, string> = {
  notChosen: 'Станок не выбран: выберите его в обычном виде',
  waiting: 'Жду станок — включите его',
};

// Ремень подключён, но пульса нет: чаще всего он сухой.
export const isHeartSilent = (status: BoardStatus | null) =>
  Boolean(status?.hrLink && !status.hrFresh);
