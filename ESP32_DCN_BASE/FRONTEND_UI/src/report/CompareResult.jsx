// The result of a comparison. sources: [{ name, table }], 2 to 8 of them. Only columns that all of them have are compared.
//   lay: how they are laid over each other at first, see sideBySide in table.js
import { useMemo, useState } from "react";
import { FiAward, FiColumns, FiDownload, FiGrid, FiPieChart, FiTrendingUp } from "react-icons/fi";
import { Btn, Card, Facts, Note, Pick, Tabs, num, saveFile, toCsv } from "../ui";
import { PagedTable } from "../ui/paged";
import { Donut, SERIES, Trend, thin } from "../charts";
import PdfDialog from "./PdfDialog";
import { MEASURES, STEPS, cellText, commonColumns, compareValues, headText, isOnOff, measureOf, numberText, sideBySide, summary, timeText, usualStep } from "./table";

const PIECES = 300; // about so many points over the whole time when the step is chosen by itself
const PDF_CHARTS = 12;
const LAYS = [
  { value: "TIME", label: "By date and time", head: "Time" }, { value: "CLOCK", label: "By the time of day", head: "Time of day", note: "The days are laid over each other" },
  { value: "START", label: "From the first row", head: "Since the first row", note: "Each one begins at its own first row" },
];
const stepFor = (tables) => {
  const spans = tables.map((t) => {
    const s = summary(t, t.columns.findIndex((c) => c.type === "TIME"));
    return s ? s.high.value - s.low.value : 0;
  });
  // Never shorter than the slowest logging time, or that one would have holes.
  const wanted = Math.max(Math.max(...spans) / 1000 / PIECES, ...tables.map((t) => usualStep(t) / 1000));
  return [2, 10, 60, 300, 900, 3600, 86400].find((s) => s >= wanted) || 86400;
};
/** A single step without a row lies between two rows that came a little early and late: the line goes through. A longer time without
 *  rows in all of them gets an empty place, so the line has a gap there. */
const forChart = (list, step) => list.flatMap((l, k) => {
  const [before, after] = [list[k - 1], list[k + 1]];
  const values = l.values.map((v, i) => (v === null && before && after && before.values[i] !== null && after.values[i] !== null ? (before.values[i] + after.values[i]) / 2 : v));
  return before && l.at - before.at > 4 * step ? [{ at: before.at + step, values: values.map(() => null) }, { ...l, values }] : [{ ...l, values }];
});
const percent = (x) => (x === null ? "" : `${x.toFixed(1)} %`);

/** Highest and lowest carry a sign and not only a colour. */
const Mark = ({ kind, children }) => {
  if (!kind) return children;
  const high = kind === "high";
  return (
    <span className={`font-semibold ${high ? "text-bad-ink" : "text-info-ink"}`} title={high ? "Highest" : "Lowest"}>
      {high ? "▲" : "▼"} {children}
    </span>
  );
};
const kindOf = (r, i) => (!r || r.same ? "" : r.high === i ? "high" : r.low === i ? "low" : "");

