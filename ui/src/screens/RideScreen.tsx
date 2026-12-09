import {getShownFan, type FanState} from '../board/boardReducer';
import {nudgeFan, type SelectMode} from '../board/fanCommand';
import {getAutoText} from '../components/fanText';
import {Icon} from '../components/Icon';
import {classNames} from '../lib/classNames';
import {HeartReading, StageReading} from './BigReadings';
import {BigScreen, type BigScreenProps} from './BigScreen';

interface ControlsProps {
  fan: FanState;
  onSelectMode: SelectMode;
}

function NudgeButton({fan, step, onSelectMode}: ControlsProps & {step: 1 | -1}) {
  const command = nudgeFan(fan, step);
  // Не disabled: на пределе кнопка потеряла бы фокус, и с клавиатуры пришлось бы искать её снова.
  return (
    <button
      className="ride-screen__button"
      onClick={() => command && onSelectMode(command)}
      aria-disabled={!command}
    >
      <span className="ride-screen__sign" aria-hidden="true">
        {step > 0 ? '+' : '−'}
      </span>
      <span className="ride-screen__label">{step > 0 ? 'Сильнее' : 'Слабее'}</span>
    </button>
  );
}

function ModeButton({fan, mode, onSelectMode}: ControlsProps & {mode: 'auto' | 'off'}) {
  // Выбор на кнопке — сразу, не дожидаясь платы: видно, что нажатие сработало.
  const {mode: shownMode, boost} = getShownFan(fan);
  const isActive = shownMode === mode;
  const isAuto = mode === 'auto';
  return (
    <button
      className={classNames(
        'ride-screen__button',
        !isAuto && 'ride-screen__button--off',
        isActive && 'ride-screen__button--active',
        fan.pending?.mode === mode && 'ride-screen__button--pending',
      )}
      onClick={() => onSelectMode({mode})}
      aria-pressed={isActive}
    >
      <Icon name={isAuto ? 'auto' : 'power'} className="ride-screen__icon" />
      {isAuto ? getAutoText(boost) : 'Выкл'}
    </button>
  );
}

// Вид для руля: главные цифры и кнопки, по которым попадает мокрая рука.
export function RideScreen({
  onSelectMode,
  ...props
}: BigScreenProps & Pick<ControlsProps, 'onSelectMode'>) {
  const {status, fan} = props;
  const controls = {fan, onSelectMode};
  return (
    <BigScreen {...props} className="ride-screen">
      <div className="big-screen__readings">
        <HeartReading status={status} />
        <StageReading fan={fan} />
      </div>
      <div className="ride-screen__controls" role="group" aria-label="Вентилятор">
        <NudgeButton {...controls} step={-1} />
        <ModeButton {...controls} mode="auto" />
        <NudgeButton {...controls} step={1} />
        <ModeButton {...controls} mode="off" />
      </div>
    </BigScreen>
  );
}
