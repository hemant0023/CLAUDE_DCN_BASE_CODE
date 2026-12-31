// A graph with a true scale below: time, or any other value. Every line has its own colour.
//   x        numbers, for time in ms       series  [{ key, name, color, unit, digits, values }], null is a gap,
//            undefined: this line has no reading at that x, it goes on to its next one
//   xText    writes one number of x        ranges  true: each line fills the height from its own lowest to its own highest value
import { useState } from "react";
import { Frame, Legend, Tip, short, ticks, useWidth } from "./index";

const MINUTE = 60000;
const TIME_STEPS = [1000, 5000, 10000, 15000, 30000, MINUTE, 2 * MINUTE, 5 * MINUTE, 10 * MINUTE, 15 * MINUTE, 30 * MINUTE,
  60 * MINUTE, 120 * MINUTE, 180 * MINUTE, 360 * MINUTE, 720 * MINUTE, 1440 * MINUTE, 2880 * MINUTE, 10080 * MINUTE];
const timeTicks = (from, to, most) => {
  const step = TIME_STEPS.find((s) => (to - from) / s <= most) || Math.ceil((to - from) / most / 86400000) * 86400000;
  const out = [];
  for (let t = Math.ceil(from / step) * step; t <= to; t += step) out.push(t);
  return out.length ? out : [from];
};
const lowHigh = (values) => values.reduce(([a, b], v) => (v === null || v === undefined ? [a, b] : [Math.min(a, v), Math.max(b, v)]), [Infinity, -Infinity]);
/** The value at a place, or the last one before it when the line has no reading just there. */
const before = (values, i) => {
  while (i > 0 && values[i] === undefined) i--;
  return values[i];
};
const wide = ([a, b]) => (a === b ? [a - (Math.abs(a) * 0.05 || 1), b + (Math.abs(b) * 0.05 || 1)] : [a, b]);

