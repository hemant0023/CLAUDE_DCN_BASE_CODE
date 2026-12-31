// Every other Modbus slave: no fixed fields. Four values on a slide with dials, and a slide with lamps for inputs and outputs.
import { FiCpu } from "react-icons/fi";
import { canDraw } from "../../lib/history";
import { Dial, Lamps } from "../graphics";

export const view = { id: "OTHER", label: "Other Modbus device", Icon: FiCpu, match: () => 1 };
const COLOURS = ["var(--s1)", "var(--s2)", "var(--s3)", "var(--s7)"];

export const slides = ({ d }) => {
  const numbers = d.POINTS.filter(canDraw).slice(0, 4);
  const bits = d.POINTS.filter((p) => p.BOOL).slice(0, 12);
  return [
    { title: "Values", points: numbers, show: <div className={`grid gap-3 ${numbers.length > 1 ? "grid-cols-2" : ""}`}>{numbers.map((p, i) => <Dial key={p.NAME} p={p} min={p.VALUE < 0 ? -Math.ceil(-p.VALUE) : 0} color={COLOURS[i]} />)}</div> },
    { title: "Inputs and outputs", points: bits, show: <Lamps points={bits} /> },
  ];
};
