// The pictures of the templates: level indicators, dials, tanks, lamps and pie charts that move with the values.
// Every picture takes points of the device ({ NAME, LABEL, UNIT, VALUE, DECIMALS, STATE, WRITE }) and leaves out what is missing.
// Who may change a value gets a pen beside its name, see ChangeContext.
import { createContext, useContext, useId } from "react";
import { FiEdit2 } from "react-icons/fi";
import { Donut, Gauge, SERIES } from "../charts";
import { Badge } from "../ui";
import { valueText } from "../ui/values";
import { historyOf } from "../lib/history";
import { isGood, nameOf, roundUp } from "./tools";

/** { number, change(p) }: the device that is shown, and what happens on a click on the pen. Without `change` nothing can be changed. */
export const ChangeContext = createContext({});

const FLAG = { LOW: ["warn", "Low"], HIGH: ["warn", "High"], OLD: ["off", "Old value"], ERROR: ["bad", "Error"], NONE: ["off", "Not read yet"] };
const clamp = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x));
const share = (p, min, max) => (isGood(p) ? clamp((p.VALUE - min) / (max - min || 1)) : 0);
/** The end of a scale: grows with the values that were seen, so the picture does not jump. */
const useTop = (points, max) => {
  const { number } = useContext(ChangeContext);
  if (max !== undefined) return max;
  const seen = points.flatMap((p) => (historyOf(number).values[p.NAME] || []).slice(-300)).filter((v) => v !== null);
  return roundUp(Math.max(0, ...points.map((p) => Math.abs(p.VALUE || 0)), ...seen.map(Math.abs)));
};

export const Name = ({ p, label, center }) => {
  const { change } = useContext(ChangeContext);
  const text = label || nameOf(p);
  return (
    <span className={`flex items-center gap-1 text-xs text-mute min-w-0 ${center ? "justify-center" : ""}`}>
      <span className="truncate" title={text}>{text}</span>
      {p.WRITE && change && <button type="button" aria-label={`Change ${text}`} onClick={() => change(p)} className="h-7 w-7 -my-1 shrink-0 grid place-items-center rounded text-accent hover:bg-panel"><FiEdit2 size={13} /></button>}
    </span>
  );
};
const Flag = ({ p }) => {
  const [kind, text] = FLAG[p.STATE] || [];
  return text ? <Badge kind={kind}>{text}</Badge> : null;
};
const Figure = ({ p, size = "text-lg" }) => (
  <span className="whitespace-nowrap"><b className={`font-semibold tabular-nums ${size}`}>{valueText(p)}</b>{isGood(p) && p.UNIT && <span className="text-sm text-mute"> {p.UNIT}</span>}</span>
);

/** The main number of a slide. */
export const Big = ({ p, label, small }) => p && (
  <div className="min-w-0">
    <Name p={p} label={label} />
    <div className="flex flex-wrap items-baseline gap-x-2"><Figure p={p} size={small ? "text-2xl" : "text-3xl"} /><Flag p={p} /></div>
  </div>
);

/** A round scale with a coloured arc. */
export const Dial = ({ p, label, min = 0, max, marks, color }) => {
  const top = useTop(p ? [p] : [], max);
  return p && (
    <div className="min-w-0 text-center">
      <Gauge value={isGood(p) ? p.VALUE : null} min={min} max={top} unit={p.UNIT} marks={marks} label={label || nameOf(p)} digits={p.DECIMALS} color={color} />
      <Name p={p} label={label} center />
      <Flag p={p} />
    </div>
  );
};

/** A full ring, for a share of 100 % or a factor of 1. */
export const Ring = ({ p, label, max = 100, color = SERIES[2] }) => p && (
  <div className="min-w-0 text-center">
    <svg viewBox="0 0 100 100" className="w-full max-w-[120px] mx-auto block" role="img" aria-label={`${label || nameOf(p)}: ${valueText(p)} ${p.UNIT || ""}`}>
      <circle cx="50" cy="50" r="41" fill="none" stroke="var(--line)" strokeWidth="10" />
      <circle cx="50" cy="50" r="41" fill="none" stroke={color} strokeWidth="10" pathLength="100" strokeDasharray={`${share({ ...p, VALUE: isGood(p) ? Math.abs(p.VALUE) : null }, 0, max) * 100} 200`} transform="rotate(-90 50 50)" className="grow-in" />
      <text x="50" y="54" textAnchor="middle" fontSize="19" fontWeight="600" fill="var(--ink)">{isGood(p) ? valueText(p) : "--"}</text>
      <text x="50" y="68" textAnchor="middle" fontSize="10" fill="var(--mute)">{p.UNIT}</text>
    </svg>
    <Name p={p} label={label} center />
  </div>
);

