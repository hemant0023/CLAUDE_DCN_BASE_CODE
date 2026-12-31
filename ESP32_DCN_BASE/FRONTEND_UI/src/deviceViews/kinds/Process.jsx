// Pressure, flow, level, distance, weight, noise and light: the usual values of a process, each with a picture that fits.
import { FiSliders } from "react-icons/fi";
import { Big, Counter, Dial, Lamps, Stream, Thermometer, Vessel } from "../graphics";

const PRESSURE = /^(bar|mbar|psi|kPa|MPa|Pa|kg\/cm²)$/i;
const FLOW = /^(m³\/h|m3\/h|l\/min|l\/h|l\/s|lpm|t\/h|kg\/h)$/i;
const VOLUME = /^(m³|m3|l|litre)$/i;
const LEVEL = /^(ft|m|cm|mm)$/i;
const MORE = /^(kg|t|dB|lx|rpm)$/i;
export const view = {
  id: "PROCESS", label: "Pressure, flow, level and more", Icon: FiSliders,
  match: ({ has }) => ([PRESSURE, FLOW, LEVEL, MORE].some((u) => has(u)) || has(/%/, /moist/i) ? 5 : 0),
};

export const slides = ({ all, one }) => {
  const flow = all(FLOW);
  const speed = flow.length ? one(/^m\/s$/) : null;
  const total = flow.length ? one(VOLUME) : null;
  const alarms = all(null, /alarm|empty|fault/i).filter((p) => !p.UNIT);
  const pressure = all(PRESSURE);
  const levels = [...all(LEVEL), ...all(/%/, /moist|level/i)];
  const more = all(MORE);
  const warm = one(/^°C$|^°F$/);
  return [
    {
      title: "Flow",
      points: [...flow, speed, total, ...alarms],
      show: (
        <div className="space-y-4">
          <Big p={flow[0]} />
          <Stream p={flow[0]} from="In" to="Out" />
          <div className="grid grid-cols-2 gap-3 items-center"><Dial p={flow[0]} /><Dial p={speed} color="var(--s2)" /></div>
          <Counter p={total} />
          <Lamps points={alarms} kinds={Object.fromEntries(alarms.map((p) => [p.NAME, "bad"]))} />
        </div>
      ),
    },
    { title: "Pressure", points: pressure, show: <div className={`grid gap-3 ${pressure.length > 1 ? "grid-cols-2" : ""}`}>{pressure.map((p) => <Dial key={p.NAME} p={p} />)}</div> },
    { title: "Level", points: levels, show: <div className="grid grid-cols-2 gap-3 items-center">{levels.map((p) => <Vessel key={p.NAME} p={p} max={p.UNIT === "%" ? 100 : undefined} />)}{levels.length === 1 && <Big p={levels[0]} />}</div> },
    { title: "Measured value", points: more, show: <div className={`grid gap-3 ${more.length > 1 ? "grid-cols-2" : ""}`}>{more.map((p) => <Dial key={p.NAME} p={p} />)}</div> },
    { title: "Temperature", points: [warm], show: <div className="grid grid-cols-2 gap-3 items-center"><Thermometer p={warm} /><Big p={warm} /></div> },
  ];
};
