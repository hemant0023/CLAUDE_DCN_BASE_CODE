// The words and rules of the logic programs, see main/LOGIC.h. The device checks everything again.
// A program is a template with LOGIC: { CYCLE_MS, TAGS: [...], RUNGS: [{ NOTE, OFF, IN: [group: [branch: [contact]]], OUT: [...] }] }

/** label: for the person. onOff: it is only on or off. value: it has a number. place: it uses a pin or a channel. */
export const KINDS = {
  INPUT: { label: "Digital input (DI)", note: "Field contact on a terminal: push button, limit switch, proximity sensor or auxiliary contact", onOff: true, place: true },
  OUTPUT: { label: "Digital output (DO)", note: "Final control element on a terminal: contactor, relay, solenoid valve or indication lamp", onOff: true, place: true },
  ADC: { label: "Analog input (AI, ADC)", note: "Transmitter signal, 4 to 20 mA or 0 to 10 V, scaled to its engineering unit", value: true, place: true },
  DAC: { label: "Analog output (AO, DAC)", note: "Reference signal for a drive, a control valve or an indicator", value: true, place: true },
  PWM: { label: "Pulse-width output (PWM)", note: "Duty cycle 0 to 100 % for a solid state relay, a fan or a proportional valve", value: true, place: true },
  SLAVE: { label: "Field device value (Modbus)", note: "Value of a slave on RS485, RS232 or Modbus TCP, to read or to write", onOff: true, value: true },
  BIT: { label: "Internal flag (BOOL)", note: "Memory bit, or a command from the web page", onOff: true },
  NUMBER: { label: "Parameter or result (REAL)", note: "Setpoint, limit, tuning parameter or calculated value", value: true },
  TIMER: { label: "Timer (TON, TOF, TP, TONR)", note: "Its contact is the timer output Q, its value is the elapsed time ET", onOff: true, value: true },
  COUNTER: { label: "Counter (CTU, CTD)", note: "Its contact is the counter output Q, its value is the current value CV", onOff: true, value: true },
};
/** sign: inside the symbol of the ladder. */
export const CONTACTS = {
  NO: { label: "Normally open contact (NO)", sign: "", hint: "Passes power while the tag is TRUE" },
  NC: { label: "Normally closed contact (NC)", sign: "/", hint: "Passes power while the tag is FALSE" },
  RISE: { label: "Rising edge contact (P)", sign: "P", hint: "Passes power for one scan when the tag changes to TRUE" },
  FALL: { label: "Falling edge contact (N)", sign: "N", hint: "Passes power for one scan when the tag changes to FALSE" },
  LOST: { label: "Signal failure contact", sign: "?", hint: "Passes power while the tag has no valid value: slave lost or wire broken" },
  EQ: { label: "Equal (EQ)", sign: "=", value: true },
  NE: { label: "Not equal (NE)", sign: "≠", value: true },
  GT: { label: "Greater than (GT)", sign: ">", value: true },
  GE: { label: "Greater than or equal (GE)", sign: "≥", value: true },
  LT: { label: "Less than (LT)", sign: "<", value: true },
  LE: { label: "Less than or equal (LE)", sign: "≤", value: true },
};
const arg = (name, label, more) => ({ name, label, ...more });
const PRESET = [arg("VALUE", "Preset time (PT)", { pin: "PT", unit: "s" })];
/**
 * sign: inside the coil or on the block. args: the parameters, also those of main/LOGIC_PROGRAM.c. pin: its name on the block.
 * box: drawn as a function block. now: the pin that shows the present value. off: what happens while the rung is off.
 */
