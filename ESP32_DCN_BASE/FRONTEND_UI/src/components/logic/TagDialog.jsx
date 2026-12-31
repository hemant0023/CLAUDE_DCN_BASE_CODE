// One tag of a logic program: its name, what it is, and the pin, channel or slave value behind it.
import { useMemo, useState } from "react";
import { Btn, Check, Dialog, Note } from "../../ui";
import { FormProblem, SchemaFields, useSchemaForm } from "../../ui/schemaForm";
import { useResource } from "../../lib/api";
import { KINDS, pointsOf } from "../../lib/logic";
import { fromForm, toForm } from "../../lib/schema";

const PULLS = [{ value: "NONE", label: "None" }, { value: "UP", label: "Up to 3.3 V" }, { value: "DOWN", label: "Down to 0 V" }];
const number = (NAME, LABEL, more) => ({ NAME, LABEL, TYPE: "NUMBER", ...more });
const yes = (NAME, LABEL, more) => ({ NAME, LABEL, TYPE: "BOOL", ...more });
const FIELDS = [
  { NAME: "NAME", LABEL: "Tag", TYPE: "TEXT", MAX_LENGTH: 15, REQUIRED: true, HINT: "Letters, digits and _, such as PUMP_1" },
  { NAME: "KIND", LABEL: "Kind", TYPE: "CHOICE", OPTIONS: Object.entries(KINDS).map(([value, k]) => ({ value, label: k.label })), DEFAULT: "INPUT" },
  { NAME: "LABEL", LABEL: "Description", TYPE: "TEXT", MAX_LENGTH: 31, DEFAULT: "" },
  { NAME: "PLACE", LABEL: "Connected to", TYPE: "CHOICE", REQUIRED: true },
  { NAME: "DEVICE", LABEL: "Slave", TYPE: "CHOICE", REQUIRED: true },
  { NAME: "POINT", LABEL: "Its value", TYPE: "CHOICE", REQUIRED: true },
  yes("INVERT_IN", "TRUE while the field contact is closed (NO contact)", { DEFAULT: true, HINT: "Clear it for NC contacts, such as stop, trip or dry run: TRUE while open, so a broken wire trips the machine (fail-safe)" }),
  yes("INVERT_OUT", "Active low output", { HINT: "For relay modules that energise with 0 V" }),
  { NAME: "PULL", LABEL: "Internal pull resistor", TYPE: "CHOICE", OPTIONS: PULLS, DEFAULT: "UP" },
  number("FREQUENCY", "Frequency", { MIN: 5, MAX: 40000, DECIMALS: 0, DEFAULT: 1000, UNIT: "Hz" }),
  number("MV_FROM", "Signal low", { DEFAULT: 0, UNIT: "mV", HINT: "4 mA on 150 ohm is 600 mV" }),
  number("MV_TO", "Signal high", { DEFAULT: 3000, UNIT: "mV", HINT: "20 mA on 150 ohm is 3000 mV" }),
  number("FROM", "Range low", { DEFAULT: 0 }),
  number("TO", "Range high", { DEFAULT: 100 }),
  { NAME: "UNIT", LABEL: "Engineering unit", TYPE: "TEXT", MAX_LENGTH: 9, DEFAULT: "" },
  number("DECIMALS", "Decimals", { MIN: 0, MAX: 6, DECIMALS: 0, DEFAULT: 0 }),
  yes("SAFE_ON", "Fail-safe state: energised", { HINT: "State while the program is stopped, for example a cooling fan. Without a tick it is de-energised" }),
  number("SAFE", "Fail-safe value", { DEFAULT: 0 }),
  yes("WRITE_SLAVE", "The program writes this value"),
  number("EVERY_S", "Minimum write interval", { MIN: 1, MAX: 3600, DECIMALS: 0, DEFAULT: 1, UNIT: "s" }),
  yes("START_ON", "Initial state TRUE"),
  number("START", "Initial value", { DEFAULT: 0 }),
  number("MIN", "Low limit", { OPTIONAL: true }),
  number("MAX", "High limit", { OPTIONAL: true }),
  yes("WRITE", "Operator can change it (web page)"),
  yes("PULSE", "Momentary push button"),
  yes("KEEP", "Retentive (RETAIN)"),
];
const RANGE = ["UNIT", "DECIMALS"];
const SHOWN = {
  INPUT: ["PLACE", "INVERT_IN", "PULL"],
  OUTPUT: ["PLACE", "INVERT_OUT", "SAFE_ON"],
  PWM: ["PLACE", "FREQUENCY", "INVERT_OUT", "SAFE", ...RANGE],
  ADC: ["PLACE", "MV_FROM", "MV_TO", "FROM", "TO", ...RANGE],
  DAC: ["PLACE", "MV_FROM", "MV_TO", "FROM", "TO", "SAFE", ...RANGE],
  SLAVE: ["DEVICE", "POINT", "WRITE_SLAVE", "EVERY_S", ...RANGE],
  BIT: ["WRITE", "PULSE", "START_ON", "KEEP"],
  NUMBER: ["START", "MIN", "MAX", "WRITE", "KEEP", ...RANGE],
  TIMER: [],
  COUNTER: ["KEEP"],
};
const shownOf = (v) => [
  "NAME", "KIND", "LABEL",
  ...SHOWN[v.KIND].filter((n) => (n !== "PULL" || /^GPIO/.test(v.PLACE)) && (n !== "EVERY_S" || v.WRITE_SLAVE) && !(v.PULSE && ["START_ON", "KEEP"].includes(n)) && (n !== "PULSE" || v.WRITE)),
];
// The form has some names of its own, because one name of the device has another meaning in another kind.
const toEdit = (t) => ({
  ...t, PLACE: t.PIN || (t.CHANNEL ? `CH${t.CHANNEL}` : ""), INVERT_IN: t.KIND === "INPUT" ? !!t.INVERT : true, INVERT_OUT: t.KIND === "INPUT" ? false : !!t.INVERT,
  SAFE_ON: !!t.SAFE, START_ON: !!t.START, WRITE_SLAVE: t.KIND === "SLAVE" && !!t.WRITE, PULL: t.PULL || (t.NAME ? "NONE" : "UP"),
  MV_TO: t.MV_TO ?? (t.KIND === "DAC" ? 2048 : 3000),
});
const toTag = ({ PLACE, INVERT_IN, INVERT_OUT, SAFE_ON, START_ON, WRITE_SLAVE, ...t }) => {
  const channel = /^CH(\d+)$/.exec(PLACE || "");
  const out = {
    ...t, ...(PLACE && (channel ? { CHANNEL: +channel[1] } : { PIN: PLACE })),
    ...((t.KIND === "INPUT" ? INVERT_IN : INVERT_OUT) && { INVERT: true }), ...(SAFE_ON && { SAFE: 1 }), ...(START_ON && { START: 1 }), ...(WRITE_SLAVE && { WRITE: true }),
  };
  // What is empty or off is the same as not there.
  return Object.fromEntries(Object.entries(out).filter(([k, v]) => v !== "" && v !== false && !(k === "PULL" && v === "NONE") && !(k === "DECIMALS" && v === 0)));
};