/** Level indicators like the rows of lamps on a panel, all on one scale. */
export const Levels = ({ points, max, colors }) => {
  const list = points.filter(Boolean);
  const top = useTop(list, max);
  return list.length > 0 && (
    <div className="space-y-2.5">
      {list.map((p, i) => (
        <div key={p.NAME}>
          <div className="flex items-baseline justify-between gap-2"><Name p={p} /><span className="flex items-center gap-2"><Flag p={p} /><Figure p={p} size="text-base" /></span></div>
          <div className="led h-3 rounded-sm bg-line overflow-hidden" role="meter" aria-label={nameOf(p)} aria-valuemin={0} aria-valuemax={top} aria-valuenow={isGood(p) ? Math.abs(p.VALUE) : 0}>
            <div className="h-full fill-in" style={{ width: `${isGood(p) ? clamp(Math.abs(p.VALUE) / top) * 100 : 0}%`, background: colors ? colors[i] : SERIES[0] }} />
          </div>
        </div>
      ))}
    </div>
  );
};

/** Standing level indicators, to compare the phases or channels. */
export const Towers = ({ points, max, colors = SERIES }) => {
  const list = points.filter(Boolean);
  const top = useTop(list, max);
  return list.length > 0 && (
    <div className="flex justify-around gap-2">
      {list.map((p, i) => (
        <div key={p.NAME} className="flex-1 min-w-0 max-w-[110px] text-center">
          <Figure p={p} size="text-base" />
          <div className="led-up relative mx-auto my-1.5 h-24 w-10 rounded bg-line overflow-hidden" role="meter" aria-label={nameOf(p)} aria-valuemin={0} aria-valuemax={top} aria-valuenow={isGood(p) ? Math.abs(p.VALUE) : 0}>
            <div className="absolute inset-x-0 bottom-0 move-in" style={{ height: `${isGood(p) ? clamp(Math.abs(p.VALUE) / top) * 100 : 0}%`, background: colors[i % colors.length] }} />
          </div>
          <Name p={p} center />
        </div>
      ))}
    </div>
  );
};

/** Parts of a whole. Only for values of one unit that make a sum together. */
export const Pie = ({ points, title }) => {
  const list = points.filter((p) => isGood(p) && p.VALUE > 0);
  return list.length > 1 && (
    <div className="pop-in">
      <Donut rows={points.filter(isGood).map((p, i) => ({ name: nameOf(p), value: Math.max(0, p.VALUE), color: SERIES[i] })).filter((r) => r.value > 0)} size={130} total={list[0].UNIT} label={title} />
    </div>
  );
};

/** A counter whose digits roll. */
export const Counter = ({ p, label }) => {
  if (!p) return null;
  const text = isGood(p) ? Math.abs(p.VALUE).toFixed(p.DECIMALS || 0) : "-----";
  const whole = text.split(".")[0].length;
  return (
    <div className="min-w-0">
      <div className="flex items-center gap-2"><Name p={p} label={label} /><Flag p={p} /></div>
      <div className="flex items-end gap-2 mt-1">
        <span className="inline-flex gap-[3px] text-2xl font-semibold tabular-nums" role="img" aria-label={`${valueText(p)} ${p.UNIT || ""}`}>
          {isGood(p) && p.VALUE < 0 && <span className="h-9 leading-9">-</span>}
          {[...text].map((c, i) => (c === "." ? <span key={`${text.length - i}.`} className="h-9 leading-9">.</span> : (
            <span key={text.length - i} className={`h-9 w-6 overflow-hidden rounded text-center leading-9 ${i > whole ? "bg-bad-soft text-bad-ink" : "bg-ink text-bg"}`}>
              {c === "-" ? "-" : (
                <span className="block move-in" style={{ transform: `translateY(-${Number(c) * 10}%)` }}>
                  {Array.from({ length: 10 }, (_, n) => <span key={n} className="block h-9">{n}</span>)}
                </span>
              )}
            </span>
          )))}
        </span>
        <span className="text-sm text-mute pb-1">{p.UNIT}</span>
      </div>
    </div>
  );
};

