// Reads a table from the SD card page after page. The device reads one small piece for each request, at its place in the file,
// so a long file costs it no more than a short one, and it goes on with its slaves and batches in between.
import axios from "axios";
import { newestFirst } from "./card";
import { readCsv, timeIndex, timeOf } from "./table";

const PAGE = 8192; // the largest piece that the device gives
const HEAD = 4096;
const PROBE = 1024; // enough for some lines, to find a time
const SMALL = 262144; // files up to this size together are read as a whole without a question
const MOST = 48 * 1048576; // more does not fit in the memory of a phone
const DAY_MS = 864e5;
const HOUR_MS = 36e5;

/** Whole lines of a file: { from, to, size, text }. place: { from } or { before } as a byte in the file, without both its end. */
export const readPage = async (path, { from, before, bytes = PAGE, signal } = {}) => {
  const { data, headers } = await axios.get("/files/page", {
    params: { PATH: path, FROM: from, BEFORE: before, SIZE: bytes }, responseType: "text", transformResponse: (x) => x, signal,
  });
  const page = { from: +headers["x-page-from"], to: +headers["x-page-to"], size: +headers["x-file-size"], text: data };
  const more = before === undefined ? page.to < page.size : page.from > 0;
  if (page.to > page.from || !more) return page;
  if (bytes < PAGE) return readPage(path, { from, before, bytes: PAGE, signal }); // one line is longer than this piece
  throw new Error("A line of this file is too long to be read.");
};
/** The first line with the names of the columns: { text, end, size } */
export const readHead = async (path, signal) => {
  const page = await readPage(path, { from: 0, bytes: HEAD, signal });
  const end = page.text.indexOf("\n") + 1;
  // Bytes and not letters: a unit such as °C has more bytes than letters.
  return end ? { text: page.text.slice(0, end), end: new TextEncoder().encode(page.text.slice(0, end)).length, size: page.size } : { text: page.text, end: page.size, size: page.size };
};
const firstCell = (line) => line.split(/[,;]/, 1)[0].replaceAll('"', "").trim();
const timesOf = (text) => text.split("\n").map((l) => timeOf(firstCell(l))).filter((t) => t !== null);

/** The place of the first line at or after a time. A few small readings find it, wherever it is. */
export const placeOf = async (path, head, ms, signal) => {
  let low = head.end;
  let high = head.size;
  while (high - low > PAGE) {
    const middle = Math.floor((low + high) / 2);
    const page = await readPage(path, { from: middle, bytes: PROBE, signal });
    const [time] = timesOf(page.text);
    if (time === undefined) return low; // these lines were written without a clock: start early, the rows are sorted out later
    if (time < ms) low = page.from;
    else high = middle;
  }
  return low;
};

export const PERIODS = [
  { value: "ALL", label: "All values" }, { value: "HOUR", label: "Newest hour", ms: HOUR_MS }, { value: "DAY", label: "Newest 24 hours", ms: DAY_MS },
  { value: "WEEK", label: "Newest 7 days", ms: 7 * DAY_MS }, { value: "OWN", label: "From and to" },
];
/** For a comparison: each file has its own time, in each[path] = { from, to }. */
export const OWN_TIMES = { value: "EACH", label: "Own time for each file" };
export const isSmall = (files) => files.reduce((a, f) => a + f.size, 0) <= SMALL;
/** What is read when nobody has chosen: everything of short files, the newest day of long ones. */
export const firstPeriod = (files) => ({ kind: isSmall(files) ? "ALL" : "DAY", from: "", to: "" });
const stop = (signal) => {
  if (signal?.aborted) throw new axios.CanceledError();
};
const lastTime = async (file, signal) => {
  const page = await readPage(file.path, { bytes: PROBE, signal });
  return timesOf(page.text).pop() ?? null;
};
const inputText = (ms) => (ms === null ? "" : new Date(ms).toISOString().slice(0, 16));
/** What stands in the fields of a file at first: all of it, or the newest day of long files. Two small readings for each file. */
export const firstTimes = async (files, signal) => {
  const each = {};
  for (const f of files) {
    const last = await lastTime(f, signal);
    const head = await readHead(f.path, signal);
    const [first = null] = timesOf((await readPage(f.path, { from: head.end, bytes: PROBE, signal })).text);
    each[f.path] = { from: inputText(isSmall(files) || last === null || first === null ? first : Math.max(first, last - DAY_MS)), to: inputText(last) };
  }
  return each;
};
/** From when to when: { from, to } in ms, null for no limit. */
const limitsOf = (period, newest, file) => {
  const own = (x) => (x ? timeOf(x) : null);
  const fixed = period.kind === "EACH" ? period.each[file.path] : period.kind === "OWN" && period;
  if (fixed) return { from: own(fixed.from), to: fixed.to ? own(fixed.to) + 59999 : null };
  const { ms } = PERIODS.find((p) => p.value === period.kind);
  return { from: ms && newest !== null ? newest - ms : null, to: null };
};

/** Reads the chosen period of some files, one page after the other, the oldest file first: [{ file, table }]
 *  onProgress(bytes read, bytes in all). signal stops it between two pages. */
export const readPeriod = async (files, period, { onProgress, signal } = {}) => {
  const list = [...files].sort((a, b) => newestFirst(b, a));
  const ends = [];
  if (period.kind !== "ALL") for (const file of list) ends.push(await lastTime(file, signal));
  const known = ends.filter((t) => t !== null);
  const newest = known.length ? Math.max(...known) : null;
  const plan = [];
  for (const [i, file] of list.entries()) {
    stop(signal);
    const { from, to } = limitsOf(period, newest, file);
    if (from !== null && ends[i] !== null && ends[i] < from) continue; // all of it is older
    const head = await readHead(file.path, signal);
    const start = from === null ? head.end : await placeOf(file.path, head, from, signal);
    const end = to === null ? head.size : Math.min(head.size, (await placeOf(file.path, head, to + 1, signal)) + PAGE);
    if (end > start) plan.push({ file, head, start, end, from, to });
  }
  const all = plan.reduce((a, p) => a + p.end - p.start, 0);
  if (all > MOST) throw new Error("These are too many values for one time. Choose a shorter period or fewer files.");
  let before = 0;
  const done = [];
  for (const { file, head, start, end, from, to } of plan) {
    const texts = [head.text];
    for (let at = start; at < end; ) {
      stop(signal);
      onProgress?.(before + at - start, all);
      const page = await readPage(file.path, { from: at, bytes: PAGE, signal });
      texts.push(page.text);
      at = page.to > at ? page.to : end;
    }
    before += end - start;
    const table = readCsv(texts.join(""));
    const time = timeIndex(table);
    const dated = table.columns[time]?.type === "TIME";
    const rows = dated && (from !== null || to !== null)
      ? table.rows.filter((r) => r[time] === null || ((from === null || r[time] >= from) && (to === null || r[time] <= to)))
      : table.rows;
    done.push({ file, table: { ...table, rows } });
  }
  return done;
};