const placesFor = (kind, hardware, mine, others) => {
  const own = (p) => others.find((t) => t.PIN === p)?.NAME;
  const line = (value, text, used, note) => ({
    value, label: `${text}${used ? `, used: ${String(used).toLowerCase()}` : note ? `, ${note}` : ""}`, disabled: !!used && value !== mine,
  });
  const pins = hardware.PINS.filter((p) =>
    kind === "INPUT" ? true : kind === "OUTPUT" ? p.OUTPUT : p.PIN.startsWith("GPIO") && (kind === "PWM" ? p.OUTPUT : kind === "ADC" && p.ADC)
  ).map((p) => line(p.PIN, p.PIN, own(p.PIN) ? `tag ${own(p.PIN)}` : p.USED, p.NOTE));
  const list = kind === "ADC" ? hardware.ANALOG_INPUTS : kind === "DAC" ? hardware.ANALOG_OUTPUTS : [];
  const channels = list.map((c) => {
    const tag = others.find((t) => t.KIND === kind && t.CHANNEL === c.CHANNEL)?.NAME;
    return line(`CH${c.CHANNEL}`, `${c.CHIP}, channel ${c.CHANNEL}`, tag ? `tag ${tag}` : c.USED, c.THERE ? "" : "chip does not answer now");
  });
  return [...channels, ...(kind === "DAC" ? [] : pins)];
};

