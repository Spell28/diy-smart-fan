import {useCallback, useState} from 'react';

import {AirflowBackground} from './airflow/AirflowBackground';
import {useBoard} from './board/useBoard';
import {useSettings} from './board/useSettings';
import {DemoAirflow} from './demo/DemoAirflow';
import {DemoBanner} from './components/DemoBanner';
import {useReloadOnNewVersion} from './hooks/useReloadOnNewVersion';
import {useScreenFit} from './hooks/useScreenFit';
import {NotificationArea} from './notifications/NotificationArea';
import {MainScreen} from './screens/MainScreen';
import {RideScreen} from './screens/RideScreen';
import {TvScreen} from './screens/TvScreen';
import {useScreenChoice} from './screens/useScreenChoice';
import {DevicesSheet} from './sheets/DevicesSheet';
import {SettingsSheet} from './sheets/SettingsSheet';
import type {SheetName} from './sheets/sheetName';
import {SystemSheet} from './sheets/SystemSheet';
import {useBoardAnnouncements} from './useBoardAnnouncements';

const hasAirflowDemo = new URLSearchParams(location.search).has('demo');
const DEFAULT_FTP = 200; // пока плата не прислала настройки

export function App() {
  const {status, isOffline, fan, selectMode, waitForNewFirmware} = useBoard();
  const {settings, loadSettings, saveSettings} = useSettings(status !== null && !isOffline);
  const [screen, setScreen] = useScreenChoice();
  const showMainScreen = () => setScreen('main');
  const [openSheet, setOpenSheet] = useState<SheetName | null>(null);
  const [hasUnsavedSettings, setHasUnsavedSettings] = useState(false);
  // Окно закрылось любым способом — несохранённого больше нет.
  const closeSheet = useCallback(() => {
    setOpenSheet(null);
    setHasUnsavedSettings(false);
  }, []);
  const reopenSettings = useCallback(
    () => setOpenSheet(current => current ?? 'settings'), // другое окно человек открыл сам
    [],
  );
  const [isUploading, setIsUploading] = useState(false);

  useScreenFit();
  useBoardAnnouncements(status, fan);
  useReloadOnNewVersion(status?.version, hasUnsavedSettings || isUploading);

  const limits = {ftp: settings?.ftp ?? DEFAULT_FTP, maxHeartRate: settings?.hrMax ?? 0};

  return (
    <>
      {import.meta.env.MODE === 'demo' && <DemoBanner />}
      {screen === 'main' && (
        <MainScreen
          status={status}
          fan={fan}
          relayMap={settings?.map}
          onSelectMode={selectMode}
          onOpenSheet={setOpenSheet}
        />
      )}
      {screen === 'ride' && (
        <RideScreen status={status} fan={fan} onSelectMode={selectMode} onExit={showMainScreen} />
      )}
      {screen === 'tv' && <TvScreen status={status} fan={fan} onExit={showMainScreen} />}

      <SettingsSheet
        isOpen={openSheet === 'settings'}
        onClose={closeSheet}
        onReopen={reopenSettings}
        hasUnsavedChanges={hasUnsavedSettings}
        onUnsavedChange={setHasUnsavedSettings}
        loadSettings={loadSettings}
        saveSettings={saveSettings}
        screen={screen}
        onScreenChange={setScreen}
      />
      <DevicesSheet isOpen={openSheet === 'devices'} onClose={closeSheet} />
      <SystemSheet
        isOpen={openSheet === 'system'}
        onClose={closeSheet}
        isUploading={isUploading}
        onUploadingChange={setIsUploading}
        onFirmwareInstalled={waitForNewFirmware}
      />
      {openSheet === null && <NotificationArea />}

      {hasAirflowDemo ? (
        <DemoAirflow {...limits} />
      ) : (
        <AirflowBackground
          {...limits}
          stage={status && !isOffline ? fan.stage : 0}
          watts={status?.trainer ? status.power : 0}
          heartRate={status?.hrFresh ? status.hr : 0}
        />
      )}
    </>
  );
}
