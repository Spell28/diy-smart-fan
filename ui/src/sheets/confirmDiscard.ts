const DISCARD_QUESTION = 'Закрыть без сохранения? Изменения пропадут.';

export const confirmDiscard = (hasUnsavedChanges: boolean) =>
  !hasUnsavedChanges || confirm(DISCARD_QUESTION);
