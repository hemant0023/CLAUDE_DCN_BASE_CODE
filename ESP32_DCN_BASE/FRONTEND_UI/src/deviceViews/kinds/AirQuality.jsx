// Air quality: CO2, fine dust and gases. Each value has its own scale.
import { FiWind } from "react-icons/fi";
import { Big, Dial, Thermometer, Vessel, Zones } from "../graphics";

const AIR = /\bCO2?\b|carbon|PM ?(1|2\.?5|10)\b|\bVOC\b|\bNO2\b|\bO[23]\b|oxygen|\bSO2\b|\bH2S\b|\bNH3\b|\bgas\b|dust/i;
export const view = { id: "AIR_QUALITY", label: "Air quality and gas", Icon: FiWind, match: ({ has }) => (has(null, AIR) && !has(null, /dissolved/i) ? 13 : 0) };
const CO2 = [[800, "good", "Fresh"], [1400, "warn", "Used air"], [5000, "bad", "Bad air"]];

export const slides = ({ all, one }) => {
  const list = all(null, AIR);
  const co2 = one(/^ppm$/, /\bCO2\b/i);
  const warm = one(/^°C$|^°F$/);
  const damp = one(/%/, /humid|^RH|^H\b/i);
  const pressure = one(/^(mbar|hPa|kPa)$/);
  return [
    {
      title: "Air quality",
      points: list,
      show: (
        <div className="space-y-4">
          {list.length === 1 && <Big p={list[0]} />}
          <div className={`grid gap-3 ${list.length > 1 ? "grid-cols-2" : ""}`}>{list.map((p, i) => <Dial key={p.NAME} p={p} max={p.UNIT === "%" ? 30 : undefined} color={`var(--s${(i % 8) + 1})`} />)}</div>
          <Zones p={co2} zones={CO2} />
        </div>
      ),
    },
    {
      title: "Temperature, humidity and pressure",
      points: [warm, damp, pressure],
      show: <div className="grid grid-cols-2 gap-3 items-end"><Thermometer p={warm} /><Vessel p={damp} max={100} round /><Dial p={pressure} />{warm && <Big p={warm} small />}</div>,
    },
  ];
};
