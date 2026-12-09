import type {CSSProperties} from 'react';

const BLADE_ANGLES = [0, 120, 240];

function getSpinStyle(stage: number) {
  const turnSeconds = stage ? (2.4 - stage * 0.25).toFixed(2) : 0;
  return {'--spin': `${turnSeconds}s`, '--run': stage ? 'running' : 'paused'} as CSSProperties;
}

export function FanRotor({stage}: {stage: number}) {
  return (
    <div className="fan__rotor" style={getSpinStyle(stage)}>
      <svg className="fan__rotor-icon" viewBox="0 0 64 64" aria-hidden="true">
        {BLADE_ANGLES.map(angle => (
          <path
            key={angle}
            d="M32 32c-3-8-2-21 6-25 6-3 11 4 7 11-3 6-8 10-13 14z"
            transform={`rotate(${angle} 32 32)`}
          />
        ))}
        <circle cx="32" cy="32" r="5" />
      </svg>
    </div>
  );
}
