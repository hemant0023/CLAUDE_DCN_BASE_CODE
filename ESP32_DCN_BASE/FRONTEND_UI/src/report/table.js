// A table of saved values: reads CSV text, finds out what each column holds, filters, averages and compares.
// A table is { columns: [{ key, name, unit, type, digits, choices? }], rows: [[...]] }.
//   type TIME: ms of the device's own clock. AGE: seconds since a start, from a device without a clock.
//   type NUMBER: a number, or null for an empty cell. CHOICE: few different texts. TEXT: anything else.
const CHOICES_MOST = 12;
const DATE = /^(\d{4})-(\d\d)-(\d\d)[ T](\d\d):(\d\d)(?::(\d\d))?/;
const AGE = /^\+(\d+) s$/;
const NUMBER = /^-?(\d+\.?\d*|\.\d+)(e[+-]?\d+)?$/i;

/* ---------- reading ---------- */
const cells = (text) => {
  const rows = [];
  let row = [];
  let from = 0;
  const comma = text.slice(0, text.indexOf("\n") + 1 || undefined);
  const sign = !comma.includes(",") && comma.includes(";") ? ";" : ",";
  const n = text.length;
  while (from < n) {
    let value;
    let end;
    if (text[from] === '"') {
      value = "";
      let i = from + 1;
      for (;;) {
        const q = text.indexOf('"', i);
        if (q < 0) {
          value += text.slice(i);
          end = n;
          break;
        }
        value += text.slice(i, q);
        if (text[q + 1] !== '"') {
          end = q + 1;
          break;
        }
        value += '"';
        i = q + 2;
      }
      while (end < n && text[end] !== sign && text[end] !== "\n") end++;
    } else {
      end = from;
      while (end < n && text[end] !== sign && text[end] !== "\n") end++;
      value = text.slice(from, end).trim();
    }
    row.push(value);
    if (end >= n || text[end] === "\n") {
      if (row.length > 1 || row[0]) rows.push(row);
      row = [];
    } else if (end === n - 1) row.push("");
    from = end + 1;
  }
  if (row.length) rows.push(row);
  return rows;
};
export const timeOf = (s) => {
  const m = DATE.exec(s);
  return m ? Date.UTC(+m[1], m[2] - 1, +m[3], +m[4], +m[5], +(m[6] || 0)) : null;
};
const decimals = (s) => {
  const dot = s.indexOf(".");
  return dot < 0 || /e/i.test(s) ? 0 : s.length - dot - 1;
};
const typeOf = (list) => {
  const filled = list.filter((s) => s !== "");
  if (!filled.length) return "TEXT";
  if (filled.every((s) => DATE.test(s))) return "TIME";
  if (filled.every((s) => AGE.test(s))) return "AGE";
  if (filled.every((s) => DATE.test(s) || AGE.test(s))) return "TIME"; // the clock was not set all the time, such rows have no date
  if (filled.every((s) => NUMBER.test(s))) return "NUMBER";
  return new Set(filled).size <= CHOICES_MOST ? "CHOICE" : "TEXT";
};
export const OWN_NAMES = { DATE_TIME: "Date and time", STATE: "State", EVENT: "Batch event", ALARM: "Alarm" };

/** Throws an Error with a plain text when it is no table. */
export const readCsv = (text) => {
  const all = cells(text.replace(/^\uFEFF/, "").replaceAll("\r\n", "\n"));
  if (all.length < 1 || all[0].length < 2) throw new Error("This file is no table. The first line must hold the names of the columns.");
  const [head, ...body] = all;
  const used = {};
  const columns = head.map((h, i) => {
    const [, name, unit] = /^(.*?)\s*\[([^\]]*)\]$/.exec(h) || [null, h || `Column ${i + 1}`, ""];
    const list = body.map((r) => r[i] ?? "");
    const type = typeOf(list);
    const key = `${name}|${unit}`.toLowerCase();
    used[key] = (used[key] || 0) + 1;
    const digits = type === "NUMBER" ? Math.min(6, list.reduce((most, s) => Math.max(most, decimals(s)), 0)) : 0;
    return { key: used[key] > 1 ? `${key} ${used[key]}` : key, name: OWN_NAMES[name] || name, unit, type, digits };
  });
  const change = columns.map((c) => {
    if (c.type === "TIME") return timeOf;
    if (c.type === "AGE") return (s) => (s ? +AGE.exec(s)[1] : null);
    if (c.type === "NUMBER") return (s) => (s === "" ? null : +s);
    return (s) => s;
  });
  const table = withChoices({ columns, rows: body.map((r) => change.map((f, i) => f(r[i] ?? ""))) });
  // A slave without alarms has nothing in this column.
  return onlyColumns(table, columns.filter((c, i) => c.name !== OWN_NAMES.ALARM || table.rows.some((r) => r[i])).map((c) => c.key));
};
const withChoices = (t) => ({
  ...t,
  columns: t.columns.map((c, i) => (c.type === "CHOICE" ? { ...c, choices: [...new Set(t.rows.map((r) => r[i]))].filter(Boolean).sort() } : c)),
});

