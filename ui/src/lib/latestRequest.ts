// Ответы на запросы могут прийти не по порядку. start() отмечает новый запрос и возвращает
// проверку: он всё ещё последний? Только ответ последнего стоит показывать.
export function createLatestRequest() {
  let lastId = 0;
  return {
    start() {
      lastId += 1;
      const id = lastId;
      return () => id === lastId;
    },
  };
}
