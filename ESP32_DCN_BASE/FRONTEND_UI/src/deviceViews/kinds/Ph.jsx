// pH value on its scale from 0 to 14, with the redox value (ORP) and the temperature beside it.
import { FiDroplet } from "react-icons/fi";
import { Big, Dial, Thermometer, Vessel, Zones } from "../graphics";

export const view = {
  id: "PH", label: "pH", Icon: FiDroplet,
  match: ({ has }) => (has(/^pH$/i) || has(null, /(^|\s)pH(\s|$)/i) ? 15 : 0),
};
const ZONES = [[4, "bad", "Strongly acid"], [6.5, "warn", "Acid"], [7.5, "good", "Neutral"], [10, "warn", "Alkaline"], [14, "bad", "Strongly alkaline"]];

export const slides = ({ one }) => {
  const ph = one(/^pH$/i) || one(null, /(^|\s)pH(\s|$)/i);
  const orp = one(/^mV$/);
  const warm = one(/^°C$|^°F$/);
  return [
    {
      title: "pH value",
      points: [ph],
      show: (
        <div className="space-y-4">
          <div className="grid grid-cols-[minmax(0,130px)_1fr] gap-4 items-center"><Vessel p={ph} max={14} round /><Big p={ph} /></div>
          <Zones p={ph} zones={ZONES} />
        </div>
      ),
    },
    {
      title: orp ? "ORP and temperature" : "Temperature",
      points: [orp, warm],
      show: <div className="grid grid-cols-2 gap-3 items-center"><Dial p={orp} min={-500} max={1000} color="var(--s7)" /><Thermometer p={warm} />{!orp && <Big p={warm} />}</div>,
    },
  ];
};