/** tag: what is there, or {} for a new one. others: the other tags of the program. ownPins: those of the stored program, they count as free. */
export default function TagDialog({ tag, others, hardware, devices, ownPins, save, onClose }) {
  const start = useMemo(() => toEdit(tag), [tag]);
  const form = useSchemaForm(FIELDS, toForm(FIELDS, start));
  const [lock, setLock] = useState(tag.INTERLOCK || []);
  const [refused, setRefused] = useState("");
  const v = form.value;
  const kind = KINDS[v.KIND];
  const device = devices.find((d) => d.NUMBER === +v.DEVICE);
  const template = useResource(v.KIND === "SLAVE" && device ? `/templates/${device.TEMPLATE}` : null);
  // The pins of the stored program are marked as used, but they are its own.
  const free = useMemo(() => ({ ...hardware, PINS: hardware.PINS.map((p) => (ownPins.includes(p.PIN) ? { ...p, USED: "" } : p)),
    ANALOG_INPUTS: hardware.ANALOG_INPUTS.map((c) => (ownPins.includes(`ADC${c.CHANNEL}`) ? { ...c, USED: "" } : c)), ANALOG_OUTPUTS: hardware.ANALOG_OUTPUTS.map((c) => (ownPins.includes(`DAC${c.CHANNEL}`) ? { ...c, USED: "" } : c)) }), [hardware, ownPins]);
  const options = {
    PLACE: kind.place ? placesFor(v.KIND, free, start.PLACE, others) : [],
    DEVICE: devices.map((d) => ({ value: d.NUMBER, label: d.NAME })),
    POINT: pointsOf(template.data).filter((p) => !v.WRITE_SLAVE || p.WRITE).map((p) => ({ value: p.NAME, label: p.LABEL ? `${p.LABEL} (${p.NAME})` : p.NAME })),
  };
  const shown = shownOf(v);
  const shownForm = { ...form, fields: form.fields.map((f) => (options[f.NAME] ? { ...f, OPTIONS: options[f.NAME] } : v.KIND === "DAC" && /^MV/.test(f.NAME) ? { ...f, HINT: "0 to 2048 mV" } : f)) };
  const outputs = others.filter((t) => t.KIND === "OUTPUT");
  const submit = (e) => {
    e.preventDefault();
    e.stopPropagation();
    setRefused("");
    form.check();
    if (shown.some((n) => form.problems[n])) return;
    const list = FIELDS.filter((f) => shown.includes(f.NAME));
    const next = { ...(tag.SLIDE && { SLIDE: tag.SLIDE }), ...toTag(fromForm(list, v)), ...(v.KIND === "OUTPUT" && lock.length && { INTERLOCK: lock }) };
    if (!/^[A-Za-z_][A-Za-z0-9_]*$/.test(next.NAME)) return setRefused("The tag needs letters, digits and _, and starts with a letter");
    if (others.some((t) => t.NAME.toUpperCase() === next.NAME.toUpperCase())) return setRefused("Another tag has this name already");
    save(next);
    onClose();
  };
  return (
    <Dialog wide title={tag.NAME ? `Tag ${tag.NAME}` : "New tag"} onClose={onClose}>
      <form onSubmit={submit} noValidate className="space-y-4">
        <SchemaFields form={shownForm} only={shown} cols="sm:grid-cols-2" />
        <p className="text-sm text-mute">{kind.note}.</p>
        {v.KIND === "ADC" && +v.MV_FROM > 0 && <Note>A signal below half of the low value is taken as a wire break. The tag then has no valid value.</Note>}
        {(v.KIND === "ADC" || v.KIND === "DAC") && <Note kind="warn">{v.KIND === "ADC" ? "Never more than 3.3 V at the pin or the chip. 0 to 10 V needs a voltage divider, 4 to 20 mA a resistor of 150 ohm." : "The chip gives 0 to 2048 mV. 0 to 10 V or 4 to 20 mA needs an amplifier behind it."}</Note>}
        {v.KIND === "SLAVE" && !devices.length && <Note kind="warn">There is no slave yet. Add it in the DCN configuration first.</Note>}
        {v.KIND === "OUTPUT" && outputs.length > 0 && (
          <fieldset className="border-t border-line pt-2">
            <legend className="text-sm font-semibold pr-3">Interlock: never energised together with</legend>
            <div className="flex flex-wrap gap-x-6">
              {outputs.map((t) => <Check key={t.NAME} label={t.LABEL ? `${t.NAME}, ${t.LABEL}` : t.NAME} value={lock.includes(t.NAME)} onChange={(on) => setLock(on ? [...lock, t.NAME] : lock.filter((n) => n !== t.NAME))} />)}
            </div>
          </fieldset>
        )}
        {refused && <Note kind="error">{refused}</Note>}
        <FormProblem form={{ ...form, problems: Object.fromEntries(shown.filter((n) => form.problems[n]).map((n) => [n, form.problems[n]])) }} />
        <div className="flex justify-end gap-2">
          <Btn kind="light" onClick={onClose}>CANCEL</Btn>
          <Btn type="submit">USE</Btn>
        </div>
      </form>
    </Dialog>
  );
}
