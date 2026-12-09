import {useState, type FormEvent, type ReactNode} from 'react';

import type {Settings} from '../board/types';
import {Icon} from '../components/Icon';
import {classNames} from '../lib/classNames';
import type {ScreenName} from '../screens/screenChoice';
import {Field, getHintId} from './Field';
import {ScreenSettings} from './ScreenSettings';
import {
  DELAY_FIELDS,
  getRelayMapError,
  HEART_FIELDS,
  POWER_FIELDS,
  toDraft,
  toSettings,
  type NumberField,
  type SettingsDraft,
} from './settingsDraft';
import {ValidatedInput} from './ValidatedInput';
import {ZoneInputs} from './ZoneInputs';

const FORM_ID = 'settingsForm';

export const RELAY_MAP_FIELD = {
  id: 'map',
  label: 'Комбинации для ступеней 1–8',
  hint: 'восемь чисел от 1 до 8, через пробел или слитно',
  help: 'Какое сочетание реле включает каждая ступень. Если ступени дуют не по порядку, переставьте числа. Если на какой-то ступени мотор гудит и не крутится, поставьте ей число соседней.',
};

interface GroupProps {
  id: string;
  title: string;
  isFirst?: boolean;
  isBusy?: boolean; // вместо полей заглушки, плата ещё не прислала значения
  children: ReactNode;
}

export function FieldGroup({id, title, isFirst, isBusy, children}: GroupProps) {
  return (
    <div role="group" aria-labelledby={id} aria-busy={isBusy || undefined}>
      <h3 id={id} className={classNames('sheet__subtitle', isFirst && 'sheet__subtitle--first')}>
        {title}
      </h3>
      {children}
    </div>
  );
}

interface Props {
  initialSettings: Settings;
  notice?: ReactNode; // над полями: например, что плата их не приняла
  screen: ScreenName;
  onScreenChange: (screen: ScreenName) => void;
  onEdit: () => void;
  onSave: (settings: Settings) => void;
}

export function SettingsForm({
  initialSettings,
  notice,
  screen,
  onScreenChange,
  onEdit,
  onSave,
}: Props) {
  const [draft, setDraft] = useState(() => toDraft(initialSettings));

  const changeDraft = (changes: Partial<SettingsDraft>) => {
    setDraft({...draft, ...changes});
    onEdit();
  };

  const handleSubmit = (event: FormEvent) => {
    event.preventDefault();
    onSave(toSettings(draft));
  };

  const renderNumberField = ({name, label, hint, help, min, max}: NumberField) => (
    <Field key={name} id={name} label={label} hint={hint} help={help}>
      <input
        className="input"
        id={name}
        type="number"
        min={min}
        max={max}
        required
        value={draft[name]}
        onChange={event => changeDraft({[name]: event.target.value})}
        aria-describedby={hint && getHintId(name)}
      />
    </Field>
  );

  return (
    <>
      <form className="sheet__body" id={FORM_ID} onSubmit={handleSubmit}>
        {notice}
        <FieldGroup id="groupPower" title="Мощность" isFirst>
          {POWER_FIELDS.map(renderNumberField)}
          <ZoneInputs
            ftp={draft.ftp}
            zones={draft.zones}
            onChange={zones => changeDraft({zones})}
          />
        </FieldGroup>
        <FieldGroup id="groupHeart" title="Пульс">
          {HEART_FIELDS.map(renderNumberField)}
        </FieldGroup>
        <FieldGroup id="groupDelay" title="Задержки, секунды">
          {DELAY_FIELDS.map(renderNumberField)}
        </FieldGroup>
        <FieldGroup id="groupRelay" title="Реле">
          <Field {...RELAY_MAP_FIELD} isWide>
            <ValidatedInput
              className="input input--text"
              id="map"
              type="text"
              inputMode="numeric"
              autoComplete="off"
              value={draft.map}
              error={getRelayMapError(draft.map)}
              onChange={event => changeDraft({map: event.target.value})}
              aria-describedby={getHintId('map')}
            />
          </Field>
        </FieldGroup>
        <FieldGroup id="groupScreen" title="Этот экран">
          <ScreenSettings screen={screen} onScreenChange={onScreenChange} />
        </FieldGroup>
      </form>
      <div className="sheet__foot">
        <button
          className="button button--primary"
          type="submit"
          form={FORM_ID}
          title="Сохранить настройки в вентилятор"
        >
          <Icon name="check" /> Сохранить
        </button>
      </div>
    </>
  );
}
