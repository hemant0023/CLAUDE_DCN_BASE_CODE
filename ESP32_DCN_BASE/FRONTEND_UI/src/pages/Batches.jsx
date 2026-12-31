// Batches: values of chosen slaves saved together under a name, all at the same moments. Every change asks for the login password.
import { useState } from "react";
import { Link } from "react-router-dom";
import { FiCheck, FiFileText, FiLayers, FiPause, FiPlay, FiPlus, FiX } from "react-icons/fi";
import { Badge, Btn, Card, Check, Dialog, Facts, Field, Note, Page, ResourceState, Table, Tabs, num } from "../ui";
import { agoText } from "../ui/values";
import { errorText, may, sendNow, useResource } from "../lib/api";
import { batchOrder, isFinished, stateOf } from "../lib/batches";
import { batchEnergy, costText, kwh, useEnergy } from "../lib/energy";
import { timeText } from "../report/table";

export const page = {
  to: "/batches", label: "Batches", note: "Save chosen slaves together, by button or at a time", Icon: FiLayers, need: "BATCHES", group: "MAIN", order: 35,
};

const UNITS = [{ id: 1, label: "Seconds" }, { id: 60, label: "Minutes" }, { id: 3600, label: "Hours" }];
/** What can be done in a state: [action, name of the button, icon, question] */
const START = ["START", "START", FiPlay, "The values of its slaves are saved from now on."];
const COMPLETE = ["COMPLETE", "COMPLETE", FiCheck, "The batch is finished then and cannot start again. Its files stay on the SD card."];
const CANCEL = ["CANCEL", "CANCEL BATCH", FiX, "The batch ends as cancelled and cannot start again. Its files stay on the SD card."];
const REMOVE = ["DELETE", "DELETE", null, "Only the entry in this list goes. Its files stay on the SD card."];
const ACTIONS = {
  READY: [START, REMOVE],
  RUNNING: [["PAUSE", "PAUSE", FiPause, "No values are saved until you continue."], COMPLETE, CANCEL],
  PAUSED: [["CONTINUE", "CONTINUE", FiPlay, "The values are saved again, in the same files."], COMPLETE, CANCEL],
  COMPLETED: [REMOVE],
  CANCELLED: [REMOVE],
};
const everyText = (s) => {
  const [size, name] = s % 3600 === 0 ? [3600, "hour"] : s % 60 === 0 ? [60, "minute"] : [1, "second"];
  return s === size ? `Every ${name}` : `Every ${num(s / size)} ${name}s`;
};
const clock = (s) => (s ? timeText(s * 1000 - new Date(s * 1000).getTimezoneOffset() * 60000) : "");

const PasswordField = ({ value, onChange }) => (
  <Field label="Your login password" type="password" value={value} maxLength={64} autoComplete="current-password" hint="The one with which you logged in" onChange={onChange} />
);

/* ---------- start and end by the clock ---------- */
const TWO = (n) => String(n).padStart(2, "0");
/** Seconds since 1970 as the text of a date and time field, in the time of this browser, and back. */
const toField = (s) => {
  if (!s) return "";
  const d = new Date(s * 1000);
  return `${d.getFullYear()}-${TWO(d.getMonth() + 1)}-${TWO(d.getDate())}T${TWO(d.getHours())}:${TWO(d.getMinutes())}`;
};
const fromField = (text) => (text ? Math.floor(new Date(text).getTime() / 1000) || 0 : 0);
/** One of the two times: by hand, or at a date and time. value: { on, text } */
const TimeChoice = ({ title, hand, value, onChange, error }) => (
  <div>
    <p className="text-sm font-medium mb-1">{title}</p>
    <div className="flex flex-wrap items-start gap-3">
      <Tabs value={value.on ? "TIME" : "HAND"} onChange={(id) => onChange({ ...value, on: id === "TIME" })} tabs={[{ id: "HAND", label: hand }, { id: "TIME", label: "At a time" }]} />
      {value.on && <div className="w-60"><Field label={`${title}, date and time`} type="datetime-local" value={value.text} error={error} onChange={(text) => onChange({ on: true, text })} /></div>}
    </div>
  </div>
);
const timeProblem = (x, after, text) => (!x.on || !x.text ? undefined : fromField(x.text) <= after ? text : undefined);

