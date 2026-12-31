// Finds values of a device by unit and name, so a view works with every maker.
const textOf = (p) => `${p.NAME} ${p.LABEL || ""}`;

export const toolsFor = (d) => {
  const list = d.POINTS || [];
  /** All values whose unit and name fit. Leave one out with null. */
  const all = (unit, name) => list.filter((p) => (!unit || unit.test(p.UNIT || "")) && (!name || name.test(textOf(p))));
  const one = (unit, name) => all(unit, name)[0] || null;
  return { d, list, all, one, has: (unit, name) => !!one(unit, name) };
};
/** The three phases or axes in their order, such as Voltage L1, L2, L3 or Vibration X, Y, Z. */
export const parts = (list, letters) =>
  letters.map((l) => list.find((p) => new RegExp(`(^|[^A-Za-z])[A-Z]?${l}(?![A-Za-z0-9])`, "i").test(p.LABEL || p.NAME)) || null);
export const nameOf = (p) => p.LABEL || p.NAME;
export const isGood = (p) => !!p && typeof p.VALUE === "number";
/** A round number above all values, for the end of a scale. */
export const roundUp = (x) => {
  if (!(x > 0)) return 1;
  const size = 10 ** Math.floor(Math.log10(x));
  return [1, 1.5, 2, 3, 5, 7.5, 10].map((k) => k * size).find((n) => n >= x * 1.02) || 10 * size;
};
/** The average of some values as a value of its own, for a device that does not send it. */
export const averageOf = (list, LABEL) => {
  const good = list.filter(isGood);
  if (!good.length) return null;
  return { NAME: `~${LABEL}`, LABEL, UNIT: good[0].UNIT, DECIMALS: good[0].DECIMALS, VALUE: good.reduce((a, p) => a + p.VALUE, 0) / good.length, STATE: "GOOD" };
};
