// The operations as a row of buttons with the number of devices. Used by Home, Dashboard and the configuration of the devices.
import { FiGrid } from "react-icons/fi";

const Tile = ({ on, Icon, label, text, onClick }) => (
  <button
    type="button"
    aria-pressed={on}
    onClick={onClick}
    className={`flex items-center gap-2.5 text-left rounded-card border px-3 py-2.5 min-w-0 transition-colors ${on ? "border-accent bg-tint" : "border-line bg-bg hover:border-accent"}`}
  >
    <span className={`grid h-9 w-9 shrink-0 place-items-center rounded-box ${on ? "bg-accent text-onaccent" : "bg-tint text-accent"}`}><Icon size={20} aria-hidden="true" /></span>
    <span className="min-w-0">
      <span className="block font-semibold text-sm leading-tight">{label}</span>
      <span className="block text-xs text-mute">{text}</span>
    </span>
  </button>
);

/** operations: from lib/operations.js. count(id): how many devices. value "ALL" shows all of them. */
export default function OperationPick({ operations, count, total, value, onChange }) {
  const text = (n) => (n ? `${n} ${n === 1 ? "device" : "devices"}` : "Not used");
  return (
    <div className="grid grid-cols-2 sm:grid-cols-3 lg:grid-cols-[repeat(auto-fit,minmax(140px,1fr))] gap-2" role="group" aria-label="Operations">
      <Tile on={value === "ALL"} Icon={FiGrid} label="All" text={text(total)} onClick={() => onChange("ALL")} />
      {operations.map((o) => <Tile key={o.id} on={value === o.id} Icon={o.Icon} label={o.label} text={o.text || text(count(o.id))} onClick={() => onChange(o.id)} />)}
    </div>
  );
}