/** Several files of one device as one table. A column that is missing in one of them stays empty there.
 *  Rows without a date stay behind the row before them. */
export const joinTables = (list) => {
  if (list.length === 1) return list[0];
  const columns = [];
  list.forEach((t) => t.columns.forEach((c) => {
    const known = columns.find((x) => x.key === c.key);
    if (!known) columns.push({ ...c });
    else {
      known.digits = Math.max(known.digits, c.digits);
      // An empty column has no type of its own. Two different types can only be shown as text.
      if (known.type !== c.type) known.type = ["TIME", "CHOICE"].find((x) => [known.type, c.type].includes(x)) || [known.type, c.type].find((x) => x !== "TEXT");
    }
  }));
  const rows = list.flatMap((t) => {
    const at = columns.map((c) => t.columns.findIndex((x) => x.key === c.key));
    return t.rows.map((r) => at.map((i, k) => (i < 0 || r[i] === "" || (columns[k].type === "TIME" && t.columns[i].type !== "TIME") ? (["CHOICE", "TEXT"].includes(columns[k].type) ? "" : null) : r[i])));
  });
  const time = columns.findIndex((c) => c.type === "TIME");
  if (time < 0) return withChoices({ columns, rows });
  let last = -Infinity;
  const order = rows.map((row) => ({ row, at: (last = row[time] ?? last) }));
  order.sort((a, b) => (a.at === b.at ? 0 : a.at - b.at));
  return withChoices({ columns, rows: order.map((x) => x.row) });
};

/* ---------- texts ---------- */
const two = (n) => String(n).padStart(2, "0");
export const timeText = (ms, short) => {
  if (ms === null) return "";
  const d = new Date(ms);
  const clock = `${two(d.getUTCHours())}:${two(d.getUTCMinutes())}:${two(d.getUTCSeconds())}`;
  const day = `${two(d.getUTCDate())}/${two(d.getUTCMonth() + 1)}`;
  if (short === "CLOCK") return clock;
  if (short === "START") return `${two(Math.floor(ms / 36e5))}${clock.slice(2)}`;
  if (short === "DAY") return `${day} ${clock.slice(0, 5)}`;
  return `${day}/${d.getUTCFullYear()} ${clock}`;
};
export const numberText = (v, digits = 0) =>
  v === null || v === undefined || !Number.isFinite(v) ? "" : v.toLocaleString("en-IN", { minimumFractionDigits: digits, maximumFractionDigits: digits });
export const cellText = (v, c) => {
  if (v === null || v === undefined) return "";
  if (c.type === "TIME") return timeText(v);
  if (c.type === "AGE") return `${numberText(v)} s after the start`;
  if (c.type === "NUMBER") return numberText(v, c.digits);
  return String(v);
};
export const headText = (c) => (c.unit ? `${c.name} (${c.unit})` : c.name);
/** Without a clock the values are at seconds since the start. */
export const timeIndex = (t) => t.columns.findIndex((c) => c.type === "TIME" || c.type === "AGE");
/** Short labels for a chart, with the day only when there is more than one. */
export const timeLabels = (t, rows = t.rows) => {
  const i = timeIndex(t);
  if (i < 0) return rows.map((_, k) => String(k + 1));
  if (t.columns[i].type === "AGE") return rows.map((r) => `${r[i]} s`);
  const dated = rows.filter((r) => r[i] !== null);
  const days = dated.length > 0 && Math.floor(dated[0][i] / 864e5) !== Math.floor(dated[dated.length - 1][i] / 864e5);
  return rows.map((r) => timeText(r[i], days ? "DAY" : "CLOCK"));
};

