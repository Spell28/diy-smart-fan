import {Skeleton} from './Skeleton';

interface Props {
  value: number | string | null;
  className: string;
  isLoading?: boolean; // плата ещё ничего не прислала: заглушка, а не прочерк
  sample?: string; // обычное значение: заглушка его ширины
}

// Показатель: null — данных нет. Прочерк диктор не произносит, поэтому для него слова.
export function Reading({value, className, isLoading = false, sample = '000'}: Props) {
  if (value === null && isLoading) {
    return (
      <b className={className}>
        <Skeleton text={sample} />
        <span className="visually-hidden">загружаю</span>
      </b>
    );
  }
  return (
    <b className={className}>
      {value ?? (
        <>
          <span aria-hidden="true">—</span>
          <span className="visually-hidden">нет данных</span>
        </>
      )}
    </b>
  );
}
