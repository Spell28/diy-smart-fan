import type {ReactNode} from 'react';

import {HelpTip} from './HelpTip';

interface Props {
  id: string;
  label: string;
  hint?: string;
  help: string;
  isWide?: boolean; // поле под подписью, а не справа
  isGroup?: boolean; // полей несколько: подпись относится ко всем
  children: ReactNode;
}

const NO_BREAK_SPACE = '\u00a0'; // значок не отрывается от подписи

export const getHintId = (id: string) => `${id}Hint`;
export const getLabelId = (id: string) => `${id}Label`;

// Строка настроек: подпись с пояснением и поле с тем же id.
export function Field({id, label, hint, help, isWide, isGroup, children}: Props) {
  return (
    <div className={isWide ? 'field field--wide' : 'field'}>
      <div className="field__text">
        {isGroup ? <span id={getLabelId(id)}>{label}</span> : <label htmlFor={id}>{label}</label>}
        {NO_BREAK_SPACE}
        <HelpTip topic={label} text={help} />
        {hint && (
          <small className="field__hint" id={getHintId(id)}>
            {hint}
          </small>
        )}
      </div>
      {children}
    </div>
  );
}
