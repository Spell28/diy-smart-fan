import {Skeleton} from '../components/Skeleton';
import {Field, getHintId, getLabelId} from './Field';
import {getZoneError} from './settingsDraft';
import {ValidatedInput} from './ValidatedInput';

const FIRST_ZONE_STAGE = 2;
const ZONE_COUNT = 7;

const ZONES_FIELD = {
  id: 'zones',
  label: 'Границы ступеней 2–8, % FTP',
  hint: 'под каждой — сколько это ватт',
  help: 'С какой мощности включается каждая ступень: первое поле — ступень 2, последнее — ступень 8. Ниже первой границы дует ступень 1. Уменьшите число, и ступень включится раньше. Каждая граница должна быть больше предыдущей.',
};

const replaceAt = (values: string[], position: number, value: string) =>
  values.map((current, index) => (index === position ? value : current));

interface Props {
  ftp: string;
  zones: string[];
  onChange: (zones: string[]) => void;
}

export function ZoneInputs({ftp, zones, onChange}: Props) {
  return (
    <Field {...ZONES_FIELD} isWide isGroup>
      <div
        className="zones"
        role="group"
        aria-labelledby={getLabelId('zones')}
        aria-describedby={getHintId('zones')}
      >
        {zones.map((zone, index) => {
          const stage = index + FIRST_ZONE_STAGE;
          const wattsId = `zoneWatts${stage}`;
          return (
            <span key={stage}>
              <ValidatedInput
                className="input input--zone"
                id={`zone${stage}`}
                type="number"
                min={1}
                max={250}
                required
                value={zone}
                error={getZoneError(zones, index)}
                onChange={event => onChange(replaceAt(zones, index, event.target.value))}
                aria-label={`Граница ступени ${stage}, %`}
                aria-describedby={wattsId}
              />{' '}
              <small className="zones__watts" id={wattsId}>
                {ftp && `${Math.round((Number(ftp) * Number(zone)) / 100)} Вт`}
              </small>
            </span>
          );
        })}
      </div>
    </Field>
  );
}

// Пока настройки не пришли: те же семь полей и подписи под ними.
export function ZoneInputsSkeleton() {
  return (
    <Field {...ZONES_FIELD} isWide isGroup>
      <div className="zones">
        {Array.from({length: ZONE_COUNT}, (_item, index) => (
          <span key={index}>
            <Skeleton className="skeleton--wide" />
            <small className="zones__watts">
              <Skeleton chars={5} />
            </small>
          </span>
        ))}
      </div>
    </Field>
  );
}
