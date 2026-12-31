// Building blocks for the views of the devices. A view needs only these, ../charts and ../ui.
import { Trend, thin, Gauge, SERIES } from "../charts";
import { Badge } from "../ui";
import { Value, valueText } from "../ui/values";
import { historyOf } from "../lib/history";
import { isGood, roundUp } from "./tools";

const FLAG = { LOW: ["warn", "Low"], HIGH: ["warn", "High"], OLD: ["off", "Old value"], ERROR: ["bad", "Error"] };
const clock = (ms) => new Date(ms).toTimeString().slice(0, 8);

/** The main number of a device. */
export const Big = ({ p, label, small }) => {
  if (!p) return null;
  const [kind, text] = FLAG[p.STATE] || [];
  return (
    <div className="min-w-0">
      <div className="text-xs text-mute">{label || p.LABEL || p.NAME}</div>
      <div className="flex flex-wrap items-baseline gap-x-2">
        <span className={`font-semibold ${small ? "text-2xl" : "text-3xl sm:text-4xl"} tabular-nums leading-tight`}>{valueText(p)}</span>
        {isGood(p) && p.UNIT && <span className="text-mute">{p.UNIT}</span>}
        {text && <Badge kind={kind}>{text}</Badge>}
      </div>
    </div>
  );
};

/** Values as small tiles. */
export const Tiles = ({ points }) => {
  const list = points.filter(Boolean);
  return list.length > 0 && <div className="grid grid-cols-2 sm:grid-cols-3 gap-2">{list.map((p) => <Value key={p.NAME} p={p} />)}</div>;
};

/** One value on a round scale. Without min and max the scale grows with the values that were seen. */
export const Dial = ({ d, p, min = 0, max, marks }) => {
  if (!p) return null;
  const seen = (historyOf(d.NUMBER).values[p.NAME] || []).filter((v) => v !== null);
  return (
    <div className="min-w-0 text-center">
      <Gauge value={isGood(p) ? p.VALUE : null} min={min} max={max ?? roundUp(Math.max(p.VALUE || 0, ...seen))} unit={p.UNIT} marks={marks} label={p.LABEL || p.NAME} digits={p.DECIMALS} />
      <div className="text-sm text-mute -mt-1">{p.LABEL || p.NAME}</div>
    </div>
  );
};

/** The last minutes. One chart may only hold values of the same unit. */
export const Recent = ({ d, points, height = 170, zero = false }) => {
  const list = points.filter(Boolean);
  const h = historyOf(d.NUMBER);
  const known = list.some((p) => (h.values[p.NAME] || []).filter((v) => v !== null).length > 2);
  if (!known) return <p className="text-xs text-mute py-3">The chart starts when some values have come in.</p>;
  const drawn = thin(h.at.map(clock), list.map((p, i) => ({ name: p.LABEL || p.NAME, color: SERIES[i], values: h.values[p.NAME] || [] })), 400);
  const unit = list[0].UNIT;
  return (
    <div>
      <div className="text-xs text-mute mb-1">{list.length === 1 ? list[0].LABEL || list[0].NAME : "Last minutes"}{unit && ` in ${unit}`}</div>
      <Trend {...drawn} height={height} zero={zero} area={list.length === 1} label={`${list.map((p) => p.LABEL || p.NAME).join(", ")}, last minutes`} />
    </div>
  );
};

/** Bars for the phases or axes, all on one scale. */
export const Level = ({ points, max }) => {
  const list = points.filter(Boolean);
  if (!list.length) return null;
  const top = max || roundUp(Math.max(...list.map((p) => Math.abs(p.VALUE || 0))));
  return (
    <div className="space-y-2">
      {list.map((p) => (
        <div key={p.NAME} className="grid grid-cols-[minmax(0,9rem)_minmax(3rem,1fr)_auto] items-center gap-2 text-sm">
          <span className="truncate text-mute" title={p.LABEL || p.NAME}>{p.LABEL || p.NAME}</span>
          <span className="h-2.5 rounded-full bg-panel overflow-hidden">
            <span className="block h-full rounded-full fill-in" style={{ width: `${Math.min(100, (Math.abs(p.VALUE || 0) / top) * 100)}%`, background: SERIES[0] }} />
          </span>
          <b className="tabular-nums whitespace-nowrap">{valueText(p)} {isGood(p) && <span className="font-normal text-mute">{p.UNIT}</span>}</b>
        </div>
      ))}
    </div>
  );
};

/** All values that a view did not show itself, folded away. */
export const Rest = ({ d, shown = [] }) => {
  const names = shown.filter(Boolean).map((p) => p.NAME);
  const list = d.POINTS.filter((p) => !names.includes(p.NAME));
  if (!list.length) return null;
  return (
    <details>
      <summary className="cursor-pointer text-sm font-semibold text-accent min-h-[36px] flex items-center">{list.length} more {list.length === 1 ? "value" : "values"}</summary>
      <div className="mt-2"><Tiles points={list} /></div>
    </details>
  );
};
