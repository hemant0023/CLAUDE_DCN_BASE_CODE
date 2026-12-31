// The water controller for the pages: its state, the words for it, and the energy meter of each motor.
// The state comes from /water/state, see PUMP_STATE in main/PUMP_CONTROL.c. All levels are in ft.
import { createContext } from "react";
import { slides as energySlides } from "../deviceViews/kinds/EnergyMeter";
import { isGood, toolsFor } from "../deviceViews/tools";

/** { w, reload, meters }: the page asks the device once and gives it to every part. w: null while nothing is known. */
export const WaterContext = createContext({ w: null, meters: [] });

export const known = (x) => typeof x === "number";
/** The water level: measured, or else the highest wet float sensor. Then the water is at least there. */
export const levelOf = (w) => {
  if (known(w.LEVEL)) return { value: w.LEVEL, measured: true };
  return { value: Math.max(0, ...w.SENSORS.filter((s) => s.WET).map((s) => s.LEVEL)), measured: false };
};
export const percentOf = (w, level) => (w.MAX_LEVEL > 0 ? Math.min(100, Math.max(0, (level / w.MAX_LEVEL) * 100)) : 0);

export const MODE = {
  AUTO: ["good", "Auto"], MANUAL: ["warn", "Manual"], MANUAL_HW: ["warn", "Manual, by hard wiring"], REMOTE: ["warn", "Remote"], OFF: ["off", "Off"], FAULT: ["bad", "Fault"], UNKNOWN: ["off", "Not known yet"],
};
/** The selector from the page: what each choice does, in the words of the question before it. */
export const CHOICES = {
  SELECTOR: ["Panel", "The selector at the panel counts again. Motors can start or stop at once."],
  AUTO: ["Auto", "The water level starts and stops the motors. They can start at once."],
  MANUAL: ["Manual", "The switches at the panel start the motors, and START and STOP on this page. Running motors stop first. The water level does not stop a motor."],
  REMOTE: ["Remote", "Only START and STOP on this page count. Running motors stop first. A motor stops by itself when the water is low, and after the time in the settings."],
  OFF: ["Off", "All motors stop and stay off."],
};
/** Why the selector cannot be set from the page now. Empty: it can. */
export const noChoice = (w) => {
  if (!w.REMOTE_ENABLED) return "Changing it from the page is not allowed in the settings.";
  if (w.PANEL === "UNKNOWN") return "The selector at the panel is not known or has a fault.";
  if (w.HARDWIRED_MANUAL && w.PANEL === "MANUAL") return "At Manual the switches at the panel are wired to the motors.";
  return "";
};
/** With the panel at Off there is no Auto and no Manual, only the page. */
export const refused = (w, id) => (id === "SELECTOR" ? false : !!noChoice(w) || (w.PANEL === "OFF" && (id === "AUTO" || id === "MANUAL")));
export const SAFETY = { CLOSED: ["good", "Closed"], OPEN: ["bad", "Open"], "NOT CONNECTED": ["bad", "Not connected"] };
export const SOURCE = { FLOAT_ONLY: "Float sensors", ULTRASONIC_ONLY: "Measured level", COMBINED: "Float sensors and measured level" };

/** What to look at for each ERROR number of docs/WATER.md. */
export const HELP = {
  1: "The input and output module does not answer. All motors are off until the restart. Check its cable, its supply and its address.",
  2: "The selector gives MANUAL and AUTO at the same time. Check the selector and its wires.",
  3: "The safety chain is open or not connected. No motor can run.",
  4: "The controller waits until its inputs are stable.",
  5: "A higher float sensor is wet while a lower one is dry. Check the float sensors and their wires.",
  6: "The float sensors and the measured level do not agree. Check both.",
  7: "The water is at the critical level.",
  8: "The water is at the high level.",
  9: "There is no valid measured level. Check the level sensor.",
  10: "The water is low.",
};
/** Can any motor run now? Why not, in the order in which it has to be repaired. */
export const lockOf = (w) => {
  if (w.SAFETY !== "CLOSED") return w.SAFETY === "OPEN" ? "Safety chain open" : "Safety chain not connected";
  if (!w.MOTORS_ENABLED) return "Not released";
  return "";
};
/** [kind of badge, words] of a motor. */
export const motorState = (w, m) => {
  if (m.ON) return ["good", "Running"];
  if (lockOf(w)) return ["off", "Locked"];
  if (m.WAIT_S > 0) return ["wait", `Starts in ${m.WAIT_S} s`];
  return ["off", "Stopped"];
};
export const runText = (s) => {
  if (s < 60) return `${Math.floor(s)} s`;
  const min = Math.floor(s / 60);
  return min < 60 ? `${min} min` : `${Math.floor(min / 60).toLocaleString("en-IN")} h ${min % 60} min`;
};

/** The energy meters that belong to the water controller: those chosen for its motors, or else all that work now. */
export const metersOf = (w, devices) => {
  if (!w?.RUNNING) return [];
  const all = (devices || []).filter((d) => d.CATEGORY === "ENERGY_METER");
  const chosen = all.filter((d) => w.MOTORS.some((m) => m.METER === d.NUMBER));
  return chosen.length ? chosen : all;
};
/** One meter measures several motors: its values belong to all of them together, not to one. */
export const isShared = (w, number) => w.MOTORS.filter((m) => m.METER === number).length > 1;
/** Power and current of a meter, found in the same way as in its own template. */
export const loadOf = (d) => {
  const [first] = energySlides(toolsFor(d));
  const power = first.graph[0];
  const current = first.points[2];
  return { power: isGood(power) && /W$/.test(power.UNIT) ? power : null, current: isGood(current) ? current : null };
};
/** The motors that a meter measures, such as "Motor 1 and motor 2". */
export const motorsOf = (w, meter) => {
  const list = (w?.MOTORS || []).filter((m) => m.METER === meter.NUMBER).map((m) => `motor ${m.NUMBER}`);
  if (!list.length) return "";
  const text = list.length > 1 ? `${list.slice(0, -1).join(", ")} and ${list[list.length - 1]}` : list[0];
  return text[0].toUpperCase() + text.slice(1);
};