/** Sends a change with the login password. onSend(password) answers the device's answer, or null when it was refused. */
function Confirm({ title, text, button, onSend, onClose }) {
  const [password, setPassword] = useState("");
  const [busy, setBusy] = useState(false);
  const run = async (e) => {
    e.preventDefault();
    setBusy(true);
    const done = await onSend(password);
    setBusy(false);
    if (done) onClose();
    else setPassword("");
  };
  return (
    <Dialog title={title} onClose={onClose}>
      <form onSubmit={run} className="space-y-4">
        <p>{text}</p>
        <PasswordField value={password} onChange={setPassword} />
        <div className="flex justify-end gap-2">
          <Btn type="button" kind="light" onClick={onClose}>BACK</Btn>
          <Btn type="submit" busy={busy} disabled={!password}>{button}</Btn>
        </div>
      </form>
    </Dialog>
  );
}

/** New: name, slaves, logging time, start and end. An existing one: all but the name. While it runs: only the end. */
function BatchDialog({ batch, slaves, limits, onClose, onDone }) {
  const [name, setName] = useState(batch?.NAME || "");
  const [ticked, setTicked] = useState(batch?.SLAVES || []);
  const [unit, setUnit] = useState(() => [3600, 60].find((u) => (batch?.EVERY_S || 60) % u === 0) || 1);
  const [every, setEvery] = useState(() => String((batch?.EVERY_S || 60) / unit));
  const [start, setStart] = useState({ on: !!batch?.START_AT, text: toField(batch?.START_AT) });
  const [end, setEnd] = useState({ on: !!batch?.END_AT, text: toField(batch?.END_AT) });
  const [password, setPassword] = useState("");
  const [busy, setBusy] = useState(false);
  const [now] = useState(() => Date.now() / 1000);
  const runs = batch?.STATE === "RUNNING";
  const mayStart = !batch || batch.STATE === "READY";
  const timed = mayStart && start.on;
  const startBad = timeProblem(start, now, "This time is over");
  const endBad = timeProblem(end, now, "This time is over") || (timed ? timeProblem(end, fromField(start.text), "It must be after the start") : undefined);
  const timesOk = (!timed || (start.text && !startBad)) && (!end.on || (end.text && !endBad));
  const noClock = !limits.NOW && (timed || end.on);
  const seconds = Math.round(+every * unit);
  const timeOk = every !== "" && seconds >= limits.EVERY_MIN && seconds <= limits.EVERY_MAX;
  const ready = timeOk && timesOk && !noClock && ticked.length > 0 && password && (batch || name.trim());
  const save = async (START_NOW) => {
    setBusy(true);
    const values = { SLAVES: ticked, EVERY_S: seconds, USER_PASSWORD: password, END_AT: end.on ? fromField(end.text) : 0, ...(mayStart && { START_AT: timed ? fromField(start.text) : 0 }) };
    const done = batch
      ? await sendNow("PUT", `/batches/${batch.NUMBER}`, values, "Changed")
      : await sendNow("POST", "/batches", { NAME: name.trim(), START: START_NOW, ...values }, START_NOW ? "The batch runs" : timed ? "The batch starts at its time" : "Created");
    setBusy(false);
    if (!done) return;
    onDone();
    onClose();
  };
  const all = slaves.length > 0 && slaves.every((s) => ticked.includes(s.NUMBER));
  return (
    <Dialog wide title={batch ? `Change ${batch.NAME}` : "New batch"} onClose={onClose}>
      <form onSubmit={(e) => { e.preventDefault(); if (ready) save(!batch && !timed); }} className="space-y-5">
        {!batch && <Field label="Batch name" value={name} maxLength={23} hint="The name of the file on the SD card. The name of a finished batch goes on in the same file" onChange={setName} />}
        {runs && <Note>While the batch runs, only its end can be changed. Pause it to change the slaves or the logging time.</Note>}
        {!runs && <div>
          <div className="flex items-center justify-between gap-2 mb-1">
            <p className="text-sm font-medium">Slaves in this batch: {ticked.length}</p>
            {slaves.length > 1 && <Btn type="button" kind="light" onClick={() => setTicked(all ? [] : slaves.map((s) => s.NUMBER))}>{all ? "NONE" : "ALL"}</Btn>}
          </div>
          <div className="grid grid-cols-1 sm:grid-cols-2 gap-x-4 max-h-64 overflow-auto border border-line rounded-box px-3 py-1">
            {slaves.map((s) => (
              <Check key={s.NUMBER} label={`${s.NUMBER}. ${s.NAME}`} value={ticked.includes(s.NUMBER)} onChange={(on) => setTicked(on ? [...ticked, s.NUMBER].sort((a, b) => a - b) : ticked.filter((x) => x !== s.NUMBER))} />
            ))}
            {!slaves.length && <p className="py-3 text-mute">No slave is set up yet.</p>}
          </div>
        </div>}
        {!runs && <div>
          <p className="text-sm font-medium mb-1">Save the values of all of them every</p>
          <div className="flex flex-wrap items-start gap-3">
            <div className="w-32"><Field label="Logging time" type="number" min={1} value={every} error={timeOk || every === "" ? undefined : `${limits.EVERY_MIN} s to ${Math.floor(limits.EVERY_MAX / 3600)} h`} onChange={setEvery} /></div>
            <div className="sm:pt-7"><Tabs value={unit} onChange={setUnit} tabs={UNITS} /></div>
          </div>
        </div>}
        {mayStart && <TimeChoice title="Start" hand="By button" value={start} onChange={setStart} error={startBad} />}
        <TimeChoice title="End" hand="None, by button" value={end} onChange={setEnd} error={endBad} />
        {noClock && <Note kind="warn">The clock of the device is not set. Set it on the page Clock first, then a batch can start or end at a time.</Note>}
        <PasswordField value={password} onChange={setPassword} />
        <div className="flex flex-wrap justify-end gap-2">
          <Btn type="button" kind="light" onClick={onClose}>CANCEL</Btn>
          {!batch && !timed && <Btn type="button" kind="light" busy={busy} disabled={!ready} onClick={() => save(false)}>CREATE ONLY</Btn>}
          <Btn type="submit" busy={busy} disabled={!ready}>{batch ? "SAVE" : timed ? "CREATE" : <><FiPlay /> CREATE AND START</>}</Btn>
        </div>
      </form>
    </Dialog>
  );
}

