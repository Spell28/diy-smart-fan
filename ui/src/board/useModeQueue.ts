import {useCallback, useRef, type Dispatch} from 'react';

import {getErrorText} from '../lib/format';
import {boardApi} from './boardApi';
import {SETTLE_MS, type BoardAction, type ModeChoice} from './boardReducer';
import type {SelectMode} from './fanCommand';

// Запросы идут по одному: параллельные могли бы прийти не по порядку, и вентилятор
// остался бы не на последней нажатой ступени. Из нажатых за это время важна только последняя.
export function useModeQueue(dispatch: Dispatch<BoardAction>): SelectMode {
  const lastChoiceIdRef = useRef(0);
  const queuedChoiceRef = useRef<ModeChoice>(null);
  const isSendingRef = useRef(false);

  const sendQueuedChoices = useCallback(async () => {
    if (isSendingRef.current) return;
    isSendingRef.current = true;
    while (queuedChoiceRef.current) {
      const choice = queuedChoiceRef.current;
      const {id} = choice;
      queuedChoiceRef.current = null;
      try {
        await boardApi.setMode(choice);
        dispatch({type: 'modeAccepted', id, settleBy: Date.now() + SETTLE_MS});
      } catch (error) {
        // Уже нажали другое — этот отказ reducer пропустит: важен только последний выбор.
        dispatch({type: 'modeRejected', id, reason: getErrorText(error)});
      }
    }
    isSendingRef.current = false;
  }, [dispatch]);

  return useCallback<SelectMode>(
    ({mode, stage = 0, boost = 0, adjust = false}) => {
      lastChoiceIdRef.current += 1;
      const id = lastChoiceIdRef.current;
      const choice: ModeChoice = {id, mode, stage, boost, adjust, settleBy: null};
      queuedChoiceRef.current = choice;
      dispatch({type: 'modeSelected', choice});
      void sendQueuedChoices();
    },
    [dispatch, sendQueuedChoices],
  );
}
