// Logic builder: programs like in a PLC or a relay cabinet, made from tags and rungs. A program is a template, and this device can run several.
import { useEffect, useState } from "react";
import { useSearchParams } from "react-router-dom";
import axios from "axios";
import toast from "react-hot-toast";
import { FiArrowLeft, FiCpu, FiPlay, FiPlus } from "react-icons/fi";
import { TbCircuitSwitchOpen } from "react-icons/tb";
import { Badge, Btn, Card, Dialog, Field, Note, Page, Pick, ResourceState, Table, num, saveFile, useConfirm } from "../ui";
import LiveProgram, { ProgramState } from "../components/logic/LiveProgram";
import ProgramEditor from "../components/logic/ProgramEditor";
import { errorText, may, refusedField, send, sendNow, useResource } from "../lib/api";
import { sentence } from "../lib/labels";
import { idFrom } from "../lib/logic";
import { EXAMPLES } from "../lib/logicExamples";

export const page = {
  to: "/logic", label: "Logic builder", note: "PLC programs as ladder diagram: field I/O, interlocks, timers, PID, slaves", Icon: TbCircuitSwitchOpen, need: "TEMPLATES", group: "CONFIGURATION", order: 30,
};

const EMPTY = { NAME: "", CATEGORY: "INPUT_OUTPUT", LOGIC: { CYCLE_MS: 100, TAGS: [], RUNGS: [] } };

const CHOICES = [{ ID: "", GROUP: "Start", NAME: "Empty program", TEXT: "Your own tags and rungs" }, ...EXAMPLES];

/** The start of a new program: empty, or a control template. */
const NewDialog = ({ onPick, onClose }) => (
  <Dialog wide title="New logic program" onClose={onClose}>
    <div className="space-y-4">
      {[...new Set(CHOICES.map((x) => x.GROUP))].map((group) => (
        <section key={group} aria-label={group}>
          <h3 className="text-sm font-semibold text-mute mb-2">{group}</h3>
          <div className="grid sm:grid-cols-2 gap-2">
            {CHOICES.filter((x) => x.GROUP === group).map((x) => (
              <button key={x.ID} type="button" onClick={() => onPick(x)} className="text-left rounded-card border border-line p-3 hover:border-accent hover:bg-tint">
                <span className="block font-semibold text-sm">{x.NAME}</span>
                <span className="block text-xs text-mute">{x.TEXT}</span>
              </button>
            ))}
          </div>
        </section>
      ))}
    </div>
  </Dialog>
);

/** Starts a template on this device: it becomes a slave with the port LOGIC, so Home, graphs, alarms and reports know its tags. */
function RunDialog({ template, free, onDone, onClose }) {
  const [x, setX] = useState({ name: template.NAME, place: free[0] });
  const [bad, setBad] = useState("");
  const [busy, setBusy] = useState(false);
  const submit = async (e) => {
    e.preventDefault();
    if (!x.name.trim()) return setBad("Enter a name");
    setBusy(true);
    try {
      await send("POST", "/devices", { NAME: x.name.trim(), TEMPLATE: template.ID, PORT: "LOGIC", SLAVE: x.place, SCAN_MS: 1000 });
      toast.success(`${x.name.trim()} runs`);
      onDone();
    } catch (error) {
      setBad(refusedField(error)?.REASON || errorText(error));
      setBusy(false);
    }
  };
  return (
    <Dialog title={`Run ${template.NAME}`} onClose={onClose}>
      <form onSubmit={submit} noValidate className="space-y-4">
        <Field label="Name" value={x.name} maxLength={31} hint="Shown on Home, in reports and in messages" onChange={(name) => setX({ ...x, name })} />
        <Pick label="Program slot" value={x.place} options={free} hint="One slot for each program that runs at the same time" onChange={(place) => setX({ ...x, place })} />
        <Note kind="warn">The outputs are energised by the logic at once. Make sure that the machine is clear and safe to start.</Note>
        {bad && <Note kind="error">{bad}</Note>}
        <div className="flex justify-end gap-2">
          <Btn kind="light" onClick={onClose}>CANCEL</Btn>
          <Btn type="submit" busy={busy}><FiPlay /> RUN</Btn>
        </div>
      </form>
    </Dialog>
  );
}

