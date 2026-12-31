// What a file shows on the screen and on paper: charts, pies, results and tables made from its own columns.
import { SERIES, thin } from "../charts";
import { drawn } from "../components/DynamicGraph";
import { costText, kwh } from "../lib/energy";
import { sentence } from "../lib/labels";
import { PDF_COLUMNS_MAX } from "./reportPdf";
import { OWN_NAMES, cellText, headText, isOnOff, numberText, ranges, shares, summary, timeIndex, timeLabels, withGaps } from "./table";

const LINES_IN_CHART = 6;
export const showCell = (v, c) => (c.type === "CHOICE" ? sentence(v) : cellText(v, c));
export const isNumber = (c) => c.type === "NUMBER";
/** Only numbers can be drawn: no words and nothing that is only on or off. */
const canDraw = (t, i) => isNumber(t.columns[i]) && !isOnOff(t, i);

/** One chart for each unit, because two units never share a scale. A long list goes on in the next chart. */
const chartGroups = (t) => {
  const byUnit = new Map();
  t.columns.forEach((c, i) => canDraw(t, i) && byUnit.set(c.unit, [...(byUnit.get(c.unit) || []), i]));
  return [...byUnit].flatMap(([unit, list]) =>
    Array.from({ length: Math.ceil(list.length / LINES_IN_CHART) }, (_, k) => {
      const at = list.slice(k * LINES_IN_CHART, (k + 1) * LINES_IN_CHART);
      const names = at.map((i) => t.columns[i].name);
      return { unit, at, title: `${names.length > 3 ? `${names.slice(0, 3).join(", ")} and ${names.length - 3} more` : names.join(", ")}${unit ? ` in ${unit}` : ""}` };
    }));
};
const seriesOf = (t, at) => at.map((i) => ({ name: t.columns[i].name, values: t.rows.map((r) => r[i]) }));

/** Everything that can be a pie: how often a text is there, the ranges of a number, or the parts of values with the same unit. */
export const pieChoices = (t) => {
  const same = new Map();
  t.columns.forEach((c, i) => isNumber(c) && c.unit && same.set(c.unit, [...(same.get(c.unit) || []), i]));
  return [
    ...t.columns.flatMap((c, i) => (c.type === "CHOICE" ? [{ value: `S${i}`, label: `${c.name}: how often`, total: "Rows", make: () => shares(t, i).map((x) => ({ ...x, name: sentence(x.name) })) }] : [])),
    ...[...same].filter(([, list]) => list.length > 1 && list.length <= 8).map(([unit, list]) => ({
      value: `U${unit}`, label: `Averages in ${unit}, as parts of their sum`, total: unit,
      make: () => list.map((i) => ({ name: t.columns[i].name, value: Math.max(0, summary(t, i)?.average || 0) })),
    })),
    ...t.columns.flatMap((c, i) => (isNumber(c) ? [{ value: `N${i}`, label: `${headText(c)}: how often in which range`, total: "Rows", make: () => ranges(t, i) }] : [])),
  ];
};

/* ---------- energy of a file ---------- */
const NO_COUNTER = /export|demand|_OUT\b|_MAX\b/i;
/** What the counter of an energy meter says: { name, start, end, used, again } in kWh, or null. A counter that began again is counted on. */
export const energyOf = (t) => {
  const list = t.columns.flatMap((c, i) => (isNumber(c) && /^kWh$/i.test(c.unit) && !NO_COUNTER.test(c.name) ? [i] : []));
  const i = list.find((k) => !/import|_IN\b/i.test(t.columns[k].name)) ?? list[0];
  if (i === undefined) return null;
  const values = t.rows.map((r) => r[i]).filter((v) => v !== null);
  if (!values.length) return null;
  const event = t.columns.findIndex((c) => c.name === OWN_NAMES.EVENT);
  let used = 0;
  let again = false;
  let before = null;
  let start = false; // the batch was started again, what the meter counted in between does not belong to it
  t.rows.forEach((r) => {
    start ||= event >= 0 && r[event] === "START";
    if (r[i] === null) return;
    const step = before === null || start ? 0 : r[i] - before;
    if (step < -0.1) again = true;
    else used += step;
    before = r[i];
    start = false;
  });
  return { name: t.columns[i].name, start: values[0], end: values[values.length - 1], used, again };
};
/** The same as lines of facts. energy: { PRICE, CURRENCY } or nothing. */
export const energyFacts = (t, energy) => {
  const e = energyOf(t);
  if (!e) return [];
  const cost = costText(e.used, energy);
  return [["Energy at the start", kwh(e.start)], ["Energy at the end", kwh(e.end)], [e.again ? "Energy used, the counter began again" : "Energy used", kwh(e.used)], ...(cost ? [["Cost", cost]] : [])];
};

