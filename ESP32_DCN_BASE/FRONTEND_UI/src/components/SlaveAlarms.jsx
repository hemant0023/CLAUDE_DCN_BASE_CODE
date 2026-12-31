// The alarms of one slave. Each one has its own value, limits, hysteresis, output C1 to C14 and colours. See main/SLAVE_ALARM.h.
import { useState } from "react";
import toast from "react-hot-toast";
import { FiPlus, FiTrash2 } from "react-icons/fi";
import { Btn, Check, Dialog, Field, Note, Pick, ResourceState } from "../ui";
import { pointsOf } from "../lib/logic";
import { errorText, send, useResource } from "../lib/api";
import { ALARM_COLORS } from "../lib/alarmLook";

const EMPTY = { NAME: "", ENABLED: true, POINT: "", KIND: "LIMITS", LOW: "", HIGH: "", REFERENCE: "", BAND: "", HYSTERESIS: "0", OUTPUT: 0, ...ALARM_COLORS };
const text = (v) => (v === undefined || v === null ? "" : String(v));
const toRow = (a) => ({
  ...EMPTY, ...a, KIND: a.REFERENCE ? "FOLLOW" : "LIMITS", LOW: text(a.LOW), HIGH: text(a.HIGH), BAND: text(a.BAND), HYSTERESIS: text(a.HYSTERESIS ?? 0),
});
/** What the device takes. Empty numbers are left out. */
const toAlarm = ({ KIND, LOW, HIGH, BAND, REFERENCE, ...a }) => ({
  ...a, HYSTERESIS: +a.HYSTERESIS || 0,
  ...(KIND === "FOLLOW" ? { REFERENCE, BAND: +BAND || 0 } : { ...(LOW !== "" && { LOW: +LOW }), ...(HIGH !== "" && { HIGH: +HIGH }) }),
});
const problems = (r) => {
  if (!r.ENABLED) return {};
  const bad = {};
  if (!r.POINT) bad.POINT = "Choose a parameter";
  if (+r.HYSTERESIS < 0) bad.HYSTERESIS = "0 or more";
  if (r.KIND === "FOLLOW") {
    if (!r.REFERENCE) bad.REFERENCE = "Choose a parameter";
    if (r.REFERENCE && r.REFERENCE === r.POINT) bad.REFERENCE = "Another one than the watched parameter";
    if (!(+r.BAND > 0)) bad.BAND = "Larger than 0";
    else if (+r.HYSTERESIS >= +r.BAND) bad.HYSTERESIS = "Smaller than the distance";
    return bad;
  }
  if (r.LOW === "" && r.HIGH === "") bad.HIGH = "Enter high or low";
  if (r.LOW !== "" && r.HIGH !== "") {
    if (+r.LOW >= +r.HIGH) bad.LOW = "Lower than high";
    else if (+r.HYSTERESIS * 2 >= +r.HIGH - +r.LOW) bad.HYSTERESIS = "Smaller than half of high minus low";
  }
  return bad;
};

const Color = ({ label, value, onChange }) => (
  <label className="flex items-center gap-2 text-sm cursor-pointer">
    <input type="color" value={value} onChange={(e) => onChange(e.target.value.toUpperCase())} className="h-10 w-12 p-1 rounded-box border border-line bg-bg cursor-pointer" /> {label}
  </label>
);

function AlarmRow({ r, number, points, outputs, tried, set, remove }) {
  const bad = tried ? problems(r) : {};
  const options = points.map((p) => ({ value: p.NAME, label: `${p.LABEL || p.NAME}${p.UNIT ? ` (${p.UNIT})` : ""}` }));
  const unit = points.find((p) => p.NAME === r.POINT)?.UNIT;
  const names = Object.fromEntries(points.map((p) => [p.NAME, p.LABEL || p.NAME]));
  const watch = (POINT) => {
    // The alarm of a PID controller usually follows its set value, as in SYSTEM_ALARM_CONFIGURATION.
    const follows = POINT === "PV" && names.SV && !r.LOW && !r.HIGH && !r.REFERENCE;
    set({ POINT, ...(follows && { KIND: "FOLLOW", REFERENCE: "SV" }) });
  };
  return (
    <fieldset className="border border-line rounded-card p-3 space-y-3 min-w-0" data-alarm={number}>
      <div className="flex items-center gap-3">
        <b className="font-semibold">Alarm {number}</b>
        <span className="flex-1"><Check label="Enabled" value={r.ENABLED} onChange={(ENABLED) => set({ ENABLED })} /></span>
        <Btn kind="light" onClick={remove} aria-label={`Remove alarm ${number}`}><FiTrash2 /></Btn>
      </div>
      <div className="grid sm:grid-cols-2 lg:grid-cols-3 gap-3 items-start">
        <Field label="Alarm name" value={r.NAME} maxLength={31} placeholder={names[r.POINT] || "Too hot"} onChange={(NAME) => set({ NAME })} />
        <Pick label="Parameter" value={r.POINT} error={bad.POINT} empty="Choose" options={options} onChange={watch} />
        <Pick label="Output" value={r.OUTPUT} options={outputs} onChange={(OUTPUT) => set({ OUTPUT })} />
        <Pick label="Limits" value={r.KIND} onChange={(KIND) => set({ KIND })} options={[{ value: "LIMITS", label: "Fixed low and high" }, { value: "FOLLOW", label: "Distance from another parameter" }]} />
        {r.KIND === "LIMITS" ? (
          <>
            <Field label="Low" unit={unit} type="number" value={r.LOW} error={bad.LOW} hint="Empty: no low limit" onChange={(LOW) => set({ LOW })} />
            <Field label="High" unit={unit} type="number" value={r.HIGH} error={bad.HIGH} hint="Empty: no high limit" onChange={(HIGH) => set({ HIGH })} />
          </>
        ) : (
          <>
            <Pick label="Follows" value={r.REFERENCE} error={bad.REFERENCE} empty="Choose" options={options} onChange={(REFERENCE) => set({ REFERENCE })} />
            <Field label="Largest distance" unit={unit} type="number" value={r.BAND} error={bad.BAND} hint="Alarm when it is further away, up or down" onChange={(BAND) => set({ BAND })} />
          </>
        )}
        <Field label="Hysteresis" unit={unit} type="number" value={r.HYSTERESIS} error={bad.HYSTERESIS} hint="So far back inside before the alarm ends" onChange={(HYSTERESIS) => set({ HYSTERESIS })} />
      </div>
      <div className="flex flex-wrap gap-x-5 gap-y-2" role="group" aria-label={`Colours of alarm ${number}`}>
        <Color label="High" value={r.COLOR_HIGH} onChange={(COLOR_HIGH) => set({ COLOR_HIGH })} />
        <Color label="Normal" value={r.COLOR_NORMAL} onChange={(COLOR_NORMAL) => set({ COLOR_NORMAL })} />
        <Color label="Low" value={r.COLOR_LOW} onChange={(COLOR_LOW) => set({ COLOR_LOW })} />
      </div>
    </fieldset>
  );
}