export default function Graph({ x, time, xName, xColor = "var(--mute)", xText, series, kind = "LINE", ranges, height = 260, small, label }) {
  const [box, w] = useWidth();
  const [at, setAt] = useState(null);
  const rows = x.flatMap((v, i) => (v === null || v === undefined ? [] : [i]));
  const spans = series.map((s) => lowHigh(rows.map((i) => s.values[i])));
  const [low, high] = spans.reduce(([a, b], [c, d]) => [Math.min(a, c), Math.max(b, d)], [Infinity, -Infinity]);
  if (!rows.length || !series.length || low === Infinity) return <Frame box={box} empty h={height} />;
  const [yLow, yHigh] = ranges ? [0, 100] : wide([low, high]);
  const ys = ticks(yHigh, yLow, small ? 2 : 4);
  const base = ys[0];
  const top = ys[ys.length - 1];
  const [xFrom, xTo] = wide(lowHigh(rows.map((i) => x[i])));
  const pad = { l: Math.max(...ys.map((t) => short(t).length)) * 7 + (ranges ? 22 : 10), r: 14, t: 10, b: time || small ? 24 : 42 };
  const iw = w - pad.l - pad.r;
  const ih = height - pad.t - pad.b;
  const most = Math.max(2, Math.floor(iw / 78));
  const xs = time ? timeTicks(xFrom, xTo, most) : ticks(xTo, xFrom, most).filter((t) => t >= xFrom && t <= xTo);
  const X = (v) => pad.l + ((v - xFrom) / (xTo - xFrom)) * iw;
  const place = series.map((s, k) => {
    const [a, b] = ranges ? wide(spans[k]) : [base, top];
    return (v) => pad.t + ih - ((v - a) / (b - a)) * ih;
  });
  const point = (i, k) => (series[k].values[i] === null || series[k].values[i] === undefined ? null : [X(x[i]), place[k](series[k].values[i])]);
  const say = (s, v) => (v === null || v === undefined ? "No data" : `${Number(v).toLocaleString("en-IN", { maximumFractionDigits: s.digits ?? 2 })} ${s.unit || ""}`);
  const move = (e) => {
    const r = e.currentTarget.getBoundingClientRect();
    const [px, py] = [e.clientX - r.left, e.clientY - r.top];
    let best = null;
    let near = Infinity;
    rows.forEach((i) => {
      const far = time
        ? Math.abs(X(x[i]) - px)
        : Math.min(...series.map((_, k) => point(i, k)).filter(Boolean).map(([a, b]) => Math.hypot(a - px, b - py)));
      if (far < near) [near, best] = [far, i];
    });
    setAt(best);
  };
  const key = (e) => {
    const d = { ArrowLeft: -1, ArrowRight: 1 }[e.key];
    if (!d) return;
    e.preventDefault();
    const now = rows.indexOf(at);
    setAt(rows[Math.min(rows.length - 1, Math.max(0, now < 0 ? (d > 0 ? 0 : rows.length - 1) : now + d))]);
  };
  const shown = at !== null && x[at] !== undefined && x[at] !== null ? at : null;
  const names = series.map((s, k) => ({
    ...s,
    name: ranges && spans[k][0] !== Infinity ? `${s.name}, ${say(s, spans[k][0])} to ${say(s, spans[k][1])}` : s.unit ? `${s.name} (${s.unit})` : s.name,
  }));
  return (
    <Frame box={box}>
      {(series.length > 1 || ranges || small) && <Legend items={names} line />}
      <div className="relative">
        <svg
          width={w} height={height} role="img" aria-label={label || `${series.map((s) => s.name).join(", ")} over ${xName || "time"}`} tabIndex={small ? undefined : 0}
          className="block max-w-full outline-none focus-visible:ring-2 focus-visible:ring-accent"
          onPointerMove={move} onPointerDown={move} onPointerLeave={() => setAt(null)} onKeyDown={key} onBlur={() => setAt(null)}
        >
          {ys.map((t) => (
            <g key={t}>
              <line x1={pad.l} x2={w - pad.r} y1={pad.t + ih - ((t - base) / (top - base)) * ih} y2={pad.t + ih - ((t - base) / (top - base)) * ih} stroke="var(--line)" />
              <text x={pad.l - 6} y={pad.t + ih - ((t - base) / (top - base)) * ih + 4} textAnchor="end" fontSize="11" fill="var(--mute)">{short(t)}{ranges && " %"}</text>
            </g>
          ))}
          <line x1={pad.l} x2={w - pad.r} y1={pad.t + ih} y2={pad.t + ih} stroke={xColor} strokeWidth="2" />
          {xs.map((t) => (
            <g key={t}>
              <line x1={X(t)} x2={X(t)} y1={pad.t + ih} y2={pad.t + ih + 4} stroke={xColor} strokeWidth="1.5" />
              <text x={X(t)} y={pad.t + ih + 17} textAnchor={X(t) < pad.l + 24 ? "start" : X(t) > w - pad.r - 24 ? "end" : "middle"} fontSize="11" fill="var(--mute)">{xText ? xText(t, xTo - xFrom) : short(t)}</text>
            </g>
          ))}
          {!time && !small && (
            <>
              <circle cx={w / 2 - xName.length * 3.4 - 8} cy={height - 8} r="4" fill={xColor} />
              <text x={w / 2} y={height - 4} textAnchor="middle" fontSize="12" fill="var(--ink)">{xName}</text>
            </>
          )}
          {series.map((s, k) => {
            const spots = rows.map((i) => point(i, k));
            if (kind === "DOTS") return <g key={s.key}>{spots.map((p, i) => p && <circle key={i} cx={p[0]} cy={p[1]} r="3" fill={s.color} fillOpacity="0.65" />)}</g>;
            const runs = [[]];
            spots.forEach((p, n) => (p ? runs[runs.length - 1].push(p) : s.values[rows[n]] === null && runs.push([])));
            return runs.filter((r) => r.length).map((r, n) => {
              const d = r.map(([a, b], i) => `${i ? "L" : "M"}${a.toFixed(1)},${b.toFixed(1)}`).join("");
              return (
                <g key={s.key + n}>
                  {kind === "AREA" && r.length > 1 && <path d={`${d}V${pad.t + ih}H${r[0][0]}Z`} fill={s.color} opacity="0.14" />}
                  <path d={d} fill="none" stroke={s.color} strokeWidth="2" strokeLinejoin="round" strokeLinecap="round" />
                  {r.length === 1 && <circle cx={r[0][0]} cy={r[0][1]} r="3" fill={s.color} />}
                </g>
              );
            });
          })}
          {shown !== null && time && <line x1={X(x[shown])} x2={X(x[shown])} y1={pad.t} y2={pad.t + ih} stroke="var(--mute)" />}
          {shown !== null && series.map((s, k) => {
            const p = point(shown, k);
            return p && <circle key={s.key} cx={p[0]} cy={p[1]} r="5" fill={s.color} stroke="var(--bg)" strokeWidth="2" />;
          })}
        </svg>
        {shown !== null && (
          <Tip x={X(x[shown])} w={w} title={time ? xText(x[shown]) : `${xName}: ${xText ? xText(x[shown]) : short(x[shown])}`} rows={series.map((s) => ({ name: s.name, color: s.color, value: say(s, before(s.values, shown)) }))} />
        )}
      </div>
    </Frame>
  );
}
