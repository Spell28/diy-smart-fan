import {useEffect, useRef, type ComponentPropsWithoutRef} from 'react';

// Поле со своей проверкой: браузер покажет error у поля и не отправит форму.
interface Props extends ComponentPropsWithoutRef<'input'> {
  error: string; // пустая строка — ошибки нет
}

export function ValidatedInput({error, ...inputProps}: Props) {
  const inputRef = useRef<HTMLInputElement>(null);

  useEffect(() => inputRef.current?.setCustomValidity(error), [error]);

  return <input {...inputProps} ref={inputRef} />;
}
