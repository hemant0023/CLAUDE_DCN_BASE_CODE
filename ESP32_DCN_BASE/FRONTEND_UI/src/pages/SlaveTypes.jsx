// Slave types: own types for "Add a slave", with their questions and answers. The types of the web pages (SERVER/SETUP) can be copied, not changed.
import { useState } from "react";
import axios from "axios";
import toast from "react-hot-toast";
import { FiLayers, FiPlus, FiTrash2 } from "react-icons/fi";
import { Badge, Btn, Card, Check, Dialog, Field, Grid, Note, Page, Pick, ResourceState, Table, saveFile, useConfirm } from "../ui";
import { LeaveGuard } from "../ui/schemaForm";
import RegisterTable from "../components/RegisterTable";
import { errorText, may, send, sendNow, useResource } from "../lib/api";
import { sentence } from "../lib/labels";
import { ORDERS, PORTS } from "../lib/lists";
import { idFrom } from "../lib/logic";

export const page = {
  to: "/slave-types", label: "Slave types", note: "Own types for the setup of slaves", Icon: FiLayers, need: "TEMPLATES", group: "CONFIGURATION", order: 25,
};

const ID_MOST = 15;
const DEPTH_MOST = 5; // of the device, see SETUP_MENU.c
const ANY = { value: "", label: "Asked when a slave is added" };
const SETS = [
  ["PROTOCOL", "Protocol", [{ value: "MODBUS_RTU", label: "Modbus RTU" }, { value: "MODBUS_ASCII", label: "Modbus ASCII" }]],
  ["BAUD_RATE", "Speed", [1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200].map((v) => ({ value: v, label: `${v} baud` }))],
  ["PARITY", "Parity", [{ value: "NONE", label: "None" }, { value: "EVEN", label: "Even" }, { value: "ODD", label: "Odd" }]],
  ["WORD_ORDER", "Word order", ORDERS],
];
const drop = (o, k) => {
  const { [k]: _, ...rest } = o;
  return rest;
};
const put = (o, k, v) => (v === "" || v === undefined ? drop(o, k) : { ...o, [k]: v });
/** A new line gets its ID from its name when it is saved. IDs that are there stay, because stored slaves and files know them. */
const withIds = (steps) => {
  const named = (list, fn) => {
    const used = list.map((x) => x.ID).filter(Boolean);
    return list.map((x) => {
      const ID = x.ID || idFrom(x.LABEL, used);
      used.push(ID);
      return fn({ ...x, ID });
    });
  };
  return named(steps, (s) => ({ ...s, OPTIONS: named(s.OPTIONS, (o) => (o.STEPS ? { ...o, STEPS: withIds(o.STEPS) } : o)) }));
};
/** What is not complete. "" when it can be saved. */
const problem = (steps, path = "") => {
  for (const [i, s] of steps.entries()) {
    const here = `${path}Question ${i + 1}`;
    if (!s.LABEL.trim()) return `${here} needs a text`;
    if (!s.OPTIONS.length) return `${here} needs an answer`;
    for (const [k, o] of s.OPTIONS.entries()) {
      if (!o.LABEL.trim()) return `${here}, answer ${k + 1} needs a text`;
      if (o.TEMPLATE === "") return `${here}, ${o.LABEL}: choose a template`;
      const deeper = o.STEPS && problem(o.STEPS, `${here}, ${o.LABEL}: `);
      if (deeper) return deeper;
    }
  }
  return "";
};

