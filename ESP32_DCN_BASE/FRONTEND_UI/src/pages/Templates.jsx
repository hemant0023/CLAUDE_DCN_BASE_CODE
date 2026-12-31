// Templates: what a kind of device can do. The ready ones cannot be changed, but a copy of them can.
import { useMemo, useState } from "react";
import toast from "react-hot-toast";
import { FiArrowUp, FiBookOpen, FiPlus } from "react-icons/fi";
import { Badge, Btn, Card, Dialog, Field, Grid, Note, Page, Pick, ResourceState, Table, saveFile, useConfirm } from "../ui";
import FormDialog from "../ui/formDialog";
import { FormProblem, LeaveGuard, SchemaFields, useSchemaForm } from "../ui/schemaForm";
import { errorText, may, send, sendNow, useResource } from "../lib/api";
import { CATEGORY_TEXT, COMMAND_FIELDS, POINT_FIELDS, TEMPLATE_FIELDS, pointHide } from "../lib/lists";
import { fromForm, toForm } from "../lib/schema";
import axios from "axios";
import { useNavigate } from "react-router-dom";

export const page = {
  to: "/templates", label: "Templates", note: "Registers and values of each kind of device", Icon: FiBookOpen, need: "TEMPLATES", group: "CONFIGURATION", order: 20,
};

const NEW = { ID: "", NAME: "", CATEGORY: "SENSOR", POINTS: [], COMMANDS: [] };
const FUNCTIONS = { 1: "coil", 2: "input bit", 3: "holding", 4: "input" };

/** A list of points or commands with its own window for one line. */
function Lines({ title, note, list, most, fields, hide, row, head, onChange, disabled, ready = (x) => x, back = (x) => x }) {
  const [edit, setEdit] = useState(null);
  const save = async (values) => {
    const line = back(values);
    if (list.some((x, i) => x.NAME === line.NAME && i !== edit)) {
      const error = new Error();
      error.response = { data: { ERROR: { FIELD: "NAME", REASON: "This short name is used already" } } };
      throw error;
    }
    onChange(edit === list.length ? [...list, line] : list.map((x, i) => (i === edit ? line : x)));
  };
  const up = (i) => onChange(list.map((x, k) => (k === i - 1 ? list[i] : k === i ? list[i - 1] : x)));
  return (
    <Card
      title={title}
      note={note}
      actions={!disabled && <Btn kind="light" disabled={list.length >= most} onClick={() => setEdit(list.length)}><FiPlus /> ADD</Btn>}
    >
      {edit !== null && (
        <FormDialog
          wide
          title={edit === list.length ? "New line" : list[edit].LABEL || list[edit].NAME}
          fields={fields}
          data={edit === list.length ? {} : ready(list[edit])}
          hide={hide}
          disabled={disabled}
          save={save}
          yes="USE"
          onClose={() => setEdit(null)}
        />
      )}
      <Table
        head={[...head, ""]}
        max="max-h-[480px]"
        rows={list.map((x, i) => [
          ...row(x),
          <span key="b" className="flex gap-2 justify-end">
            {!disabled && i > 0 && <Btn kind="light" className="!px-3" aria-label={`Move ${x.NAME} up`} onClick={() => up(i)}><FiArrowUp /></Btn>}
            <Btn kind="light" aria-label={`${disabled ? "Show" : "Change"} ${x.NAME}`} onClick={() => setEdit(i)}>{disabled ? "SHOW" : "CHANGE"}</Btn>
            {!disabled && <Btn kind="light" aria-label={`Remove ${x.NAME}`} onClick={() => onChange(list.filter((_, k) => k !== i))}>REMOVE</Btn>}
          </span>,
        ])}
      />
    </Card>
  );
}
const pointReady = (p) => ({ ...p, KIND: p.FORMULA ? "FORMULA" : "REGISTER" });
const pointBack = ({ KIND, ...p }) => p;

