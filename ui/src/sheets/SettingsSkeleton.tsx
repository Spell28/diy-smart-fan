import {Icon} from '../components/Icon';
import {Skeleton} from '../components/Skeleton';
import type {ScreenName} from '../screens/screenChoice';
import {Field} from './Field';
import {FieldGroup, RELAY_MAP_FIELD} from './SettingsForm';
import {ScreenSettings} from './ScreenSettings';
import {DELAY_FIELDS, HEART_FIELDS, POWER_FIELDS, type NumberField} from './settingsDraft';
import {ZoneInputsSkeleton} from './ZoneInputs';

interface Props {
  error: string | null;
  onRetry: () => void;
  screen: ScreenName;
  onScreenChange: (screen: ScreenName) => void;
}

// Форма, пока плата не прислала настройки: те же подписи и подсказки, вместо чисел — заглушки.
// Порядок групп — как в SettingsForm: окно сразу нужной высоты. «Этот экран» от платы
// не зависит и работает сразу, поэтому он не «занят».
export function SettingsSkeleton({error, onRetry, screen, onScreenChange}: Props) {
  const renderField = ({name, label, hint, help}: NumberField) => (
    <Field key={name} id={name} label={label} hint={hint} help={help} isGroup>
      <Skeleton className="skeleton--input" />
    </Field>
  );

  return (
    <>
      <div className="sheet__body">
        <FieldGroup id="groupPower" title="Мощность" isFirst isBusy>
          {POWER_FIELDS.map(renderField)}
          <ZoneInputsSkeleton />
        </FieldGroup>
        <FieldGroup id="groupHeart" title="Пульс" isBusy>
          {HEART_FIELDS.map(renderField)}
        </FieldGroup>
        <FieldGroup id="groupDelay" title="Задержки, секунды" isBusy>
          {DELAY_FIELDS.map(renderField)}
        </FieldGroup>
        <FieldGroup id="groupRelay" title="Реле" isBusy>
          <Field {...RELAY_MAP_FIELD} isWide isGroup>
            <Skeleton className="skeleton--wide" />
          </Field>
        </FieldGroup>
        <FieldGroup id="groupScreen" title="Этот экран">
          <ScreenSettings screen={screen} onScreenChange={onScreenChange} />
        </FieldGroup>
      </div>
      <div className="sheet__foot" role="status">
        {error ? (
          <>
            <p className="sheet__error">{error}</p>
            <button className="button" onClick={onRetry}>
              Повторить
            </button>
          </>
        ) : (
          <button className="button button--primary" disabled>
            <Icon name="check" /> Загружаю…
          </button>
        )}
      </div>
    </>
  );
}