export default function CompareResult({ sources, lay: first = "TIME", facts = [], name }) {
  const [measure, setMeasure] = useState("average");
  const [key, setKey] = useState("");
  const [step, setStep] = useState(0);
  const [lay, setLay] = useState(first);
  const [tab, setTab] = useState("VALUES");
  const [pdf, setPdf] = useState(false);
  const tables = useMemo(() => sources.map((s) => s.table), [sources]);
  // Two devices may have the same name.
  const names = sources.map((s, i) => (sources.findIndex((x) => x.name === s.name) < i ? `${s.name} (${i + 1})` : s.name));
  const { common, others } = useMemo(() => commonColumns(tables), [tables]);
  const results = useMemo(
    () => common.map((c) => ({ c, all: tables.map((t) => summary(t, t.columns.findIndex((x) => x.key === c.key))) })),
    [common, tables]
  );
  const seconds = step || stepFor(tables);
  // Something that is only on or off stays in the tables, and is no choice for a graph.
  const drawable = useMemo(() => {
    const list = common.filter((c) => !tables.every((t) => isOnOff(t, t.columns.findIndex((x) => x.key === c.key))));
    return list.length ? list : common;
  }, [common, tables]);
  const chosen = drawable.find((c) => c.key === key) || drawable[0];
  const lines = useMemo(() => (chosen ? sideBySide(tables, chosen.key, seconds, lay) : []), [tables, chosen, seconds, lay]);
  if (!common.length) return <Note kind="warn">These have no value with the same name and unit, so there is nothing to compare.</Note>;

  const label = MEASURES.find((m) => m.value === measure).label;
  const rows = results.map(({ c, all }) => {
    const values = all.map((s) => measureOf(s, measure));
    return { c, values, r: compareValues(values) };
  });
  const digits = (c) => c.digits + (measure === "average" ? 1 : 0);
  const own = sources.map((s, i) => {
    const has = rows.filter((x) => x.r && x.values[i] !== null);
    const away = has.filter((x) => x.r.average).map((x) => ((x.values[i] - x.r.average) / Math.abs(x.r.average)) * 100);
    return {
      name: names[i], rows: s.table.rows.length, values: has.length,
      high: has.filter((x) => kindOf(x.r, i) === "high").length, low: has.filter((x) => kindOf(x.r, i) === "low").length,
      away: away.length ? away.reduce((a, b) => a + b, 0) / away.length : null,
    };
  });
  const top = own.reduce((a, b) => (b.high > a.high ? b : a));
  const least = own.reduce((a, b) => (b.low > a.low ? b : a));
  const widest = rows.filter((x) => x.r?.percent).reduce((a, b) => (!a || b.r.percent > a.r.percent ? b : a), null);
  const sentences = [
    top.high > 0 && `${top.name} is highest in ${top.high} of ${rows.length} values.`,
    least.low > 0 && `${least.name} is lowest in ${least.low} of ${rows.length}.`,
    widest && `The largest difference is ${percent(widest.r.percent)}, at ${headText(widest.c)}.`,
    !top.high && "All values are the same.",
  ].filter(Boolean).join(" ");

  /* the tables as plain text, for the screen, the CSV file and the PDF */
  const HEAD = ["Value", ...names, "Highest", "Lowest", "Difference", "Difference in %", "Average"];
  const right = [...names.map((_, i) => i + 1), names.length + 3, names.length + 4, names.length + 5];
  const line = ({ c, values, r }) => [
    headText(c), ...values.map((v) => numberText(v, digits(c))),
    r ? (r.same ? "All the same" : names[r.high]) : "", r ? (r.same ? "All the same" : names[r.low]) : "",
    r ? numberText(r.difference, digits(c)) : "", r ? percent(r.percent) : "", r ? numberText(r.average, digits(c)) : "",
  ];
  const OWN_HEAD = ["", "Rows", "Values compared", "Highest", "Lowest", "Away from the average"];
  const ownLine = (o) => [o.name, num(o.rows), String(o.values), `${o.high} times`, `${o.low} times`, o.away === null ? "" : `${o.away > 0 ? "+" : ""}${o.away.toFixed(1)} %`];
  const TIME_HEAD = [LAYS.find((l) => l.value === lay).head, ...names, "Highest", "Difference"];
  const timeRight = [...names.map((_, i) => i + 1), names.length + 2];
  const more = chosen.digits + 1;
  const timeCell = (at) => timeText(at, lay === "TIME" ? undefined : lay);
  const timeLine = (l) => {
    const r = compareValues(l.values);
    return [timeCell(l.at), ...l.values.map((v) => numberText(v, more)), r ? (r.same ? "All the same" : names[r.high]) : "", r ? numberText(r.difference, more) : ""];
  };
  const chartOf = (c, at) => {
    const list = forChart(c === chosen ? lines : sideBySide(tables, c.key, at, lay), at * 1000);
    const days = lay === "TIME" && list.length && Math.floor(list[0].at / 864e5) !== Math.floor(list[list.length - 1].at / 864e5);
    return thin(list.map((l) => timeText(l.at, days ? "DAY" : lay === "START" ? "START" : "CLOCK")), names.map((n, i) => ({ name: n, values: list.map((l) => l.values[i]) })), 700);
  };
  const share = results.find((x) => x.c.key === chosen.key).all.map((s, i) => ({ name: names[i], color: SERIES[i], value: measureOf(s, measure) }));
  const canShare = share.every((x) => x.value === null || x.value >= 0) && share.some((x) => x.value > 0);

  const parts = [
    { id: "FACTS", label: "What is compared", make: () => [{ facts: [...facts, ["Compared", names.join(", ")], ["Values that all have", String(common.length)], ["Shown", label]] }, { note: sentences }] },
    { id: "MATRIX", label: "Result of each value", make: () => [{ table: { title: `${label} side by side`, head: HEAD, rows: rows.map(line), right } }] },
    { id: "OWN", label: "Result of each one", make: () => [{ table: { title: "Result of each one", head: OWN_HEAD, rows: own.map(ownLine), right: [1, 2, 3, 4, 5] } }] },
    { id: "GRAPH", label: drawable.length > 1 ? `Graphs of ${Math.min(PDF_CHARTS, drawable.length)} values` : "Graph", make: () => drawable.slice(0, PDF_CHARTS).map((c) => ({ chart: { title: headText(c), ...chartOf(c, seconds) } })) },
    canShare && { id: "PIE", label: `Pie chart of ${headText(chosen)}`, make: () => [{ pie: { title: `${headText(chosen)}: ${label.toLowerCase()}, as parts of the sum`, rows: share, say: (v) => numberText(v, chosen.digits + 1) } }] },
    { id: "TABLE", label: `Table of ${headText(chosen)} over time, ${num(lines.length)} rows`, make: () => [{ table: { title: `${headText(chosen)} over time`, head: TIME_HEAD, rows: lines.map(timeLine), right: timeRight } }] },
  ].filter(Boolean);
  const csv = () => saveFile(`${name}.csv`, `\uFEFF${toCsv(tab === "TIME" ? [TIME_HEAD, ...lines.map(timeLine)] : [HEAD, ...rows.map(line)])}`);
  const valuePick = <Pick label="Value" value={chosen.key} onChange={setKey} options={drawable.map((c) => ({ value: c.key, label: headText(c) }))} />;
  const measurePick = <Pick label="Compare the" value={measure} onChange={setMeasure} options={MEASURES} />;

  return (
    <>
      {pdf && <PdfDialog title={`Comparison: ${names.join(", ")}`.slice(0, 120)} name={name} parts={parts} onClose={() => setPdf(false)} />}
      <Card
        title="Result"
        Icon={FiAward}
        actions={<><Btn kind="light" onClick={csv}><FiDownload /> CSV</Btn><Btn onClick={() => setPdf(true)}><FiDownload /> PDF</Btn></>}
      >
        <div className="space-y-4">
          <p className="text-[17px]">{sentences}</p>
          {facts.length > 0 && <Facts rows={facts} />}
          {others.length > 0 && <Note>Not compared, because not all have it: {others.map(headText).join(", ")}.</Note>}
        </div>
      </Card>
      <Tabs
        value={tab}
        onChange={setTab}
        tabs={[{ id: "VALUES", label: "Each value", Icon: FiGrid }, { id: "OWN", label: "Each one", Icon: FiColumns }, { id: "TIME", label: "Over time", Icon: FiTrendingUp }, { id: "PIE", label: "Pie chart", Icon: FiPieChart }]}
      />
      {tab === "VALUES" && (
        <>
          <div className="max-w-xs">{measurePick}</div>
          <PagedTable
            items={rows}
            head={HEAD}
            right={right}
            row={(x) => line(x).map((s, i) => (i > 0 && i <= names.length ? <Mark key={i} kind={kindOf(x.r, i - 1)}>{s}</Mark> : s))}
          />
          <p className="text-xs text-mute">▲ highest and ▼ lowest of the row.</p>
        </>
      )}
      {tab === "OWN" && (
        <>
          <div className="max-w-xs">{measurePick}</div>
          <PagedTable items={own} head={OWN_HEAD} right={[1, 2, 3, 4, 5]} row={ownLine} />
        </>
      )}
      {tab === "TIME" && (
        <>
          <div className="grid grid-cols-1 sm:grid-cols-3 gap-4">
            {valuePick}
            <Pick label="Laid over each other" value={lay} onChange={setLay} options={LAYS} />
            <Pick label="One row for" value={step} onChange={setStep} options={[{ value: 0, label: "Chosen by itself" }, ...STEPS.slice(1)]} />
          </div>
          <Card title={headText(chosen)} note={LAYS.find((l) => l.value === lay).note}>
            <Trend {...chartOf(chosen, seconds)} zero={false} height={300} label={headText(chosen)} />
          </Card>
          <PagedTable
            items={lines}
            head={TIME_HEAD}
            right={timeRight}
            row={(l) => {
              const r = compareValues(l.values);
              return timeLine(l).map((s, i) => (i > 0 && i <= names.length ? <Mark key={i} kind={kindOf(r, i - 1)}>{s}</Mark> : s));
            }}
          />
        </>
      )}
      {tab === "PIE" && (
        <Card>
          <div className="grid grid-cols-1 sm:grid-cols-2 gap-4 max-w-2xl mb-4">{valuePick}{measurePick}</div>
          {canShare
            ? <div className="max-w-2xl"><Donut rows={share.map((x) => ({ ...x, value: x.value ?? 0 }))} format={(v) => cellText(v, { ...chosen, digits: chosen.digits + 1 })} total={chosen.unit || "Sum"} label={`Parts of ${headText(chosen)}`} /></div>
            : <Note>A pie chart needs values above zero. Choose another value.</Note>}
        </Card>
      )}
    </>
  );
}