function Editor({ start, id, readOnly, choices, onClose, onSaved }) {
  const fields = useMemo(() => TEMPLATE_FIELDS(choices.CATEGORY).map((f) => (f.NAME === "ID" ? { ...f, DISABLED: !!id } : f)), [choices, id]);
  const form = useSchemaForm(fields, toForm(fields, start));
  const [points, setPoints] = useState(start.POINTS || []);
  const [commands, setCommands] = useState(start.COMMANDS || []);
  const [busy, setBusy] = useState(false);
  const [sure, setSure] = useState(false);
  const dirty = !readOnly && (!id || form.dirty || points !== start.POINTS || commands !== (start.COMMANDS || commands));
  const save = async (e) => {
    e.preventDefault();
    if (!form.check()) return;
    setBusy(true);
    try {
      const body = { ...fromForm(fields, form.value), ...(start.SLIDES && { SLIDES: start.SLIDES }), POINTS: points, COMMANDS: commands };
      await send(id ? "PUT" : "POST", id ? `/templates/${id}` : "/templates", body);
      toast.success("Template saved");
      onSaved();
    } catch (error) {
      form.refuse(error);
      setBusy(false);
    }
  };
  return (
    <form onSubmit={save} noValidate className="space-y-4">
      <LeaveGuard when={dirty && !busy} />
      {sure && (
        <Dialog title="Close without saving?" onClose={() => setSure(false)}>
          <p className="text-sm mb-5">This template is not saved yet.</p>
          <div className="flex justify-end gap-2">
            <Btn kind="light" onClick={() => setSure(false)}>STAY HERE</Btn>
            <Btn kind="red" onClick={onClose}>CLOSE</Btn>
          </div>
        </Dialog>
      )}
      <Card title={id || "New template"}><SchemaFields form={form} disabled={readOnly || busy} /></Card>
      <Lines
        title="Values"
        note={`Up to ${choices.POINTS_MAX}. A calculation can use the lines above it`}
        list={points}
        most={choices.POINTS_MAX}
        fields={POINT_FIELDS}
        hide={pointHide}
        ready={pointReady}
        back={pointBack}
        onChange={setPoints}
        disabled={readOnly}
        head={["Short name", "Name", "Unit", "From", "Type", "Factor"]}
        row={(p) => [
          p.NAME,
          p.LABEL || "",
          p.UNIT || "",
          p.FORMULA || `${p.ADDRESS} (${FUNCTIONS[p.FUNCTION || 3]})`,
          p.FORMULA ? "Calculation" : `${p.TYPE || "U16"}${p.WRITE ? ", can be changed" : ""}`,
          p.FORMULA ? "" : p.SCALE ?? 1,
        ]}
      />
      <Lines
        title="Commands"
        note={`Up to ${choices.COMMANDS_MAX}, such as start, stop or reset`}
        list={commands}
        most={choices.COMMANDS_MAX}
        fields={COMMAND_FIELDS}
        onChange={setCommands}
        disabled={readOnly}
        head={["Short name", "Text", "Address", "Value"]}
        row={(c) => [c.NAME, c.LABEL || "", c.ADDRESS, c.VALUE]}
      />
      <FormProblem form={form} />
      <div className="flex justify-end gap-2">
        <Btn kind="light" onClick={() => (dirty ? setSure(true) : onClose())}>{readOnly ? "CLOSE" : "CANCEL"}</Btn>
        {!readOnly && <Btn type="submit" busy={busy} disabled={!points.length || !dirty}>SAVE</Btn>}
      </div>
    </form>
  );
}