const Hardware = ({ h }) => (
  <details className="bg-bg border border-line rounded-card px-4">
    <summary className="cursor-pointer min-h-[52px] flex items-center gap-2 text-[17px] font-semibold"><FiCpu className="text-accent" aria-hidden="true" /> Terminals and channels of this board</summary>
    <div className="pb-4 space-y-3">
      {!h.CHIP && <Note kind="warn">The I/O expander for the terminals C1 to C16 (TCA9555) does not respond.</Note>}
      <Table
        head={["Terminal", "Function", "Used by", "Note"]} max="max-h-[420px]"
        rows={[
          ...h.PINS.map((p) => [p.PIN, ["DI", p.OUTPUT && "DO", p.OUTPUT && p.PIN.startsWith("GPIO") && "PWM", p.ADC && "AI"].filter(Boolean).join(", "), p.USED ? sentence(p.USED) : "Free", p.NOTE]),
          ...h.ANALOG_INPUTS.map((c) => [`ADC ${c.CHANNEL}`, "Analog input", c.USED ? sentence(c.USED) : "Free", `${c.CHIP}${c.THERE ? "" : ", does not answer now"}`]),
          ...h.ANALOG_OUTPUTS.map((c) => [`DAC ${c.CHANNEL}`, "Analog output", c.USED ? sentence(c.USED) : "Free", `${c.CHIP}${c.THERE ? "" : ", does not answer now"}`]),
        ]}
      />
    </div>
  </details>
);