function Option({ o, n, templates, depth, onChange, onRemove, disabled }) {
  const [registers, setRegisters] = useState(false);
  const gives = o.TEMPLATE !== undefined ? "TEMPLATE" : o.DEFAULT ? "OWN" : "NOTHING";
  const set = (k, v) => onChange(put(o, k, v));
  const sets = o.SET || {};
  const setIn = (patch) => onChange(put(o, "SET", Object.keys(patch).length ? patch : undefined));
  const template = templates.find((t) => t.ID === o.TEMPLATE);
  const logic = !!template?.LOGIC;
  const kind = (to) => {
    const base = drop(drop(o, "TEMPLATE"), "DEFAULT");
    if (sets.PORT === "LOGIC") base.SET = drop(sets, "PORT");
    onChange(to === "TEMPLATE" ? { ...base, TEMPLATE: "" } : to === "OWN" ? { ...base, DEFAULT: { POINTS: [{ NAME: "VALUE_1", FUNCTION: 3, ADDRESS: 0, TYPE: "U16" }] } } : base);
  };
  const choose = (TEMPLATE) => {
    const isLogic = templates.find((t) => t.ID === TEMPLATE)?.LOGIC;
    const port = isLogic ? "LOGIC" : sets.PORT === "LOGIC" ? undefined : sets.PORT;
    const SET = put(sets, "PORT", port);
    onChange(put({ ...o, TEMPLATE }, "SET", Object.keys(SET).length ? SET : undefined));
  };
  return (
    <details open={!o.ID || undefined} className="border border-line rounded-box px-3 bg-bg">
      <summary className="cursor-pointer min-h-[44px] flex items-center gap-2 text-sm">
        <span className="flex-1 min-w-0"><b>{o.LABEL || `Answer ${n}`}</b> <span className="text-mute">{template ? `${template.NAME}` : gives === "OWN" ? "own values" : ""}{o.STEPS?.length ? ` ${o.STEPS.length} more ${o.STEPS.length === 1 ? "question" : "questions"}` : ""}</span></span>
        <span className="text-accent font-semibold">{disabled ? "Show" : "Change"}</span>
      </summary>
      <div className="space-y-3 pb-3">
        {registers && (
          <RegisterTable title={`Values of ${o.LABEL || "this answer"}`} points={o.DEFAULT.POINTS} yes="USE" onClose={() => setRegisters(false)} save={async (POINTS) => onChange({ ...o, DEFAULT: { ...o.DEFAULT, POINTS } })} />
        )}
        <Grid>
          <Field label="Answer" value={o.LABEL} maxLength={31} disabled={disabled} placeholder="Such as EM2M" onChange={(v) => onChange({ ...o, LABEL: v })} />
          <Field label="Note" value={o.NOTE} maxLength={95} disabled={disabled} onChange={(v) => set("NOTE", v)} />
          <Pick label="This answer gives" value={gives} disabled={disabled} onChange={kind} options={[{ value: "TEMPLATE", label: "A template" }, { value: "OWN", label: "Own values, filled in by the person" }, { value: "NOTHING", label: "Only the settings below or more questions" }]} />
          {gives === "TEMPLATE" && <Pick label="Template" value={o.TEMPLATE} disabled={disabled} onChange={choose} options={templates.map((t) => ({ value: t.ID, label: `${t.NAME}${t.MAKER ? `, ${t.MAKER}` : ""}${t.LOGIC ? " (logic)" : ""}` }))} />}
          {gives === "OWN" && <div className="sm:pt-6"><Btn kind="light" disabled={disabled} onClick={() => setRegisters(true)}>PROPOSED VALUES ({o.DEFAULT.POINTS?.length || 0})</Btn></div>}
        </Grid>
        {logic ? <p className="text-sm text-mute">A logic program runs on this device itself, so it needs no line and no address.</p> : (
          <Grid cols="sm:grid-cols-2 lg:grid-cols-5">
            <Pick label="Connected to" value={sets.PORT || ""} disabled={disabled} onChange={(v) => setIn(put(sets, "PORT", v))} options={[ANY, ...PORTS.filter((p) => p.value !== "LOGIC" && p.value !== "BOARD")]} />
            {SETS.map(([k, label, options]) => <Pick key={k} label={label} value={sets[k] ?? ""} disabled={disabled} onChange={(v) => setIn(put(sets, k, v))} options={[{ value: "", label: "As it is" }, ...options]} />)}
          </Grid>
        )}
        {(o.STEPS?.length > 0 || (depth < DEPTH_MOST && !disabled)) && (
          <Check label="More questions after this answer" value={!!o.STEPS?.length} disabled={disabled} onChange={(on) => onChange(put(o, "STEPS", on ? [{ LABEL: "", OPTIONS: [] }] : undefined))} />
        )}
        {o.STEPS?.length > 0 && <Steps list={o.STEPS} templates={templates} depth={depth + 1} disabled={disabled} onChange={(STEPS) => onChange(put(o, "STEPS", STEPS.length ? STEPS : undefined))} />}
        {!disabled && <div className="flex justify-end"><Btn kind="light" className="!text-bad" onClick={onRemove}><FiTrash2 /> REMOVE ANSWER</Btn></div>}
      </div>
    </details>
  );
}
/** Questions one after the other. An answer can have questions of its own. */
function Steps({ list, templates, depth, onChange, disabled }) {
  const change = (i, patch) => onChange(list.map((s, k) => (k === i ? { ...s, ...patch } : s)));
  return (
    <div className={`space-y-3 ${depth > 1 ? "border-l-2 border-accent pl-3" : ""}`}>
      {list.map((s, i) => (
        <fieldset key={i} className="rounded-card border border-line bg-panel p-3 min-w-0 space-y-3">
          <div className="flex items-end gap-2">
            <div className="flex-1 min-w-0"><Field label={`Question ${i + 1}`} value={s.LABEL} maxLength={31} disabled={disabled} placeholder="Such as Company, Model" onChange={(LABEL) => change(i, { LABEL })} /></div>
            {!disabled && <Btn kind="light" className="!px-3 !min-h-[44px] !text-bad" aria-label={`Remove question ${s.LABEL || i + 1}`} onClick={() => onChange(list.filter((_, k) => k !== i))}><FiTrash2 /></Btn>}
          </div>
          {s.OPTIONS.map((o, k) => (
            <Option
              key={k} o={o} n={k + 1} templates={templates} depth={depth} disabled={disabled}
              onChange={(next) => change(i, { OPTIONS: s.OPTIONS.map((x, m) => (m === k ? next : x)) })} onRemove={() => change(i, { OPTIONS: s.OPTIONS.filter((_, m) => m !== k) })}
            />
          ))}
          {!disabled && <Btn kind="light" onClick={() => change(i, { OPTIONS: [...s.OPTIONS, { LABEL: "", TEMPLATE: "" }] })}><FiPlus /> ADD ANSWER</Btn>}
        </fieldset>
      ))}
      {!disabled && <Btn kind="light" onClick={() => onChange([...list, { LABEL: "", OPTIONS: [] }])}><FiPlus /> ADD QUESTION</Btn>}
    </div>
  );
}

