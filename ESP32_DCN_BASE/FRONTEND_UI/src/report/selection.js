// The chosen files as things that can be compared: slaves, batches or single files.
import { dayText, batchText } from "./card";
import { joinTables, summary, timeIndex } from "./table";

export const COMPARE_MOST = 8;
export const slaveText = (f) => `${f.number}. ${f.slave}`;
const WAYS = [
  { value: "SLAVE", label: "Slaves", of: (f) => f.folder, name: slaveText },
  { value: "BATCH", label: "Batches", of: (f) => f.batch, name: (f) => batchText(f.batch) },
  { value: "FILE", label: "Files", of: (f) => f.path, name: null },
];
const count = (files, of) => new Set(files.map(of)).size;
/** A file by its batch and part, and by its slave when there are several of them. */
export const fileText = (f, files) => [
  count(files, (x) => x.folder) > 1 && slaveText(f), `${batchText(f.batch)}${f.part > 1 ? ` part ${f.part}` : ""}`,
].filter(Boolean).join(", ");
/** The ways in which these files can be compared, the most natural one first. */
export const waysOf = (files) => WAYS.filter((w) => count(files, w.of) > 1 && count(files, w.of) <= COMPARE_MOST);
/** Real time when all have mostly the same period, else each one from its own first row. */
export const layOf = (sources) => {
  const spans = sources.map((s) => spanOf(s.table));
  const together = Math.min(...spans.map((s) => s.to)) - Math.max(...spans.map((s) => s.from));
  const shortest = Math.min(...spans.map((s) => s.to - s.from));
  return together >= shortest / 2 ? "TIME" : "START";
};
/** The first and the last time of a table with dates, in ms. */
export const spanOf = (table) => {
  const s = summary(table, timeIndex(table));
  return { from: s?.low.value ?? 0, to: s?.high.value ?? 0 };
};
/** list: [{ file, table }]. One table for each slave, batch or file: [{ name, files, table }] */
export const sourcesOf = (list, way) => {
  const files = list.map((x) => x.file);
  const map = new Map();
  list.forEach((x) => map.set(way.of(x.file), [...(map.get(way.of(x.file)) || []), x]));
  return [...map.values()].map((l) => ({ name: way.name ? way.name(l[0].file) : fileText(l[0].file, files), files: l.map((x) => x.file), table: joinTables(l.map((x) => x.table)) }));
};
/** One table for each slave in each batch. */
export const bySlave = (list) => {
  const several = count(list, (x) => x.file.batch) > 1;
  return sourcesOf(list, { of: (f) => `${f.batch}/${f.folder}`, name: (f) => `${slaveText(f)}${several ? `, ${batchText(f.batch)}` : ""}` });
};
export const periodText = (files) => {
  const days = files.map((f) => f.day).filter(Boolean).sort();
  if (!days.length) return "Clock was not set";
  return days[0] === days[days.length - 1] ? dayText(days[0]) : `${dayText(days[0])} to ${dayText(days[days.length - 1])}`;
};
