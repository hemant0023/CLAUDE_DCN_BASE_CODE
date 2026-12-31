// One file from the SD card, or several files of one slave as one table: filter, table, graphs, pie chart, results, CSV and PDF.
import { useMemo, useState } from "react";
import { FiBarChart2, FiColumns, FiDownload, FiFileText, FiFilter, FiGrid, FiPieChart, FiTrendingUp } from "react-icons/fi";
import { Btn, Card, Check, Facts, Note, Pick, Tabs, num, saveFile, toCsv } from "../ui";
import { PagedTable } from "../ui/paged";
import { Donut } from "../charts";
import GraphBoard from "../components/DynamicGraph";
import { defaultGraphs, graphsOf } from "../lib/graphs";
import { useEnergy } from "../lib/energy";
import { sentence } from "../lib/labels";
import Filters from "./Filters";
import PdfDialog from "./PdfDialog";
import { sizeText } from "./card";
import { RESULT_HEAD, energyFacts, energyOf, graphData, graphTime, isNumber, ownCharts, pieChoices, resultPart, resultRows, showCell, tablePart, unitCharts } from "./fileParts";
import { STEPS, averageRows, cellText, filterRows, headText, onlyColumns, summary, timeIndex } from "./table";

/** file: { device, batch, names, size, table } */
export default function OpenedFile({ file, onClose }) {
  const [filters, setFilters] = useState({});
  const [step, setStep] = useState(0);
  const [keys, setKeys] = useState(() => file.table.columns.map((c) => c.key));
  const [sort, setSort] = useState("");
  const [down, setDown] = useState(false);
  const [tab, setTab] = useState("TABLE");
  const [pie, setPie] = useState("");
  const [pdf, setPdf] = useState(false);
  const all = file.table;
  const time = timeIndex(all);
  const energy = useEnergy(!!energyOf(all), true).data; // for the price

  const filtered = useMemo(() => filterRows(all, filters), [all, filters]);
  const averaged = useMemo(() => averageRows(filtered, step), [filtered, step]);
  const t = useMemo(() => onlyColumns(averaged, keys), [averaged, keys]);
  const sorted = useMemo(() => {
    const i = t.columns.findIndex((c) => c.key === sort);
    if (i < 0) return down ? [...t.rows].reverse() : t.rows;
    const side = down ? -1 : 1;
    const text = !isNumber(t.columns[i]) && t.columns[i].type !== "TIME" && t.columns[i].type !== "AGE";
    return [...t.rows].sort((a, b) => {
      if (a[i] === null || b[i] === null) return (a[i] === null) - (b[i] === null); // empty cells always last
      return side * (text ? a[i].localeCompare(b[i]) : a[i] - b[i]);
    });
  }, [t, sort, down]);
  const pies = useMemo(() => pieChoices(t), [t]);
  // At first the one that has more than one part.
  const firstPie = useMemo(() => pies.find((p) => p.make().filter((x) => x.value > 0).length > 1) || pies[0], [pies]);
  const chosenPie = pies.find((p) => p.value === pie) || firstPie;
  // The graph needs the time also when its column is not shown.
  const graph = useMemo(() => graphData(averaged, t), [averaged, t]);
  const defaults = useMemo(() => defaultGraphs(graph.columns), [graph]);
  const inTime = graphTime(averaged);

  const span = time >= 0 ? summary(filtered, time) : null;
  const say = (at) => cellText(at, all.columns[time]);
  const facts = [
    ["Slave", file.device],
    file.batch && ["Batch", file.batch],
    [file.names.length > 1 ? "Files" : "File", file.names.length > 3 ? `${file.names.length} files, ${file.names[0]} to ${file.names[file.names.length - 1]}` : file.names.join(", ")],
    ["Size", sizeText(file.size)],
    ["Rows", filtered.rows.length === all.rows.length ? num(all.rows.length) : `${num(filtered.rows.length)} of ${num(all.rows.length)}`],
    ["Columns", keys.length === all.columns.length ? String(keys.length) : `${keys.length} of ${all.columns.length}`],
    span && ["First row", say(span.low.value)],
    span && ["Last row", say(span.high.value)],
    ...energyFacts(filtered, energy),
    step > 0 && ["Average over", STEPS.find((s) => s.value === step).label],
  ].filter(Boolean);
  const active = Object.values(filters).filter((f) => f && Object.values(f).some((x) => (Array.isArray(x) ? x.length : x))).length;
  const right = t.columns.flatMap((c, i) => (isNumber(c) ? [i] : []));
  const name = `${file.device}_${file.names[0].replace(/\.csv$/i, "")}`;
  const filterText = all.columns.flatMap((c) => {
    const f = filters[c.key];
    if (f?.is?.length) return [`${c.name} is ${f.is.map(sentence).join(" or ")}`];
    if (f?.has) return [`${c.name} contains "${f.has}"`];
    const plain = (x) => (c.type === "TIME" ? x.replace("T", " ") : x);
    return f?.from || f?.to ? [`${headText(c)}${f.from ? ` from ${plain(f.from)}` : ""}${f.to ? ` to ${plain(f.to)}` : ""}`] : [];
  }).join("; ");

  const parts = [
    { id: "FACTS", label: "Details of the file", make: () => [{ facts: facts.map(([k, v]) => [k, String(v)]) }, ...(filterText ? [{ note: `Filter: ${filterText}` }] : [])] },
    { id: "RESULT", label: "Smallest, largest and average", make: () => resultPart(t) },
    { id: "GRAPH", label: "Graphs", make: () => {
      const { own, list } = graphsOf("report", graph.columns, defaults);
      return own ? ownCharts(list, graph, inTime) : unitCharts(averaged, t);
    } },
    chosenPie && { id: "PIE", label: "Pie chart", make: () => [{ pie: { title: chosenPie.label, rows: chosenPie.make() } }] },
    { id: "TABLE", label: `Table with ${num(sorted.length)} rows`, make: (some) => tablePart({ ...t, rows: sorted }, some) },
  ].filter(Boolean);
  const toggle = (key, on) => setKeys(on ? all.columns.map((c) => c.key).filter((k) => k === key || keys.includes(k)) : keys.filter((k) => k !== key));

  return (
    <>
      {pdf && <PdfDialog title={`${file.device}, ${span ? say(span.low.value).slice(0, 10) : file.names[0]}`} name={name} parts={parts} columns={t.columns.map((c) => ({ key: c.key, label: headText(c) }))} onClose={() => setPdf(false)} />}
      <Card
        title={file.device}
        Icon={FiFileText}
        note="Details of the open file"
        actions={(
          <>
            <Btn kind="light" onClick={onClose}>BACK TO THE FILES</Btn>
            <Btn kind="light" disabled={!sorted.length} onClick={() => saveFile(`${name}.csv`, `\uFEFF${toCsv([t.columns.map(headText), ...sorted.map((r) => r.map((v, i) => (isNumber(t.columns[i]) ? (v === null ? "" : +v.toFixed(t.columns[i].digits)) : cellText(v, t.columns[i]))))])}`)}><FiDownload /> CSV</Btn>
            <Btn disabled={!sorted.length} onClick={() => setPdf(true)}><FiDownload /> PDF</Btn>
          </>
        )}
      >
        <Facts rows={facts} />
      </Card>
      <Card title="Filter" Icon={FiFilter} note="Made from the columns of this file" actions={active > 0 && <Btn kind="light" onClick={() => setFilters({})}>CLEAR {active}</Btn>}>
        <Filters table={all} filters={filters} onChange={setFilters} />
        <details className="mt-4 border-t border-line pt-2">
          <summary className="cursor-pointer min-h-[40px] flex items-center gap-2 text-sm font-semibold text-accent"><FiColumns /> Columns: {keys.length} of {all.columns.length}</summary>
          <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-4 gap-x-4">
            {all.columns.map((c) => <Check key={c.key} label={headText(c)} value={keys.includes(c.key)} disabled={keys.length === 1 && keys[0] === c.key} onChange={(on) => toggle(c.key, on)} />)}
          </div>
        </details>
      </Card>
      <div className="grid grid-cols-1 sm:grid-cols-3 gap-4">
        {time >= 0 && <Pick label="One row for" value={step} onChange={setStep} options={STEPS} hint={step ? "Numbers are averages, texts are the last one" : undefined} />}
        <Pick label="Sort by" value={sort} onChange={setSort} options={[{ value: "", label: "Order of the file" }, ...t.columns.map((c) => ({ value: c.key, label: headText(c) }))]} />
        <Pick label="Order" value={down ? "D" : "U"} onChange={(v) => setDown(v === "D")} options={[{ value: "U", label: sort ? "Smallest first" : "Oldest first" }, { value: "D", label: sort ? "Largest first" : "Newest first" }]} />
      </div>
      <Tabs
        value={tab}
        onChange={setTab}
        tabs={[{ id: "TABLE", label: "Table", Icon: FiGrid }, { id: "GRAPH", label: "Graph", Icon: FiTrendingUp }, { id: "PIE", label: "Pie chart", Icon: FiPieChart }, { id: "RESULT", label: "Results", Icon: FiBarChart2 }]}
      />
      {!t.rows.length && <Note>No row fits the filter.</Note>}
      {t.rows.length > 0 && tab === "TABLE" && <PagedTable key={file.names[0]} items={sorted} head={t.columns.map(headText)} right={right} row={(r) => r.map((v, i) => (t.columns[i].type === "TIME" ? <span key={i} className="whitespace-nowrap tabular-nums">{showCell(v, t.columns[i])}</span> : showCell(v, t.columns[i])))} />}
      {t.rows.length > 0 && tab === "GRAPH" && (
        graph.columns.length
          ? <Card title="Graphs" note="Each graph has its own axes, colours and time"><GraphBoard key={file.names[0]} data={graph} save="report" defaults={defaults} xText={inTime} /></Card>
          : <Note>No number was saved in this file, so there is nothing to draw.</Note>
      )}
      {t.rows.length > 0 && tab === "PIE" && (chosenPie ? (
        <Card>
          <div className="max-w-md mb-4"><Pick label="Pie chart of" value={chosenPie.value} onChange={setPie} options={pies} /></div>
          <div className="max-w-2xl"><Donut rows={chosenPie.make()} total={chosenPie.total} label={chosenPie.label} /></div>
        </Card>
      ) : <Note>This file has nothing that can be shown as parts.</Note>)}
      {t.rows.length > 0 && tab === "RESULT" && <PagedTable items={resultRows(t)} head={RESULT_HEAD} right={[1, 3, 5, 6, 7, 8]} row={(r) => r} empty="No number was saved in this file" />}
    </>
  );
}
