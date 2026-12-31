// Graphs that the person sets up. Every graph has its own X axis, Y axis, colours, time and kind of drawing, and a change of
// one never changes another. At first there are the graphs that fit the values, see lib/graphs.js.
//   data      { at: [ms or null], columns: [{ key, name, unit, digits, values }] }
//   save      name under which this browser keeps the graphs       defaults  the graphs at the first start
//   xText     writes a time: (ms, span of the graph in ms)
import { useMemo, useState } from "react";
import { FiPlus, FiRotateCcw, FiSliders, FiTrash2, FiX } from "react-icons/fi";
import { SERIES, thin } from "../charts";
import Graph from "../charts/Graph";
import { GRAPHS_MOST, KINDS, TIME, graphsOf, keepGraphs, newGraph } from "../lib/graphs";
import { Btn, Field, Note, Pick } from "../ui";

const MINUTE = 60000;
const SPANS = [
  [1, "Last minute"], [5, "Last 5 minutes"], [15, "Last 15 minutes"], [60, "Last hour"], [360, "Last 6 hours"], [1440, "Last day"], [10080, "Last 7 days"], [43200, "Last 30 days"],
];
const filled = (values) => {
  let last = null;
  return values.map((v) => (v === undefined ? last : (last = v)));
};
/** What a graph shows of the data. */
export const drawn = (choice, data, most) => {
  const over = data.columns.find((c) => c.key === choice.x);
  const end = data.at.reduce((a, b) => (b > a ? b : a), -Infinity);
  const from = choice.span ? end - choice.span * MINUTE : -Infinity;
  const rows = data.at.flatMap((t, i) => (t === null || t >= from ? [i] : []));
  const take = (list) => (rows.length === list.length ? list : rows.map((i) => list[i]));
  const all = choice.y.map((s) => ({ ...data.columns.find((c) => c.key === s.key), color: s.color })).map((s) => ({ ...s, values: take(s.values) }));
  // A graph of one value over another needs both at every moment, so the last reading of each stays until its next one.
  const pairs = over ? all.map((s) => ({ ...s, values: filled(s.values) })) : all;
  const { labels, series } = thin(over ? filled(take(over.values)) : take(data.at), pairs, most);
  return { x: labels, series, over };
};
const oneUnit = (series) => new Set(series.map((s) => s.unit || "")).size <= 1;

/** A small copy of the first graph, without settings. */
export function GraphPreview({ data, save, defaults, xText, height = 130 }) {
  const [choice] = graphsOf(save, data.columns, defaults).list;
  if (data.at.length < 3) return <p className="text-xs text-mute py-3">The graph starts when some values have come in.</p>;
  if (!choice) return <p className="text-xs text-mute py-3">No graph is set up.</p>;
  const { x, series, over } = drawn({ ...choice, y: choice.y.slice(0, 3) }, data, 240);
  return (
    <>
      <p className="text-xs font-semibold mb-1 pr-8">{choice.title}</p>
      <Graph small time={!over} x={x} series={series} kind={choice.kind} ranges={!oneUnit(series)} xColor={choice.xColor} xName={over?.name || "Time"} xText={over ? undefined : xText} height={height} />
    </>
  );
}

const Colour = ({ name, value, onChange }) => {
  const [open, setOpen] = useState(false);
  return (
    <span className="relative">
      <button type="button" aria-label={`Colour of ${name}`} aria-expanded={open} onClick={() => setOpen(!open)} className="h-9 w-9 grid place-items-center rounded hover:bg-panel">
        <span className="h-5 w-5 rounded-full border border-line" style={{ background: value }} />
      </button>
      {open && (
        <span className="absolute z-20 left-0 top-10 flex flex-wrap gap-1 w-[196px] p-2 bg-bg border border-line rounded-box shadow-lg">
          {[...SERIES, "var(--mute)"].map((c, i) => (
            <button key={c} type="button" aria-label={`Colour ${i + 1}`} onClick={() => { onChange(c); setOpen(false); }} className="h-8 w-8 grid place-items-center rounded hover:bg-panel">
              <span className={`h-5 w-5 rounded-full ${c === value ? "ring-2 ring-ink ring-offset-2 ring-offset-bg" : ""}`} style={{ background: c }} />
            </button>
          ))}
          <label className="flex items-center gap-2 w-full text-xs text-mute px-1">
            Own colour
            <input type="color" value={value.startsWith("#") ? value : "#257de0"} onChange={(e) => onChange(e.target.value)} className="h-7 w-10 bg-transparent" />
          </label>
        </span>
      )}
    </span>
  );
};
const Pair = ({ label, value, onChange, options }) => (
  <div role="group" aria-label={label}>
    <span className="block text-sm font-medium mb-1">{label}</span>
    <div className="flex border border-line rounded-box overflow-hidden min-h-[42px]">
      {options.map(([v, text]) => (
        <button key={text} type="button" aria-pressed={v === value} onClick={() => onChange(v)} className={`flex-1 px-3 text-sm font-semibold ${v === value ? "bg-accent text-onaccent" : "hover:bg-panel"}`}>{text}</button>
      ))}
    </div>
  </div>
);

