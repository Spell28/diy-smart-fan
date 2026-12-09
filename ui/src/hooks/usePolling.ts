import {useEffect, useEffectEvent} from 'react';

// Повторяет задачу, пока isActive. Следующий запрос — только после ответа на прошлый,
// чтобы не копить их на медленной связи. signal прерван — результат уже не нужен.
export function usePolling(
  task: (signal: AbortSignal) => Promise<unknown>,
  intervalMs: number,
  isActive: boolean,
) {
  const runTask = useEffectEvent(task);

  useEffect(() => {
    if (!isActive) return;
    const controller = new AbortController();
    let isRunning = false;
    const tick = async () => {
      if (isRunning) return;
      isRunning = true;
      try {
        await runTask(controller.signal);
      } finally {
        isRunning = false;
      }
    };
    void tick();
    const timer = setInterval(tick, intervalMs);
    return () => {
      clearInterval(timer);
      controller.abort();
    };
  }, [intervalMs, isActive]);
}
