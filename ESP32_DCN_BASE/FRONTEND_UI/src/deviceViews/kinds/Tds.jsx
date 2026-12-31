// Water quality: dissolved solids (TDS), conductivity, salinity, oxygen, turbidity, chlorine and ORP.
import { FiFilter } from "react-icons/fi";
import { Big, Dial, Levels, Thermometer, Vessel } from "../graphics";

const WATER = /\bTDS\b|conductiv|salin|dissolved|saturation|turbid|chlorine|\bORP\b/i;
export const view = { id: "TDS", label: "Water quality, TDS and conductivity", Icon: FiFilter, match: ({ has }) => (has(null, WATER) || has(/S\/cm$/) ? 14 : 0) };

export const slides = ({ all, one }) => {
  const list = all(null, WATER);
  const main = one(null, /\bTDS\b/i) || list[0] || one(/S\/cm$/);
  const rest = list.filter((p) => p !== main);
  const warm = one(/^°C$|^°F$/);
  return [
    {
      title: "Water quality",
      points: [main, ...rest],
      show: (
        <div className="space-y-4">
          <div className="grid grid-cols-2 gap-3 items-center"><Vessel p={main} max={main?.UNIT === "%" ? 100 : undefined} color="var(--s3)" />{rest[0] ? <Dial p={rest[0]} color="var(--s2)" /> : <Big p={main} />}</div>
          <div className="space-y-2.5">{rest.slice(1).map((p) => <Levels key={p.NAME} points={[p]} max={p.UNIT === "%" ? 100 : undefined} />)}</div>
        </div>
      ),
    },
    { title: "Temperature", points: [warm], show: <div className="grid grid-cols-2 gap-3 items-center"><Thermometer p={warm} /><Big p={warm} /></div> },
  ];
};
