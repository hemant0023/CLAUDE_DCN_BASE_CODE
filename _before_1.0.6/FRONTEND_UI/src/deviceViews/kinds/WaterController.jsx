// The water controller of this device: tank, motors, and how long they ran.
import { MdOutlineWaterDrop } from "react-icons/md";
import { Link } from "react-router-dom";
import { Badge, num } from "../../ui";
import { sentence } from "../../lib/labels";
import { may, useResource } from "../../lib/api";
import Tank from "../../components/Tank";
import { Levels, Vessel } from "../graphics";

export const view = {
  id: "WATER_CONTROLLER", label: "Water controller", Icon: MdOutlineWaterDrop,
  match: ({ d }) => (d.TEMPLATE === "WATER" ? 30 : 0),
};

const State = () => {
  const r = useResource("/water/state", { poll: 3000 });
  const w = r.data?.RUNNING ? r.data : null;
  if (!w) return <p className="text-sm text-mute">{r.data ? "The water controller does not work now." : r.error || "Reading"}</p>;
  return (
    <div className="space-y-4">
      <div className="flex flex-wrap gap-2"><Badge kind={w.ALARM ? "bad" : "good"}>{sentence(w.STATUS)}</Badge><Badge>Selector {sentence(w.MODE).toLowerCase()}</Badge></div>
      <Tank w={w} small />
      <ul className="grid grid-cols-3 gap-2 text-sm">
        {w.MOTORS.map((m) => (
          <li key={m.NUMBER} className="border border-line rounded-box px-3 py-2">
            <span className="block text-xs text-mute">Motor {m.NUMBER}</span>
            <Badge kind={m.ON ? "good" : "off"}>{m.ON ? "Runs" : "Off"}</Badge>
            <span className="block text-xs text-mute mt-1">{num(m.TODAY_S / 60)} min today</span>
          </li>
        ))}
      </ul>
      <Link to="/water" className="text-sm font-semibold text-accent underline">Open the water controller</Link>
    </div>
  );
};

export const slides = ({ one, all }) => {
  const level = one(null, /^LEVEL\b/);
  const run = all(/^min$/, /today/i);
  return [
    { title: "Tank and motors", points: [level], graph: [level], show: may("WATER") ? <State /> : <Vessel p={level} /> },
    { title: "Running time today", points: run, show: <Levels points={run} /> },
  ];
};
