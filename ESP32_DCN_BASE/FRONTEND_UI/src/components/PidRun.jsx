// The profile of a PID controller on its card, like in the first program: output START and STOP, steps, times and state,
// and the window that starts a profile or only a set point.
import { useContext, useEffect, useState } from "react";
import { FiPlay } from "react-icons/fi";
import { BOX, Badge, Btn, Dialog, Field, Labelled, Note, Pick, ResourceState, num, useConfirm } from "../ui";
import { may, sendNow, useResource } from "../lib/api";
import { PidRunsContext, hms, isActive, minutesOf } from "../lib/pidRuns";
import { sentence } from "../lib/labels";

const KIND = { RUNNING: "good", PAUSED: "warn", ENDING: "wait", DONE: "good", STOPPED: "off" };
export const RunState = ({ run }) => <Badge kind={run ? KIND[run.STATE] || "off" : "off"}>{run ? sentence(run.TEXT) : "Config new batch"}</Badge>;

/** The value that switches the output: STOP (0 runs, 1 stops) or RUN (1 runs, 0 stops). */
export const outputOf = (points) => {
  const p = points.find((x) => x.WRITE && /^STOP$/i.test(x.NAME)) || points.find((x) => x.WRITE && /^RUN$/i.test(x.NAME));
  if (!p) return null;
  const stop = /^STOP$/i.test(p.NAME);
  return { p, on: typeof p.VALUE === "number" || typeof p.VALUE === "boolean" ? (Number(p.VALUE) === 0) === stop : null, value: (on) => (on === stop ? 0 : 1) };
};

/** START is green and STOP is red. Without a profile or set point the output stays off, so the button is off too. */
export const OutputButton = ({ d, run, onDone }) => {
  const [wish, setWish] = useState(null);
  const output = outputOf(d.POINTS);
  if (!output) return null;
  const ready = isActive(run) && !run.TEXT.endsWith("INITIALIZE") && output.on !== null;
  const press = async () => {
    const on = !output.on;
    setWish(on);
    if (await sendNow("POST", "/devices/command", { DEVICE: d.NUMBER, POINT: output.p.NAME, VALUE: output.value(on) }, `Control output ${on ? "started" : "stopped"}`)) await onDone();
    setWish(null);
  };
  const text = wish !== null ? (wish ? "STARTING..." : "STOPPING...") : !ready ? "DISABLED" : output.on ? "STOP" : "START";
  const look = !ready && wish === null ? "!bg-panel !text-mute border border-line" : output.on ? "!bg-bad !text-white" : "!bg-good !text-white";
  return <Btn className={`min-w-[130px] ${look}`} disabled={!ready || !may("DEVICES", "CONTROL") || wish !== null} onClick={press} aria-label={`Output of ${d.NAME}: ${text}`} data-output={text}>{text}</Btn>;
};

/** Seconds since the reading, only while the time of the run goes on. */
const useSince = (run, at) => {
  const goes = run?.STATE === "RUNNING" && run.STARTED;
  const [now, setNow] = useState(at);
  useEffect(() => {
    if (!goes) return undefined;
    const t = setInterval(() => setNow(new Date().getTime()), 1000);
    return () => clearInterval(t);
  }, [goes]);
  return goes ? Math.max(0, Math.min(10, (now - at) / 1000)) : 0;
};

const Bar = ({ name, now, all, done }) => {
  const share = all > 0 ? Math.min(100, (now / all) * 100) : 0;
  return (
    <div className="relative h-7 bg-panel border border-line rounded-full overflow-hidden" role="progressbar" aria-label={name} aria-valuenow={Math.round(share)} aria-valuemin={0} aria-valuemax={100}>
      <div className={`absolute inset-y-0 left-0 opacity-40 transition-all ${done ? "bg-good" : "bg-accent"}`} style={{ width: `${share}%` }} />
      <div className="absolute inset-0 flex items-center justify-between gap-2 px-3 text-xs font-semibold text-ink tabular-nums whitespace-nowrap">
        <span>{name}</span><span>{hms(now)} / {all > 0 ? hms(all) : "no end"}</span><span>{all > 0 ? `${Math.round(share)}%` : ""}</span>
      </div>
    </div>
  );
};
const stepText = (run) => (run.PROFILE === 0 ? "Set point" : `Steps: ${run.DELAY ? "PD" : run.STEP} / ${run.STEPS}${run.ROUNDS > 1 ? `, round ${run.ROUND} / ${run.ROUNDS}` : ""}`);
/** The step and the whole run, the time goes on between two readings. */
export const RunBars = ({ run }) => {
  const { at } = useContext(PidRunsContext);
  const more = useSince(run, at);
  if (!run) return null;
  // A set point waits until the actual value is there, a hold time with a tolerance too.
  const add = /^WAITING/.test(run.STATUS) ? 0 : more;
  const limit = (now, all) => (all > 0 ? Math.min(all, now + add) : now + add);
  return (
    <div className="space-y-2" data-run={run.TEXT}>
      {run.PROFILE > 0 && <Bar name={stepText(run)} now={limit(run.STEP_S, run.STEP_ALL_S)} all={run.STEP_ALL_S} done={run.STATE === "DONE"} />}
      <Bar name="Elapsed" now={limit(run.RUN_S, run.RUN_ALL_S)} all={run.RUN_ALL_S} done={run.STATE === "DONE"} />
    </div>
  );
};

