import {useCallback, useEffect, useReducer, useRef} from 'react';

import {getRollbackText} from '../components/fanText';
import {useNotifications} from '../notifications/notificationsContext';

import {
  boardReducer,
  initialBoardState,
  selectFanState,
  type FanState,
  type Rollback,
} from './boardReducer';
import {LiveConnection} from './LiveConnection';
import {useModeQueue} from './useModeQueue';

// Выбор показан сразу, но не удался: экран уже вернулся к правде, а подсказка и диктор
// объясняют, почему кнопка «отскочила», и говорят, что сейчас на самом деле.
function useRollbackWarning(rollback: Rollback | null, fan: FanState) {
  const {notifyError} = useNotifications();
  const fanRef = useRef(fan);
  useEffect(() => {
    fanRef.current = fan;
  });
  useEffect(() => {
    if (rollback) notifyError(getRollbackText(rollback.reason, fanRef.current));
  }, [notifyError, rollback]);
}

// Живое состояние платы и управление режимом вентилятора.
export function useBoard() {
  const [state, dispatch] = useReducer(boardReducer, initialBoardState);
  const connectionRef = useRef<LiveConnection>(null);

  useEffect(() => {
    const connection = new LiveConnection({
      onStatus: status => dispatch({type: 'statusReceived', status, now: Date.now()}),
      onLost: () => dispatch({type: 'connectionLost'}),
    });
    connectionRef.current = connection;
    return () => connection.close();
  }, []);

  const fan = selectFanState(state);
  const selectMode = useModeQueue(dispatch);
  useRollbackWarning(state.rollback, fan);
  const waitForNewFirmware = useCallback(() => connectionRef.current?.waitForNewFirmware(), []);

  return {
    status: state.status,
    isOffline: state.isOffline,
    fan,
    selectMode,
    waitForNewFirmware,
  };
}
