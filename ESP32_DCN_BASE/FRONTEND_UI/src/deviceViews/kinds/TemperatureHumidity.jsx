// Temperature and humidity (UT-1403 of the old project), with the dew point that follows from both. Also for temperatures alone.
// The second slide has the offsets, gains and the fault of the sensor, as in SLAVE_SYSTEM_MAIN.c.
import { FiThermometer } from "react-icons/fi";
import { Lamps, Levels, Thermometer, Tiles, Vessel, Big } from "../graphics";
import { isGood } from "../tools";

const SENSOR = /offset|correction|limit|gain|fault|^OFF_/i;
const textOf = (p) => `${p.NAME} ${p.LABEL}`;
export const view = {
  id: "TEMPERATURE_HUMIDITY", label: "Temperature and humidity", Icon: FiThermometer,
  match: ({ has }) => (has(/^°C$|^°F$/) ? (has(/%/, /humid|^RH|^H\b/i) ? 8 : 4) : 0),
};
/** Magnus formula, good from -45 to 60 °C. */
const dewPoint = (t, h) => {
  const g = Math.log(h / 100) + (17.62 * t) / (243.12 + t);
  return (243.12 * g) / (17.62 - g);
};

export const slides = ({ d, all }) => {
  const warm = all(/^°C$|^°F$/).filter((p) => !SENSOR.test(textOf(p)));
  const damp = all(/%/, /humid|^RH|^H\b/i).find((p) => !SENSOR.test(textOf(p))) || null;
  const sensor = d.POINTS.filter((p) => SENSOR.test(textOf(p)));
  const [t] = warm;
  const dew = isGood(t) && t.UNIT === "°C" && isGood(damp) && damp.VALUE > 0 ? dewPoint(t.VALUE, damp.VALUE) : null;
  const more = warm.slice(1);
  return [
    {
      title: damp ? "Temperature and humidity" : "Temperature",
      points: [t, damp],
      graph: [t],
      show: (
        <div className="space-y-3">
          <div className="grid grid-cols-2 gap-3 items-end">
            <Thermometer p={t} />
            {damp ? <Vessel p={damp} max={100} round /> : <Big p={t} />}
          </div>
          {damp && <Big p={t} />}
          {dew !== null && <p className="text-sm text-mute">Dew point {dew.toFixed(1)} °C</p>}
        </div>
      ),
    },
    { title: "More temperatures", points: more, show: <Levels points={more} /> },
    {
      title: "Sensor value",
      points: sensor,
      show: <div className="space-y-3"><Tiles points={sensor.filter((p) => !p.BOOL)} /><Lamps points={sensor.filter((p) => p.BOOL)} kinds={Object.fromEntries(sensor.map((p) => [p.NAME, "bad"]))} /></div>,
    },
  ];
};
