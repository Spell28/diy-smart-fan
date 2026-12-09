import {getShownFan, type FanState} from '../board/boardReducer';
import {nudgeBoost, type SelectMode} from '../board/fanCommand';
import {getAutoText, getPendingNote, getReasonText, getStageText} from '../components/fanText';
import {Icon, type IconName} from '../components/Icon';
import {Skeleton} from '../components/Skeleton';
import {classNames} from '../lib/classNames';
import {FanRotor} from './FanRotor';
import {StageBars} from './StageBars';

interface Props {
  fan: FanState;
  relayMap?: number[];
  onSelectMode: SelectMode;
}

interface ModeButtonProps {
  mode: 'auto' | 'off';
  name: string;
  icon: IconName;
  title: string;
  fan: FanState;
  onSelectMode: SelectMode;
}

function ModeButton({mode, name, icon, title, fan, onSelectMode}: ModeButtonProps) {
  const isActive = getShownFan(fan).mode === mode;
  return (
    <button
      className={classNames(
        'fan__mode',
        isActive && 'fan__mode--active',
        fan.pending?.mode === mode && 'fan__mode--pending',
      )}
      onClick={() => onSelectMode({mode})}
      aria-pressed={isActive}
      title={title}
    >
      <Icon name={icon} className="fan__mode-icon" /> {name}
    </button>
  );
}

interface BoostButtonProps {
  step: 1 | -1;
  fan: FanState;
  onSelectMode: SelectMode;
}

function BoostButton({step, fan, onSelectMode}: BoostButtonProps) {
  const command = nudgeBoost(fan, step);
  const name = step > 0 ? 'Сильнее' : 'Слабее';
  return (
    <button
      className="fan__mode fan__mode--boost"
      onClick={() => command && onSelectMode(command)}
      // Не disabled: на пределе кнопка потеряла бы фокус клавиатуры.
      aria-disabled={!command}
      aria-label={name}
      title={`${name}, не выключая «Авто»`}
    >
      <Icon name={step > 0 ? 'plus' : 'minus'} />
    </button>
  );
}

// Строка под ступенью: почему она такая или что ещё в пути. До первых данных — заглушка.
function FanNote({fan}: {fan: FanState}) {
  if (fan.pending) return getPendingNote(fan);
  if (fan.isKnown) return getReasonText(fan);
  return (
    <>
      <Skeleton chars={18} />
      <span className="visually-hidden">подключаюсь</span>
    </>
  );
}

export function FanPanel({fan, relayMap, onSelectMode}: Props) {
  const {pending} = fan;
  const shown = getShownFan(fan);
  const modeProps = {fan, onSelectMode};

  return (
    <section className="fan" aria-label="Вентилятор">
      <div className="fan__head">
        <FanRotor stage={shown.stage} />
        <div>
          <b className="fan__stage">{fan.isKnown ? getStageText(shown) : <Skeleton chars={9} />}</b>
          <p className={classNames('fan__reason', pending && 'fan__reason--pending')}>
            <FanNote fan={fan} />
          </p>
        </div>
      </div>
      <div className="fan__modes" role="group" aria-label="Режим">
        <BoostButton step={-1} {...modeProps} />
        <ModeButton
          mode="auto"
          name={getAutoText(shown.boost)}
          icon="auto"
          title="Авто: ступень по мощности и пульсу"
          {...modeProps}
        />
        <BoostButton step={1} {...modeProps} />
        <ModeButton
          mode="off"
          name="Выкл"
          icon="power"
          title="Выключить вентилятор"
          {...modeProps}
        />
      </div>
      <StageBars
        currentStage={shown.stage}
        pendingStage={pending?.mode === 'manual' ? pending.stage : undefined}
        isManual={shown.mode === 'manual'}
        relayMap={relayMap}
        onSelect={selected => onSelectMode({mode: 'manual', stage: selected})}
      />
      <div className="fan__scale" aria-hidden="true">
        <span>слабее</span>
        <span>сильнее</span>
      </div>
    </section>
  );
}