export const OUTPUTS = {
  COIL: { label: "Output coil", sign: "", hint: "TRUE while the rung has power" },
  NCOIL: { label: "Negated coil (/)", sign: "/", hint: "TRUE while the rung has no power" },
  SET: { label: "Set coil (S)", sign: "S", hint: "Latches the tag TRUE until a reset coil clears it" },
  RESET: { label: "Reset coil (R)", sign: "R", hint: "Clears a flag, an output, a timer, a counter or a totalizer" },
  PCOIL: { label: "Rising edge coil (P)", sign: "P", hint: "TRUE for one scan when the rung gets power" },
  FCOIL: { label: "Falling edge coil (N)", sign: "N", hint: "TRUE for one scan when the rung loses power" },
  TOGGLE: { label: "Toggle coil (T)", sign: "T", hint: "Changes its state each time the rung gets power" },
  SR: { label: "SR latch, set dominant", sign: "SR", box: true, in: "S1", args: [arg("R", "Reset input (R)")], hint: "The rung sets. If set and reset come together, set wins" },
  RS: { label: "RS latch, reset dominant", sign: "RS", box: true, in: "S", args: [arg("R", "Reset input (R1)", { pin: "R1" })], hint: "The rung sets. If set and reset come together, reset wins" },
  TON: { label: "On-delay timer (TON)", sign: "TON", box: true, in: "IN", now: "ET", args: PRESET, hint: "Q becomes TRUE when the rung has had power for the preset time" },
  TOF: { label: "Off-delay timer (TOF)", sign: "TOF", box: true, in: "IN", now: "ET", args: PRESET, hint: "Q stays TRUE for the preset time after the rung lost power" },
  TP: { label: "Pulse timer (TP)", sign: "TP", box: true, in: "IN", now: "ET", args: PRESET, hint: "Q is TRUE for exactly the preset time after a rising edge" },
  TONR: { label: "Retentive on-delay timer (TONR)", sign: "TONR", box: true, in: "IN", now: "ET", args: PRESET, hint: "Accumulates the time with power. A reset coil clears it" },
  CTU: { label: "Up counter (CTU)", sign: "CTU", box: true, in: "CU", now: "CV", args: [arg("VALUE", "Preset value (PV)", { pin: "PV" })], hint: "Counts rising edges of the rung. Q is TRUE from the preset value on" },
  CTD: { label: "Down counter (CTD)", sign: "CTD", box: true, in: "CD", now: "CV", args: [], hint: "Counts the same counter down, for example pieces that leave" },
  MOVE: { label: "Compute and assign (MOVE)", sign: "MOVE", box: true, in: "EN", args: [arg("VALUE", "Expression", { pin: "IN" })], hint: "Writes the result to the tag while the rung has power" },
  SCALE: {
    label: "Linear scaling (SCALE)", sign: "SCALE", box: true, in: "EN", hint: "Converts one range into another, limited to its ends",
    args: [arg("IN", "Input (IN)"), arg("IN_MIN", "Input low"), arg("IN_MAX", "Input high"), arg("OUT_MIN", "Output low"), arg("OUT_MAX", "Output high")],
  },
  HYSTERESIS: {
    label: "Two-point controller (HYSTERESIS)", sign: "HYST", box: true, in: "EN", hint: "On-off control with a dead band. Switch-on above switch-off: cooling or draining. Below: heating or filling",
    args: [arg("IN", "Process value (IN)"), arg("ON_AT", "Switch-on point"), arg("OFF_AT", "Switch-off point")],
  },
  PID: {
    label: "PID controller (PID)", sign: "PID", box: true, in: "EN", hint: "Continuous closed-loop control with anti-windup and bumpless auto-manual changeover",
    args: [
      arg("PV", "Process value (PV)"), arg("SP", "Setpoint (SP)"), arg("KP", "Proportional gain (KP)"), arg("TI", "Integral time (TI)", { unit: "s", optional: "0", hint: "0: no integral action" }), arg("TD", "Derivative time (TD)", { unit: "s", optional: "0", hint: "0: no derivative action" }),
      arg("OUT_MIN", "Output low limit", { optional: "0" }), arg("OUT_MAX", "Output high limit", { optional: "100" }), arg("AUTO", "Auto mode (0: manual)", { optional: "1" }), arg("MAN", "Manual output", { optional: "0" }),
    ],
    yes: { name: "DIRECT", label: "Direct acting: output rises with the process value (cooling)" },
  },
  RAMP: {
    label: "Ramp, rate limiter (RAMP)", sign: "RAMP", box: true, in: "EN", hint: "The tag follows the target with a limited rate, for soft start and soft stop",
    args: [arg("IN", "Target (IN)"), arg("UP", "Rate up, per second", { pin: "UP" }), arg("DOWN", "Rate down, per second")],
  },
  LAG1: { label: "Low-pass filter (LAG1)", sign: "LAG1", box: true, in: "EN", args: [arg("IN", "Input (IN)"), arg("T", "Filter time constant (T)", { unit: "s" })], hint: "First order lag that smooths a noisy measured value" },
  INTEGRAL: {
    label: "Totalizer, hour meter (INTEGRAL)", sign: "TOTAL", box: true, in: "EN", hint: "Integrates a rate over time. IN 1 with time base 3600 counts running hours",
    args: [arg("IN", "Rate (IN)"), arg("PER_S", "Time base of the rate", { unit: "s", hint: "60 for a rate per minute, 3600 per hour" })],
  },
  BLINK: { label: "Flasher (BLINK)", sign: "BLINK", box: true, in: "EN", args: [arg("ON_S", "On time", { unit: "s" }), arg("OFF_S", "Off time", { unit: "s" })], hint: "Pulses the tag while the rung has power" },
};
export const FORMULA_HINT = "Number, tag or expression, such as (TEMP-20)*5";
export const FUNCTIONS = "+ - * / ( ) MIN MAX AVG LIMIT(low,x,high) ABS SQRT POW(x,y) EXP LN MOD(x,y) ROUND TRUNC SIN COS TAN SEL(switch,x if 0,y if 1)";

