// The choices of the step by step setup. They are JSON files in the device (SERVER/SETUP), one for each type of operation, and are never written here.
import { FiActivity, FiBell, FiCpu, FiSliders, FiThermometer, FiZap } from "react-icons/fi";
import { MdOutlineWaterDrop } from "react-icons/md";
import { sentence } from "./labels";

const ICONS = { ENERGY_METER: FiZap, PID_CONTROLLER: FiThermometer, SENSORS: FiActivity, MODBUS: FiCpu, CUSTOM_CONTROLLER: FiSliders, WATER_CONTROLLER: MdOutlineWaterDrop, SIREN_SYSTEM: FiBell };
export const typeIcon = (id) => ICONS[id] || FiCpu;

/** Can slaves of these two types work at the same time? Energy meters, PID controllers, sensors and Modbus slaves do,
 *  and they also work beside the water controller (WITH_OTHERS). Every other custom system works alone. */
export const workTogether = (types, a, b) => {
  const [x, y] = [a, b].map((id) => types.find((t) => t.ID === id));
  return !a || !b || a === b || (!!x?.TOGETHER && !!(y?.TOGETHER || y?.WITH_OTHERS)) || (!!x?.WITH_OTHERS && !!y?.TOGETHER);
};
/** Does the type of the device have to change for a slave of this type? The joint types also work while the water controller is the type, not the other way round. */
export const needsChange = (types, now, id) => {
  const has = (key) => (t) => !!types.find((x) => x.ID === t)?.[key];
  return id !== now && !(has("TOGETHER")(id) && (has("TOGETHER")(now) || has("WITH_OTHERS")(now)));
};
/** What this device works as, for a title. about: the answer of /about */
const KIND_TEXT = { ENERGY_METER: "Energy meters", PID_CONTROLLER: "PID controllers", SENSOR: "Sensors", INPUT_OUTPUT: "Inputs and outputs", OTHER: "Modbus slaves" };
export const systemName = (about) => {
  if (!about?.TOGETHER) return about?.OPERATION_LABEL || "";
  const list = (about.OPERATIONS || []).map((k) => KIND_TEXT[k] || sentence(k));
  if (about.OPERATION === "WATER_CONTROLLER" && !about.OPERATIONS?.includes("WATER_CONTROLLER")) list.unshift(about.OPERATION_LABEL);
  return list.length < 2 ? list[0] || about.OPERATION_LABEL : `${list.slice(0, -1).join(", ")} and ${list[list.length - 1]}`;
};

/** The types of the first choice. Those with a GROUP come under the type of that name. */
export const topTypes = (types) => types.filter((t) => !types.some((g) => g.ID === t.GROUP));
export const topOf = (types, id) => {
  const group = types.find((t) => t.ID === id)?.GROUP;
  return types.some((t) => t.ID === group) ? group : id;
};
/** A group and all that is under it. Empty when the type is no group. */
export const groupOf = (types, id) => (types.some((t) => t.GROUP === id) ? types.filter((t) => t.ID === id || t.GROUP === id) : []);

/**
 * Walks through the steps with the choices that are made. An option can have steps of its own, they come right after it.
 * picks: { "PROTOCOL": "RTU", "COMPANY": "SELEC", "COMPANY/SELEC/MAKE": "EM2M" }
 * Answers the steps to show, the next open one included, and what all chosen options together give.
 */
export const walkSteps = (steps, picks) => {
  const out = { shown: [], done: true, TEMPLATE: "", SET: {}, DEFAULT: null };
  const walk = (list, path) => {
    for (const step of list || []) {
      const key = path + step.ID;
      const options = step.OPTIONS || [];
      const chosen = options.find((o) => o.ID === picks[key]) || (options.length === 1 ? options[0] : undefined);
      out.shown.push({ key, step, chosen });
      if (!chosen) return false;
      out.TEMPLATE = chosen.TEMPLATE || out.TEMPLATE;
      out.DEFAULT = chosen.DEFAULT || out.DEFAULT;
      Object.assign(out.SET, chosen.SET);
      if (!walk(chosen.STEPS, `${key}/${chosen.ID}/`)) return false;
    }
    return true;
  };
  out.done = walk(steps, "");
  return out;
};
