// Придуманная тренировка для демо: разминка и два интервала, 5 минут по кругу.
// Ступени — те, что плата выбрала бы сама при FTP 201.

const PART_SECONDS = 60;

const PARTS = [
  {power: 110, hr: 115, stage: 2},
  {power: 230, hr: 155, stage: 8},
  {power: 120, hr: 135, stage: 3},
  {power: 230, hr: 160, stage: 8},
  {power: 120, hr: 130, stage: 3},
];

export function rideAt(seconds: number) {
  return PARTS[Math.floor(seconds / PART_SECONDS) % PARTS.length];
}