export const RESULT_HEAD = ["Value", "Smallest", "At", "Largest", "At", "Average", "First", "Last", "Change"];
export const resultRows = (t) => {
  const time = timeIndex(t);
  const when = (at) => (time < 0 ? "" : cellText(at, t.columns[time]));
  return t.columns.flatMap((c, i) => {
    const s = isNumber(c) && summary(t, i);
    if (!s) return [];
    const say = (v, more = 0) => numberText(v, c.digits + more);
    return [[headText(c), say(s.low.value), when(s.low.at), say(s.high.value), when(s.high.at), say(s.average, 1), say(s.first), say(s.last), say(s.change)]];
  });
};

/** Writes the time below the graph: the clock of the device, or the time since a start. */
export const graphTime = (table) => {
  const clock = table.columns[timeIndex(table)];
  if (!clock) return (ms) => `Row ${ms / 1000 + 1}`;
  if (clock.type === "AGE") return (ms) => cellText(ms / 1000, clock);
  return (ms, span) => {
    const text = new Date(ms).toISOString();
    const day = `${text.slice(8, 10)}/${text.slice(5, 7)}`;
    if (span === undefined) return `${day} ${text.slice(11, 19)}`;
    return span > 259200000 ? day : span > 86400000 ? `${day} ${text.slice(11, 16)}` : text.slice(11, span < 600000 ? 19 : 16);
  };
};

/** The numbers of a table for the graphs. t: the same rows with only the columns that are shown. */
export const graphData = (all, some = all) => {
  const [table, t] = withGaps(all, some);
  const time = timeIndex(table);
  const scale = table.columns[time]?.type === "AGE" ? 1000 : 1; // an age is in seconds
  return {
    at: table.rows.map((r, i) => (time < 0 ? i * 1000 : r[time] === null ? null : r[time] * scale)),
    columns: t.columns.flatMap((c, i) => (canDraw(t, i) ? [{ key: c.key, name: c.name, unit: c.unit, digits: c.digits, values: t.rows.map((r) => r[i]) }] : [])),
  };
};

/* ---------- the same for a PDF ---------- */
/** One graph for each unit. table: with all columns, for the time. */
export const unitCharts = (all, some = all, before = "") => {
  const [table, t] = withGaps(all, some);
  const labels = timeLabels(table);
  return chartGroups(t).map((g) => ({ chart: { title: before + g.title, ...thin(labels, seriesOf(t, g.at), 700) } }));
};
/** The colour of a series on white paper. */
const onPaper = (color) => (color.startsWith("#") ? color : { slot: SERIES.indexOf(color) });
/** The graphs as the person set them up. Two units never share a scale on paper, so such a graph becomes two. */
export const ownCharts = (choices, data, xText) => choices.flatMap((g) => {
  const { x, series, over } = drawn(g, data, 700);
  const sets = new Map();
  series.forEach((s, i) => {
    const set = g.each ? i : s.unit || "";
    sets.set(set, [...(sets.get(set) || []), s]);
  });
  const real = x.filter((v) => v !== null);
  const span = real.length ? Math.max(...real) - Math.min(...real) : 0;
  return [...sets.values()].map((list) => ({
    chart: {
      title: `${sets.size > 1 ? `${g.title || "Graph"}: ${list.map((s) => s.name).join(", ")}` : g.title || list.map((s) => s.name).join(", ")}${list[0].unit ? ` in ${list[0].unit}` : ""}`,
      labels: over ? [] : x.map((v) => (v === null ? "" : xText(v, span))),
      ...(over ? { xs: x, xName: headText(over) } : {}),
      dots: g.kind === "DOTS",
      series: list.map((s) => ({ name: s.name, colour: onPaper(s.color), values: s.values })),
    },
  }));
});
export const resultPart = (t, title = "Results") => {
  const rows = resultRows(t);
  return rows.length ? [{ table: { title, head: RESULT_HEAD, rows, right: [1, 3, 5, 6, 7, 8] } }] : [];
};
/** The table with these columns. More columns than one table can have go on in the next one, which begins with the time again. */
export const tablePart = (t, keys, title = "Values") => {
  const time = timeIndex(t);
  const all = t.columns.flatMap((c, i) => (!keys || keys.includes(c.key) ? [i] : []));
  const first = all.includes(time) ? [time] : [];
  const rest = all.filter((i) => !first.includes(i));
  const room = PDF_COLUMNS_MAX - first.length;
  const pieces = Math.max(1, Math.ceil(rest.length / room));
  return Array.from({ length: pieces }, (_, k) => {
    const at = pieces === 1 ? all : [...first, ...rest.slice(k * room, (k + 1) * room)];
    const columns = at.map((i) => t.columns[i]);
    return { table: {
      title: pieces > 1 ? `${title}, part ${k + 1} of ${pieces}` : title, head: columns.map(headText),
      right: columns.flatMap((c, i) => (isNumber(c) ? [i] : [])), rows: t.rows.map((r) => at.map((i) => showCell(r[i], t.columns[i]))),
    } };
  });
};