const nameless = (choice, data) => choice.y.map((s) => data.columns.find((c) => c.key === s.key)?.name).filter(Boolean).slice(0, 3).join(", ");

/** One graph with its own settings. */
function OneGraph({ data, choice, onChange, onRemove, xText, height, alone }) {
  const [open, setOpen] = useState(false);
  const change = (patch) => onChange({ ...choice, ...patch });
  const { x, series, over } = useMemo(() => drawn(choice, data, 1000), [choice, data]);
  const known = data.at.filter((t) => t !== null);
  const minutes = known.length ? (known[known.length - 1] - known[0]) / MINUTE : 0;
  const spans = [{ value: 0, label: "All of it" }, ...SPANS.filter(([n]) => n < minutes || n === choice.span).map(([value, label]) => ({ value, label }))];
  const free = data.columns.filter((c) => c.key !== choice.x && !choice.y.some((s) => s.key === c.key));
  const nextColour = SERIES.find((c) => !choice.y.some((s) => s.color === c)) || SERIES[0];
  const setX = (key) => {
    const rest = choice.y.filter((s) => s.key !== key);
    const other = data.columns.find((c) => c.key !== key);
    const kind = key !== TIME ? "DOTS" : choice.kind === "DOTS" ? "LINE" : choice.kind;
    change({ x: key, y: rest.length || !other ? rest : [{ key: other.key, color: SERIES[0] }], kind });
  };
  const paint = (key, color) => change({ y: choice.y.map((s) => (s.key === key ? { ...s, color } : s)) });
  const ranges = !choice.each && !oneUnit(series);
  const shared = {
    x, time: !over, xText: over ? undefined : xText, xColor: choice.xColor, kind: choice.kind,
    xName: over ? `${over.name}${over.unit ? ` (${over.unit})` : ""}` : "Time",
  };
  const title = choice.title || nameless(choice, data);
  return (
    <section className={`space-y-3 min-w-0 border border-line rounded-card p-3 ${open || alone ? "lg:col-span-2" : ""}`} data-graph aria-label={title}>
      <div className="flex items-center gap-1">
        <h3 className="flex-1 min-w-0 truncate font-semibold">{title}</h3>
        <button type="button" aria-label={`Settings of the graph ${title}`} aria-expanded={open} title="X axis, Y axis, colours and time" onClick={() => setOpen(!open)} className={`h-9 px-2 inline-flex items-center gap-1 rounded text-sm font-semibold ${open ? "bg-accent text-onaccent" : "text-accent hover:bg-panel"}`}><FiSliders /> <span className="hidden sm:inline">SETTINGS</span></button>
        <button type="button" aria-label={`Remove the graph ${title}`} title="Remove this graph" onClick={onRemove} className="h-9 w-9 grid place-items-center rounded text-mute hover:bg-panel hover:text-ink"><FiTrash2 /></button>
      </div>
      {open && (
        <div className="space-y-4 border-y border-line py-3">
          <div className="max-w-sm"><Field label="Name of this graph" value={choice.title} maxLength={60} onChange={(text) => change({ title: text })} /></div>
          <div className="grid sm:grid-cols-2 lg:grid-cols-4 gap-3 items-end">
            <div className="flex items-end gap-1">
              <div className="flex-1 min-w-0">
                <Pick label="X axis" value={choice.x} onChange={setX} options={[{ value: TIME, label: "Time" }, ...data.columns.map((c) => ({ value: c.key, label: c.name }))]} />
              </div>
              <span className="pb-[3px]"><Colour name="the X axis" value={choice.xColor} onChange={(xColor) => change({ xColor })} /></span>
            </div>
            <Pick label="Time" value={choice.span} onChange={(v) => change({ span: Number(v) })} options={spans} />
            <Pick label="Drawn as" value={choice.kind} onChange={(kind) => change({ kind })} options={KINDS} />
            <Pair label="Graphs" value={choice.each} onChange={(each) => change({ each })} options={[[false, "All in one"], [true, "One each"]]} />
          </div>
          <div className="flex flex-wrap items-center gap-2">
            <span className="text-sm font-medium">Y axis</span>
            {choice.y.map((s) => {
              const c = data.columns.find((v) => v.key === s.key);
              return c && (
                <span key={s.key} className="inline-flex items-center border border-line rounded-box text-sm">
                  <Colour name={c.name} value={s.color} onChange={(color) => paint(s.key, color)} />
                  {c.name}{c.unit && <span className="text-mute ml-1">{c.unit}</span>}
                  <button type="button" aria-label={`Leave out ${c.name}`} disabled={choice.y.length === 1} onClick={() => change({ y: choice.y.filter((v) => v.key !== s.key) })} className="h-9 w-9 grid place-items-center text-mute hover:text-ink disabled:opacity-30"><FiX /></button>
                </span>
              );
            })}
            {free.length > 0 && choice.y.length < SERIES.length && (
              <select aria-label="Add a value to the Y axis" value="" onChange={(e) => e.target.value && change({ y: [...choice.y, { key: e.target.value, color: nextColour }] })} className="min-h-[38px] max-w-[220px] border border-line rounded-box bg-bg px-2 text-sm font-semibold text-accent">
                <option value="">+ Add a value</option>
                {free.map((c) => <option key={c.key} value={c.key}>{c.name}{c.unit ? ` (${c.unit})` : ""}</option>)}
              </select>
            )}
          </div>
        </div>
      )}
      {!choice.y.length && <Note>Add a value to the Y axis.</Note>}
      {!choice.each && choice.y.length > 0 && <Graph {...shared} series={series} ranges={ranges} height={height} />}
      {ranges && <p className="text-xs text-mute">These values have different units. So each line goes from its own lowest value (0 %) to its own highest value (100 %). Point at the graph to read the real values.</p>}
      {choice.each && (
        <div className={`grid gap-4 ${series.length > 1 && (open || alone) ? "lg:grid-cols-2" : ""}`}>
          {series.map((s) => (
            <div key={s.key} className="min-w-0">
              <div className="text-sm font-semibold flex items-center gap-2 mb-1"><span className="h-2.5 w-2.5 rounded-full" style={{ background: s.color }} />{s.name}{s.unit && <span className="font-normal text-mute">{s.unit}</span>}</div>
              <Graph {...shared} series={[s]} height={Math.round(height * 0.6)} />
            </div>
          ))}
        </div>
      )}
    </section>
  );
}