/** Gates are drawn with contacts, as in every ladder. make: the tags become one group of branches. */
const open_ = (TAG) => ({ TYPE: "NO", TAG });
const closed = (TAG) => ({ TYPE: "NC", TAG });
export const GATES = {
  AND: { label: "AND", hint: "TRUE when all inputs are TRUE: contacts in series", make: (t) => [t.map(open_)] },
  OR: { label: "OR", hint: "TRUE when at least one input is TRUE: contacts in parallel", make: (t) => t.map((x) => [open_(x)]) },
  NOT: { label: "NOT", hint: "TRUE when the input is FALSE: normally closed contact", one: true, make: (t) => [[closed(t[0])]] },
  NAND: { label: "NAND", hint: "FALSE only when all inputs are TRUE", make: (t) => t.map((x) => [closed(x)]) },
  NOR: { label: "NOR", hint: "TRUE only when all inputs are FALSE", make: (t) => [t.map(closed)] },
  XOR: { label: "XOR", hint: "TRUE when exactly one of two inputs is TRUE", two: true, make: ([a, b]) => [[open_(a), closed(b)], [closed(a), open_(b)]] },
  XNOR: { label: "XNOR", hint: "TRUE when both inputs are equal", two: true, make: ([a, b]) => [[open_(a), open_(b)], [closed(a), closed(b)]] },
};
/** Arithmetic blocks. They are stored as MOVE with an expression. */
export const MATH = {
  ADD: { label: "Add (ADD)", sign: "+", join: "+" }, SUB: { label: "Subtract (SUB)", sign: "−", join: "-" }, MUL: { label: "Multiply (MUL)", sign: "×", join: "*" }, DIV: { label: "Divide (DIV)", sign: "÷", join: "/" },
  MIN: { label: "Minimum (MIN)", sign: "MIN", call: "MIN" }, MAX: { label: "Maximum (MAX)", sign: "MAX", call: "MAX" }, AVG: { label: "Average (AVG)", sign: "AVG", call: "AVG" }, MOD: { label: "Modulo (MOD)", sign: "MOD", call: "MOD" },
  POW: { label: "Power (POW)", sign: "xʸ", call: "POW" }, ABS: { label: "Absolute value (ABS)", sign: "|x|", call: "ABS", one: true }, SQRT: { label: "Square root (SQRT)", sign: "√", call: "SQRT", one: true }, ROUND: { label: "Round (ROUND)", sign: "≈", call: "ROUND", one: true },
};
const wrap = (x) => (/^[A-Za-z0-9_.]+$/.test(x) ? x : `(${x})`);
export const mathText = (type, [a, b]) => (MATH[type].join ? `${wrap(a)}${MATH[type].join}${wrap(b)}` : `${MATH[type].call}(${MATH[type].one ? a : `${a},${b}`})`);
/** The arithmetic block of an expression with one step, else null. */
export const mathOf = (value) => {
  const two = /^\s*([A-Za-z_]\w*|\d+\.?\d*)\s*([-+*/])\s*([A-Za-z_]\w*|\d+\.?\d*)\s*$/.exec(value);
  if (two) return { type: { "+": "ADD", "-": "SUB", "*": "MUL", "/": "DIV" }[two[2]], in: [two[1], two[3]] };
  const call = /^\s*([A-Z]+)\(\s*([\w.]+)\s*(?:,\s*([\w.]+)\s*)?\)\s*$/i.exec(value);
  const type = call?.[1].toUpperCase();
  return MATH[type]?.call && !!call[3] === !MATH[type].one ? { type, in: call.slice(2, 4).filter(Boolean) } : null;
};

