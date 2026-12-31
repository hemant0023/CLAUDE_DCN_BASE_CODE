// The graphs that come by themselves, and the ones that the person set up.
// A graph is { id, title, x, xColor, y: [{ key, color }], span, each, kind }. Every graph has its own axes and settings.
//   columns: [{ key, name, unit }]
import { SERIES } from "../charts";

export const TIME = "TIME";
export const GRAPHS_MOST = 12;
const DEFAULTS_MOST = 6;
export const KINDS = [{ value: "LINE", label: "Lines" }, { value: "AREA", label: "Filled lines" }, { value: "DOTS", label: "Dots" }];

/** What a unit measures, for the title of a graph with several values. */
const QUANTITIES = [
  [/^k?V$/, "Voltage"], [/^m?A$/, "Current"], [/^[kM]?W$/, "Power"], [/^[kM]?Wh$/, "Energy"], [/^[kM]?VA$/, "Apparent power"], [/^[kM]?VAh$/, "Apparent energy"],
  [/^[kM]?var$/i, "Reactive power"], [/^[kM]?varh$/i, "Reactive energy"], [/^Hz$/, "Frequency"], [/^°[CF]$/, "Temperature"], [/^(bar|mbar|k?Pa|MPa|psi)$/, "Pressure"],
  [/^mm\/s$/, "Vibration speed"], [/^°\/s$/, "Turning speed"], [/^°$/, "Angle"], [/^ppm$|^mg\/L$/i, "Concentration"], [/^rpm$/i, "Speed"],
];
const titleOf = (list, unit) => {
  if (list.length === 1) return list[0].name;
  const known = QUANTITIES.find(([test]) => test.test(unit));
  if (known) return known[1];
  return list.length > 3 ? `${list.slice(0, 2).map((c) => c.name).join(", ")} and ${list.length - 2} more` : list.map((c) => c.name).join(", ");
};
export const newGraph = (columns, title = "") => ({
  id: `G${Date.now().toString(36)}${Math.floor(Math.random() * 1e6).toString(36)}`,
  title, x: TIME, xColor: "var(--mute)", y: columns.slice(0, SERIES.length).map((c, i) => ({ key: c.key, color: SERIES[i] })), span: 0, each: false, kind: "LINE",
});
/** One graph for each unit, so voltages come together and currents come together. first: keys in the order of the template. */
export const defaultGraphs = (columns, first = []) => {
  const place = (c) => (first.includes(c.key) ? first.indexOf(c.key) : first.length + columns.indexOf(c));
  const units = new Map();
  [...columns].sort((a, b) => place(a) - place(b)).forEach((c) => {
    const unit = c.unit || `~${c.key}`; // values without a unit have nothing in common
    units.set(unit, [...(units.get(unit) || []), c]);
  });
  // Values of the template first, then those with a unit.
  const rank = (list) => (first.includes(list[0].key) ? 0 : list[0].unit ? 1 : 2);
  return [...units.values()].sort((a, b) => rank(a) - rank(b)).slice(0, DEFAULTS_MOST)
    .map((list, i) => ({ ...newGraph(list, titleOf(list, list[0].unit)), id: `D${i}` }));
};
/** One value of all slaves in one graph: for each unit that two or more of them have. sources: [{ columns, first: keys in the order of the template }] */
export const sharedGraphs = (sources) => {
  const units = new Map();
  sources.forEach((s) => new Set(s.columns.map((c) => c.unit).filter(Boolean)).forEach((unit) => {
    units.set(unit, [...(units.get(unit) || []), (s.first || []).map((key) => s.columns.find((c) => c.key === key)).find((c) => c?.unit === unit) || s.columns.find((c) => c.unit === unit)]);
  }));
  const several = [...units].filter(([, list]) => list.length > 1).sort((a, b) => b[1].length - a[1].length).slice(0, 4);
  const list = several.map(([unit, l]) => ({ ...newGraph(l, QUANTITIES.find(([test]) => test.test(unit))?.[1] || unit), id: `D${unit}` }));
  return list.length ? list : [{ ...newGraph(sources.flatMap((s) => s.columns.slice(0, 1)), "First value of each slave"), id: "D0" }];
};

/* ---------- what this browser keeps ---------- */
const placeOf = (save) => `dcn-graphs-${save}`;
/** The graphs of the person, or else the ones that come by themselves. Values that are gone are left out. */
export const graphsOf = (save, columns, defaults) => {
  let kept = null;
  try {
    kept = JSON.parse(localStorage.getItem(placeOf(save)));
  } catch {
    // Nothing readable is kept: the ones that come by themselves.
  }
  if (!Array.isArray(kept)) return { own: false, list: defaults };
  const has = (key) => columns.some((c) => c.key === key);
  const list = kept.slice(0, GRAPHS_MOST).map((g) => ({
    ...newGraph([]), ...g, x: has(g.x) ? g.x : TIME, y: (Array.isArray(g.y) ? g.y : []).filter((s) => has(s.key)),
  })).filter((g) => g.y.length);
  return kept.length && !list.length ? { own: false, list: defaults } : { own: true, list };
};
export const keepGraphs = (save, list) => {
  try {
    if (list) localStorage.setItem(placeOf(save), JSON.stringify(list));
    else localStorage.removeItem(placeOf(save));
  } catch {
    // A browser without storage: the choice stays until the page is closed.
  }
};