/** All graphs of one slave, or of one file. */
export default function GraphBoard({ data, save, defaults, xText, height = 300 }) {
  const [own, setOwn] = useState(null); // what the person changed on this page
  const known = graphsOf(save, data.columns, defaults);
  const list = own || known.list;
  const isOwn = !!own || known.own;
  const set = (next) => {
    setOwn(next);
    keepGraphs(save, next);
  };
  const add = () => {
    const used = new Set(list.flatMap((g) => g.y.map((s) => s.key)));
    const next = data.columns.find((c) => !used.has(c.key)) || data.columns[0];
    set([...list, newGraph([next])]);
  };
  const reset = () => {
    keepGraphs(save, null);
    setOwn(null);
  };
  return (
    <div className="space-y-4" data-board>
      {!list.length && <Note>No graph is left. Add one, or take the default graphs.</Note>}
      <div className="grid lg:grid-cols-2 gap-4 items-start">
        {list.map((g) => (
          <OneGraph
            key={g.id} data={data} choice={g} xText={xText} height={height} alone={list.length === 1}
            onChange={(next) => set(list.map((x) => (x.id === g.id ? next : x)))} onRemove={() => set(list.filter((x) => x.id !== g.id))}
          />
        ))}
      </div>
      <div className="flex flex-wrap gap-2">
        <Btn kind="light" disabled={list.length >= GRAPHS_MOST || !data.columns.length} onClick={add}><FiPlus /> ADD A GRAPH</Btn>
        {isOwn && <Btn kind="light" onClick={reset}><FiRotateCcw /> DEFAULT GRAPHS</Btn>}
      </div>
    </div>
  );
}
