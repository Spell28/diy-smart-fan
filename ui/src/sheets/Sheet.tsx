import {
  useEffect,
  useRef,
  type MouseEvent,
  type PointerEvent,
  type ReactNode,
  type Ref,
  type SyntheticEvent,
} from 'react';

import {Icon} from '../components/Icon';
import {NotificationArea} from '../notifications/NotificationArea';
import {confirmDiscard} from './confirmDiscard';

interface Props {
  title: string;
  isOpen: boolean;
  onClose: () => void;
  hasUnsavedChanges?: boolean; // перед закрытием спросить
  titleRef?: Ref<HTMLHeadingElement>;
  headerAction?: ReactNode;
  children: ReactNode;
}

const isOnBackdrop = (event: SyntheticEvent) => event.target === event.currentTarget;

// Окно поверх пульта. Содержимое остаётся на странице и закрытым: журнал и ход загрузки
// прошивки не теряются.
export function Sheet({
  title,
  isOpen,
  onClose,
  hasUnsavedChanges = false,
  titleRef,
  headerAction,
  children,
}: Props) {
  const dialogRef = useRef<HTMLDialogElement>(null);
  const isPressOnBackdropRef = useRef(false);

  useEffect(() => {
    const dialog = dialogRef.current!;
    if (isOpen && !dialog.open) {
      dialog.showModal();
      // Диктор сначала назовёт окно, а не кнопку в нём. Рамку фокуса тут не рисуем: это
      // не кнопка. Если фокус придёт сюда позже, например с пропавшей кнопки, рамка нужна:
      // иначе с клавиатуры не понять, где он.
      const title = dialog.querySelector('h2');
      title?.classList.add('sheet__title--opening');
      title?.addEventListener('blur', () => title.classList.remove('sheet__title--opening'), {
        once: true,
      });
      title?.focus();
    } else if (!isOpen && dialog.open) {
      dialog.close();
    }
  }, [isOpen]);

  const requestClose = () => {
    if (confirmDiscard(hasUnsavedChanges)) onClose();
  };

  // Esc. Такое же событие приходит и от поля выбора файла внутри окна.
  const handleCancel = (event: SyntheticEvent) => {
    if (!isOnBackdrop(event)) return;
    event.preventDefault();
    requestClose();
  };

  // Браузер закрыл окно сам. Если закрыли мы, могло уже открыться другое.
  const handleClosed = () => {
    if (isOpen) onClose();
  };

  // Тап мимо окна попадает в сам dialog, а не в его содержимое. Нажатие проверяем отдельно:
  // click придёт сюда же, если выделяли текст в поле и отпустили мышь за его краем.
  const handlePointerDown = (event: PointerEvent) => {
    isPressOnBackdropRef.current = isOnBackdrop(event);
  };
  const handleClick = (event: MouseEvent) => {
    if (isOnBackdrop(event) && isPressOnBackdropRef.current) requestClose();
  };

  return (
    <dialog
      className="sheet"
      ref={dialogRef}
      onCancel={handleCancel}
      onClose={handleClosed}
      onPointerDown={handlePointerDown}
      onClick={handleClick}
      aria-label={title}
    >
      <div className="sheet__head">
        <h2 className="sheet__title" ref={titleRef} tabIndex={-1}>
          {title}
        </h2>
        {headerAction}
        <button
          className="icon-button icon-button--sheet"
          onClick={requestClose}
          aria-label="Закрыть"
          title="Закрыть"
        >
          <Icon name="close" />
        </button>
      </div>
      {children}
      {isOpen && <NotificationArea />}
    </dialog>
  );
}
