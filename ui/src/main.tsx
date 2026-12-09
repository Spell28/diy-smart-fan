import {StrictMode} from 'react';
import {createRoot} from 'react-dom/client';

import {App} from './App';
import {ErrorBoundary} from './components/ErrorBoundary';
import {MotionProvider} from './motion/MotionProvider';
import {NotificationsProvider} from './notifications/NotificationsProvider';
import './styles/index.css';

createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <ErrorBoundary>
      <NotificationsProvider>
        <MotionProvider>
          <App />
        </MotionProvider>
      </NotificationsProvider>
    </ErrorBoundary>
  </StrictMode>,
);