/** The toolbar: every component in its group. kind: contact, gate, out or math. */
const all = (kind, names) => names.map((type) => ({ kind, type }));
export const PALETTE = [
  { label: "Contacts", items: all("contact", ["NO", "NC", "RISE", "FALL", "LOST"]) },
  { label: "Logic gates", items: all("gate", Object.keys(GATES)) },
  { label: "Compare", items: all("contact", ["EQ", "NE", "GT", "GE", "LT", "LE"]) },
  { label: "Coils and latches", items: all("out", ["COIL", "NCOIL", "SET", "RESET", "PCOIL", "FCOIL", "TOGGLE", "SR", "RS"]) },
  { label: "Timers and counters", items: all("out", ["TON", "TOF", "TP", "TONR", "CTU", "CTD"]) },
  { label: "Math", items: [...all("out", ["MOVE"]), ...all("math", Object.keys(MATH))] },
  { label: "Process control", items: all("out", ["PID", "HYSTERESIS", "SCALE", "RAMP", "LAG1", "INTEGRAL", "BLINK"]) },
];
export const partOf = ({ kind, type }) => ({ contact: CONTACTS, gate: GATES, out: OUTPUTS, math: MATH })[kind][type];

const isSwitch = (t) => t.KIND === "OUTPUT" || t.KIND === "BIT" || (t.KIND === "SLAVE" && t.WRITE);
/** The tags that fit to a contact or an output. */
export const contactFits = (type, t) => (CONTACTS[type].value ? KINDS[t.KIND].value : type === "LOST" || KINDS[t.KIND].onOff);
export const outputFits = (type, t) => {
  if (["COIL", "NCOIL", "SET", "PCOIL", "FCOIL", "TOGGLE", "SR", "RS", "HYSTERESIS", "BLINK"].includes(type)) return isSwitch(t);
  if (type === "RESET") return isSwitch(t) || ["NUMBER", "TIMER", "COUNTER"].includes(t.KIND);
  if (OUTPUTS[type].args === PRESET) return t.KIND === "TIMER";
  if (type === "CTU" || type === "CTD") return t.KIND === "COUNTER";
  if (type === "INTEGRAL") return t.KIND === "NUMBER";
  if (type === "RAMP" || type === "LAG1") return ["PWM", "DAC", "NUMBER"].includes(t.KIND);
  return ["PWM", "DAC", "NUMBER"].includes(t.KIND) || (type === "MOVE" && t.KIND === "COUNTER") || (t.KIND === "SLAVE" && t.WRITE);
};
/** The parameters of a contact or an output. */
export const argsOf = (out, type) => (out ? OUTPUTS[type].args || [] : CONTACTS[type].value ? [arg("VALUE", "Compare with")] : []);

/** Where a tag is: "C5", "GPIO4", "ADC 1", or the slave and its value. */
export const placeText = (t, slaves = []) => {
  if (t.PIN) return t.PIN;
  if (t.CHANNEL) return `${t.KIND} ${t.CHANNEL}`;
  if (t.KIND === "SLAVE") return `${slaves.find((d) => d.NUMBER === t.DEVICE)?.NAME || `Slave ${t.DEVICE}`}: ${t.POINT}`;
  return "";
};
export const valueText = (t, x) => {
  if (!x || x.VALUE === null || x.VALUE === undefined) return "No value";
  if (["INPUT", "OUTPUT", "BIT"].includes(t.KIND)) return x.VALUE ? "TRUE" : "FALSE";
  const digits = t.DECIMALS ?? (t.KIND === "TIMER" ? 1 : Number.isInteger(x.VALUE) ? 0 : 2);
  return `${Number(x.VALUE).toFixed(digits)}${t.UNIT ? ` ${t.UNIT}` : t.KIND === "PWM" ? " %" : t.KIND === "TIMER" ? " s" : ""}`;
};

/** The values of a template. Those of a logic template are its tags. */
export const pointsOf = (template) =>
  template?.POINTS || (template?.LOGIC?.TAGS || []).map((t) => ({ ...t, KIND: undefined, ...(["INPUT", "OUTPUT", "BIT"].includes(t.KIND) && { TYPE: "BOOL" }), WRITE: t.KIND !== "SLAVE" && !!t.WRITE }));

/* ---------- names inside the program ---------- */
const same = (a, b) => String(a).toUpperCase() === String(b).toUpperCase();
const inFormula = (value, name) => typeof value === "string" && value.toUpperCase().split(/[^A-Z0-9_]+/).includes(name.toUpperCase());
const eachItem = (rung, fn) => ({ ...rung, ...(rung.IN && { IN: rung.IN.map((g) => g.map((b) => b.map(fn))) }), OUT: (rung.OUT || []).map(fn) });
/** What the parameters of a contact or an output say. */
const texts = (x) => Object.entries(x).filter(([k]) => k !== "TYPE" && k !== "TAG").map(([, v]) => v);
const items = (rung) => [...(rung.IN || []).flat(2), ...(rung.OUT || [])];

