// The editor of one logic template: its name, its tags and its rungs.
import { useMemo, useRef, useState } from "react";
import toast from "react-hot-toast";
import { FiArrowDown, FiArrowUp, FiCopy, FiPlus, FiPower, FiTrash2 } from "react-icons/fi";
import { Badge, Btn, Card, Dialog, Note, Table } from "../../ui";
import { FormProblem, LeaveGuard, SchemaFields, useSchemaForm } from "../../ui/schemaForm";
import { errorText, send } from "../../lib/api";
import { TEMPLATE_FIELDS } from "../../lib/lists";
import { KINDS, lineOf, moveItem, placeText, putItem, renameTag, usesOf } from "../../lib/logic";
import { fromForm, toForm } from "../../lib/schema";
import ItemDialog from "./ItemDialog";
import GateDialog from "./GateDialog";
import Ladder from "./Ladder";
import Palette from "./Palette";
import StructuredText from "./StructuredText";
import TagDialog from "./TagDialog";

const HEAD = ["ID", "NAME", "CATEGORY", "NOTE"];
const CYCLE = { NAME: "CYCLE_MS", LABEL: "Scan time", TYPE: "NUMBER", MIN: 20, MAX: 5000, DECIMALS: 0, DEFAULT: 100, UNIT: "ms", HINT: "100 ms suits most applications" };
const pinOf = (t) => t.PIN || (t.CHANNEL ? `${t.KIND}${t.CHANNEL}` : null);

const Tool = ({ Icon, label, red, on, ...p }) => (
  <button type="button" aria-label={label} title={label} aria-pressed={on} className={`h-9 w-9 grid place-items-center rounded-box border border-line enabled:hover:bg-tint disabled:opacity-40 ${red ? "text-bad" : "text-ink"} ${on ? "bg-warn-soft" : "bg-bg"}`} {...p}>
    <Icon size={16} aria-hidden="true" />
  </button>
);