export default function Templates() {
  const r = useResource("/templates");
  const [open, setOpen] = useState(null);
  const [kind, setKind] = useState("ALL");
  const [find, setFind] = useState("");
  const [dialog, ask] = useConfirm();
  const navigate = useNavigate();
  const change = may("TEMPLATES", "CONFIGURE");
  const read = async (id, then) => {
    try {
      then((await axios.get(`/templates/${id}`)).data.DATA);
    } catch (e) {
      toast.error(errorText(e));
    }
  };
  const close = () => setOpen(null);
  const saved = () => {
    close();
    r.reload();
  };
  const fromFile = async (file) => {
    if (!file) return;
    try {
      const t = JSON.parse(await file.text());
      if (!t.ID || !Array.isArray(t.POINTS)) throw new Error();
      setOpen({ start: t });
    } catch {
      toast.error("This file is not a template");
    }
  };
  const list = (r.data?.ITEMS || []).filter(
    (t) => (kind === "ALL" || t.CATEGORY === kind) && (!find || `${t.ID} ${t.NAME} ${t.MAKER}`.toLowerCase().includes(find.toLowerCase()))
  );
  if (open) {
    return (
      <Page title="Templates" note="What a kind of device can do">
        <Editor {...open} choices={r.data.CHOICES} onClose={close} onSaved={saved} />
      </Page>
    );
  }
  return (
    <Page
      title="Templates"
      note="What a kind of device can do. A new kind needs no new firmware"
      actions={change && r.data && <Btn onClick={() => setOpen({ start: NEW })}><FiPlus /> NEW TEMPLATE</Btn>}
    >
      {dialog}
      <ResourceState r={r} what="the templates" />
      {r.data && (
        <>
          <Note>The ready templates come from documents of the makers. Compare the values with the display of the device before you use them.</Note>
          <Grid>
            <Pick label="Kind" value={kind} onChange={setKind} options={[{ value: "ALL", label: "All" }, ...r.data.CHOICES.CATEGORY.map((value) => ({ value, label: CATEGORY_TEXT[value] || value }))]} />
            <Field label="Find" value={find} onChange={setFind} placeholder="Name, maker" />
            {change && (
              <Field label="Open a template file" type="file" accept=".json" value={undefined} onChange={() => {}} onClick={(e) => { e.currentTarget.value = ""; }} onInput={(e) => fromFile(e.target.files?.[0])} />
            )}
          </Grid>
          <Table
            head={["Name", "Maker", "Kind", "Values", "Used by", ""]}
            right={[3, 4]}
            rows={list.map((t) => [
              <span key="n"><b>{t.NAME}</b> <span className="text-mute">{t.ID}</span> {t.READY && <Badge>Ready</Badge>}</span>,
              t.MAKER,
              `${CATEGORY_TEXT[t.CATEGORY] || t.CATEGORY}${t.LOGIC ? ", logic" : ""}`,
              t.POINTS,
              t.USED_BY,
              <span key="b" className="flex flex-wrap gap-2 justify-end">
                {/* Tags and rungs have a page of their own. */}
                {t.LOGIC && <Btn kind="light" aria-label={`Open the logic of ${t.NAME}`} onClick={() => navigate(`/logic?TEMPLATE=${t.ID}`)}>OPEN LOGIC</Btn>}
                {!t.LOGIC && (t.READY || !change) && <Btn kind="light" aria-label={`Show ${t.NAME}`} onClick={() => read(t.ID, (x) => setOpen({ start: x, id: t.ID, readOnly: true }))}>SHOW</Btn>}
                {!t.LOGIC && !t.READY && change && <Btn kind="light" aria-label={`Change ${t.NAME}`} onClick={() => read(t.ID, (x) => setOpen({ start: x, id: t.ID }))}>CHANGE</Btn>}
                {!t.LOGIC && change && <Btn kind="light" aria-label={`Copy ${t.NAME}`} onClick={() => read(t.ID, (x) => setOpen({ start: { ...x, ID: "" } }))}>COPY</Btn>}
                <Btn kind="light" aria-label={`Save ${t.NAME} as a file`} onClick={() => read(t.ID, (x) => saveFile(`${t.ID}.json`, JSON.stringify(x, null, 2), "application/json"))}>FILE</Btn>
                {!t.READY && change && (
                  <Btn
                    kind="light"
                    aria-label={`Delete ${t.NAME}`}
                    disabled={t.USED_BY > 0}
                    onClick={() => ask({
                      title: `Delete ${t.NAME}?`, text: "The template is removed from this device.", yes: "DELETE", danger: true,
                      run: async () => (await sendNow("DELETE", `/templates/${t.ID}`)) && r.reload(),
                    })}
                  >
                    DELETE
                  </Btn>
                )}
              </span>,
            ])}
          />
        </>
      )}
    </Page>
  );
}
