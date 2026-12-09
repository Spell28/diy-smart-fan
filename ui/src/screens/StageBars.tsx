import {Fragment, type CSSProperties} from 'react';

import {classNames} from '../lib/classNames';

const STAGES = [1, 2, 3, 4, 5, 6, 7, 8];
const FIRST_STRONG_STAGE = 5;
// Комбинации реле 1–4 идут через конденсатор и дуют мягко.
const LAST_SOFT_RELAY_COMBINATION = 4;

function getStageTitle(stage: number, relayMap?: number[]) {
  const title = `Ступень ${stage} вручную`;
  if (!relayMap) return title;
  const isSoft = relayMap[stage - 1] <= LAST_SOFT_RELAY_COMBINATION;
  return `${title} (${isSoft ? 'мягко' : 'сильно'})`;
}

const getBarStyle = (stage: number) => ({'--bar-height': `${34 + stage * 8.25}%`}) as CSSProperties;

interface Props {
  currentStage: number;
  pendingStage?: number; // выбрана, но плата ещё не подтвердила
  isManual: boolean;
  relayMap?: number[];
  onSelect: (stage: number) => void;
}

export function StageBars({currentStage, pendingStage, isManual, relayMap, onSelect}: Props) {
  return (
    <div className="stages" role="group" aria-label="Ступень вручную">
      {STAGES.map(stage => {
        const isCurrent = stage === currentStage;
        return (
          <Fragment key={stage}>
            {/* Промежуток между слабой и сильной половиной */}
            {stage === FIRST_STRONG_STAGE && <span className="stages__gap" />}
            <button
              className={classNames(
                'stages__bar',
                stage <= currentStage && 'stages__bar--lit',
                isCurrent && 'stages__bar--current',
                isCurrent && isManual && 'stages__bar--manual',
                stage === pendingStage && 'stages__bar--pending',
              )}
              style={getBarStyle(stage)}
              onClick={() => onSelect(stage)}
              aria-label={`Ступень ${stage}`}
              aria-pressed={isCurrent && isManual}
              title={getStageTitle(stage, relayMap)}
            >
              {stage}
            </button>
          </Fragment>
        );
      })}
    </div>
  );
}
