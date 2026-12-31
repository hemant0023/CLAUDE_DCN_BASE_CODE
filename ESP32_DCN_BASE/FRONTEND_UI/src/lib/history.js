// The last values of all devices, kept in this browser while its pages are open. For the graphs of the home page.
// They come from the same live message as the templates, and each point stands at the time when the slave was read.
// The device keeps the long history on the SD card, see the page Report.
const MOST = 1800;
const GAP_MS = 20000;
const SAME_MS = 300; // the time of one reading differs by this much from message to message
const all = new Map(); // number of the device: { key, at: [], values: { point: [] } }

const NUMBER = /^\s*-?(\d+\.?\d*|\.\d+)(e[+-]?\d+)?\s*$/i;
const texts = new Set(); // "number of the slave.name" of the values that are words, such as ON or a state
/** A number that came as text becomes a number. A value that is a word gets TEXT, also while the slave does not answer. */
export const readValues = (devices) => devices?.map((d) => ({
  ...d,
  POINTS: d.POINTS.map((p) => {
    const key = `${d.NUMBER}.${p.NAME}`;
    const given = typeof p.VALUE === "string";
    const VALUE = given && NUMBER.test(p.VALUE) ? Number(p.VALUE) : given && !p.VALUE.trim() ? null : p.VALUE;
    if (typeof VALUE === "string") texts.add(key);
    else if (typeof VALUE === "number") texts.delete(key);
    return texts.has(key) || VALUE !== p.VALUE ? { ...p, VALUE, TEXT: texts.has(key) } : p;
  }),
}));
/** Only numbers can be drawn: no words and nothing that is only on or off. */
export const canDraw = (p) => !p.BOOL && !p.TEXT;

const isLost = (d) => d.STATE === "LOST" || d.STATE === "OFF";
/** When the values were read, in ms: by the clock of the device, or by this browser when the device has none. null: never. */
export const readTime = (d) => {
  if (d.READ_AT) return d.READ_AT;
  return typeof d.READ_AGO_MS === "number" ? Date.now() - d.READ_AGO_MS : null;
};
export const remember = (devices) => {
  devices.forEach((d) => {
    let h = all.get(d.NUMBER);
    const key = `${d.NAME} ${d.TEMPLATE} ${d.READ_AT ? "CLOCK" : ""}`;
    if (!h || h.key !== key) all.set(d.NUMBER, (h = { key, at: [], values: {} }));
    const last = h.at[h.at.length - 1];
    const push = (time, valueOf) => {
      h.at.push(time);
      d.POINTS.forEach((p) => (h.values[p.NAME] ||= Array(h.at.length - 1).fill(null)).push(valueOf(p)));
    };
    if (isLost(d)) {
      // One empty point ends the line, and the graph shows a gap until the slave answers again.
      if (last && !h.gap) push(last + 1, () => null);
      h.gap = true;
      return;
    }
    const time = readTime(d);
    if (time === null || (last && Math.abs(time - last) < SAME_MS)) return; // the same reading once more is no new point
    if (last && time < last) { // the clock was set back
      h.at = [];
      h.values = {};
    } else if (last && time - last > GAP_MS && !h.gap) push(last + 1, () => null); // nobody looked: a gap and no straight line
    h.gap = false;
    push(time, (p) => (typeof p.VALUE !== "number" ? null : p.VALUE));
    if (h.at.length > MOST) {
      // The older half keeps every second reading: so the graph reaches further back, with less detail there.
      const keep = (_, i) => i > MOST / 2 || i % 2 === 0;
      h.at = h.at.filter(keep);
      Object.keys(h.values).forEach((name) => (h.values[name] = h.values[name].filter(keep)));
    }
  });
};
export const historyOf = (number) => all.get(number) || { at: [], values: {} };