/** The numbers of the rungs that use this tag, and the tags that are interlocked with it. */
export const usesOf = (name, tags, rungs) => ({
  rungs: rungs.map((r, i) => (items(r).some((x) => same(x.TAG, name) || texts(x).some((v) => inFormula(v, name))) ? i + 1 : 0)).filter(Boolean),
  tags: tags.filter((t) => t.INTERLOCK?.some((n) => same(n, name))).map((t) => t.NAME),
});
/** A tag got another name: everything that uses it follows. */
export const renameTag = (from, to, tags, rungs) => {
  const word = new RegExp(`(^|[^A-Za-z0-9_])${from}(?![A-Za-z0-9_])`, "gi");
  const text = (v) => (inFormula(v, from) ? v.replace(word, (_, before) => before + to) : v);
  const item = (x) => Object.fromEntries(Object.entries(x).map(([k, v]) => [k, k === "TYPE" ? v : k === "TAG" ? (same(v, from) ? to : v) : text(v)]));
  return {
    tags: tags.map((t) => (t.INTERLOCK ? { ...t, INTERLOCK: t.INTERLOCK.map((n) => (same(n, from) ? to : n)) } : t)),
    rungs: rungs.map((r) => eachItem(r, item)),
  };
};

/* ---------- changes of a rung ---------- */
/** where: { g, b, c } for a contact, or { o } for an output. item null removes it, and what is empty then goes too. */
export const putItem = (rung, where, item) => {
  if (where.o !== undefined) {
    const OUT = [...(rung.OUT || [])];
    OUT.splice(where.o, 1, ...(item ? [item] : []));
    return { ...rung, OUT };
  }
  const IN = (rung.IN || []).map((g) => g.map((b) => [...b]));
  const { g, b, c } = where;
  if (Array.isArray(item)) return { ...rung, IN: [...IN.slice(0, g), item, ...IN.slice(g)] }; // a gate is a group of its own
  IN[g] ||= [];
  IN[g][b] ||= [];
  IN[g][b].splice(c, 1, ...(item ? [item] : []));
  return { ...rung, IN: IN.map((x) => x.filter((y) => y.length)).filter((x) => x.length) };
};
/** Moves a contact in its branch, or an output in its list. by: -1 or 1. */
export const moveItem = (rung, where, by) => {
  const swap = (list, i) => {
    const out = [...list];
    [out[i], out[i + by]] = [out[i + by], out[i]];
    return out;
  };
  if (where.o !== undefined) return { ...rung, OUT: swap(rung.OUT, where.o) };
  return { ...rung, IN: rung.IN.map((g, i) => (i === where.g ? g.map((b, k) => (k === where.b ? swap(b, where.c) : b)) : g)) };
};

/** Where the power is in a rung. text: from the device, "1:0110": the rung, then each contact in its order. null: not known. */
export const powerOf = (rung, text) => {
  if (!text) return null;
  const bits = text.slice(2);
  let n = 0;
  let on = true;
  const groups = (rung.IN || []).map((group) => {
    const into = on;
    const branches = group.map((branch) => {
      let power = into;
      return branch.map(() => {
        const contact = bits[n++] === "1";
        const before = power;
        power = power && contact;
        return { before, contact, after: power };
      });
    });
    on = branches.some((b) => b[b.length - 1]?.after);
    return { into, branches, out: on };
  });
  return { groups, on: text[0] === "1" };
};

/** "MUST ... (RUNGS, LINE 5)" of the device: which line it means. */
export const lineOf = (error) => {
  const hit = /\((TAGS|RUNGS), LINE (\d+)\)/.exec(error || "");
  return hit && { list: hit[1], line: +hit[2] };
};
export const idFrom = (name, used, most = 15) => {
  const base = name.toUpperCase().replace(/[^A-Z0-9]+/g, "_").replace(/^_|_$/g, "").slice(0, most) || "NEW";
  for (let n = 1; ; n++) {
    const id = n === 1 ? base : `${base.slice(0, most - 1 - String(n).length)}_${n}`;
    if (!used.some((x) => same(x, id))) return id;
  }
};