function Batch({ b, slaves, energy, control, onAction, onEdit }) {
  const [kind, text] = stateOf(b);
  const nameOf = (n) => slaves.find((s) => s.NUMBER === n)?.NAME || `Slave ${n} (not there)`;
  const facts = [
    ["Slaves", b.SLAVES.map(nameOf).join(", ")],
    ["Logging time", everyText(b.EVERY_S)],
    ["File, one for each slave", b.FILE],
    b.STATE === "READY" && b.START_AT > 0 && ["Starts by itself", clock(b.START_AT)],
    b.STATE !== "READY" && ["Started", clock(b.STARTED) || (b.START_AT && b.STATE === "CANCELLED" ? "Never, its time was over" : "Clock was not set")],
    !isFinished(b) && ["Ends", b.END_AT ? `By itself, ${clock(b.END_AT)}` : "By button"],
    isFinished(b) && ["Ended", clock(b.ENDED) || "Clock was not set"],
    b.PAUSES > 0 && ["Pauses", num(b.PAUSES)],
    b.STATE === "RUNNING" && ["Last saved", b.SAVED_S === null ? "Not yet" : agoText(b.SAVED_S)],
    ["Created by", b.BY],
  ].filter(Boolean);
  return (
    <Card title={b.NAME} Icon={FiLayers} actions={<Badge kind={kind}>{text}</Badge>}>
      <div className="space-y-4" data-batch={b.NAME}>
        {b.TROUBLE && <Note kind="error">The last values could not be saved. Look at the SD card.</Note>}
        <Facts rows={facts} />
        {b.ENERGY?.length > 0 && (
          <Table
            head={["Energy meter", "At the start", b.STATE === "RUNNING" ? "Now" : "At the end", "Used", ...(energy?.PRICE > 0 ? ["Cost"] : [])]} right={[1, 2, 3, 4]}
            rows={b.ENERGY.map(([n]) => {
              const e = batchEnergy(b, n);
              return [nameOf(n), kwh(e.start), kwh(e.now), <b key="u">{kwh(e.used)}</b>, ...(energy?.PRICE > 0 ? [costText(e.used, energy)] : [])];
            })}
          />
        )}
        <div className="flex flex-wrap gap-2">
          {control && (ACTIONS[b.STATE] || []).map((a) => {
            const Icon = a[2];
            return <Btn key={a[0]} kind={["START", "CONTINUE"].includes(a[0]) ? "dark" : "light"} onClick={() => onAction(b, a)}>{Icon && <Icon />} {a[1]}</Btn>;
          })}
          {control && !isFinished(b) && <Btn kind="light" onClick={() => onEdit(b)}>CHANGE</Btn>}
          {b.STATE !== "READY" && may("REPORT") && (
            <Link to={`/report?batch=${encodeURIComponent(b.FILE.replace(/\.csv$/i, ""))}`} className="inline-flex items-center gap-2 min-h-[44px] px-3 font-semibold text-accent hover:underline"><FiFileText /> REPORT</Link>
          )}
        </div>
      </div>
    </Card>
  );
}