function Editor({ stored, points, pins, onClose, onSaved, number }) {
  const [rows, setRows] = useState(() => (stored.ALARMS || []).map(toRow));
  const [tried, setTried] = useState(false);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const set = (i, patch) => setRows(rows.map((r, k) => (k === i ? { ...r, ...patch } : r)));
  // A pin belongs to one alarm only: those of other slaves and of the other rows here are not offered.
  const outputsFor = (i) => {
    const mine = new Set(rows.filter((_, k) => k !== i).map((r) => r.OUTPUT));
    const free = pins.PINS.filter((p) => (p.FREE || p.DEVICE === number) && !p.WHY && !mine.has(p.PIN));
    return [{ value: 0, label: "None, only on the screen" }, ...free.map((p) => ({ value: p.PIN, label: `C${p.PIN}` }))];
  };
  const save = async (e) => {
    e.preventDefault();
    setTried(true);
    if (rows.some((r) => Object.keys(problems(r)).length)) return;
    setBusy(true);
    setError("");
    try {
      const { NUMBER: _, ...body } = stored;
      await send("PUT", `/devices/${number}`, { ...body, ALARMS: rows.map(toAlarm) });
      toast.success("Alarms saved");
      onSaved?.();
      onClose();
    } catch (x) {
      setError(errorText(x));
      setBusy(false);
    }
  };
  const blocked = pins.PINS.find((p) => p.WHY && p.PIN === 1)?.WHY;
  return (
    <form onSubmit={save} noValidate className="space-y-4">
      {!pins.CHIP && <Note kind="warn">The chip with the outputs C1 to C14 does not answer now. The alarms still show on the screen.</Note>}
      {blocked && <Note kind="warn">The water controller uses the pins, so no output can be chosen.</Note>}
      {!rows.length && <Note>No alarm yet. Each alarm watches one parameter and can switch one output.</Note>}
      {rows.map((r, i) => (
        <AlarmRow key={i} r={r} number={i + 1} points={points} outputs={outputsFor(i)} tried={tried} set={(patch) => set(i, patch)} remove={() => setRows(rows.filter((_, k) => k !== i))} />
      ))}
      {error && <Note kind="error">The device refused this: {error}</Note>}
      <div className="flex flex-wrap justify-end gap-2">
        <Btn kind="light" className="mr-auto" disabled={rows.length >= pins.ALARMS_MAX} onClick={() => setRows([...rows, EMPTY])}><FiPlus /> ADD ALARM</Btn>
        <Btn kind="light" onClick={onClose}>CANCEL</Btn>
        <Btn type="submit" busy={busy}>SAVE</Btn>
      </div>
    </form>
  );
}

/** number, name: the slave. */
export default function SlaveAlarms({ number, name, onClose, onSaved }) {
  const device = useResource(`/devices/${number}`);
  const template = useResource(device.data ? `/templates/${device.data.TEMPLATE}` : null);
  const pins = useResource("/devices/alarm");
  // The names that this slave has of its own, and only the values that are read.
  const own = Object.fromEntries((device.data?.POINTS || []).map((p) => [p.NAME, p]));
  const points = pointsOf(template.data).map((p) => ({ ...p, ...own[p.NAME] })).filter((p) => p.USED !== false);
  const failed = [[device, "this slave"], [template, "its values"], [pins, "the outputs"]].find(([r]) => !r.data);
  return (
    <Dialog wide title={`Alarms of ${name}`} onClose={onClose}>
      {failed ? <ResourceState r={failed[0]} what={failed[1]} /> : <Editor stored={device.data} points={points} pins={pins.data} number={number} onClose={onClose} onSaved={onSaved} />}
    </Dialog>
  );
}