const Waves = ({ y, color }) => (
  <g className="move-in" style={{ transform: `translateY(${y}px)` }}>
    <path className="wave wave-slow" d={`M-176 4${"q22 -8 44 0t44 0".repeat(5)}V260H-176z`} fill={color} opacity="0.45" />
    <path className="wave" d={`M-176 8${"q22 7 44 0t44 0".repeat(5)}V260H-176z`} fill={color} opacity="0.85" />
  </g>
);
/** A tank that fills up. */
export const Vessel = ({ p, max, round, color = "var(--water)" }) => {
  const id = useId();
  const top = useTop(p ? [p] : [], max);
  if (!p) return null;
  const shape = round ? "M60 8C60 8 104 58 104 88A44 44 0 0 1 16 88C16 58 60 8 60 8z" : "M14 8H106V122Q106 132 96 132H24Q14 132 14 122z";
  return (
    <div className="min-w-0 text-center">
      <svg viewBox="0 0 120 138" className="w-full max-w-[130px] mx-auto block" role="img" aria-label={`${nameOf(p)}: ${valueText(p)} ${p.UNIT || ""}`}>
        <defs><clipPath id={id}><path d={shape} /></clipPath></defs>
        <path d={shape} fill="var(--panel)" />
        <g clipPath={`url(#${id})`}><Waves y={132 - share(p, 0, top) * 122} color={color} /></g>
        <path d={shape} fill="none" stroke="var(--steel)" strokeWidth="3" />
        {!round && [0.25, 0.5, 0.75].map((k) => <line key={k} x1="14" x2="24" y1={132 - k * 122} y2={132 - k * 122} stroke="var(--steel)" strokeWidth="2" />)}
        <text x="60" y={round ? 96 : 78} textAnchor="middle" fontSize="20" fontWeight="600" fill="var(--ink)" stroke="var(--bg)" strokeWidth="4" paintOrder="stroke">{isGood(p) ? valueText(p) : "--"}</text>
        <text x="60" y={round ? 111 : 93} textAnchor="middle" fontSize="11" fill="var(--ink)" stroke="var(--bg)" strokeWidth="3" paintOrder="stroke">{p.UNIT}</text>
      </svg>
      <Name p={p} center />
      <Flag p={p} />
    </div>
  );
};

/** A thermometer. marks: [{ p, name }] are other points on the same scale, such as the set value. */
export const Thermometer = ({ p, marks = [], min, max, color = SERIES[1] }) => {
  const list = [p, ...marks.map((m) => m.p)].filter(isGood);
  const top = useTop(list, max);
  if (!p) return null;
  const low = min ?? (list.some((x) => x.VALUE < 0) ? -roundUp(Math.max(...list.map((x) => -x.VALUE))) : 0);
  const y = (v) => 112 - clamp((v - low) / (top - low || 1)) * 98;
  return (
    <svg viewBox="0 0 130 150" className="w-full max-w-[150px] mx-auto block" role="img" aria-label={`${nameOf(p)}: ${valueText(p)} ${p.UNIT || ""}`}>
      <path d="M32 14a9 9 0 0 1 18 0v96a17 17 0 1 1 -18 0z" fill="var(--panel)" stroke="var(--steel)" strokeWidth="2.5" />
      <circle cx="41" cy="125" r="12" fill={color} />
      <line x1="41" x2="41" y1="122" y2="14" pathLength="100" stroke={color} strokeWidth="9" strokeDasharray={`${isGood(p) ? ((122 - y(p.VALUE)) / 108) * 100 : 0} 200`} className="grow-in" />
      {[0, 0.25, 0.5, 0.75, 1].map((k) => (
        <g key={k}>
          <line x1="22" x2="29" y1={112 - k * 98} y2={112 - k * 98} stroke="var(--mute)" strokeWidth="1.5" />
          <text x="19" y={116 - k * 98} textAnchor="end" fontSize="9" fill="var(--mute)">{+(low + k * (top - low)).toFixed(top - low < 8 ? 1 : 0)}</text>
        </g>
      ))}
      {marks.filter((m) => isGood(m.p)).map((m) => (
        <g key={m.name} className="move-in" style={{ transform: `translateY(${y(m.p.VALUE)}px)` }}>
          <path d="M54 0l8 -5v10z" fill="var(--ink)" />
          <text x="65" y="4" fontSize="11" fill="var(--ink)">{m.name} {valueText(m.p)}</text>
        </g>
      ))}
    </svg>
  );
};