export default function LogicBuilder() {
  const [query, setQuery] = useSearchParams(); // ?DEVICE=3 opens the live view, ?TEMPLATE=PUMPS the editor
  const live = +query.get("DEVICE") || 0;
  const wanted = query.get("TEMPLATE");
  const t = useResource("/templates");
  const h = useResource("/logic/hardware");
  const run = useResource("/logic");
  const mayDevices = may("CONFIGURATION");
  const d = useResource(mayDevices ? "/devices" : null);
  const [open, setOpen] = useState(null);
  const [start, setStart] = useState(false);
  const [toRun, setToRun] = useState(null);
  const [dialog, ask] = useConfirm();
  const change = may("TEMPLATES", "CONFIGURE");
  const place = may("CONFIGURATION", "CONFIGURE");
  const devices = d.data?.ITEMS || [];
  const ready = t.data && h.data && (d.data || !mayDevices);
  const programs = (t.data?.ITEMS || []).filter((x) => x.LOGIC);
  const reload = () => [t, h, run, d].forEach((r) => r.reload());
  const read = async (id, then) => {
    try {
      then((await axios.get(`/templates/${id}`)).data.DATA);
    } catch (e) {
      toast.error(errorText(e));
    }
  };
  const openStored = (x) => read(x.ID, (data) => setOpen({ start: data, id: x.ID, used: x.USED_BY, readOnly: x.READY || !change }));
  useEffect(() => {
    if (!wanted || !ready) return;
    const x = programs.find((p) => p.ID === wanted);
    if (x) openStored(x);
    setQuery({}, { replace: true });
    // eslint-disable-next-line react-hooks/exhaustive-deps -- only when the address or the first data comes
  }, [wanted, !!ready]);

  if (live) {
    return (
      <Page title="Logic builder" note="Live view" actions={<Btn kind="light" onClick={() => { setQuery({}); run.reload(); }}><FiArrowLeft /> BACK</Btn>}>
        <LiveProgram number={live} devices={devices} />
      </Page>
    );
  }
  if (open) {
    const close = () => setOpen(null);
    return (
      <Page title="Logic builder" note="Tag list first, then the ladder diagram">
        <ProgramEditor {...open} choices={t.data.CHOICES} hardware={h.data} devices={devices} onClose={close} onSaved={() => { close(); reload(); }} />
      </Page>
    );
  }
  const usedIds = (t.data?.ITEMS || []).map((x) => x.ID);
  const begin = (x) => {
    setStart(false);
    setOpen({ start: x.ID ? { ...EMPTY, ID: idFrom(x.ID, usedIds), NAME: x.NAME, NOTE: x.NOTE, LOGIC: x.LOGIC } : EMPTY });
  };
  const fromFile = async (file) => {
    if (!file) return;
    try {
      const x = JSON.parse(await file.text());
      if (!Array.isArray(x.LOGIC?.TAGS)) throw new Error();
      setOpen({ start: { ...x, ID: idFrom(x.ID || x.NAME || "", usedIds) } });
    } catch {
      toast.error("This file is not a logic program");
    }
  };
  const running = run.data?.ITEMS || [];
  const places = h.data ? Array.from({ length: h.data.PROGRAMS_MAX }, (_, i) => i + 1) : [];
  const taken = devices.filter((x) => x.PORT === "LOGIC").map((x) => x.SLAVE);
  const free = places.filter((n) => !taken.includes(n));
  const turn = async (p, ENABLED) =>
    read2(p.DEVICE, async (stored) => {
      const { NUMBER: _, ...body } = stored;
      if (await sendNow("PUT", `/devices/${p.DEVICE}`, { ...body, ENABLED }, `${p.NAME}: ${ENABLED ? "runs" : "stopped"}`)) reload();
    });
  const read2 = async (number, then) => {
    try {
      await then((await axios.get(`/devices/${number}`)).data.DATA);
    } catch (e) {
      toast.error(errorText(e));
    }
  };
  return (
    <Page title="Logic builder" note={page.note} actions={change && ready && <Btn onClick={() => setStart(true)}><FiPlus /> NEW PROGRAM</Btn>}>
      {dialog}
      {start && <NewDialog onPick={begin} onClose={() => setStart(false)} />}
      {toRun && <RunDialog template={toRun} free={free} onClose={() => setToRun(null)} onDone={() => { setToRun(null); reload(); }} />}
      <ResourceState r={run} what="the running logic" />
      {run.data && h.data && (
        <Card title="Running programs" Icon={FiPlay} note={`${running.length} of ${h.data.PROGRAMS_MAX} program slots used`}>
          <Table
            head={["Slot", "Name", "State", "Scan time", "Longest scan", ""]} right={[3, 4]} empty="No program runs. Make a program below and press RUN."
            rows={running.map((p) => [
              p.SLOT,
              <span key="n"><b>{p.NAME}</b><span className="block text-xs text-mute">{p.TEMPLATE}</span></span>,
              <span key="s"><ProgramState p={p} />{p.ERROR && <span className="block text-xs text-mute mt-1">{sentence(p.ERROR)}</span>}</span>,
              `${p.CYCLE_MS} ms`,
              `${num(p.LONGEST_US / 1000, 1)} ms`,
              <span key="b" className="flex flex-wrap gap-2 justify-end">
                <Btn kind="light" aria-label={`Live view of ${p.NAME}`} onClick={() => setQuery({ DEVICE: String(p.DEVICE) })}>LIVE VIEW</Btn>
                {place && (p.STATE === "STOP"
                  ? <Btn kind="light" aria-label={`Start ${p.NAME}`} onClick={() => ask({ title: `Start ${p.NAME}?`, text: "The outputs are energised by the logic at once. Make sure that the machine is clear and safe to start.", yes: "START", run: () => turn(p, true) })}>START</Btn>
                  : <Btn kind="light" aria-label={`Stop ${p.NAME}`} onClick={() => turn(p, false)}>STOP</Btn>)}
                {place && <Btn kind="light" aria-label={`Remove ${p.NAME}`} onClick={() => ask({ title: `Remove ${p.NAME}?`, text: "The program stops and its outputs are de-energised. The template stays.", yes: "REMOVE", danger: true, run: async () => (await sendNow("DELETE", `/devices/${p.DEVICE}`)) && reload() })}>REMOVE</Btn>}
              </span>,
            ])}
          />
        </Card>
      )}
      <ResourceState r={t.data ? h : t} what="the templates" />
      {ready && (
        <Card
          title="Program templates" note={h.data.STORAGE_SIZE ? `Template storage: ${num(h.data.STORAGE_USED / 1024)} of ${num(h.data.STORAGE_SIZE / 1024)} KB used` : "Saved in the device"}
          actions={change && (
            <label className="px-4 py-2 min-h-[40px] rounded-box font-semibold text-sm inline-flex items-center border border-line cursor-pointer hover:bg-panel focus-within:outline focus-within:outline-2 focus-within:outline-accent">
              OPEN A FILE
              <input type="file" accept=".json" className="sr-only" aria-label="Open a file" onChange={(e) => { fromFile(e.target.files?.[0]); e.target.value = ""; }} />
            </label>
          )}
        >
          <Table
            head={["Name", "Tags", "Runs", ""]} right={[1, 2]} empty="No logic template yet. Press NEW PROGRAM."
            rows={programs.map((x) => [
              <span key="n"><b>{x.NAME}</b> <span className="text-mute">{x.ID}</span> {x.READY && <Badge>Ready</Badge>}</span>,
              x.POINTS,
              x.USED_BY,
              <span key="b" className="flex flex-wrap gap-2 justify-end">
                {place && <Btn aria-label={`Run ${x.NAME}`} disabled={!free.length} title={free.length ? undefined : "All program slots are used"} onClick={() => setToRun(x)}>RUN</Btn>}
                <Btn kind="light" aria-label={`${x.READY || !change ? "Show" : "Change"} ${x.NAME}`} onClick={() => openStored(x)}>{x.READY || !change ? "SHOW" : "CHANGE"}</Btn>
                {change && <Btn kind="light" aria-label={`Copy ${x.NAME}`} onClick={() => read(x.ID, (data) => setOpen({ start: { ...data, ID: idFrom(x.ID, usedIds) } }))}>COPY</Btn>}
                <Btn kind="light" aria-label={`Save ${x.NAME} as a file`} onClick={() => read(x.ID, (data) => saveFile(`${x.ID}.json`, JSON.stringify(data, null, 2), "application/json"))}>FILE</Btn>
                {!x.READY && change && <Btn kind="light" aria-label={`Delete ${x.NAME}`} disabled={x.USED_BY > 0} onClick={() => ask({ title: `Delete ${x.NAME}?`, text: "The template is removed from this device.", yes: "DELETE", danger: true, run: async () => (await sendNow("DELETE", `/templates/${x.ID}`)) && reload() })}>DELETE</Btn>}
              </span>,
            ])}
          />
        </Card>
      )}
      {h.data && <Hardware h={h.data} />}
    </Page>
  );
}
