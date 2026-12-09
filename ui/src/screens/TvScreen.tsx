import {CadenceReading, HeartReading, StageReading} from './BigReadings';
import {BigScreen, type BigScreenProps} from './BigScreen';

// Вид для телевизора: только цифры.
export function TvScreen(props: BigScreenProps) {
  const {status, fan} = props;
  return (
    <BigScreen {...props} className="tv-screen" isExitFocused>
      <div className="big-screen__readings">
        <HeartReading status={status} />
        <CadenceReading status={status} />
        <StageReading fan={fan} />
      </div>
    </BigScreen>
  );
}