function Editor({ start, id, readOnly, types, templates, onClose, onSaved }) {
  const [x, setX] = useState(start);
  const [bad, setBad] = useState("");
  const [busy, setBusy] = useState(false);
  const [sure, setSure] = useState(false);
  const dirty = !readOnly && (!id || x !== start);
  const set = (patch) => {
    setX({ ...x, ...patch });
    setBad("");
  };
  const save = async (e) => {
    e.preventDefault();
    const why = !x.LABEL.trim() ? "The type needs a name" : problem(x.STEPS);
    if (why) return setBad(why);
    setBusy(true);
    const body = { ...x, ID: id || idFrom(x.ID || x.LABEL, types.map((t) => t.ID), ID_MOST), STEPS: withIds(x.STEPS) };
    try {
      await send(id ? "PUT" : "POST", id ? `/setup-menu/${id}` : "/setup-menu", body);
      toast.success("Slave type saved");
      onSaved();
    } catch (error) {
      setBad(errorText(error));
      setBusy(false);
    }
  };
  return (
    <form onSubmit={save} noValidate className="space-y-4">
      <LeaveGuard when={dirty && !busy} />
      {sure && (
        <Dialog title="Close without saving?" onClose={() => setSure(false)}>
          <p className="text-sm mb-5">Your changes are not saved yet.</p>
          <div className="flex justify-end gap-2">
            <Btn kind="light" onClick={() => setSure(false)}>STAY HERE</Btn>
            <Btn kind="red" onClick={onClose}>CLOSE</Btn>
          </div>
        </Dialog>
      )}
      <Card title={id || "New slave type"}>
        <Grid>
          <Field label="Name" value={x.LABEL} maxLength={31} disabled={readOnly} placeholder="Such as Chiller" onChange={(LABEL) => set({ LABEL })} />
          <Field label="Note" value={x.NOTE} maxLength={95} disabled={readOnly} onChange={(v) => setX(put(x, "NOTE", v))} />
          <Pick
            label="Works" value={x.GROUP || ""} disabled={readOnly} onChange={(v) => setX(put(x, "GROUP", v))}
            options={[{ value: "", label: "Together with the other slaves" }, { value: "CUSTOM_CONTROLLER", label: "Alone, as a custom controller" }]}
          />
        </Grid>
      </Card>
      <Card title="Questions and answers" note="They come one after the other when a slave of this type is added. The last answer gives the template.">
        <Steps list={x.STEPS} templates={templates} depth={1} disabled={readOnly} onChange={(STEPS) => set({ STEPS })} />
      </Card>
      {bad && <Note kind="error">{bad}</Note>}
      <div className="flex justify-end gap-2">
        <Btn kind="light" onClick={() => (dirty ? setSure(true) : onClose())}>{readOnly ? "CLOSE" : "CANCEL"}</Btn>
        {!readOnly && <Btn type="submit" busy={busy} disabled={!dirty}>SAVE</Btn>}
      </div>
    </form>
  );
}