/** The rows of the first program. */
export const RunRows = ({ run, unit }) => {
  const rate = (x) => `${num(x, 1)}${unit ? ` ${unit}` : ""} per min`;
  const rows = [
    ["Profile", run.PROFILE_NAME], ["Ramp up rate", rate(run.RAMP_UP)], ["Ramp down rate", rate(run.RAMP_DOWN)], ["Steps", run.PROFILE ? `${run.DELAY ? "PD" : run.STEP} / ${run.STEPS}` : "--"],
    ["Running", `${hms(run.STEP_S)} / ${hms(run.STEP_ALL_S)}`], ["SV point", `${num(run.TARGET, 1)}${unit ? ` ${unit}` : ""}`], ["Elapse", `${hms(run.RUN_S)} / ${run.RUN_ALL_S ? hms(run.RUN_ALL_S) : "no end"}`],
    ...(run.PAUSED_S ? [["Paused for", hms(run.PAUSED_S)]] : []),
  ];
  return (
    <dl className="text-sm divide-y divide-line">
      {rows.map(([name, text]) => <div key={name} className="flex justify-between gap-3 py-1.5"><dt className="text-mute">{name}</dt><dd className="font-semibold tabular-nums text-right">{text}</dd></div>)}
    </dl>
  );
};

/** What a person can do with the run: end it, or start a new one. Without an output also pause and continue. */
export const RunButtons = ({ d, run, onDone }) => {
  const [open, setOpen] = useState(false);
  const [dialog, ask] = useConfirm();
  if (!may("PID", "CONTROL") && !may("DEVICES", "CONTROL")) return null;
  const act = async (ACTION) => (await sendNow("POST", "/pid/runs", { DEVICE: d.NUMBER, ACTION })) && onDone();
  const noOutput = run?.OUTPUT === "NONE";
  if (!isActive(run)) {
    return (
      <>
        {open && <StartDialog devices={[d]} onClose={() => setOpen(false)} onDone={onDone} />}
        <Btn kind="light" onClick={() => setOpen(true)}>SET PROFILE</Btn>
      </>
    );
  }
  return (
    <>
      {dialog}
      {noOutput && run.STATE === "RUNNING" && <Btn kind="light" onClick={() => act("PAUSE")}>PAUSE</Btn>}
      {noOutput && run.STATE === "PAUSED" && <Btn kind="light" onClick={() => act("CONTINUE")}>CONTINUE</Btn>}
      <Btn kind="light" onClick={() => ask({ title: "End this run?", text: `${noOutput ? "The last set value stays in the controller." : "The output is switched off."}${run.BATCH ? " Its batch is completed too." : ""}`, yes: "END", danger: true, run: () => act("STOP") })}>END</Btn>
    </>
  );
};

/** The state in one line, with what the device waits for. */
export const RunNote = ({ run }) => (run?.ERROR
  ? <Note kind="error">{sentence(run.ERROR)}</Note>
  : isActive(run) && !["RAMP", "HOLD", "END DELAY", ""].includes(run.STATUS) ? <p className="text-xs text-mute text-center">{sentence(run.STATUS)}</p> : null);

const UNITS = [["H", "h"], ["M", "min"], ["S", "s"]];
/** Hours, minutes and seconds under one label. */
export const TimeFields = ({ value, onChange, label = "Time" }) => (
  <Labelled label={label} unit="h, min, s">
    <div className="grid grid-cols-3 gap-1.5">
      {UNITS.map(([key, unit]) => (
        <input
          key={key}
          aria-label={`${label}, ${unit}`}
          inputMode="numeric"
          value={value[key]}
          className={BOX}
          onChange={(e) => /^\d*$/.test(e.target.value) && onChange({ ...value, [key]: e.target.value })}
        />
      ))}
    </div>
  </Labelled>
);

