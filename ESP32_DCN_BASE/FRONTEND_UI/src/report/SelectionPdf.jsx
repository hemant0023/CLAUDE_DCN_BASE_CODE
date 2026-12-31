// The chosen files as PDF: one for all, with the slaves side by side, or one for each file. list: [{ file, table }]
import { useState } from "react";
import { Pick, num } from "../ui";
import { useEnergy } from "../lib/energy";
import PdfDialog from "./PdfDialog";
import { dayText, batchText, sizeText } from "./card";
import { energyFacts, resultPart, tablePart, unitCharts } from "./fileParts";
import { bySlave, fileText, periodText, slaveText } from "./selection";
import { STEPS, averageRows, commonColumns, compareValues, headText, numberText, summary } from "./table";

const COMPARE_IN_PDF = 8;
const ROWS_GOOD = 3000; // more rows are first shown as averages

/** The averages of all slaves next to each other. */
const besideEachOther = (sources) => {
  const { common } = commonColumns(sources.map((s) => s.table));
  const rows = common.flatMap((c) => {
    const values = sources.map((s) => summary(s.table, s.table.columns.findIndex((x) => x.key === c.key))?.average ?? null);
    const r = compareValues(values);
    return r ? [[headText(c), ...values.map((v) => numberText(v, c.digits + 1)), r.same ? "All the same" : sources[r.high].name, r.same ? "All the same" : sources[r.low].name, numberText(r.difference, c.digits + 1)]] : [];
  });
  const n = sources.length;
  return rows.length ? [{ table: { title: "Averages side by side", head: ["Value", ...sources.map((s) => s.name), "Highest", "Lowest", "Difference"], rows, right: [...sources.map((_, i) => i + 1), n + 3] } }] : [];
};
/** The parts for some tables with names. */
const partsOf = (sources, files, step, energy) => {
  const used = sources.map((s) => ({ name: s.name, facts: energyFacts(s.table, energy) })).filter((s) => s.facts.length);
  const one = sources.length === 1;
  const say = (title, s) => (one ? title : `${s.name}: ${title.toLowerCase()}`);
  const shown = () => sources.map((s) => ({ ...s, table: averageRows(s.table, step) }));
  const fileRows = files.map((f) => [f.name, slaveText(f), batchText(f.batch), dayText(f.day), sizeText(f.size)]);
  return [
    { id: "FACTS", label: "What was chosen", make: () => [
      { facts: [["Files", String(files.length)], ["Period", periodText(files)], ["Slaves", [...new Set(files.map(slaveText))].join(", ")], ["Batch", [...new Set(files.map((f) => batchText(f.batch)))].join(", ")], ...(step ? [["Average over", STEPS.find((x) => x.value === step).label]] : [])] },
      ...(files.length > 1 ? [{ table: { title: "Files", head: ["File", "Slave", "Batch", "Last change", "Size"], rows: fileRows, right: [4] } }] : []),
    ] },
    !one && sources.length <= COMPARE_IN_PDF && { id: "COMPARE", label: "Slaves side by side", make: () => besideEachOther(sources) },
    used.length > 0 && { id: "ENERGY", label: "Energy used", make: () => [{ table: { title: "Energy", head: ["Slave", "At the start", "At the end", "Used", ...(energy?.PRICE > 0 ? ["Cost"] : [])], rows: used.map((s) => [s.name, ...s.facts.map((f) => f[1])]), right: [1, 2, 3, 4] } }] },
    { id: "RESULT", label: "Smallest, largest and average", make: () => sources.flatMap((s) => resultPart(s.table, say("Results", s))) },
    { id: "GRAPH", label: "Graphs", make: () => shown().flatMap((s) => unitCharts(s.table, s.table, one ? "" : `${s.name}: `)) },
    { id: "TABLE", label: "Tables with the values", make: () => shown().flatMap((s) => tablePart(s.table, null, say("Values", s))) },
  ].filter(Boolean);
};

export default function SelectionPdf({ list, onClose }) {
  const files = list.map((x) => x.file);
  const rows = list.reduce((a, x) => a + x.table.rows.length, 0);
  const [step, setStep] = useState(() => {
    if (rows <= ROWS_GOOD) return 0;
    return (STEPS.find((s) => s.value && bySlave(list).reduce((a, x) => a + averageRows(x.table, s.value).rows.length, 0) <= ROWS_GOOD) || STEPS[STEPS.length - 1]).value;
  });
  const energy = useEnergy(true, true).data;
  const sources = bySlave(list);
  const each = list.length > 1 ? list.map((x) => {
    const name = fileText(x.file, files);
    return { title: `${slaveText(x.file)}, ${batchText(x.file.batch)}${x.file.part > 1 ? ` part ${x.file.part}` : ""}`, name: `${x.file.slave}_${x.file.name.replace(/\.csv$/i, "")}`, parts: partsOf([{ name, table: x.table }], [x.file], step, energy) };
  }) : [];
  const who = [...new Set(files.map((f) => f.slave))];
  return (
    <PdfDialog
      title={`${who.length > 3 ? `${who.length} slaves` : who.join(", ")}, ${periodText(files)}`.slice(0, 120)}
      name={`Report_${who.length > 3 ? `${who.length}_slaves` : who.join("_")}`} parts={partsOf(sources, files, step, energy)} each={each} onClose={onClose}
    >
      <Pick label="One row for" value={step} onChange={setStep} options={STEPS} hint={`The files have ${num(rows)} rows`} />
    </PdfDialog>
  );
}