const NEW = { LABEL: "", STEPS: [{ LABEL: "Model", OPTIONS: [{ LABEL: "", TEMPLATE: "" }] }] };
export default function SlaveTypes() {
  const r = useResource("/setup-menu");
  const t = useResource("/templates");
  const [open, setOpen] = useState(null);
  const [dialog, ask] = useConfirm();
  const change = may("TEMPLATES", "CONFIGURE");
  const types = r.data?.ITEMS || [];
  const read = async (id, then) => {
    try {
      then((await axios.get(`/setup-menu/${id}`)).data.DATA);
    } catch (e) {
      toast.error(errorText(e));
    }
  };
  const fromFile = async (file) => {
    if (!file) return;
    try {
      const x = JSON.parse(await file.text());
      if (!x.LABEL || !Array.isArray(x.STEPS)) throw new Error();
      setOpen({ start: x });
    } catch {
      toast.error("This file is not a slave type");
    }
  };
  if (open) {
    const close = () => setOpen(null);
    return (
      <Page title="Slave types" note={page.note}>
        <Editor {...open} types={types} templates={t.data.ITEMS} onClose={close} onSaved={() => { close(); r.reload(); }} />
      </Page>
    );
  }
  const loaded = r.data && t.data;
  return (
    <Page title="Slave types" note="What can be chosen when a slave is added" actions={change && loaded && <Btn onClick={() => setOpen({ start: NEW })}><FiPlus /> NEW TYPE</Btn>}>
      {dialog}
      {!loaded && <ResourceState r={r.data ? t : r} what="the types" />}
      {loaded && (
        <Card
          title="Types"
          actions={change && (
            <label className="px-4 py-2 min-h-[40px] rounded-box font-semibold text-sm inline-flex items-center border border-line cursor-pointer hover:bg-panel focus-within:outline focus-within:outline-2 focus-within:outline-accent">
              OPEN A FILE
              <input type="file" accept=".json" className="sr-only" aria-label="Open a file" onChange={(e) => { fromFile(e.target.files?.[0]); e.target.value = ""; }} />
            </label>
          )}
        >
          <Table
            head={["Name", "Note", "Works", ""]}
            rows={types.map((x) => [
              <span key="n"><b>{x.LABEL}</b> <span className="text-mute">{x.ID}</span> {!x.OWN && <Badge>Ready</Badge>}</span>,
              x.ERROR ? `Its file has a mistake: ${sentence(x.ERROR)}` : x.NOTE || "",
              x.TOGETHER ? "With other types" : "Alone",
              <span key="b" className="flex flex-wrap gap-2 justify-end">
                {!x.ERROR && <Btn kind="light" aria-label={`${x.OWN && change ? "Change" : "Show"} ${x.LABEL}`} onClick={() => read(x.ID, (data) => setOpen({ start: data, id: x.ID, readOnly: !x.OWN || !change }))}>{x.OWN && change ? "CHANGE" : "SHOW"}</Btn>}
                {!x.ERROR && change && <Btn kind="light" aria-label={`Copy ${x.LABEL}`} onClick={() => read(x.ID, (data) => setOpen({ start: { ...data, LABEL: `${data.LABEL} copy`.slice(0, 31) } }))}>COPY</Btn>}
                {!x.ERROR && <Btn kind="light" aria-label={`Save ${x.LABEL} as a file`} onClick={() => read(x.ID, (data) => saveFile(`${x.ID}.json`, JSON.stringify(data, null, 2), "application/json"))}>FILE</Btn>}
                {x.OWN && change && <Btn kind="light" aria-label={`Delete ${x.LABEL}`} onClick={() => ask({ title: `Delete ${x.LABEL}?`, text: "It cannot be chosen any more. Its templates stay.", yes: "DELETE", danger: true, run: async () => (await sendNow("DELETE", `/setup-menu/${x.ID}`)) && r.reload() })}>DELETE</Btn>}
              </span>,
            ])}
          />
        </Card>
      )}
    </Page>
  );
}