/* ---------- Structured Text ---------- */
/** The program as Structured Text, for documents and for people who read it better than a ladder. */
export const structuredText = ({ TAGS = [], RUNGS = [] }) => {
  const kindOf = (name) => TAGS.find((t) => same(t.NAME, name))?.KIND;
  const instances = [];
  const signal = (x) => (["TIMER", "COUNTER"].includes(kindOf(x.TAG)) ? `${x.TAG}.Q` : x.TAG);
  const plain = (name) => ({ TIMER: `${name}.ET`, COUNTER: `${name}.CV` })[kindOf(name)] || name;
  const expr = (v) => String(v).replace(/[A-Za-z_]\w*/g, plain);
  const sign = { EQ: "=", NE: "<>", GT: ">", GE: ">=", LT: "<", LE: "<=" };
  const time = (v) => (Number.isFinite(+v) ? `T#${+v}s` : `SECONDS(${expr(v)})`);
  const edge = (type, clk, before) => {
    const name = `${type}_${instances.filter((x) => x.type === type).length + 1}`;
    instances.push({ type, name });
    before.push(`${name}(CLK := ${clk});`);
    return `${name}.Q`;
  };
  const lines = RUNGS.map((r, i) => {
    const before = [];
    const one = (x) => ({ NO: () => signal(x), NC: () => `NOT ${signal(x)}`, RISE: () => edge("R_TRIG", signal(x), before), FALL: () => edge("F_TRIG", signal(x), before), LOST: () => `NOT VALID(${x.TAG})` })[x.TYPE]?.() || `(${plain(x.TAG)} ${sign[x.TYPE]} ${expr(x.VALUE)})`;
    const groups = (r.IN || []).map((g) => {
      const parts = g.map((b) => b.map(one).join(" AND "));
      return parts.length > 1 ? `(${parts.map((p, n) => (g[n].length > 1 ? `(${p})` : p)).join(" OR ")})` : parts[0];
    });
    const all = groups.join(" AND ") || "TRUE";
    const shared = groups.length > 0 && r.OUT?.length > 1; // the rung is solved once, before its outputs change a tag
    if (shared) before.push(`POWER := ${all};`);
    const power = shared ? "POWER" : all;
    const when = (text) => (groups.length ? [`IF ${power} THEN`, `  ${text}`, "END_IF;"] : [text]);
    const body = (r.OUT || []).flatMap((o) => {
      const tag = o.TAG;
      const kind = kindOf(tag);
      if (o.TYPE === "COIL") return [`${tag} := ${power};`];
      if (o.TYPE === "NCOIL") return [`${tag} := NOT (${power});`];
      if (o.TYPE === "PCOIL" || o.TYPE === "FCOIL") return [`${tag} := ${edge(o.TYPE === "PCOIL" ? "R_TRIG" : "F_TRIG", power, before)};`];
      if (o.TYPE === "TOGGLE") return [`IF ${edge("R_TRIG", power, before)} THEN`, `  ${tag} := NOT ${tag};`, "END_IF;"];
      if (o.TYPE === "SET") return when(`${tag} := TRUE;`);
      if (o.TYPE === "RESET") return kind === "TIMER" || kind === "COUNTER" ? [`${tag}(R := ${power});`] : when(`${tag} := ${kind === "NUMBER" ? "0.0" : "FALSE"};`);
      if (OUTPUTS[o.TYPE].args === PRESET) return [`${tag}(IN := ${power}, PT := ${time(o.VALUE)});  (* ${o.TYPE} *)`];
      if (o.TYPE === "CTU") return [`${tag}(CU := ${power}, PV := ${expr(o.VALUE)});`];
      if (o.TYPE === "CTD") return [`${tag}(CD := ${power});`];
      if (o.TYPE === "MOVE") return when(`${tag} := ${expr(o.VALUE)};`);
      const type = OUTPUTS[o.TYPE];
      const set = type.args.filter((a) => o[a.name] !== undefined).map((a) => `${a.pin || a.name} := ${expr(o[a.name])}`);
      if (o.DIRECT) set.push("DIRECT := TRUE");
      return [`${tag} := ${o.TYPE}(${type.in} := ${power}, ${set.join(", ")});`];
    });
    const text = [...before, ...body];
    return [`(* Rung ${i + 1}${r.NOTE ? `: ${r.NOTE}` : ""}${r.OFF ? ", disabled" : ""} *)`, ...(r.OFF ? text.map((x) => `// ${x}`) : text)].join("\n");
  });
  return lines.join("\n\n");
};
