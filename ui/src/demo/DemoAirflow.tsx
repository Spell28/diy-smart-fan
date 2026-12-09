// ВРЕМЕННО: демо-панель потока, http://fan.local/?demo
// Ползунки двигают только фон, вентилятор и станок не трогают.
// Убрать вместе со styles/demo.css и hasAirflowDemo в App.tsx.

import {useState} from 'react';

import {AirflowBackground} from '../airflow/AirflowBackground';
import type {Limits} from '../airflow/Airflow';
import {Icon} from '../components/Icon';

const SLIDERS = [
  {key: 'stage', name: 'Ступень', max: 8, step: 1},
  {key: 'watts', name: 'Ватты', max: 600, step: 10},
  {key: 'heartRate', name: 'Пульс', max: 200, step: 1},
] as const;

function exitDemo() {
  location.search = '';
}

export function DemoAirflow({ftp, maxHeartRate}: Limits) {
  const [values, setValues] = useState({stage: 5, watts: 200, heartRate: 140});

  return (
    <>
      <AirflowBackground {...values} ftp={ftp} maxHeartRate={maxHeartRate} />
      <div className="demo" role="region" aria-label="Демо потока">
        <b className="demo__title">
          Демо потока
          <button
            className="icon-button icon-button--small"
            onClick={exitDemo}
            aria-label="Выйти из демо"
            title="Выйти из демо"
          >
            <Icon name="close" />
          </button>
        </b>
        {SLIDERS.map(({key, name, max, step}) => (
          <label className="demo__row" key={key}>
            {name}
            <input
              className="demo__range"
              type="range"
              min={0}
              max={max}
              step={step}
              value={values[key]}
              onChange={event => setValues({...values, [key]: Number(event.target.value)})}
            />
            <output className="demo__value">{values[key]}</output>
          </label>
        ))}
        <div className="note">Пульс 0 — без ремня. Порог пульса и FTP — из настроек.</div>
      </div>
    </>
  );
}