/* ---------- filters ---------- */
const filled = (x) => x !== "" && x !== undefined && x !== null;
const inputTime = (s) => (filled(s) ? timeOf(s.length === 10 ? `${s} 00:00` : s) : null);
/** filters: { [key]: { from, to } or { is: [...] } or { has } }. An empty filter lets everything pass. */
export const filterRows = (t, filters) => {
  const tests = t.columns.flatMap((c, i) => {
    const f = filters[c.key];
    if (!f) return [];
    if (["TIME", "NUMBER", "AGE"].includes(c.type)) {
      if (!filled(f.from) && !filled(f.to)) return [];
      const from = c.type === "TIME" ? inputTime(f.from) : filled(f.from) ? +f.from : null;
      let to = c.type === "TIME" ? inputTime(f.to) : filled(f.to) ? +f.to : null;
      if (c.type === "TIME" && to !== null && f.to.length < 19) to += 59999; // "to 14:30" holds the whole minute
      return [(r) => r[i] !== null && (from === null || r[i] >= from) && (to === null || r[i] <= to)];
    }
    if (f.is?.length) return [(r) => f.is.includes(r[i])];
    if (filled(f.has)) return [(r) => String(r[i]).toLowerCase().includes(f.has.trim().toLowerCase())];
    return [];
  });
  return tests.length ? { ...t, rows: t.rows.filter((r) => tests.every((ok) => ok(r))) } : t;
};
export const onlyColumns = (t, keys) => {
  const at = t.columns.flatMap((c, i) => (keys.includes(c.key) ? [i] : []));
  return { columns: at.map((i) => t.columns[i]), rows: t.rows.map((r) => at.map((i) => r[i])) };
};

/** Only on and off, saved as 1 and 0 without a unit: nothing for a graph. An average of it stays that. */
export const isOnOff = (t, i) => {
  const { unit, digits, onOff } = t.columns[i];
  return onOff ?? (!unit && !digits && t.rows.some((r) => r[i] !== null) && t.rows.every((r) => r[i] === null || r[i] === 0 || r[i] === 1));
};

/* ---------- averages ---------- */
export const STEPS = [
  { value: 0, label: "Every row" }, { value: 60, label: "1 minute" }, { value: 300, label: "5 minutes" }, { value: 900, label: "15 minutes" },
  { value: 3600, label: "1 hour" }, { value: 86400, label: "1 day" },
];
/** One row for each piece of time. Numbers become their average, texts the last one. */
export const averageRows = (t, seconds) => {
  const time = timeIndex(t);
  if (!seconds || time < 0) return t;
  const size = t.columns[time].type === "TIME" ? seconds * 1000 : seconds;
  const rows = [];
  let group = [];
  let mark; // null for rows without a date
  const close = () => {
    if (!group.length) return;
    rows.push(t.columns.map((c, i) => {
      if (i === time) return mark === null ? null : mark * size;
      if (c.type !== "NUMBER") return group[group.length - 1][i];
      const list = group.map((r) => r[i]).filter((v) => v !== null);
      return list.length ? list.reduce((a, b) => a + b, 0) / list.length : null;
    }));
  };
  t.rows.forEach((r) => {
    const m = r[time] === null ? null : Math.floor(r[time] / size);
    if (m !== mark) {
      close();
      group = [];
      mark = m;
    }
    group.push(r);
  });
  close();
  return { columns: t.columns.map((c, i) => (c.type === "NUMBER" ? { ...c, digits: Math.max(c.digits, 1), onOff: isOnOff(t, i) } : c)), rows };
};

/* ---------- results ---------- */
/** Smallest, largest, average, first, last and the change of one column of numbers, or null without values. */
export const summary = (t, i) => {
  const time = timeIndex(t);
  let low = null;
  let high = null;
  let sum = 0;
  let count = 0;
  let first = null;
  let last = null;
  t.rows.forEach((r) => {
    const v = r[i];
    if (v === null) return;
    if (!low || v < low.value) low = { value: v, at: r[time] };
    if (!high || v > high.value) high = { value: v, at: r[time] };
    first ??= v;
    last = v;
    sum += v;
    count++;
  });
  return count ? { low, high, average: sum / count, sum, count, first, last, change: last - first } : null;
};
export const MEASURES = [
  { value: "average", label: "Average" }, { value: "low", label: "Smallest" }, { value: "high", label: "Largest" },
  { value: "last", label: "Last value" }, { value: "change", label: "Change from first to last" },
];
export const measureOf = (s, measure) => (!s ? null : measure === "low" || measure === "high" ? s[measure].value : s[measure]);

