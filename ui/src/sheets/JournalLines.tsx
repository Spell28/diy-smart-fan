import {memo, useLayoutEffect, useRef, type UIEvent} from 'react';

import type {LogLine} from '../board/types';
import {Skeleton} from '../components/Skeleton';
import {classNames} from '../lib/classNames';
import {formatLogTime} from '../lib/format';

// Ближе этого к низу считаем, что читают последние строки, и прокручиваем к новым.
const STICKY_SCROLL_PX = 30;
const TROUBLE_PATTERN = /ОШИБ|ПАДЕН|СТОРОЖ|Потерян|не получилось|не удалось|ВНИМАНИЕ/i;
const STAGE_CHANGE_PREFIX = '>>';

function getLineModifier(text: string) {
  if (TROUBLE_PATTERN.test(text)) return 'journal__line--bad';
  return text.startsWith(STAGE_CHANGE_PREFIX) && 'journal__line--stage';
}

// Пока первые строки не пришли: несколько строк-заглушек разной длины, как в настоящем журнале.
const SKELETON_LINE_CHARS = [34, 22, 40, 28, 36, 18];

function SkeletonLines() {
  return SKELETON_LINE_CHARS.map((chars, index) => (
    <div key={index} className="journal__line" aria-hidden="true">
      <Skeleton chars={chars} />
    </div>
  ));
}

interface Props {
  lines: LogLine[];
  isLoaded: boolean;
}

export const JournalLines = memo(function JournalLines({lines, isLoaded}: Props) {
  const containerRef = useRef<HTMLDivElement>(null);
  const isAtEndRef = useRef(true);

  useLayoutEffect(() => {
    const container = containerRef.current!;
    if (isAtEndRef.current) container.scrollTop = container.scrollHeight;
  }, [lines]);

  const handleScroll = ({currentTarget}: UIEvent) => {
    const {scrollHeight, scrollTop, clientHeight} = currentTarget;
    isAtEndRef.current = scrollHeight - scrollTop - clientHeight < STICKY_SCROLL_PX;
  };

  // tabIndex: иначе журнал не прокрутить с клавиатуры. Вслух сам не читается — строк много.
  return (
    <div
      className="journal__lines"
      ref={containerRef}
      onScroll={handleScroll}
      role="log"
      aria-label="Строки журнала"
      aria-live="off"
      tabIndex={0}
      aria-busy={!isLoaded}
    >
      {!isLoaded && <SkeletonLines />}
      {lines.map(([sequence, bootMilliseconds, text, epochSeconds]) => (
        <div key={sequence} className={classNames('journal__line', getLineModifier(text))}>
          <time className="journal__time">{formatLogTime(epochSeconds, bootMilliseconds)}</time>
          {text}
        </div>
      ))}
    </div>
  );
});
