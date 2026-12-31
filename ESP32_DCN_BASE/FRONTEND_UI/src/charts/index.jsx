// Chart set drawn as plain SVG: no chart library and nothing loaded from the internet.
// Every chart takes plain arrays, fits its container and has a tooltip. ChartCard adds a table view.
//   Trend     lines or areas over time      labels: [...], series: [{name, color?, values: [...]}]
//   Columns   vertical bars, stacked or grouped, same props as Trend
//   Bars      horizontal bars               rows: [{name, value, color?, note?}]
//   Donut     parts of a whole (2 to 6)     rows: [{name, value, color?}]
//   Gauge     one value against limits      value, min, max, marks: [{at, name}]
//   Graph     time or another value below, see Graph.jsx
//   Spark     tiny line with no axes        values
import { useEffect, useId, useRef, useState } from "react";

// This order keeps neighbours apart for colour-blind readers. Do not reorder.
// The values are --s1 to --s8 in src/index.css, checked for light and dark backgrounds.
export const SERIES = Array.from({ length: 8 }, (_, i) => `var(--s${i + 1})`);
export const OTHER = "#8a8a8a";
const INK = "var(--ink)";
const SOFT = "var(--mute)";
const GRID = "var(--line)";
const BASE = "var(--mute)";

const plain = (v) => Number(v).toLocaleString("en-IN", { maximumFractionDigits: 2 });
/** Indian short form: 12.5K, 3.2 lakh, 1.1 Cr (crore). Not "L", which would read as litres */
export const short = (v) => {
  const a = Math.abs(v);
  const cut = (n, s) => `${+(v / n).toFixed(1)}${s}`;
  if (a >= 1e7) return cut(1e7, " Cr");
  if (a >= 1e5) return cut(1e5, " lakh");
  if (a >= 1e4) return cut(1e3, "K");
  return plain(v);
};
export const ticks = (max, min = 0, n = 4) => {
  const raw = (max - min || 1) / n;
  const mag = 10 ** Math.floor(Math.log10(raw));
  const step = [1, 2, 2.5, 5, 10].map((k) => k * mag).find((s) => s >= raw * 0.999);
  const lo = Math.floor(min / step + 1e-9) * step;
  const out = [];
  for (let i = 0; i < 20; i++) {
    out.push(+(lo + i * step).toFixed(10));
    if (lo + i * step >= max - step * 1e-6) break;
  }
  return out.length > 1 ? out : [lo, lo + step];
};
export const useWidth = () => {
  const ref = useRef(null);
  const [w, setW] = useState(600);
  useEffect(() => {
    if (!ref.current) return undefined;
    const ro = new ResizeObserver(([e]) => setW(Math.max(220, Math.floor(e.contentRect.width))));
    ro.observe(ref.current);
    return () => ro.disconnect();
  }, []);
  return [ref, w];
};
export const Tip = ({ x, w, y = 0, title, rows }) => (
  <div
    className="absolute z-10 pointer-events-none bg-bg border border-line rounded shadow-lg px-3 py-2 text-xs max-w-[240px]"
    style={{ top: y, ...(x > w / 2 ? { right: w - x + 12 } : { left: x + 12 }) }}
  >
    <div className="text-mute mb-1">{title}</div>
    {rows.map((r, i) => (
      <div key={i} className="flex items-center gap-2 whitespace-nowrap">
        {r.color && <span className="inline-block w-3 h-0.5" style={{ background: r.color }} />}
        <b className="text-ink tabular-nums">{r.value}</b>
        <span className="text-mute truncate">{r.name}</span>
      </div>
    ))}
  </div>
);
export const Legend = ({ items, line }) => (
  <ul className="flex flex-wrap gap-x-4 gap-y-1 text-xs text-ink mb-2">
    {items.map((s) => (
      <li key={s.name} className="flex items-center gap-1.5">
        <span className={`inline-block ${line ? "w-4 h-0.5" : "w-3 h-3 rounded-sm"}`} style={{ background: s.color }} />
        {s.name}
      </li>
    ))}
  </ul>
);
// The wrapper keeps the width observer attached when a chart goes from empty to filled.
export const Frame = ({ box, empty, h, children }) => (
  <div ref={box} className="relative">
    {empty ? (
      <div className="flex items-center justify-center text-sm text-mute" style={{ height: h }}>
        No data for this selection
      </div>
    ) : (
      children
    )}
  </div>
);
const paint = (list) => list.map((s, i) => ({ ...s, color: s.color || SERIES[i] || OTHER }));

