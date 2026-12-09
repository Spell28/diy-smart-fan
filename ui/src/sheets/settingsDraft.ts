// Поля окна «Настройки»: описание, перевод в данные платы и обратно, проверка.

import type {Settings} from '../board/types';

type NumberSetting = Exclude<keyof Settings, 'zones' | 'map'>;

// Пока человек печатает, в полях текст: пустое поле и «0» — разные вещи.
export type SettingsDraft = Record<NumberSetting, string> & {zones: string[]; map: string};

export interface NumberField {
  name: NumberSetting;
  label: string;
  hint?: string; // коротко, видно всегда
  help: string; // подробно, по значку «i»
  min: number;
  max: number;
}

export const POWER_FIELDS: NumberField[] = [
  {
    name: 'ftp',
    label: 'FTP, Вт',
    hint: 'от него считаются зоны',
    help: 'Мощность, которую вы можете держать около часа. От неё в процентах считаются границы всех ступеней. Чем больше FTP, тем слабее дует при той же мощности.',
    min: 50,
    max: 600,
  },
  {
    name: 'hyst',
    label: 'Запас на границах, Вт',
    hint: 'чтобы ступень не дёргалась',
    help: 'Мощность всё время немного скачет. Поэтому на ходу ступень меняется, только если граница пройдена с этим запасом. Вентилятор часто переключается туда-сюда — увеличьте. Реагирует слишком поздно — уменьшите, но не меньше 3: иначе реле щёлкают у границы зоны.',
    min: 3,
    max: 50,
  },
];

export const HEART_FIELDS: NumberField[] = [
  {
    name: 'warmHr',
    label: 'Разминка, пока пульс ниже',
    hint: 'не сильнее ступени 2, не дольше 5 минут; 0 — без разминки',
    help: 'В начале тренировки сильный ветер ни к чему. Пока пульс ниже этого числа, «Авто» дует не сильнее ступени 2. Через 5 минут педалирования ограничение снимется при любом пульсе. Кнопка «+» и порог пульса важнее разминки. Нужен пульсометр. Чтобы выключить разминку, поставьте 0.',
    min: 0,
    max: 200,
  },
  {
    name: 'hrMax',
    label: 'Порог',
    hint: 'с него — ступень 8; 0 — выключить',
    help: 'Защита от перегрева. Пока вы крутите педали и пульс не ниже этого числа, «Авто» включает ступень 8 при любой мощности. Перед этим проходит время из «Сильнее через». Нужен пульсометр. Чтобы пульс не включал ступень 8, поставьте 0. Разминка и обдув после финиша отключаются отдельно.',
    min: 0,
    max: 230,
  },
  {
    name: 'hrHyst',
    label: 'Запас',
    hint: 'на сколько ниже порога снять ступень 8',
    help: 'Чтобы ступень 8 не переключалась туда-сюда, когда пульс держится около порога. Например, при пороге 165 и запасе 5 пульс должен опуститься ниже 160. После этого пройдёт ещё время из «Слабее через».',
    min: 0,
    max: 30,
  },
  {
    name: 'coolHr',
    label: 'Обдув после финиша, пока пульс от',
    hint: 'ступень 2, не дольше 5 минут; 0 — не дуть',
    help: 'После финиша ещё жарко, поэтому вентилятор не выключается, а дует слабо, пока пульс не опустится ниже этого числа. Самое долгое — 5 минут с последнего оборота педалей. Нужен пульсометр. Чтобы выключить обдув, поставьте 0.',
    min: 0,
    max: 200,
  },
];

export const DELAY_FIELDS: NumberField[] = [
  {
    name: 'upDelay',
    label: 'Сильнее через',
    help: 'Сколько ждать, прежде чем дуть сильнее, когда выросла мощность или пульс дошёл до порога. Меньше — быстрее ответ на ускорение, но чаще переключения. Мощность усредняется за 5 секунд, поэтому выходит до 5 секунд дольше. Меньше 2 секунд нельзя: реле щёлкали бы от каждого скачка мощности.',
    min: 2,
    max: 120,
  },
  {
    name: 'downDelay',
    label: 'Слабее через',
    help: 'Сколько ещё дуть с прежней силой, когда мощность упала. Вам ещё жарко, а ветер уже ослаб — увеличьте, например до 60. Для интервалов ставьте больше, чем длится отдых. Меньше 5 секунд нельзя: реле щёлкали бы от каждого скачка мощности.',
    min: 5,
    max: 300,
  },
  {
    name: 'stopDelay',
    label: 'Выключить без педалей через',
    help: 'Через сколько секунд без педалей «Авто» выключит вентилятор. Ослабнуть он может раньше, по «Слабее через». Если пульс ещё высокий, вместо выключения будет обдув после финиша. Ручной режим выключается сам через 3 часа после последнего выбора, если педали не крутили 10 минут.',
    min: 10,
    max: 1800,
  },
];

const NUMBER_FIELDS = [...POWER_FIELDS, ...HEART_FIELDS, ...DELAY_FIELDS];
const STAGE_COUNT = 8;
const RELAY_COMBINATION_COUNT = 8;

type NumberValues<Value> = Record<NumberSetting, Value>;

const mapNumberFields = <Value>(getValue: (name: NumberSetting) => Value) =>
  Object.fromEntries(NUMBER_FIELDS.map(({name}) => [name, getValue(name)])) as NumberValues<Value>;

export const toDraft = (settings: Settings): SettingsDraft => ({
  ...mapNumberFields(name => String(settings[name])),
  zones: settings.zones.map(String),
  map: settings.map.join(' '),
});

// Числа через пробел, запятую или слитно: на цифровой клавиатуре iPhone пробела нет.
// Запятая в конце и лишние пробелы не мешают.
export function parseRelayMap(text: string) {
  const trimmed = text.replace(/^[\s,]+|[\s,]+$/g, '');
  const separator = /^\d{8}$/.test(trimmed) ? '' : /[\s,]+/;
  return trimmed.split(separator).map(Number);
}

export const toSettings = (draft: SettingsDraft): Settings => ({
  ...mapNumberFields(name => Number(draft[name])),
  zones: draft.zones.map(Number),
  map: parseRelayMap(draft.map),
});

// Эти ошибки браузер сам не найдёт. Пустая строка — ошибки нет.
export function getZoneError(zones: string[], index: number) {
  const isGrowing = index === 0 || Number(zones[index]) > Number(zones[index - 1]);
  return isGrowing ? '' : 'Должна быть больше предыдущей границы';
}

export function getRelayMapError(text: string) {
  const relayMap = parseRelayMap(text);
  const isValid =
    relayMap.length === STAGE_COUNT &&
    relayMap.every(
      combination =>
        Number.isInteger(combination) && combination >= 1 && combination <= RELAY_COMBINATION_COUNT,
    );
  return isValid ? '' : 'Нужно восемь чисел от 1 до 8, через пробел или слитно';
}
