const twoDigits = (value: number) => String(value).padStart(2, '0');

export const formatKilobytes = (bytes: number) => `${Math.round(bytes / 1024)} КБ`;

export function formatUptime(seconds: number) {
  const hours = Math.floor(seconds / 3600);
  const minutes = Math.floor((seconds % 3600) / 60);
  return hours ? `${hours} ч ${minutes} мин` : `${minutes} мин`;
}

export function formatLastSeen(seconds: number) {
  if (seconds < 10) return 'сейчас';
  if (seconds < 60) return 'меньше минуты';
  return `${Math.floor(seconds / 60)} мин`;
}

function formatSinceBoot(milliseconds: number) {
  const seconds = Math.floor(milliseconds / 1000);
  const parts = [Math.floor(seconds / 3600), Math.floor(seconds / 60) % 60, seconds % 60];
  return parts.map(twoDigits).join(':');
}

// Дата и время, а если часы платы не были установлены — время от её запуска.
export function formatLogTime(epochSeconds: number, bootMilliseconds: number) {
  if (!epochSeconds) return formatSinceBoot(bootMilliseconds);
  const date = new Date(epochSeconds * 1000);
  const day = [date.getDate(), date.getMonth() + 1].map(twoDigits).join('.');
  const time = [date.getHours(), date.getMinutes(), date.getSeconds()].map(twoDigits).join(':');
  return `${day} ${time}`;
}

// Текст ошибки для середины фразы: без точки в конце и со строчной буквы («Нет связи» —
// «нет связи»), но сокращения вроде FTP остаются как есть.
export function getErrorText(error: unknown) {
  const text = (error instanceof Error ? error.message : String(error)).replace(/\.$/, '');
  return /^\p{Lu}\p{Ll}/u.test(text) ? text[0].toLowerCase() + text.slice(1) : text;
}