/** Card with a title and a switch to the same numbers as a table. */
export const ChartCard = ({ title, note, table, children, className = "" }) => {
  const [asTable, setAsTable] = useState(false);
  return (
    <figure className={`bg-bg border border-line rounded-card p-4 min-w-0 m-0 break-inside-avoid ${className}`}>
      <figcaption className="flex justify-between items-start gap-2 mb-3">
        <div>
          <div className="text-sm font-semibold text-ink">{title}</div>
          {note && <div className="text-xs text-mute">{note}</div>}
        </div>
        {table && (
          <button
            type="button"
            onClick={() => setAsTable(!asTable)}
            className="text-xs font-semibold text-ink border border-line rounded px-2 min-h-[32px] hover:bg-panel print:hidden"
          >
            {asTable ? "CHART" : "TABLE"}
          </button>
        )}
      </figcaption>
      {asTable ? (
        <div className="overflow-auto max-h-80">
          <table className="w-full text-xs">
            <thead>
              <tr>
                {table.head.map((h, i) => (
                  <th key={i} className={`px-2 py-1 bg-panel sticky top-0 ${i ? "text-right" : "text-left"}`}>
                    {h}
                  </th>
                ))}
              </tr>
            </thead>
            <tbody>
              {table.rows.map((r, i) => (
                <tr key={i} className="border-t border-line">
                  {r.map((c, j) => (
                    <td key={j} className={`px-2 py-1 tabular-nums ${j ? "text-right" : ""}`}>
                      {typeof c === "number" ? plain(c) : c}
                    </td>
                  ))}
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      ) : (
        children
      )}
    </figure>
  );
};

/** Axes and pointer handling shared by Trend and Columns. */
const Plot = ({ empty, labels, series, height, format, line, max, min = 0, limits = [], label, band, children }) => {
  const [box, w] = useWidth();
  const [at, setAt] = useState(null);
  if (empty) return <Frame box={box} empty h={height} />;
  const n = labels.length;
  const ys = ticks(Math.max(max, ...limits.map((l) => l.at), min + 1e-9), min);
  const base = ys[0];
  const top = ys[ys.length - 1];
  const pad = { l: Math.max(...ys.map((t) => short(t).length)) * 7 + 10, r: 12, t: 12, b: 24 };
  const iw = w - pad.l - pad.r;
  const ih = height - pad.t - pad.b;
  const step = band ? iw / n : iw / Math.max(1, n - 1);
  const X = (i) => pad.l + (band ? step * (i + 0.5) : n === 1 ? iw / 2 : step * i);
  const Y = (v) => pad.t + ih - ((v - base) / (top - base)) * ih;
  const widest = Math.max(...labels.map((l) => l.length)) * 6.5 + 18;
  const fit = Math.min(n, Math.max(2, 1 + Math.floor(iw / (widest * 1.4))));
  const every = Math.max(1, Math.ceil((n * widest) / iw));
  // Lines get labels evenly from the first to the last point, columns below every so many columns.
  const marks = band
    ? labels.flatMap((_, i) => (i % every ? [] : [i]))
    : [...new Set(Array.from({ length: fit }, (_, k) => Math.round((k * (n - 1)) / Math.max(1, fit - 1))))];
  const move = (e) => {
    const x = e.clientX - e.currentTarget.getBoundingClientRect().left;
    setAt(Math.min(n - 1, Math.max(0, band ? Math.floor((x - pad.l) / step) : Math.round((x - pad.l) / step))));
  };
  const key = (e) => {
    const d = { ArrowLeft: -1, ArrowRight: 1 }[e.key];
    if (!d) return;
    e.preventDefault();
    setAt((a) => Math.min(n - 1, Math.max(0, (a ?? (d > 0 ? -1 : n)) + d)));
  };
  const show = at !== null && at < n;
  return (
    <Frame box={box}>
      {series.length > 1 && <Legend items={series} line={line} />}
      <div className="relative">
        <svg
          width={w}
          height={height}
          className="block max-w-full outline-none focus-visible:ring-2 focus-visible:ring-accent"
          role="img"
          aria-label={label}
          tabIndex={0}
          onPointerMove={move}
          onPointerDown={move}
          onPointerLeave={() => setAt(null)}
          onKeyDown={key}
          onBlur={() => setAt(null)}
        >
          {ys.map((t) => (
            <g key={t}>
              <line x1={pad.l} x2={w - pad.r} y1={Y(t)} y2={Y(t)} stroke={t === base ? BASE : GRID} />
              <text x={pad.l - 6} y={Y(t) + 4} textAnchor="end" fontSize="11" fill={SOFT}>
                {short(t)}
              </text>
            </g>
          ))}
          {marks.map((i, k) => (
            <text
              key={i}
              x={X(i)}
              y={height - 6}
              textAnchor={band || marks.length === 1 ? "middle" : k === 0 ? "start" : k === marks.length - 1 ? "end" : "middle"}
              fontSize="11"
              fill={SOFT}
            >
              {labels[i]}
            </text>
          ))}
          {children({ X, Y, step, base, at: show ? at : null, pad })}
          {limits.map((l) => (
            <g key={l.name}>
              <line x1={pad.l} x2={w - pad.r} y1={Y(l.at)} y2={Y(l.at)} stroke={SOFT} strokeWidth="1.5" strokeDasharray="6 4" />
              <text
                x={w - pad.r}
                y={Y(l.at) - 4}
                textAnchor="end"
                fontSize="11"
                fill={INK}
                stroke="var(--bg)"
                strokeWidth="3"
                paintOrder="stroke"
              >
                {l.name} {format(l.at)}
              </text>
            </g>
          ))}
        </svg>
        {show && (
          <Tip
            x={X(at)}
            w={w}
            title={labels[at]}
            rows={[
              ...series.map((s) => ({ name: s.name, color: s.color, value: s.values[at] === null ? "No data" : format(s.values[at]) })),
              ...limits.map((l) => ({ name: l.name, value: format(l.at) })),
            ]}
          />
        )}
      </div>
    </Frame>
  );
};

/** Not more points than a screen can show: the smallest and the largest value of each piece stay, so no peak is lost. */
export const thin = (labels, series, most = 900) => {
  if (labels.length <= most) return { labels, series };
  const pieces = Math.max(20, Math.floor(most / (2 * series.length)));
  const keep = new Set([0, labels.length - 1]);
  for (let p = 0; p < pieces; p++) {
    const from = Math.floor((p * labels.length) / pieces);
    const to = Math.floor(((p + 1) * labels.length) / pieces);
    series.forEach((s) => {
      let low = -1;
      let high = -1;
      let gap = -1;
      for (let i = from; i < to; i++) {
        const v = s.values[i];
        if (v === null) gap = i;
        else if (v !== undefined) {
          if (low < 0 || v < s.values[low]) low = i;
          if (high < 0 || v > s.values[high]) high = i;
        }
      }
      [low, high, gap].forEach((i) => i >= 0 && keep.add(i));
    });
  }
  const rows = [...keep].sort((a, b) => a - b);
  return { labels: rows.map((i) => labels[i]), series: series.map((s) => ({ ...s, values: rows.map((i) => s.values[i]) })) };
};

/** null in `values` is a gap in the line. `area` fills under it, `stepped` suits prices. */
export const Trend = ({ labels, series, height = 240, format = plain, area, stepped, zero = true, limits, label = "Line chart" }) => {
  const list = paint(series);
  const all = list.flatMap((s) => s.values).filter((v) => v !== null);
  const min = zero ? Math.min(0, ...all) : Math.min(...all);
  return (
    <Plot
      {...{ labels, series: list, height, format, limits, label }}
      empty={!labels.length || !all.length}
      min={min}
      max={Math.max(...all)}
      line
    >
      {({ X, Y, base, at, pad }) => (
        <>
          {list.map((s) => {
            const runs = [[]];
            s.values.forEach((v, i) => (v === null ? runs.push([]) : runs[runs.length - 1].push([X(i), Y(v)])));
            return runs
              .filter((r) => r.length)
              .map((r, k) => {
                const d = r.map(([x, y], i) => (i ? (stepped ? `H${x}V${y}` : `L${x},${y}`) : `M${x},${y}`)).join("");
                return (
                  <g key={s.name + k}>
                    {area && r.length > 1 && <path d={`${d}V${Y(base)}H${r[0][0]}Z`} fill={s.color} opacity="0.1" />}
                    <path d={d} fill="none" stroke={s.color} strokeWidth="2" strokeLinejoin="round" strokeLinecap="round" />
                    {r.length === 1 && <circle cx={r[0][0]} cy={r[0][1]} r="4" fill={s.color} />}
                  </g>
                );
              });
          })}
          {at !== null && <line x1={X(at)} x2={X(at)} y1={pad.t} y2={Y(base)} stroke={BASE} />}
          {at !== null &&
            list.map((s) => s.values[at] !== null && (
              <circle
                key={s.name}
                cx={X(at)}
                cy={Y(s.values[at])}
                r="5"
                fill={s.color}
                stroke="var(--bg)"
                strokeWidth="2"
              />
            ))}
        </>
      )}
    </Plot>
  );
};

const capped = (x, y, w, h) => {
  const k = Math.min(4, w / 2, h);
  return `M${x},${y + h}V${y + k}Q${x},${y} ${x + k},${y}H${x + w - k}Q${x + w},${y} ${x + w},${y + k}V${y + h}Z`;
};
export const Columns = ({ labels, series, height = 240, format = plain, stacked = true, limits, label = "Bar chart" }) => {
  const list = paint(series);
  const sums = labels.map((_, i) => {
    const v = list.map((s) => s.values[i] || 0);
    return stacked ? v.reduce((a, b) => a + b, 0) : Math.max(...v);
  });
  return (
    <Plot {...{ labels, series: list, height, format, limits, label }} empty={!sums.some((v) => v > 0)} max={Math.max(...sums)} band>
      {({ X, Y, step, at }) =>
        labels.map((_, i) => {
          const bw = Math.max(1, Math.min(24, stacked ? step * 0.7 : (step * 0.8) / list.length - 2));
          const shown = list.filter((s) => s.values[i] > 0);
          let sum = 0;
          return (
            <g key={i} opacity={at === null || at === i ? 1 : 0.55}>
              {shown.map((s, k) => {
                const from = stacked ? sum : 0;
                sum += s.values[i];
                const x = stacked ? X(i) - bw / 2 : X(i) - ((bw + 2) * list.length) / 2 + list.indexOf(s) * (bw + 2);
                const y = Y(from + s.values[i]);
                const h = Math.max(0.5, Y(from) - y - (stacked && k ? 2 : 0));
                return !stacked || k === shown.length - 1 ? (
                  <path key={s.name} d={capped(x, y, bw, h)} fill={s.color} />
                ) : (
                  <rect key={s.name} x={x} y={y} width={bw} height={h} fill={s.color} />
                );
              })}
            </g>
          );
        })
      }
    </Plot>
  );
};

/** About how wide a text of 12 px is. Capitals need more room than small letters. */
const widthOf = (text) => [...text].reduce((sum, c) => sum + (/[MWmw@%₹]/.test(c) ? 11.5 : /[A-Z]/.test(c) ? 8.5 : 6.8), 0);
const cutTo = (text, width) => {
  if (widthOf(text) <= width) return text;
  let short = text;
  while (short && widthOf(`${short}…`) > width) short = short.slice(0, -1);
  return `${short.trimEnd()}…`;
};

export const Bars = ({ rows, format = plain, color = SERIES[0], label = "Bar chart" }) => {
  const [box, w] = useWidth();
  const [at, setAt] = useState(null);
  if (!rows.length) return <Frame box={box} empty h={160} />;
  const max = Math.max(...rows.map((r) => r.value), 1e-9);
  const nameW = Math.min(w * 0.4, Math.max(...rows.map((r) => widthOf(r.name))) + 12);
  const valueW = Math.max(...rows.map((r) => format(r.value).length)) * 7.5 + 10;
  const row = 30;
  return (
    <Frame box={box}>
      <svg
        width={w}
        height={rows.length * row}
        role="img"
        aria-label={label}
        className="block max-w-full"
        onPointerLeave={() => setAt(null)}
      >
        {rows.map((r, i) => {
          const bw = Math.max(1, (r.value / max) * (w - nameW - valueW));
          const y = i * row + 6;
          const k = Math.min(4, bw);
          return (
            <g key={`${i} ${r.name}`} onPointerMove={() => setAt(i)}>
              <rect x="0" y={i * row} width={w} height={row} fill={at === i ? "var(--panel)" : "transparent"} />
              <text x={nameW - 6} y={y + 13} textAnchor="end" fontSize="12" fill={INK}>
                {cutTo(r.name, nameW - 8)}
              </text>
              <path d={`M${nameW},${y}h${bw - k}q${k},0 ${k},${k}v${18 - 2 * k}q0,${k} ${-k},${k}h${-(bw - k)}z`} fill={r.color || color} />
              <text x={nameW + bw + 6} y={y + 13} fontSize="12" fill={INK}>
                {format(r.value)}
              </text>
            </g>
          );
        })}
      </svg>
      {at !== null && rows[at] && (
        <Tip
          x={w * 0.6}
          w={w}
          y={at * row + row}
          title={rows[at].name}
          rows={[{ name: rows[at].note || "", value: format(rows[at].value) }]}
        />
      )}
    </Frame>
  );
};

export const Donut = ({ rows, format = plain, total = "Total", size = 190, label = "Share chart" }) => {
  const [at, setAt] = useState(null);
  const list = paint(rows).filter((r) => r.value > 0);
  const sum = list.reduce((a, r) => a + r.value, 0);
  if (!sum) return <Frame empty h={size} />;
  const R = size / 2;
  const r = R * 0.62;
  let a = -Math.PI / 2;
  const pt = (ang, rad) => `${R + rad * Math.cos(ang)},${R + rad * Math.sin(ang)}`;
  const hit = at === null ? null : list[at];
  return (
    <div className="flex flex-wrap items-center gap-5">
      <svg width={size} height={size} role="img" aria-label={label} className="shrink-0">
        {list.map((s, i) => {
          const from = a;
          a += (s.value / sum) * Math.PI * 2;
          const to = Math.min(a, from + Math.PI * 2 - 1e-4);
          const big = to - from > Math.PI ? 1 : 0;
          return (
            <path
              key={s.name}
              d={`M${pt(from, R - 1)}A${R - 1},${R - 1} 0 ${big} 1 ${pt(to, R - 1)}L${pt(to, r)}A${r},${r} 0 ${big} 0 ${pt(from, r)}Z`}
              fill={s.color}
              stroke="var(--bg)"
              strokeWidth={list.length > 1 ? 2 : 0}
              opacity={at === null || at === i ? 1 : 0.5}
              onPointerMove={() => setAt(i)}
              onPointerLeave={() => setAt(null)}
            />
          );
        })}
        <text x={R} y={R - 2} textAnchor="middle" fontSize="16" fontWeight="600" fill={INK}>
          {format(hit ? hit.value : sum)}
        </text>
        <text x={R} y={R + 16} textAnchor="middle" fontSize="11" fill={SOFT}>
          {hit ? `${((hit.value / sum) * 100).toFixed(1)} %` : total}
        </text>
      </svg>
      <ul className="text-sm space-y-1.5 min-w-[150px] flex-1">
        {list.map((s, i) => (
          <li key={s.name} className="flex items-center gap-2" onPointerEnter={() => setAt(i)} onPointerLeave={() => setAt(null)}>
            <span className="w-3 h-3 rounded-sm shrink-0" style={{ background: s.color }} />
            <span className="text-ink flex-1 truncate">{s.name}</span>
            <b className="tabular-nums text-ink">{((s.value / sum) * 100).toFixed(1)} %</b>
          </li>
        ))}
      </ul>
    </div>
  );
};

export const Gauge = ({ value, min = 0, max, marks = [], unit = "", color = SERIES[0], label, digits = 2 }) => {
  const id = useId();
  const known = typeof value === "number" && Number.isFinite(value);
  const f = known ? Math.min(1, Math.max(0, (value - min) / (max - min))) : 0;
  const pt = (k, r) => [100 - r * Math.cos(Math.PI * k), 100 - r * Math.sin(Math.PI * k)];
  const arc = (k) => `M${pt(0, 80)}A80,80 0 0 1 ${pt(k, 80)}`;
  return (
    <svg viewBox="0 0 200 122" className="w-full max-w-[240px] mx-auto block" role="img" aria-labelledby={id}>
      <title id={id}>{`${label || "Gauge"}: ${known ? plain(value) : "not known"} ${unit}`}</title>
      <path d={arc(1)} fill="none" stroke="var(--line)" strokeWidth="16" />
      <path d={arc(1)} pathLength="100" fill="none" stroke={color} strokeWidth="16" strokeDasharray={`${f * 100} 200`} className="grow-in" />
      {marks.map((m) => {
        const k = Math.min(1, Math.max(0, (m.at - min) / (max - min)));
        const [x1, y1] = pt(k, 70);
        const [x2, y2] = pt(k, 92);
        return (
          <line key={m.name} x1={x1} y1={y1} x2={x2} y2={y2} stroke={INK} strokeWidth="1.5">
            <title>{`${m.name}: ${plain(m.at)} ${unit}`}</title>
          </line>
        );
      })}
      <text x="100" y="92" textAnchor="middle" fontSize="22" fontWeight="600" fill={INK}>
        {known ? plain(+value.toFixed(digits)) : "--"}
      </text>
      <text x="100" y="112" textAnchor="middle" fontSize="11" fill={SOFT}>
        {unit}
      </text>
    </svg>
  );
};

export const Spark = ({ values, width = 110, height = 30, color = SERIES[0] }) => {
  if (values.length < 2) return null;
  const low = Math.min(...values);
  const range = Math.max(...values) - low || 1;
  const pts = values.map((v, i) => [2 + (i / (values.length - 1)) * (width - 8), height - 4 - ((v - low) / range) * (height - 8)]);
  const [x, y] = pts[pts.length - 1];
  return (
    <svg width={width} height={height} aria-hidden="true" className="shrink-0">
      <polyline points={pts.map((p) => p.join(",")).join(" ")} fill="none" stroke={color} strokeWidth="2" strokeLinejoin="round" />
      <circle cx={x} cy={y} r="3" fill={color} />
    </svg>
  );
};
