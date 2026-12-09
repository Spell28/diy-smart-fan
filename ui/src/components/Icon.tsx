import {classNames} from '../lib/classNames';

const ICONS = {
  bike: (
    <>
      <circle cx="5.5" cy="16" r="3.5" />
      <circle cx="18.5" cy="16" r="3.5" />
      <path d="M5.5 16 9 8h6l3.5 8M9 8l3 8h-6.5M8 5h3" />
    </>
  ),
  heart: (
    <path d="M12 20s-7.5-4.6-7.5-10.3A4.2 4.2 0 0 1 12 7.2a4.2 4.2 0 0 1 7.5 2.5C19.5 15.4 12 20 12 20z" />
  ),
  phone: (
    <>
      <rect x="7" y="2.5" width="10" height="19" rx="2.5" />
      <path d="M11 18h2" />
    </>
  ),
  sliders: (
    <>
      <path d="M4 6h9M17 6h3M4 12h3M11 12h9M4 18h11M19 18h1" />
      <circle cx="15" cy="6" r="2" />
      <circle cx="9" cy="12" r="2" />
      <circle cx="17" cy="18" r="2" />
    </>
  ),
  terminal: (
    <>
      <rect x="3" y="4" width="18" height="16" rx="3" />
      <path d="m7.5 9.5 3 2.5-3 2.5M13 15h3.5" />
    </>
  ),
  info: (
    <>
      <circle cx="12" cy="12" r="9" />
      <path d="M12 11v5.5M12 7.5v.01" />
    </>
  ),
  close: <path d="M6 6l12 12M18 6 6 18" />,
  minus: <path d="M5 12h14" />,
  plus: <path d="M5 12h14M12 5v14" />,
  search: (
    <>
      <circle cx="10.5" cy="10.5" r="6.5" />
      <path d="m15.5 15.5 4.5 4.5" />
    </>
  ),
  refresh: <path d="M20 12a8 8 0 1 1-2.4-5.7M20 4v5h-5" />,
  power: <path d="M12 3v8M7.2 6.3a7.5 7.5 0 1 0 9.6 0" />,
  auto: <path d="M5 19 10.5 5h3L19 19M7.4 13.5h9.2" />,
  cadence: (
    <>
      <circle cx="12" cy="12" r="8" />
      <circle cx="12" cy="12" r="1.6" />
      <path d="M12 12 16 7" />
    </>
  ),
  speed: <path d="M4 17a8 8 0 1 1 16 0M12 17l4.5-5" />,
  trash: <path d="M4 7h16M9.5 7V4.5h5V7M6.5 7l1 13h9l1-13" />,
  upload: <path d="M12 16V4M7 9l5-5 5 5M4 20h16" />,
  check: <path d="m5 12.5 4.5 4.5L19 7" />,
  restart: <path d="M4 12a8 8 0 1 0 2.4-5.7M4 4v5h5" />,
  pause: <path d="M8.5 5v14M15.5 5v14" />,
  play: <path d="M7.5 5v14l11-7z" />,
  wifi: (
    <>
      <path d="M2.5 9a14 14 0 0 1 19 0M5.5 12.5a9.5 9.5 0 0 1 13 0M8.8 16a5 5 0 0 1 6.4 0" />
      <circle cx="12" cy="19.2" r=".6" />
    </>
  ),
};

export type IconName = keyof typeof ICONS;

export function Icon({name, className}: {name: IconName; className?: string}) {
  return (
    <svg className={classNames('icon', className)} viewBox="0 0 24 24" aria-hidden="true">
      {ICONS[name]}
    </svg>
  );
}
