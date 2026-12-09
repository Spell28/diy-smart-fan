import {useEffect, useRef} from 'react';
import {createPortal} from 'react-dom';

import {useMotion} from '../motion/motionContext';
import {Airflow, type Limits, type Ride} from './Airflow';

interface Props extends Ride, Limits {
  stage: number;
}

export function AirflowBackground({stage, watts, heartRate, ftp, maxHeartRate}: Props) {
  const {isReduced} = useMotion();
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const airflowRef = useRef<Airflow>(null);

  // Создаётся первым: эффекты ниже передают в него данные.
  useEffect(() => {
    const airflow = new Airflow(canvasRef.current!);
    airflowRef.current = airflow;
    return () => airflow.destroy();
  }, []);

  useEffect(() => airflowRef.current?.setStill(isReduced), [isReduced]);
  useEffect(() => airflowRef.current?.setLimits({ftp, maxHeartRate}), [ftp, maxHeartRate]);
  useEffect(() => airflowRef.current?.setRide({watts, heartRate}), [watts, heartRate]);
  useEffect(() => airflowRef.current?.setStage(stage), [stage]);

  // Вне body: на широком экране body масштабируется.
  return createPortal(
    <canvas className="air" ref={canvasRef} aria-hidden="true" />,
    document.documentElement,
  );
}