/** Lamps for alarms, outputs and states. kinds: { NAME: "bad" } colours one of them, green is usual. */
export const Lamps = ({ points, kinds = {} }) => {
  const list = points.filter(Boolean);
  return list.length > 0 && (
    <ul className="grid grid-cols-2 sm:grid-cols-3 gap-2">
      {list.map((p) => {
        const on = isGood(p) ? p.VALUE !== 0 : !!p.VALUE;
        const kind = kinds[p.NAME] || "good";
        return (
          <li key={p.NAME} className="flex items-center gap-2.5 border border-line rounded-box px-3 py-2 min-w-0">
            <span
              className={`h-4 w-4 shrink-0 rounded-full border border-line ${on && kind === "bad" ? "blink" : ""}`}
              style={on ? { background: `var(--${kind})`, boxShadow: `0 0 10px var(--${kind})` } : { background: "var(--panel)" }}
            />
            <span className="min-w-0"><Name p={p} /><b className="text-sm font-semibold">{p.VALUE === null ? "Not known" : p.BOOL || [0, 1].includes(p.VALUE) ? (on ? "On" : "Off") : valueText(p)}</b></span>
          </li>
        );
      })}
    </ul>
  );
};

/** A line that moves from left to right, faster with a larger value. For flow and power. */
export const Stream = ({ p, max, from, to, color = SERIES[0] }) => {
  const top = useTop(p ? [p] : [], max);
  if (!p) return null;
  const k = isGood(p) ? Math.abs(p.VALUE) / (top || 1) : 0;
  const back = isGood(p) && p.VALUE < 0;
  return (
    <div>
      <svg viewBox="0 0 300 44" className="w-full block" role="img" aria-label={`${nameOf(p)}: ${valueText(p)} ${p.UNIT || ""}`}>
        <rect x="2" y="12" width="296" height="20" rx="10" fill="var(--panel)" stroke="var(--line)" strokeWidth="2" />
        {k > 0.001 && (
          <g transform={back ? "matrix(-1 0 0 1 300 0)" : undefined}>
            <line x1="14" x2="286" y1="22" y2="22" stroke={color} strokeWidth="8" strokeLinecap="round" strokeDasharray="10 14" className="run-dash" style={{ "--time": `${(0.35 + (1 - clamp(k)) * 2).toFixed(1)}s` }} />
          </g>
        )}
      </svg>
      {from && <div className="flex justify-between text-xs text-mute -mt-1"><span>{from}</span><span>{to}</span></div>}
    </div>
  );
};

/** A wave whose height and speed follow the strength of a vibration. */
export const Swing = ({ p, max, color = SERIES[6] }) => {
  const id = useId();
  const top = useTop(p ? [p] : [], max);
  if (!p) return null;
  const h = share(p, 0, top) * 30;
  return (
    <svg viewBox="0 0 300 70" className="w-full block rounded-box bg-panel" role="img" aria-label={`${nameOf(p)}: ${valueText(p)} ${p.UNIT || ""}`}>
      <defs><clipPath id={id}><rect width="300" height="70" rx="6" /></clipPath></defs>
      <line x1="0" x2="300" y1="35" y2="35" stroke="var(--line)" />
      <g clipPath={`url(#${id})`}>
        <path className="swing" style={{ "--time": `${(1.6 - share(p, 0, top) * 1.2).toFixed(1)}s` }} d={`M0 35${`q15 ${-2 * h} 30 0t30 0`.repeat(7)}`} fill="none" stroke={color} strokeWidth="3" />
      </g>
    </svg>
  );
};

