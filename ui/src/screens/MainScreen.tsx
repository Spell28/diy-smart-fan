import type {FanState} from '../board/boardReducer';
import type {SelectMode} from '../board/fanCommand';
import type {BoardStatus} from '../board/types';
import {classNames} from '../lib/classNames';
import type {SheetName} from '../sheets/sheetName';
import {FanPanel} from './FanPanel';
import {RidePanel} from './RidePanel';
import {TopBar} from './TopBar';

interface Props {
  status: BoardStatus | null;
  fan: FanState;
  relayMap?: number[];
  onSelectMode: SelectMode;
  onOpenSheet: (sheet: SheetName) => void;
}

// Обычный вид: всё управление и вход в окна.
export function MainScreen({status, fan, relayMap, onSelectMode, onOpenSheet}: Props) {
  const {isOffline} = fan;
  return (
    <main className={classNames('remote', isOffline && 'remote--offline')}>
      <h1 className="visually-hidden" tabIndex={-1}>
        Пульт вентилятора
      </h1>
      <TopBar status={status} isOffline={isOffline} onOpenSheet={onOpenSheet} />
      <RidePanel
        status={status}
        isOffline={isOffline}
        onOpenDevices={() => onOpenSheet('devices')}
      />
      <FanPanel fan={fan} relayMap={relayMap} onSelectMode={onSelectMode} />
    </main>
  );
}
