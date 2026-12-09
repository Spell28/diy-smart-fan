import {expect, test} from 'vitest';

import type {LogLine, LogPage} from '../board/types';
import {JournalFeed, type JournalView} from './journalFeed';

const line = (sequence: number): LogLine => [sequence, sequence * 1000, `строка ${sequence}`, 0];

function createFeed() {
  const requests: {after: number; answer: (page: LogPage) => void}[] = [];
  const views: JournalView[] = [];
  const feed = new JournalFeed(
    after =>
      new Promise(resolve => {
        requests.push({after, answer: resolve});
      }),
    view => views.push(view),
  );
  return {feed, requests, views};
}

const tick = () => new Promise(resolve => setTimeout(resolve));

test('страница, запрошенная до очистки, не возвращает стёртые строки', async () => {
  const {feed, requests, views} = createFeed();
  const polling = feed.loadNew();
  let isCleared = false;
  const clearing = feed.clear(async () => {
    isCleared = true;
  });
  expect(views.at(-1)?.lines).toEqual([]);

  requests[0].answer({id: 1, lines: [line(1), line(2)], more: false});
  await polling;
  await tick();
  expect(isCleared).toBe(true);
  expect(views.at(-1)?.lines).toEqual([]);

  // После очистки журнал читается с начала.
  expect(requests[1].after).toBe(0);
  requests[1].answer({id: 2, lines: [line(1)], more: false});
  await clearing;
  expect(views.at(-1)?.lines).toEqual([line(1)]);
});

test('новые строки дописываются, второй опрос в пути не задваивает их', async () => {
  const {feed, requests, views} = createFeed();
  const first = feed.loadNew();
  const second = feed.loadNew();
  requests[0].answer({id: 1, lines: [line(1), line(2)], more: false});
  await Promise.all([first, second]);
  expect(requests).toHaveLength(1);

  const next = feed.loadNew();
  expect(requests[1].after).toBe(2);
  requests[1].answer({id: 1, lines: [line(3)], more: false});
  await next;
  expect(views.at(-1)).toEqual({lines: [line(1), line(2), line(3)], isLoaded: true});
});