/** start: a template with LOGIC. id: it is stored under this ID. used: the number of devices that run it. */
export default function ProgramEditor({ start, id, used = 0, readOnly, choices, hardware, devices, onClose, onSaved }) {
  const fields = useMemo(
    () => [...TEMPLATE_FIELDS(choices.CATEGORY).filter((f) => HEAD.includes(f.NAME)).map((f) => (f.NAME === "ID" ? { ...f, DISABLED: !!id } : f)), CYCLE],
    [choices, id]
  );
  const form = useSchemaForm(fields, toForm(fields, { ...start, CYCLE_MS: start.LOGIC.CYCLE_MS }));
  const [x, setX] = useState({ tags: start.LOGIC.TAGS, rungs: start.LOGIC.RUNGS || [] });
  const [tag, setTag] = useState(null); // the place in the list of tags
  const [item, setItem] = useState(null); // { rung, where, part: of the toolbar }
  const [part, setPart] = useState(null); // chosen in the toolbar: { kind, type }
  const [wrong, setWrong] = useState(null); // { list, line } that the device refused
  const [busy, setBusy] = useState(false);
  const [sure, setSure] = useState(false);
  const first = useRef(x);
  const { tags, rungs } = x;
  const dirty = !readOnly && (!id || form.dirty || x !== first.current);
  const ownPins = useMemo(() => (used ? start.LOGIC.TAGS.map(pinOf).filter(Boolean) : []), [start, used]);
  const change = (next) => {
    setX({ ...x, ...next });
    setWrong(null);
  };
  const setRung = (i, rung) => change({ rungs: rungs.map((r, k) => (k === i ? rung : r)) });
  const saveTag = (next) => {
    const old = tags[tag];
    if (!old) return change({ tags: [...tags, next] });
    const list = tags.map((t, i) => (i === tag ? next : t));
    change(old.NAME === next.NAME ? { tags: list } : renameTag(old.NAME, next.NAME, list, rungs));
  };
  const save = async (e) => {
    e.preventDefault();
    if (!form.check()) return;
    setBusy(true);
    setWrong(null);
    const { CYCLE_MS, ...head } = fromForm(fields, form.value);
    const rest = Object.fromEntries(["MAKER", "SLIDES"].filter((k) => start[k]).map((k) => [k, start[k]]));
    try {
      await send(id ? "PUT" : "POST", id ? `/templates/${id}` : "/templates", { ...rest, ...head, LOGIC: { CYCLE_MS, TAGS: tags, RUNGS: rungs } });
      toast.success("Logic saved");
      onSaved(head.ID);
    } catch (error) {
      form.refuse(error);
      setWrong(lineOf(errorText(error)));
      setBusy(false);
    }
  };
  const move = (i, by) => {
    const list = [...rungs];
    [list[i], list[i + by]] = [list[i + by], list[i]];
    change({ rungs: list });
  };
  const listOf = (rung, w) => (w.o !== undefined ? rung?.OUT : rung?.IN?.[w.g]?.[w.b]) || [];
  const at = item && (item.where.o ?? item.where.c);
  const line = item && listOf(rungs[item.rung], item.where);
  const open = (rung) => (readOnly ? undefined : (where, fresh) => setItem({ rung, where, part: fresh ? part : null }));
  const badLine = (list, i) => wrong?.list === list && wrong.line === i + 1;
  /** tag: a new internal tag that was made together with it. */
  const saveItem = (next, tag) => {
    change({ rungs: rungs.map((r, k) => (k === item.rung ? putItem(r, item.where, next) : r)), ...(tag && { tags: [...tags, tag] }) });
    setPart(null);
  };
  const tagsFull = tags.length >= hardware.TAGS_MAX;
  const rungsFull = rungs.length >= hardware.RUNGS_MAX;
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
      {tag !== null && <TagDialog tag={tags[tag] || {}} others={tags.filter((_, i) => i !== tag)} hardware={hardware} devices={devices} ownPins={ownPins} save={saveTag} onClose={() => setTag(null)} />}
      {item && ["gate", "math"].includes(item.part?.kind) && (
        <GateDialog
          part={item.part} tags={tags} slaves={devices} onClose={() => setItem(null)}
          save={(next) => { setRung(item.rung, putItem(rungs[item.rung], item.where, next)); setPart(null); }}
        />
      )}
      {item && !["gate", "math"].includes(item.part?.kind) && (
        <ItemDialog
          type={item.part?.type} full={tagsFull}
          out={item.where.o !== undefined} item={line[at] || null} tags={tags} slaves={devices} onClose={() => setItem(null)}
          save={saveItem} remove={() => setRung(item.rung, putItem(rungs[item.rung], item.where, null))}
          before={at > 0 && !!line[at]} after={at < line.length - 1} move={(by) => setRung(item.rung, moveItem(rungs[item.rung], item.where, by))}
        />
      )}
      {used > 0 && !readOnly && <Note kind="warn">This logic is running. When you save, it stops for a moment and starts again with the changes. Retentive values are kept.</Note>}
      <Card title={id || "New logic program"}><SchemaFields form={form} disabled={readOnly || busy} /></Card>
      <Card
        title="Tag list" note={`Inputs, outputs, flags, parameters, timers and counters. ${tags.length} of ${hardware.TAGS_MAX}`}
        actions={!readOnly && <Btn kind="light" disabled={tagsFull} onClick={() => setTag(tags.length)}><FiPlus /> ADD TAG</Btn>}
      >
        <Table
          head={["Tag", "Description", "Type", "Address", "Rungs", ""]}
          max="max-h-[420px]" empty="No tag yet. Start with the field inputs and outputs."
          rows={tags.map((t, i) => {
            const uses = usesOf(t.NAME, tags, rungs);
            const inUse = uses.rungs.length + uses.tags.length > 0;
            return [
              <span key="n"><b className={badLine("TAGS", i) ? "text-bad" : ""}>{t.NAME}</b> {badLine("TAGS", i) && <Badge kind="bad">Refused</Badge>}</span>,
              t.LABEL || "",
              <span key="k">{KINDS[t.KIND].label}{t.INTERLOCK?.length > 0 && <span className="block text-xs text-mute">Interlocked with {t.INTERLOCK.join(", ")}</span>}{t.WRITE && t.KIND !== "SLAVE" && <span className="block text-xs text-mute">Operator can change it</span>}</span>,
              placeText(t, devices) || "Internal",
              uses.rungs.join(", "),
              !readOnly && (
                <span key="b" className="flex gap-2 justify-end">
                  <Btn kind="light" aria-label={`Change tag ${t.NAME}`} onClick={() => setTag(i)}>CHANGE</Btn>
                  <Btn kind="light" aria-label={`Remove tag ${t.NAME}`} title={inUse ? "A rung or an interlock uses it" : undefined} disabled={inUse} onClick={() => change({ tags: tags.filter((_, k) => k !== i) })}>REMOVE</Btn>
                </span>
              ),
            ];
          })}
        />
      </Card>
      <Card
        title="Ladder diagram" note={readOnly ? "Scanned from the first rung to the last" : "Choose a component, then press a marked place in a rung. On a computer it can be dragged too. Press an element to change it."}
        actions={!readOnly && <Btn kind="light" disabled={rungsFull || !tags.length} onClick={() => change({ rungs: [...rungs, { IN: [], OUT: [] }] })}><FiPlus /> ADD RUNG</Btn>}
      >
        {!readOnly && tags.length > 0 && <Palette part={part} onPick={setPart} />}
        {!rungs.length && <p className="text-sm text-mute py-4 text-center">{tags.length ? "No rung yet. Press ADD RUNG." : "Add the tags first, then the rungs."}</p>}
        <ol className="space-y-3">
          {rungs.map((r, i) => (
            <li key={i} aria-label={`Rung ${i + 1}`} className={`border rounded-card min-w-0 ${badLine("RUNGS", i) ? "border-bad" : "border-line"}`}>
              <div className="flex flex-wrap items-center gap-2 px-3 py-2 border-b border-line bg-panel rounded-t-card">
                <span className="font-semibold text-sm tabular-nums">{i + 1}</span>
                {readOnly ? <span className="flex-1 text-sm">{r.NOTE}</span> : (
                  <input
                    aria-label={`Note of rung ${i + 1}`} placeholder="Rung comment" maxLength={63} value={r.NOTE || ""}
                    onChange={(e) => { const { NOTE: _, ...rest } = r; setRung(i, e.target.value ? { NOTE: e.target.value, ...rest } : rest); }}
                    className="flex-1 min-w-[140px] h-9 px-2 rounded-box border border-transparent hover:border-line focus:border-line bg-transparent focus:bg-bg text-sm text-ink"
                  />
                )}
                {badLine("RUNGS", i) && <Badge kind="bad">Refused</Badge>}
                {r.OFF && <Badge>Disabled</Badge>}
                {!readOnly && (
                  <span className="flex gap-1">
                    <Tool Icon={FiArrowUp} label={`Move rung ${i + 1} up`} disabled={!i} onClick={() => move(i, -1)} />
                    <Tool Icon={FiArrowDown} label={`Move rung ${i + 1} down`} disabled={i === rungs.length - 1} onClick={() => move(i, 1)} />
                    <Tool Icon={FiPower} label={r.OFF ? `Enable rung ${i + 1}` : `Disable rung ${i + 1}`} on={!!r.OFF} onClick={() => { const { OFF, ...rest } = r; setRung(i, OFF ? rest : { ...rest, OFF: true }); }} />
                    <Tool Icon={FiCopy} label={`Copy rung ${i + 1}`} disabled={rungsFull} onClick={() => change({ rungs: [...rungs.slice(0, i + 1), structuredClone(r), ...rungs.slice(i + 1)] })} />
                    <Tool Icon={FiTrash2} red label={`Remove rung ${i + 1}`} onClick={() => change({ rungs: rungs.filter((_, k) => k !== i) })} />
                  </span>
                )}
              </div>
              <div className="px-2"><Ladder rung={r} tags={tags} slaves={devices} open={open(i)} part={part} /></div>
            </li>
          ))}
        </ol>
      </Card>
      <StructuredText logic={{ TAGS: tags, RUNGS: rungs }} />
      <FormProblem form={form} />
      <div className="flex justify-end gap-2">
        <Btn kind="light" onClick={() => (dirty ? setSure(true) : onClose())}>{readOnly ? "CLOSE" : "CANCEL"}</Btn>
        {!readOnly && <Btn type="submit" busy={busy} disabled={!dirty || !tags.length}>SAVE</Btn>}
      </div>
    </form>
  );
}