const SHOW = [{ id: "OPEN", label: "Open" }, { id: "FINISHED", label: "Finished" }, { id: "ALL", label: "All" }];
/** Only a running batch and one that waits for its time change by themselves. */
const whileOpen = (d) => (d?.ITEMS.some((b) => b.STATE === "RUNNING" || (!isFinished(b) && (b.START_AT || b.END_AT))) ? 10000 : 0);
export default function Batches() {
  const r = useResource("/batches", { poll: whileOpen });
  const devices = useResource("/devices");
  const energy = useEnergy(!!r.data?.ITEMS.some((b) => b.ENERGY?.length), true).data; // for the price
  const [show, setShow] = useState("ALL");
  const [edit, setEdit] = useState(null);
  const [act, setAct] = useState(null);
  const control = may("BATCHES", "CONTROL");
  const all = r.data?.ITEMS || [];
  const slaves = devices.data?.ITEMS || [];
  // Only the slaves that work now have values to save.
  const working = slaves.filter((s) => s.IN_USE);
  const list = all.filter((b) => show === "ALL" || isFinished(b) === (show === "FINISHED")).sort(batchOrder);
  const full = r.data && all.filter((b) => !isFinished(b)).length >= r.data.BATCHES_MAX;
  return (
    <Page wide title="Batches" note="Chosen slaves, saved together at the same moments" actions={control && <Btn disabled={!r.data || full} onClick={() => setEdit({})}><FiPlus /> NEW BATCH</Btn>}>
      {edit && <BatchDialog batch={edit.NUMBER ? edit : null} slaves={working} limits={r.data} onClose={() => setEdit(null)} onDone={r.reload} />}
      {act && (
        <Confirm
          title={`${act.a[1][0]}${act.a[1].slice(1).toLowerCase()} ${act.b.NAME}?`} text={act.a[3]} button={act.a[1]} onClose={() => setAct(null)}
          onSend={async (USER_PASSWORD) => {
            const done = await sendNow("POST", "/batches/action", { BATCH: act.b.NUMBER, ACTION: act.a[0], USER_PASSWORD });
            r.reload();
            return done;
          }}
        />
      )}
      <ResourceState r={r} what="the batches" />
      {devices.error && <Note kind="warn">The slaves could not be read: {errorText(devices.error)}</Note>}
      {full && <Note>{all.length} batches are open, more are not possible. Complete or cancel one first.</Note>}
      {all.length > 0 && <Tabs value={show} onChange={setShow} tabs={SHOW} />}
      {r.data && !all.length && <Note>No batch yet. Values are saved on the SD card only while a batch runs. Each of its slaves gets a file of its own.</Note>}
      {all.length > 0 && !list.length && <Note>Nothing here.</Note>}
      <div className="grid lg:grid-cols-2 gap-4 items-start">
        {list.map((b) => <Batch key={b.NUMBER} b={b} slaves={slaves} energy={energy} control={control} onAction={(x, a) => setAct({ b: x, a })} onEdit={setEdit} />)}
      </div>
    </Page>
  );
}
