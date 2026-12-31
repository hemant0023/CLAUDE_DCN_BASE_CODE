// Vibration of a machine: strength on each axis as in SLAVE_SYSTEM_MAIN.c, how often it swings, how far it moves.
import { FiActivity } from "react-icons/fi";
import { Big, Dial, Swing, Thermometer, Towers } from "../graphics";
import { isGood, parts } from "../tools";

export const view = {
  id: "VIBRATION", label: "Vibration", Icon: FiActivity,
  match: ({ has }) => (has(null, /vibrat/i) || has(/^mm\/s$/) ? 17 : 0),
};
const AXES = ["X", "Y", "Z"];

export const slides = ({ all, one }) => {
  const speeds = all(/^mm\/s$/).length ? all(/^mm\/s$/) : all(null, /vibrat/i);
  const axes = parts(speeds, AXES).filter(Boolean);
  const list = axes.length ? axes : speeds.slice(0, 3);
  const worst = list.filter(isGood).reduce((a, b) => (!a || b.VALUE > a.VALUE ? b : a), null);
  const often = all(/^Hz$/i).slice(0, 3);
  const move = all(/^(µm|um|mm)$/).slice(0, 3);
  const warm = one(/^°C$|^°F$/);
  return [
    {
      title: "Vibration",
      points: list,
      graph: list,
      show: (
        <div className="space-y-4">
          <Big p={worst} label={worst ? `Strongest: ${worst.LABEL || worst.NAME}` : ""} />
          <Swing p={worst} />
          <Towers points={list} />
          <p className="text-xs text-mute">Which strength is too much depends on the machine. Set a high limit for each value, then an alarm comes by itself.</p>
        </div>
      ),
    },
    { title: "Movement", points: move, show: <Towers points={move} /> },
    { title: "Frequency", points: often, show: <div className="grid grid-cols-2 sm:grid-cols-3 gap-3">{often.map((p) => <Dial key={p.NAME} p={p} color="var(--s7)" />)}</div> },
    { title: "Temperature", points: [warm], show: <div className="grid grid-cols-2 gap-3 items-center"><Thermometer p={warm} /><Big p={warm} /></div> },
  ];
};
