import type {BoardStatus} from '../board/types';
import {Icon} from '../components/Icon';
import type {SheetName} from '../sheets/sheetName';
import {DeviceLinks} from './DeviceLinks';

interface Props {
  status: BoardStatus | null;
  isOffline: boolean;
  onOpenSheet: (sheet: SheetName) => void;
}

export function TopBar({status, isOffline, onOpenSheet}: Props) {
  return (
    <div className="topbar">
      <DeviceLinks status={status} isOffline={isOffline} onClick={() => onOpenSheet('devices')} />
      <span className="topbar__spacer" />
      <button
        className="icon-button topbar__button"
        onClick={() => onOpenSheet('settings')}
        aria-label="Настройки"
        title="Настройки: FTP, пульс, границы ступеней, задержки"
      >
        <Icon name="sliders" />
      </button>
      <button
        className="icon-button topbar__button"
        onClick={() => onOpenSheet('system')}
        aria-label="Система и журнал"
        title="Система: память, Wi-Fi, журнал, прошивка"
      >
        <Icon name="terminal" />
      </button>
    </div>
  );
}
