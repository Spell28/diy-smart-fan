import type {BoardStatus} from '../board/types';
import type {IconName} from './Icon';

export type LinkState = 'connected' | 'silent' | 'lost';

const STATE_TEXT: Record<LinkState, string> = {
  connected: 'на связи',
  silent: 'подключён, но пульса нет',
  lost: 'нет связи',
};

// Станок, пульсометр, телефон — всегда в этом порядке.
export function getDeviceLinks(status: BoardStatus | null) {
  const heartWithoutPulse: LinkState = status?.hrLink ? 'silent' : 'lost';
  const links: {icon: IconName; name: string; state: LinkState}[] = [
    {icon: 'bike', name: 'Станок', state: status?.trainer ? 'connected' : 'lost'},
    {icon: 'heart', name: 'Пульсометр', state: status?.hrFresh ? 'connected' : heartWithoutPulse},
    {icon: 'phone', name: 'Телефон с MyWhoosh', state: status?.phone ? 'connected' : 'lost'},
  ];
  return links.map(link => ({...link, text: `${link.name}: ${STATE_TEXT[link.state]}`}));
}
