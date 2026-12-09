import {classNames} from '../lib/classNames';
import {useNotificationState} from './notificationsContext';

// Открытое окно лежит поверх всей страницы, и всё вне его не видно ни глазу, ни диктору.
// Поэтому область одна, но стоит то на главном экране, то внутри открытого окна.
export function NotificationArea() {
  const {toast, politeSpeech, urgentSpeech} = useNotificationState();
  return (
    <>
      <div
        className={classNames(
          'toast',
          toast.isVisible && 'toast--visible',
          toast.isError && 'toast--bad',
        )}
        aria-hidden="true"
      >
        {toast.text}
      </div>
      <div className="visually-hidden" role="status">
        {politeSpeech}
      </div>
      <div className="visually-hidden" role="alert">
        {urgentSpeech}
      </div>
    </>
  );
}