/** The result of values that stand side by side: who is highest and lowest, and how far they are apart. */
export const compareValues = (values) => {
  const known = values.map((v, i) => ({ v, i })).filter((x) => x.v !== null && x.v !== undefined);
  if (known.length < 2) return null;
  const high = known.reduce((a, b) => (b.v > a.v ? b : a));
  const low = known.reduce((a, b) => (b.v < a.v ? b : a));
  const average = known.reduce((a, b) => a + b.v, 0) / known.length;
  return { high: high.i, low: low.i, same: high.v === low.v, difference: high.v - low.v, percent: average ? ((high.v - low.v) / Math.abs(average)) * 100 : null, average };
};
/** Columns of numbers with the same name and unit in all tables, and the ones that are not in all. */
export const commonColumns = (tables) => {
  const all = new Map();
  tables.forEach((t) => t.columns.forEach((c) => {
    if (c.type !== "NUMBER") return;
    const x = all.get(c.key) || { ...c, tables: 0 };
    all.set(c.key, { ...x, digits: Math.max(x.digits, c.digits), tables: x.tables + 1 });
  }));
  const list = [...all.values()];
  return { common: list.filter((c) => c.tables === tables.length), others: list.filter((c) => c.tables < tables.length) };
};
/** One column of several tables side by side, one row for each piece of time.
 * lay: TIME as it was, CLOCK days over each other by the time of day, START each one from its own first row. */
export const sideBySide = (tables, key, seconds, lay) => {
  const size = seconds * 1000;
  const lines = new Map();
  tables.forEach((t, k) => {
    const i = t.columns.findIndex((c) => c.key === key);
    const time = t.columns.findIndex((c) => c.type === "TIME");
    if (i < 0 || time < 0) return;
    const start = lay === "START" ? t.rows.reduce((a, r) => (r[time] !== null && r[time] < a ? r[time] : a), Infinity) : 0;
    t.rows.forEach((r) => {
      if (r[i] === null || r[time] === null) return;
      const at = Math.floor((lay === "CLOCK" ? r[time] % 864e5 : r[time] - start) / size) * size;
      const line = lines.get(at) || tables.map(() => null);
      const cell = (line[k] ||= { sum: 0, count: 0 });
      cell.sum += r[i];
      cell.count++;
      lines.set(at, line);
    });
  });
  return [...lines.keys()].sort((a, b) => a - b).map((at) => ({ at, values: lines.get(at).map((c) => (c ? c.sum / c.count : null)) }));
};

/* ---------- gaps ---------- */
const GAP = 4; // so many times the usual step without a row: the batch had a pause or the device was off
const middleOf = (list) => [...list].sort((a, b) => a - b)[Math.floor(list.length / 2)] || 0;
/** The usual time between two rows, in the unit of the time column. */
export const usualStep = (t) => {
  const i = timeIndex(t);
  if (i < 0) return 0;
  const steps = t.rows.map((r, k) => (k && r[i] !== null && t.rows[k - 1][i] !== null ? r[i] - t.rows[k - 1][i] : 0)).filter((x) => x > 0);
  return steps.length ? middleOf(steps) : 0;
};
/** Both tables with an empty row in each gap, so a graph has no line there. some: the same rows with fewer columns. */
export const withGaps = (all, some = all) => {
  const i = timeIndex(all);
  const most = GAP * usualStep(all);
  const places = new Set(most ? all.rows.flatMap((r, k) => (k && r[i] !== null && all.rows[k - 1][i] !== null && r[i] - all.rows[k - 1][i] > most ? [k] : [])) : []);
  if (!places.size) return [all, some];
  const fill = (t, time) => ({
    ...t, rows: t.rows.flatMap((r, k) => (places.has(k) ? [t.columns.map((c, n) => (n === time ? (all.rows[k - 1][i] + all.rows[k][i]) / 2 : null)), r] : [r])),
  });
  return [fill(all, i), some === all ? fill(all, i) : fill(some, some.columns.findIndex((c) => c.key === all.columns[i].key))];
};

/* ---------- parts for a pie ---------- */
/** How often each text of a column is there, the smallest ones together. */
export const shares = (t, i, most = 6) => {
  const count = new Map();
  t.rows.forEach((r) => r[i] && count.set(r[i], (count.get(r[i]) || 0) + 1));
  const list = [...count].map(([name, value]) => ({ name, value })).sort((a, b) => b.value - a.value);
  if (list.length <= most) return list;
  return [...list.slice(0, most - 1), { name: "Others", value: list.slice(most - 1).reduce((a, x) => a + x.value, 0) }];
};
/** How often a number is in each fifth of its range. */
export const ranges = (t, i, pieces = 5) => {
  const s = summary(t, i);
  const c = t.columns[i];
  if (!s) return [];
  if (s.low.value === s.high.value) return [{ name: numberText(s.low.value, c.digits), value: s.count }];
  const size = (s.high.value - s.low.value) / pieces;
  const list = Array.from({ length: pieces }, (_, k) => ({
    name: `${numberText(s.low.value + k * size, c.digits)} to ${numberText(s.low.value + (k + 1) * size, c.digits)}`, value: 0,
  }));
  t.rows.forEach((r) => r[i] !== null && list[Math.min(pieces - 1, Math.floor((r[i] - s.low.value) / size))].value++);
  return list;
};
