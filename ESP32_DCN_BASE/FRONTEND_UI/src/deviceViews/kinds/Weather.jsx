// Wind and weather station: a wheel that turns with the wind, a compass, rain, and the air.
import { FiWind } from "react-icons/fi";
import { Big, Compass, Dial, Levels, Thermometer, Vessel, Wheel } from "../graphics";

export const view = { id: "WEATHER", label: "Wind and weather", Icon: FiWind, match: ({ has }) => (has(null, /wind|rain/i) ? 18 : 0) };

export const slides = ({ all, one }) => {
  const speed = one(/^(m\/s|km\/h)$/, /wind/i);
  const side = one(/^°$/, /wind/i);
  const rain = one(null, /rain/i);
  const warm = one(/^°C$|^°F$/);
  const damp = one(/%/, /humid|^H\b/i);
  const air = all(null, /pressure|PM ?(1|2\.?5|10)\b|light|noise/i);
  return [
    { title: "Wind", points: [speed, side], show: <div className="grid grid-cols-2 gap-3 items-start"><Wheel p={speed} max={30} /><Compass p={side} letters /></div> },
    {
      title: "Temperature, humidity and rain",
      points: [warm, damp, rain],
      show: <div className="grid grid-cols-2 gap-3 items-end"><Thermometer p={warm} /><Vessel p={damp} max={100} round /><Vessel p={rain} />{warm && <Big p={warm} small />}</div>,
    },
    { title: "Air, light and noise", points: air, show: <div className="space-y-2.5">{air.length > 2 ? air.map((p) => <Levels key={p.NAME} points={[p]} />) : air.map((p) => <Dial key={p.NAME} p={p} />)}</div> },
  ];
};