const valueOf = (d, name) => d?.POINTS?.find((p) => p.NAME === name)?.VALUE;
/** Only a set point, or a saved profile. With a batch name the values are saved too, and the batch ends with the run. */
export function StartDialog({ devices, first, onClose, onDone }) {
  const profiles = useResource(may("PID") ? "/pid/profiles" : null);
  const [device, setDevice] = useState(devices[0]?.NUMBER);
  const [choice, setChoice] = useState(first || 0);
  const [sv, setSv] = useState("");
  const [time, setTime] = useState({ H: "0", M: "0", S: "0" });
  const [batch, setBatch] = useState("");
  const [every, setEvery] = useState("15");
  const [password, setPassword] = useState("");
  const [busy, setBusy] = useState(false);
  const d = devices.find((x) => x.NUMBER === device);
  const low = valueOf(d, "SV_LOW");
  const high = valueOf(d, "SV_HIGH");
  const range = typeof low === "number" && typeof high === "number" && high > low;
  const svBad = choice === 0 && sv !== "" && range && (+sv < low || +sv > high);
  const mayBatch = may("BATCHES", "CONTROL");
  const ready = device && (choice > 0 || (sv !== "" && !Number.isNaN(+sv) && !svBad)) && (!batch.trim() || (password && +every >= 5));
  const start = async (e) => {
    e.preventDefault();
    if (!ready) return;
    setBusy(true);
    let number;
    let good = true;
    if (batch.trim()) {
      const made = await sendNow("POST", "/batches", { NAME: batch.trim(), SLAVES: [device], EVERY_S: Math.round(+every), START: true, USER_PASSWORD: password }, "The batch runs");
      number = made?.DATA?.NUMBER;
      good = !!made;
    }
    const what = choice > 0 ? { PROFILE: choice } : { SET_POINT: +sv, HOLD_MIN: minutesOf(time) };
    const done = good && (await sendNow("POST", "/pid/runs", { DEVICE: device, ACTION: "START", ...what, ...(number && { BATCH: number }) }, "Set. The output can be started in a moment"));
    if (good && !done && number) await sendNow("POST", "/batches/action", { BATCH: number, ACTION: "CANCEL", USER_PASSWORD: password }, "The batch was cancelled");
    setBusy(false);
    if (done) {
      onDone();
      onClose();
    }
  };
  const list = profiles.data?.ITEMS || [];
  return (
    <Dialog title={devices.length === 1 && d ? `Profile of ${d.NAME}` : "Start a profile"} onClose={onClose}>
      <form onSubmit={start} className="space-y-4">
        {devices.length !== 1 && <Pick label="Controller" value={device} onChange={setDevice} options={devices.map((x) => ({ value: x.NUMBER, label: x.NAME }))} empty="No PID controller found" />}
        <Pick label="Profile" value={choice} onChange={setChoice} options={[{ value: 0, label: "ONLY SET POINT" }, ...list.map((p) => ({ value: p.NUMBER, label: `CUSTOM PROFILE: ${p.NAME}` }))]} />
        {may("PID") && !profiles.data && <ResourceState r={profiles} what="the profiles" />}
        {choice === 0 && (
          <div className="grid sm:grid-cols-2 gap-3 items-start">
            <Field label="Target value (SV)" type="number" value={sv} onChange={setSv} hint={range ? `From ${low} to ${high}` : undefined} error={svBad ? `It must be from ${low} to ${high}` : undefined} />
            <TimeFields label="Hold it for" value={time} onChange={setTime} />
            <p className="sm:col-span-2 text-xs text-mute">The time begins when the actual value has reached the set value. 0: without an end.</p>
          </div>
        )}
        {mayBatch && (
          <div className="grid sm:grid-cols-2 gap-3 items-start">
            <Field label="Batch ID" value={batch} maxLength={23} onChange={setBatch} hint="Empty: the values are not saved" />
            {batch.trim() && <Field label="Save the values every" unit="s" type="number" value={every} onChange={setEvery} hint="5 or more" />}
            {batch.trim() && <Field label="Your login password" type="password" autoComplete="current-password" value={password} onChange={setPassword} />}
          </div>
        )}
        <Note>The set value and the ramp are sent first, with the output off. Then press START on the controller, and the time begins.</Note>
        <div className="flex justify-end gap-2">
          <Btn kind="light" onClick={onClose}>CANCEL</Btn>
          <Btn type="submit" busy={busy} disabled={!ready}><FiPlay /> SET</Btn>
        </div>
      </form>
    </Dialog>
  );
}
