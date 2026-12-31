// How a device, a value and a state look. Shared by Home, Live values, Devices and PID.
import { Badge } from "./index";

export const DEVICE_STATE = {
  GOOD: ["good", "Good"], TROUBLE: ["warn", "Some errors"], LOST: ["bad", "No communication"], BLOCKED: ["bad", "Blocked"], WAITING: ["wait", "Waiting"], OFF: ["off", "Off"],
};
export const DeviceState = ({ state }) => {
  const [kind, text] = DEVICE_STATE[state] || ["off", state];
  return <Badge kind={kind}>{text}</Badge>;
};
export const valueText = (p) => {
  if (p.VALUE === null || p.VALUE === undefined) return "No value";
  if (p.BOOL) return p.VALUE ? "On" : "Off";
  if (typeof p.VALUE === "string") return p.VALUE;
  return Number(p.VALUE).toLocaleString("en-IN", { minimumFractionDigits: p.DECIMALS || 0, maximumFractionDigits: p.DECIMALS || 0 });
};
const VALUE_STATE = { LOW: ["warn", "Low"], HIGH: ["warn", "High"], OLD: ["off", "Old value"], ERROR: ["bad", "Error"], NONE: ["off", "Not read yet"] };

/** One value. onClick only for a value that may be changed. */
export const Value = ({ p, onClick }) => {
  const [kind, text] = VALUE_STATE[p.STATE] || [];
  const inside = (
    <>
      <span className="block text-xs text-mute truncate" title={p.LABEL || p.NAME}>{p.LABEL || p.NAME}</span>
      <span className="block text-lg font-semibold tabular-nums leading-tight">
        {valueText(p)} {p.VALUE !== null && p.UNIT && <span className="text-sm font-normal text-mute">{p.UNIT}</span>}
      </span>
      {text && <span className="block mt-1"><Badge kind={kind}>{text}</Badge></span>}
      {onClick && <span className="block text-xs font-semibold text-accent mt-1">CHANGE</span>}
    </>
  );
  const look = "min-w-0 text-left border border-line rounded-box px-3 py-2";
  return onClick ? <button type="button" onClick={onClick} className={`${look} hover:bg-panel`}>{inside}</button> : <div className={look}>{inside}</div>;
};
export const agoText = (s) => (s === null || s === undefined ? "Never" : s < 90 ? `${s} s ago` : s < 5400 ? `${Math.round(s / 60)} min ago` : `${Math.round(s / 3600)} h ago`);
