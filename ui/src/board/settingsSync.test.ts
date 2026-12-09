import {expect, test} from 'vitest';

import {SettingsSync, type SettingsSnapshot} from './settingsSync';
import type {Settings} from './types';

const base: Settings = {
  ftp: 200,
  hrMax: 165,
  hrHyst: 5,
  coolHr: 110,
  warmHr: 120,
  hyst: 10,
  upDelay: 5,
  downDelay: 35,
  stopDelay: 90,
  zones: [45, 55, 65, 75, 85, 95, 105],
  map: [1, 2, 3, 4, 5, 6, 7, 8],
};

// Ответы платы приходят, когда тест скажет.
function deferred<Value>() {
  let resolve!: (value: Value) => void;
  let reject!: (error: unknown) => void;
  const promise = new Promise<Value>((onResolve, onReject) => {
    resolve = onResolve;
    reject = onReject;
  });
  return {promise, resolve, reject};
}

function createSync() {
  const loads: ReturnType<typeof deferred<Settings>>[] = [];
  const saves: {settings: Settings; answer: ReturnType<typeof deferred<unknown>>}[] = [];
  const snapshots: SettingsSnapshot[] = [];
  const sync = new SettingsSync(
    {
      getSettings: () => {
        loads.push(deferred());
        return loads[loads.length - 1].promise;
      },
      saveSettings: settings => {
        saves.push({settings, answer: deferred()});
        return saves[saves.length - 1].answer.promise;
      },
    },
    snapshot => snapshots.push(snapshot),
  );
  return {sync, loads, saves, snapshots};
}

const tick = () => new Promise(resolve => setTimeout(resolve));

test('поздняя загрузка не затирает то, что сохранили после её начала', async () => {
  const {sync, loads, saves, snapshots} = createSync();
  const loading = sync.fetch();
  const saved = {...base, ftp: 250};
  const saving = sync.save(saved);
  saves[0].answer.resolve({ok: true});
  expect(await saving).toEqual({status: 'saved', isLatest: true});

  loads[0].resolve(base);
  expect(await loading).toBe(saved);
  expect(snapshots.at(-1)).toEqual({saved, saving: null});
});

test('сохранения идут по одному, из ждущих отправляется только последнее', async () => {
  const {sync, saves} = createSync();
  const first = sync.save({...base, ftp: 210});
  const skipped = sync.save({...base, ftp: 220});
  const last = sync.save({...base, ftp: 230});
  expect(saves).toHaveLength(1);
  expect(await skipped).toEqual({status: 'skipped'});

  saves[0].answer.reject(new Error('нет связи'));
  // Отказ не последнего: после него ещё ждёт новое.
  expect(await first).toMatchObject({status: 'failed', isLatest: false});
  await tick();
  expect(saves.map(({settings}) => settings.ftp)).toEqual([210, 230]);
  saves[1].answer.reject(new Error('плохое поле'));
  expect(await last).toMatchObject({status: 'failed', isLatest: true});
});

test('пока плата сохраняет, окно открывается с отправленным', async () => {
  const {sync, loads} = createSync();
  const sent = {...base, ftp: 240};
  void sync.save(sent);
  expect(await sync.load()).toBe(sent);
  expect(loads).toHaveLength(0);
});
