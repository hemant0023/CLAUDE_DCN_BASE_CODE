// The alarms of a slave in the pages: names of the states, the colour of each state, and which alarm is the most important one.
export const ALARM_TEXT = { NORMAL: "Normal", LOW: "Low", HIGH: "High", NO_VALUE: "No value" };
export const ALARM_COLORS = { COLOR_HIGH: "#D93025", COLOR_NORMAL: "#188038", COLOR_LOW: "#FBC02D" };
export const isActive = (a) => a.STATE === "LOW" || a.STATE === "HIGH";
/** The colour that the person chose for the present state. Without a value there is none. */
export const alarmColor = (a) => a[`COLOR_${a.STATE}`] || "";
/** High goes before low, and a new alarm before an acknowledged one. */
const weight = (a) => (a.STATE === "HIGH" ? 4 : a.STATE === "LOW" ? 2 : a.STATE === "NORMAL" ? 1 : 0) + (isActive(a) && !a.SILENT ? 4 : 0);
export const worstAlarm = (list = []) => [...list].sort((a, b) => weight(b) - weight(a))[0];
/** Style of the border of a slave: the colour of its worst alarm, as a shade around it. */
export const alarmBorder = (list) => {
  const a = worstAlarm(list);
  const color = a && alarmColor(a);
  if (!color) return undefined;
  return { "--alarm": color, borderColor: color, boxShadow: isActive(a) ? `0 0 0 3px ${color}, 0 0 26px 4px ${color}` : `0 0 0 1px ${color}, 0 0 14px ${color}66` };
};