/** A wheel that turns, for wind and turning speeds. */
export const Wheel = ({ p, max }) => {
  const top = useTop(p ? [p] : [], max);
  if (!p) return null;
  const k = share(p, 0, top);
  return (
    <div className="min-w-0 text-center">
      <svg viewBox="0 0 120 120" className="w-full max-w-[120px] mx-auto block" role="img" aria-label={`${nameOf(p)}: ${valueText(p)} ${p.UNIT || ""}`}>
        <circle cx="60" cy="60" r="54" fill="var(--panel)" stroke="var(--line)" strokeWidth="3" />
        <g className={k > 0.001 ? "spin" : ""} style={{ "--time": `${(0.6 + (1 - k) * 4).toFixed(1)}s` }}>
          <circle cx="60" cy="60" r="50" fill="none" />
          {[0, 120, 240].map((a) => <path key={a} d="M60 60C52 40 54 22 66 12C74 28 72 46 60 60z" fill={SERIES[0]} transform={`rotate(${a} 60 60)`} />)}
        </g>
        <circle cx="60" cy="60" r="7" fill="var(--steel)" />
      </svg>
      <Figure p={p} /><Name p={p} center />
    </div>
  );
};

/** A compass, for a direction in degrees. */
export const Compass = ({ p, letters }) => p && (
  <div className="min-w-0 text-center">
    <svg viewBox="0 0 120 120" className="w-full max-w-[130px] mx-auto block" role="img" aria-label={`${nameOf(p)}: ${valueText(p)} degrees`}>
      <circle cx="60" cy="60" r="54" fill="var(--panel)" stroke="var(--line)" strokeWidth="4" />
      {Array.from({ length: 12 }, (_, i) => <line key={i} x1="60" x2="60" y1="10" y2={i % 3 ? 15 : 19} stroke="var(--mute)" strokeWidth="1.5" transform={`rotate(${i * 30} 60 60)`} />)}
      {(letters ? ["N", "E", "S", "W"] : ["0", "90", "180", "270"]).map((t, i) => (
        <text key={t} x={60 + 33 * Math.sin((i * Math.PI) / 2)} y={64 - 33 * Math.cos((i * Math.PI) / 2)} textAnchor="middle" fontSize="11" fill="var(--ink)">{t}</text>
      ))}
      <g className="move-in" style={{ transform: `rotate(${isGood(p) ? p.VALUE : 0}deg)`, transformOrigin: "60px 60px" }}><path d="M60 14l8 46-8 10-8-10z" fill="var(--accent)" opacity="0.9" /></g>
    </svg>
    <Figure p={p} /><Name p={p} center />
  </div>
);

/** A bar with zones from one end to the other and a pointer. zones: [[end, "good" | "warn" | "bad" | "info", text]] */
export const Zones = ({ p, min = 0, zones }) => {
  if (!p) return null;
  const end = zones[zones.length - 1][0];
  const at = zones.findIndex(([to]) => p.VALUE <= to);
  return (
    <div role="img" aria-label={`${nameOf(p)} ${valueText(p)} on a scale from ${min} to ${end}`}>
      <div className="relative pt-4">
        {isGood(p) && <span className="absolute top-0 -translate-x-1/2 move-in" style={{ left: `${share(p, min, end) * 100}%` }}><svg width="16" height="14" aria-hidden="true"><path d="M8 14L1 1h14z" fill="var(--ink)" /></svg></span>}
        <div className="flex gap-0.5 h-3.5 rounded-full overflow-hidden">
          {zones.map(([to, kind], i) => <span key={to} style={{ width: `${((to - (i ? zones[i - 1][0] : min)) / (end - min)) * 100}%`, background: `var(--${kind})` }} />)}
        </div>
      </div>
      <div className="flex justify-between text-xs text-mute mt-1.5"><span>{min}</span>{isGood(p) && <b className="text-ink">{zones[at < 0 ? zones.length - 1 : at][2]}</b>}<span>{end}</span></div>
    </div>
  );
};

/** Values as tiles, each with a level indicator of its own when it is a number. */
export const Tiles = ({ points }) => {
  const list = points.filter(Boolean);
  return list.length > 0 && <div className="grid grid-cols-2 sm:grid-cols-3 gap-2">{list.map((p) => <Tile key={p.NAME} p={p} />)}</div>;
};
const Tile = ({ p }) => {
  const top = useTop([p]);
  return (
    <div className="min-w-0 border border-line rounded-box px-3 py-2">
      <Name p={p} />
      <Figure p={p} />
      {isGood(p) && !p.BOOL && <div className="h-1.5 mt-1.5 rounded-full bg-line overflow-hidden"><div className="h-full rounded-full fill-in" style={{ width: `${clamp(Math.abs(p.VALUE) / top) * 100}%`, background: SERIES[0] }} /></div>}
      <span className="block mt-1 empty:hidden"><Flag p={p} /></span>
    </div>
  );
};
