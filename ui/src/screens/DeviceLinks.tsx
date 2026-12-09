import type {BoardStatus} from '../board/types';
import {getDeviceLinks, type LinkState} from '../components/deviceLinkText';
import {Icon, type IconName} from '../components/Icon';
import {classNames} from '../lib/classNames';

interface LinkProps {
  icon: IconName;
  state: LinkState;
  text: string;
}

function DeviceLink({icon, state, text}: LinkProps) {
  return (
    <span
      className={classNames(
        'links__item',
        state === 'connected' && 'links__item--ok',
        state === 'silent' && 'links__item--warn',
      )}
      title={text}
    >
      <Icon name={icon} className="links__icon" />
    </span>
  );
}

interface Props {
  status: BoardStatus | null;
  isOffline: boolean;
  onClick: () => void;
}

// Кто на связи. Для диктора состояние — в имени кнопки.
export function DeviceLinks({status, isOffline, onClick}: Props) {
  const links = getDeviceLinks(status);
  const summary = isOffline ? 'Нет связи с вентилятором' : links.map(({text}) => text).join('; ');

  return (
    <button
      className="links"
      onClick={onClick}
      aria-label={status || isOffline ? `Устройства. ${summary}` : 'Устройства'}
      title="Устройства: связь, поиск, выбор"
    >
      {links.map(({icon, name, state, text}) => (
        <DeviceLink key={name} icon={icon} state={state} text={text} />
      ))}
    </button>
  );
}
